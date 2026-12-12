#pragma once
// UFC3MONS 1.13: save backup and restore for the launcher (Saves tab, user request 10/12/2026).
//
// The backup is a ZIP with the save alone, below the launcher's user folder (Storage(game)/"user"):
//   <edition>/<profile>/5451087D/00000001/**   Career, created fighters (CAF), edits and lists
//                                                (UFC2012_HLR_QUE_* left out: saved replays, 13 MB each)
//   <edition>/<profile>/5451087D/Headers/00000001/** (the replays' headers left out too)
//   <edition>/achievements/**                    unlocks and the offline progress
// The profile 0000000000000000 holds the installed DLC (00000002) and is never in a backup.
// A restore accepts only a ZIP made here (marker entry, stored entries, CRC checked, relative paths), keeps the
// current save in backups/save-before-restore-<stamp>.zip first, then replaces only what the ZIP brings.
#include "ufc_diagnostic.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace ufc::save_backup {
namespace fs = std::filesystem;
using ufc::diagnostic::Entries;

inline constexpr const char* kMarker = "UFC3MONS-SAVE-BACKUP.txt";
inline constexpr const char* kTitle = "5451087D";
inline constexpr const char* kDlcProfile = "0000000000000000";

inline std::string Slash(const fs::path& p) {
  const auto s = p.generic_u8string();
  return std::string(s.begin(), s.end());
}

inline fs::path FromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

// True for a path (relative to the user folder, '/'-separated) that belongs in a backup.
inline bool IsSave(const std::string& rel) {
  std::vector<std::string> part;
  for (size_t at = 0;;) {
    const size_t next = rel.find('/', at);
    part.push_back(rel.substr(at, next == std::string::npos ? std::string::npos : next - at));
    if (next == std::string::npos) break;
    at = next + 1;
  }
  for (const auto& p : part)
    if (p.empty() || p == "." || p == "..") return false;
  if (part.size() >= 3 && part[1] == "achievements") return true;
  if (part.size() < 5 || part[1] == kDlcProfile || part[2] != kTitle) return false;
  if (part[3] == "00000001") return part[4].rfind("UFC2012_HLR_QUE_", 0) != 0;
  return part[3] == "Headers" && part.size() >= 6 && part[4] == "00000001" && part[5].rfind("UFC2012_HLR_QUE_", 0) != 0;
}

inline std::string ReadAll(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) throw std::runtime_error("cannot read " + Slash(file));
  return std::string((std::istreambuf_iterator<char>(in)), {});
}

// Every save file under the user folder, as ZIP entries (marker first).
inline Entries Collect(const fs::path& user) {
  Entries out;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(user, fs::directory_options::skip_permission_denied, ec), end;
       !ec && it != end; it.increment(ec)) {
    std::error_code e;
    if (it->is_symlink(e)) {
      if (it->is_directory(e)) it.disable_recursion_pending();  // the DLC link of test copies
      continue;
    }
    if (!it->is_regular_file(e)) continue;
    const std::string rel = Slash(fs::relative(it->path(), user, e));
    if (!e && IsSave(rel)) out.emplace_back(rel, ReadAll(it->path()));
  }
  if (out.empty()) return out;
  std::string marker = "UFC3MONS save backup\nfiles=" + std::to_string(out.size()) + "\n";
  out.insert(out.begin(), {kMarker, std::move(marker)});
  return out;
}

inline uint32_t Le(const std::string& z, size_t at, int size) {
  if (at + size > z.size()) throw std::runtime_error("truncated");
  uint32_t v = 0;
  for (int i = size - 1; i >= 0; --i) v = v << 8 | uint8_t(z[at + i]);
  return v;
}

