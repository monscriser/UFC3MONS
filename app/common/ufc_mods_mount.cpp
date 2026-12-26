// Mods tab (P14.9) + RecompLauncher HMM (ModsDB.ini / mod.ini) loader, game side:
// before the title starts, every enabled file under ufc_mods_dir/DAT and every active mod in
// ufc_hmm_mods_db replaces the game file at the same path (read-only redirect; original files
// and saves are never touched). See ufc_mods.h.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

REXCVAR_DEFINE_STRING(ufc_mods_dir, "", "Mods", "Launcher mods folder (<storage>/mods); empty = no mods");
REXCVAR_DEFINE_STRING(ufc_hmm_mods_db, "", "Mods", "Optional Hedge Mod Manager / RecompLauncher ModsDB.ini path");

namespace {
std::string U8(const std::filesystem::path& p) { auto s = p.u8string(); return {reinterpret_cast<const char*>(s.data()), s.size()}; }
std::string Trim(std::string s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
  return s;
}
std::string Unquote(std::string s) {
  s = Trim(std::move(s));
  if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
  return s;
}
std::string LowerStr(std::string s) {
  for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
std::map<std::string, std::map<std::string, std::string>> ParseIni(const std::filesystem::path& path) {
  std::map<std::string, std::map<std::string, std::string>> out;
  std::ifstream in(path);
  if (!in) return out;
  std::string section;
  for (std::string line; std::getline(in, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::string t = Trim(line);
    if (t.empty() || t[0] == ';' || t[0] == '#') continue;
    if (t.front() == '[' && t.back() == ']') {
      section = LowerStr(Trim(t.substr(1, t.size() - 2)));
      continue;
    }
    const auto eq = t.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = LowerStr(Trim(t.substr(0, eq)));
    const std::string val = Unquote(t.substr(eq + 1));
    out[section][key] = val;
  }
  return out;
}

bool ApplyModOverride(rex::Runtime* runtime, const std::string& rel_slash, const std::filesystem::path& host_file,
                      std::set<std::string>& applied_keys, unsigned& loaded, unsigned& failed) {
  const std::string lower_key = LowerStr(rel_slash);
  if (applied_keys.count(lower_key)) return false;
  if (lower_key == "default.xex" || lower_key.ends_with("/default.xex")) {
    ++failed;
    REXLOG_WARN("[ufc-mods] refused executable override: {}", rel_slash);
    return false;
  }
  std::error_code ec;
  const auto fsize = std::filesystem::file_size(host_file, ec);
  if (ec || fsize == 0) {
    ++failed;
    REXLOG_WARN("[ufc-mods] skipped empty/unreadable mod file: {}", rel_slash);
    return false;
  }
  if ((lower_key.ends_with(".pac") || lower_key.ends_with(".mpc")) && fsize < 16) {
    ++failed;
    REXLOG_WARN("[ufc-mods] skipped truncated archive mod ({} bytes): {}", fsize, rel_slash);
    return false;
  }
  std::string guest = "game:\\" + rel_slash;
  std::replace(guest.begin(), guest.end(), '/', '\\');
  auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(runtime->file_system()->ResolvePath(guest));
  if (entry && entry->OverrideReadOnlyFile(host_file)) {
    applied_keys.insert(lower_key);
    ++loaded;
    REXLOG_INFO("[ufc-mods] {} -> {} ({} bytes)", rel_slash, U8(host_file), entry->size());
    return true;
  }
  ++failed;
  REXLOG_WARN("[ufc-mods] not applied: {} (the game has no host file at this path)", rel_slash);
  return false;
}

void MountHmmMods(rex::Runtime* runtime, const std::filesystem::path& db_path, std::set<std::string>& applied_keys,
                  unsigned& loaded, unsigned& failed) {
  std::error_code ec;
  if (!std::filesystem::is_regular_file(db_path, ec)) return;
  const auto db = ParseIni(db_path);
  const auto main_it = db.find("main");
  const auto mods_it = db.find("mods");
  if (main_it == db.end() || mods_it == db.end()) return;
  int count = 0;
  if (auto it = main_it->second.find("activemodcount"); it != main_it->second.end()) {
    try { count = std::max(0, std::stoi(it->second)); } catch (...) { count = 0; }
  }
  unsigned active_mods = 0;
  for (int i = 0; i < count; ++i) {
    const auto act = main_it->second.find("activemod" + std::to_string(i));
    if (act == main_it->second.end()) continue;
    const auto mod_entry = mods_it->second.find(LowerStr(act->second));
    if (mod_entry == mods_it->second.end() || mod_entry->second.empty()) continue;
    std::filesystem::path mod_ini = std::filesystem::u8path(mod_entry->second);
    if (mod_ini.is_relative()) mod_ini = db_path.parent_path() / mod_ini;
    if (!std::filesystem::is_regular_file(mod_ini, ec)) continue;
    ++active_mods;
    const auto mod_root = mod_ini.parent_path();
    const auto ini = ParseIni(mod_ini);
    std::vector<std::filesystem::path> dirs;
    if (auto mit = ini.find("main"); mit != ini.end()) {
      int inc = 0;
      if (auto cit = mit->second.find("includedircount"); cit != mit->second.end()) {
        try { inc = std::max(0, std::stoi(cit->second)); } catch (...) { inc = 0; }
      }
      for (int d = 0; d < inc; ++d) {
        if (auto dit = mit->second.find("includedir" + std::to_string(d)); dit != mit->second.end() && !dit->second.empty()) {
          dirs.push_back((mod_root / std::filesystem::u8path(dit->second)).lexically_normal());
        }
      }
    }
    if (dirs.empty()) dirs.push_back(mod_root);

    for (const auto& dir : dirs) {
      if (!std::filesystem::is_directory(dir, ec)) continue;
      // 1) Mirror layout: <dir>/DAT/...
      const auto dat_dir = dir / "DAT";
      if (std::filesystem::is_directory(dat_dir, ec)) {
        for (std::filesystem::recursive_directory_iterator it(dat_dir, ec), end; !ec && it != end; it.increment(ec)) {
          if (!it->is_regular_file(ec) || U8(it->path().filename()).find(".new") != std::string::npos) continue;
          std::string rel = U8(it->path().lexically_relative(dir));
          std::replace(rel.begin(), rel.end(), '\\', '/');
          ApplyModOverride(runtime, rel, it->path(), applied_keys, loaded, failed);
        }
      }
      // 2) Loose fighter files in mod root (NNN.pac / NNN_acce.mpc -> DAT/chara/NNN/...)
      for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string fname = U8(it->path().filename());
        const std::string low = LowerStr(fname);
        if (low.size() >= 7 && std::isdigit(static_cast<unsigned char>(low[0])) &&
            std::isdigit(static_cast<unsigned char>(low[1])) && std::isdigit(static_cast<unsigned char>(low[2])) &&
            (low.substr(3) == ".pac" || low.substr(3) == "_acce.mpc")) {
          ApplyModOverride(runtime, "DAT/chara/" + low.substr(0, 3) + "/" + fname, it->path(), applied_keys, loaded, failed);
        }
      }
    }
  }
  REXLOG_INFO("[ufc-mods] hmm db={} active_mods={}", U8(db_path), active_mods);
}
}  // namespace

void MountUfcMods(rex::Runtime* runtime) {
  std::set<std::string> applied_keys;
  unsigned loaded = 0, off = 0, failed = 0;

  const std::string dir = REXCVAR_GET(ufc_mods_dir);
  if (!dir.empty()) {
    const auto root = std::filesystem::u8path(dir);
    std::error_code e;
    if (std::filesystem::is_directory(root / "DAT", e)) {
      std::set<std::string> disabled;
      {
        std::ifstream in(root / "disabled.txt");
        for (std::string line; std::getline(in, line);) {
          while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
          if (!line.empty()) disabled.insert(line);
        }
      }
      for (std::filesystem::recursive_directory_iterator it(root / "DAT", e), end; !e && it != end; it.increment(e)) {
        if (!it->is_regular_file(e) || U8(it->path().filename()).find(".new") != std::string::npos) continue;
        std::string key = U8(it->path().lexically_relative(root));
        std::replace(key.begin(), key.end(), '\\', '/');
        if (disabled.count(key)) { ++off; continue; }
        ApplyModOverride(runtime, key, it->path(), applied_keys, loaded, failed);
      }
    }
  }

  const std::string hmm_db = REXCVAR_GET(ufc_hmm_mods_db);
  if (!hmm_db.empty()) {
    MountHmmMods(runtime, std::filesystem::u8path(hmm_db), applied_keys, loaded, failed);
  }

  if (loaded || off || failed) {
    REXLOG_INFO("[ufc-mods] loaded={} disabled={} not_applied={}", loaded, off, failed);
  }
}
