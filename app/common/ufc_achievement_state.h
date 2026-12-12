#pragma once

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <toml++/toml.hpp>

namespace ufc::achievements {

// The SDK records Windows FILETIME ticks. Legacy state has no recorded timestamp.
using Unlocks = std::map<uint32_t, std::optional<uint64_t>>;

inline std::filesystem::path UnlockPath(const std::filesystem::path& user_data_root, uint32_t title_id) {
  if (user_data_root.empty() || title_id == 0) {
    throw std::invalid_argument("Achievement state requires a user data root and a title ID");
  }
  std::ostringstream filename;
  filename.imbue(std::locale::classic());
  filename << std::uppercase << std::hex << std::setfill('0') << std::setw(8) << title_id << ".toml";
  return user_data_root / "achievements" / filename.str();
}

// Read the SDK's file without starting a game, migrating it, or changing its contents.
// Missing state returns nullopt. Malformed or inaccessible state reports an error.
inline std::optional<Unlocks> ReadUnlocks(const std::filesystem::path& path) {
  std::error_code error;
  const auto status = std::filesystem::symlink_status(path, error);
  if (error == std::errc::no_such_file_or_directory || status.type() == std::filesystem::file_type::not_found) {
    return std::nullopt;
  }
  if (error || !std::filesystem::is_regular_file(status)) {
    throw std::runtime_error("Achievement state is not a readable regular file");
  }
  std::ifstream input(path, std::ios::binary);
  if (!input) throw std::runtime_error("Could not open achievement state");
  const auto save = toml::parse(input);
  if (input.bad()) throw std::runtime_error("Could not read complete achievement state");

  Unlocks result;
  const auto* node = save.get("unlocked");
  if (const auto* table = node ? node->as_table() : nullptr) {
    for (const auto& [key, value] : *table) {
      const auto name = key.str();
      uint32_t id = 0;
      const auto parsed = std::from_chars(name.data(), name.data() + name.size(), id);
      const auto* entry = value.as_table();
      if (!id || parsed.ec != std::errc{} || parsed.ptr != name.data() + name.size() || !entry) {
        throw std::runtime_error("Invalid achievement state entry");
      }
      const auto* timestamp = entry->get("filetime");
      const auto* integer = timestamp ? timestamp->as_integer() : nullptr;
      if (timestamp && (!integer || integer->get() < 0)) {
        throw std::runtime_error("Invalid achievement unlock timestamp");
      }
      const auto filetime = integer && integer->get()
          ? std::optional<uint64_t>{static_cast<uint64_t>(integer->get())}
          : std::nullopt;
      if (!result.emplace(id, filetime).second) throw std::runtime_error("Duplicate achievement ID");
    }
  } else if (const auto* legacy = node ? node->as_array() : nullptr) {
    for (const auto& value : *legacy) {
      const auto* integer = value.as_integer();
      if (!integer || integer->get() <= 0 || integer->get() > std::numeric_limits<uint32_t>::max()) {
        throw std::runtime_error("Invalid legacy achievement ID");
      }
      result.try_emplace(static_cast<uint32_t>(integer->get()), std::nullopt);
    }
  } else if (!save.empty()) {
    throw std::runtime_error("Unsupported achievement state format");
  }
  return result;
}

// Before the game opens: keeps a copy of readable progress, and brings it back when the file was damaged or its last
// write was cut short. The damaged file stays beside it.
inline void Preserve(const std::filesystem::path& path) {
  namespace fs = std::filesystem;
  const auto beside = [&](const char* ending) { auto other = path; other += ending; return other; };
  const auto copy = [](const fs::path& from, const fs::path& to) {
    auto part = to;
    part += ".part";
    fs::copy_file(from, part, fs::copy_options::overwrite_existing);
    fs::rename(part, to);
  };
  bool damaged = false;
  try {
    const auto unlocks = ReadUnlocks(path);
    if (unlocks && !unlocks->empty()) copy(path, beside(".bak"));
    if (unlocks) return;
    damaged = fs::exists(beside(".tmp"));
  } catch (const std::exception&) {
    damaged = true;
  }
  if (!damaged || !fs::exists(beside(".bak"))) return;
  if (fs::exists(path)) fs::rename(path, beside(".damaged"));
  copy(beside(".bak"), path);
}

}  // namespace ufc::achievements