// The entries of a backup ZIP; throws when it is not one made by Collect + Zip.
inline Entries Read(const std::string& z) {
  if (z.size() < 22) throw std::runtime_error("not a ZIP");
  size_t end = std::string::npos;
  for (size_t at = z.size() - 22 + 1; at-- > 0 && z.size() - at <= 22 + 65535;)
    if (Le(z, at, 4) == 0x06054b50u) { end = at; break; }
  if (end == std::string::npos) throw std::runtime_error("not a ZIP");
  const uint32_t count = Le(z, end + 10, 2);
  size_t at = Le(z, end + 16, 4);
  Entries out;
  for (uint32_t i = 0; i < count; ++i) {
    if (Le(z, at, 4) != 0x02014b50u) throw std::runtime_error("bad central directory");
    const uint32_t method = Le(z, at + 10, 2), crc = Le(z, at + 16, 4), size = Le(z, at + 20, 4),
                   raw = Le(z, at + 24, 4), name_len = Le(z, at + 28, 2), extra = Le(z, at + 30, 2),
                   comment = Le(z, at + 32, 2), local = Le(z, at + 42, 4);
    if (at + 46 + name_len > z.size()) throw std::runtime_error("truncated");
    std::string name = z.substr(at + 46, name_len);
    at += 46 + name_len + extra + comment;
    if (method != 0 || size != raw) throw std::runtime_error("compressed entry");
    if (Le(z, local, 4) != 0x04034b50u) throw std::runtime_error("bad entry");
    const size_t data = local + 30 + Le(z, local + 26, 2) + Le(z, local + 28, 2);
    if (data + size > z.size()) throw std::runtime_error("truncated");
    std::string bytes = z.substr(data, size);
    if (ufc::diagnostic::Crc32(bytes) != crc) throw std::runtime_error("CRC mismatch in " + name);
    if (name != kMarker && !IsSave(name)) throw std::runtime_error("unexpected file " + name);
    out.emplace_back(std::move(name), std::move(bytes));
  }
  if (out.empty() || out.front().first != kMarker) throw std::runtime_error("not a UFC3MONS save backup");
  return out;
}

inline void WriteFile(const fs::path& file, const std::string& bytes) {
  fs::create_directories(file.parent_path());
  const fs::path tmp = file.string() + ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    if (!out) throw std::runtime_error("cannot write " + Slash(file));
  }
  fs::rename(tmp, file);
}

// Writes a backup ZIP of the user folder into `folder`; returns its path.
inline fs::path Backup(const fs::path& user, const fs::path& folder, const std::string& name) {
  const auto entries = Collect(user);
  if (entries.empty()) throw std::runtime_error("no save");
  const fs::path file = folder / name;
  WriteFile(file, ufc::diagnostic::Zip(entries));
  return file;
}

// The folders a restore replaces: each profile's 00000001 (replays kept), Headers/00000001 and achievements.
inline std::set<fs::path> Replaced(const fs::path& user, const Entries& entries) {
  std::set<fs::path> out;
  for (const auto& [name, data] : entries) {
    if (name == kMarker) continue;
    const auto first = name.find('/'), second = name.find('/', first + 1);
    const std::string edition = name.substr(0, first), next = name.substr(first + 1, second - first - 1);
    if (next == "achievements") out.insert(user / FromUtf8(edition) / "achievements");
    else out.insert(user / FromUtf8(edition) / FromUtf8(next) / kTitle);
  }
  return out;
}

// Replaces the current save with the backup's; the current one goes to `keep` first. Returns the kept ZIP or {}.
inline fs::path Restore(const fs::path& user, const fs::path& zip, const fs::path& keep, const std::string& keep_name) {
  const auto entries = Read(ReadAll(zip));
  fs::path kept;
  if (!Collect(user).empty()) kept = Backup(user, keep, keep_name);
  for (const auto& root : Replaced(user, entries)) {
    std::error_code ec;
    if (root.filename() == "achievements") {
      fs::remove_all(root, ec);
      continue;
    }
    for (const char* sub : {"00000001", "Headers/00000001"}) {
      const fs::path dir = root / sub;
      for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const auto leaf = it->path().filename().string();
        if (leaf.rfind("UFC2012_HLR_QUE_", 0) == 0) continue;  // replays and their headers are not in backups: kept
        std::error_code e;
        fs::remove_all(it->path(), e);
      }
    }
  }
  for (const auto& [name, data] : entries)
    if (name != kMarker) WriteFile(user / FromUtf8(name), data);
  return kept;
}
}  // namespace ufc::save_backup
