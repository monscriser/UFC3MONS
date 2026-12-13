#pragma once

#include "ufc_library.h"
#include <cctype>
#include <regex>

namespace ufc::diagnostic {
using Entry = std::pair<std::string, std::string>;
using Entries = std::vector<Entry>;

inline constexpr auto Unavailable = "unavailable";
inline constexpr size_t MaxLogBytes = 512 * 1024;

inline std::string Tail(const fs::path& file) {
  std::error_code error;
  if (!fs::is_regular_file(fs::symlink_status(file, error))) return {};
  std::ifstream input(file, std::ios::binary | std::ios::ate);
  const auto size = input.tellg();
  if (size <= 0) return {};
  const auto bytes = std::min(static_cast<std::streamoff>(size), static_cast<std::streamoff>(MaxLogBytes));
  input.seekg(static_cast<std::streamoff>(size) - bytes);
  std::string text(static_cast<size_t>(bytes), '\0');
  input.read(text.data(), bytes);
  text.resize(static_cast<size_t>(input.gcount()));
  return text;
}

// Log messages may contain arbitrary paths, command lines, URLs and credentials.
// Emit known categories and counts instead of copying free-form messages.
inline std::string LogSummary(std::string_view text) {
  std::array<std::pair<std::string_view, int>, 8> events = {{
      {"vulkan", 0}, {"device lost", 0}, {"vk_error", 0}, {"fatal", 0},
      {"exception", 0}, {"error", 0}, {"warning", 0},
      {"physicalheap::alloc unable to alloc physical memory in parent heap", 0},
  }};
  static const std::regex crash_location(
      R"(((code=0x[0-9A-Fa-f]{8})|(frame=([1-9]|1[0-6]))) module=[A-Za-z0-9_.-]{1,64} offset=0x[0-9A-Fa-f]{1,16})");
  constexpr std::string_view crash_tag = "[ufc-crash-export] ";
  std::string crash;
  size_t crash_records = 0;
  size_t lines = 0;
  while (!text.empty()) {
    const auto end = text.find('\n');
    std::string line(text.substr(0, end));
    if (crash_records < 17) {
      const auto marker = line.find(crash_tag);
      if (marker != line.npos) {
        const auto record = Trim(line.substr(marker + crash_tag.size()));
        if (std::regex_match(record, crash_location)) {
          crash += "crash_" + record + '\n';
          ++crash_records;
        }
      }
    }
    for (auto& c : line) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (auto& [name, count] : events) if (line.find(name) != std::string::npos) ++count;
    ++lines;
    if (end == std::string_view::npos) break;
    text.remove_prefix(end + 1);
  }
  auto result = "sampled_lines=" + std::to_string(lines) + "\n";
  for (const auto& [name, count] : events) result += std::string(name) + '=' + std::to_string(count) + '\n';
  return result + crash;
}

inline bool Numeric(std::string_view value) {
  if (value.starts_with('-')) value.remove_prefix(1);
  return !value.empty() && value.size() <= 10 && value.find_first_not_of("0123456789") == value.npos;
}

inline std::string_view OutcomeValue(std::string_view outcome, const char* key) {
  const std::string field = std::string("\n") + key + '=';
  const auto pos = outcome.find(field);
  if (pos == outcome.npos) return {};
  outcome.remove_prefix(pos + field.size());
  return outcome.substr(0, outcome.find('\n'));
}

inline bool IsResolution(std::string_view value) {
  const auto split = value.find(" x ");
  return split != value.npos && value.size() <= 13 &&
         value.find_first_not_of("0123456789 x") == value.npos &&
         Numeric(value.substr(0, split)) && Numeric(value.substr(split + 3));
}

inline bool SessionName(std::string_view name) {
  for (const auto* prefix : {"windows-original-", "windows-reborn-", "linux-original-", "linux-reborn-"})
    if (name.starts_with(prefix)) {
      name.remove_prefix(std::char_traits<char>::length(prefix));
      return name.size() >= 16 && name.size() <= 50 && name.find_first_not_of("0123456789TZ-") == name.npos;
    }
  return false;
}

inline bool LogName(std::string_view name) {
  if (name == "ufc3.log" || name == "stdout.txt" || name == "stderr.txt") return true;
  if (!name.starts_with("ufc3.")) return false;
  name.remove_prefix(5);
  if (name.starts_with("log.")) name.remove_prefix(4);
  else if (name.ends_with(".log")) name.remove_suffix(4);
  else return false;
  return !name.empty() && name.size() < 3 && name.find_first_not_of("0123456789") == name.npos;
}

inline Entries Collect(const fs::path& log_root, std::string metadata) {
  Entries entries;
  std::vector<std::pair<std::string, fs::path>> sessions;
  std::error_code error;
  if (fs::is_directory(fs::symlink_status(log_root, error))) {
    for (fs::directory_iterator it(log_root, error), end; !error && it != end; it.increment(error)) {
      const auto name = U8(it->path().filename());
      std::error_code status_error;
      if (SessionName(name) && fs::is_directory(it->symlink_status(status_error)))
        sessions.emplace_back(name.substr(name.find('-', name.find('-') + 1) + 1), it->path());
    }
  }
  std::sort(sessions.rbegin(), sessions.rend());
  std::string last_failure = Unavailable, effective = Unavailable;
  std::string actual_internal = Unavailable, actual_output = Unavailable;
  bool found_failure = false;
  size_t exported = 0;
  for (const auto& [timestamp, session] : sessions) {
    const auto outcome = Tail(session / "diagnostic-result.ini");
    const auto failed = outcome.starts_with("failed=1\n");
    if (exported == 0) {
      const auto backend = OutcomeValue(outcome, "effective_backend");
      if (backend == "native" || backend == "xenos") {
        effective = backend;
        const auto internal = OutcomeValue(outcome, "internal_resolution");
        const auto output = OutcomeValue(outcome, "output_resolution");
        if (IsResolution(internal)) actual_internal = internal;
        if (IsResolution(output)) actual_output = output;
      }
    }
    const auto failure = failed && !found_failure;
    if (failure) {
      found_failure = true;
      const auto code = OutcomeValue(outcome, "exit_code");
      if (Numeric(code)) last_failure = code;
    }
    if (exported >= 2 && !failure) continue;
    const std::string group = failure ? "last-failure" : "recent-" + std::to_string(exported + 1);
    std::vector<fs::path> logs;
    error.clear();
    for (fs::directory_iterator it(session, error), end; !error && it != end; it.increment(error))
      if (LogName(U8(it->path().filename()))) logs.push_back(it->path());
    std::sort(logs.begin(), logs.end());
    size_t count = 0;
    for (const auto& file : logs) {
      const auto contents = Tail(file);
      if (!contents.empty())
        entries.emplace_back("logs/" + group + "/log-" + std::to_string(++count) + ".txt", LogSummary(contents));
      if (count == 10) break;
    }
    ++exported;
    if (exported >= 2 && found_failure) break;
  }
  metadata += "effective_backend=" + effective + "\nlast_failure_exit_code=" + last_failure + '\n';
  metadata += "actual_internal_resolution=" + actual_internal + "\nactual_output_resolution=" + actual_output + '\n';
  metadata += "log_entries=" + std::to_string(entries.size()) + '\n';
  entries.emplace_back("summary.txt", std::move(metadata));
  std::string manifest = "file\tbytes\n";
  for (const auto& [name, content] : entries) manifest += name + '\t' + std::to_string(content.size()) + '\n';
  entries.emplace_back("manifest.tsv", std::move(manifest));
  return entries;
}

inline uint32_t Crc32(std::string_view bytes) {
  uint32_t crc = 0xffffffffu;
  for (const unsigned char b : bytes) {
    crc ^= b;
    for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
  }
  return ~crc;
}

// Stored entries keep this small exporter independent of external archivers.
inline std::string Zip(const Entries& entries) {
  std::string zip, central;
  auto little = [](std::string& out, uint32_t number, int size) {
    for (int i = 0; i < size; ++i) out.push_back(static_cast<char>((number >> (i * 8)) & 255));
  };
  for (const auto& [name, data] : entries) {
    const auto crc = Crc32(data);
    const auto offset = static_cast<uint32_t>(zip.size());
    const auto header = [&](std::string& out) {
      little(out, 20, 2);  // version needed
      little(out, 0, 2);   // flags
      little(out, 0, 2);   // stored
      little(out, 0, 2);   // time
      little(out, 33, 2);  // 1980-01-01
      little(out, crc, 4);
      little(out, static_cast<uint32_t>(data.size()), 4);
      little(out, static_cast<uint32_t>(data.size()), 4);
      little(out, static_cast<uint32_t>(name.size()), 2);
      little(out, 0, 2);
    };
    little(zip, 0x04034b50, 4);
    header(zip);
    zip += name + data;
    little(central, 0x02014b50, 4);
    little(central, 20, 2);
    header(central);
    little(central, 0, 2);  // comment
    little(central, 0, 2);  // disk
    little(central, 0, 2);  // internal attributes
    little(central, 0, 4);  // external attributes
    little(central, offset, 4);
    central += name;
  }
  const auto start = static_cast<uint32_t>(zip.size());
  zip += central;
  little(zip, 0x06054b50, 4);
  little(zip, 0, 4);
  little(zip, static_cast<uint32_t>(entries.size()), 2);
  little(zip, static_cast<uint32_t>(entries.size()), 2);
  little(zip, static_cast<uint32_t>(central.size()), 4);
  little(zip, start, 4);
  little(zip, 0, 2);
  return zip;
}

inline fs::path Export(const fs::path& destination, std::string_view version, const Entries& entries) {
  if (!fs::is_directory(destination)) throw std::runtime_error("Choose an existing destination folder.");
  if (version.empty() || version.find_first_not_of("0123456789.") != version.npos)
    throw std::runtime_error("Invalid diagnostic version.");
  const auto bytes = Zip(entries);
  if (fs::space(destination).available < bytes.size()) throw std::runtime_error("Not enough space for the report.");
  const auto staging = destination / (".ufc3mons-diagnostic-" + NewLogSessionId());
  if (!fs::create_directory(staging)) throw std::runtime_error("Cannot prepare the report.");
  const auto temporary = staging / "report.zip";
  const auto cleanup = [&] {
    std::error_code ignored;
    fs::remove(temporary, ignored);
    fs::remove(staging, ignored);
  };
  try {
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    if (!output || settings_io::Read(temporary) != bytes) throw std::runtime_error("Report verification failed.");
    const auto now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::ostringstream prefix;
    prefix << "UFC3MONS-" << version << "-Diagnostico-" << std::put_time(&local, "%Y-%m-%d_%H-%M-%S");
    for (int suffix = 0; suffix < 100; ++suffix) {
      const auto file = destination / (prefix.str() + (suffix ? "-" + std::to_string(suffix) : "") + ".zip");
#ifdef _WIN32
      if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_WRITE_THROUGH)) {
        if (GetLastError() == ERROR_ALREADY_EXISTS || GetLastError() == ERROR_FILE_EXISTS) continue;
        throw std::runtime_error("Cannot publish the report at the selected destination.");
      }
#else
      std::error_code error;
      fs::create_hard_link(temporary, file, error);
      if (error == std::errc::file_exists) continue;
      if (error) throw std::runtime_error("Cannot publish the report at the selected destination.");
#endif
      cleanup();
      return file;
    }
    throw std::runtime_error("Too many reports with the same timestamp.");
  } catch (...) {
    cleanup();
    throw;
  }
}
}  // namespace ufc::diagnostic
