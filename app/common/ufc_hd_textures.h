#pragma once
// Optional HD texture pack (Vulkan Native): the launcher downloads it with one click and the game reads it from its own
// folder next to the installation, shared by both editions. The game's files are never changed.
// The download itself is in ufc_update_launcher.h.
#include "ufc_library.h"
#include <functional>

namespace ufc::hd_textures {
using MigrationProgress = std::function<void(size_t done, size_t total, const std::string& detail)>;
inline MigrationProgress& ProgressHook() {
 static MigrationProgress hook;
 return hook;
}
inline bool IsOwnedFile(const fs::path& filename) {
 const auto name = U8(filename);
 const auto ext = U8(filename.extension());
 if (ext == ".dds" || ext == ".new") return true;
 return name == "installed.json" || name == "disabled" || name == "progress.txt" ||
        name == "download.zip" || name == "texture.new" || name == "cancel" || name == "textures.lock";
}
inline bool AllOwnedEntries(const fs::path& dir) {
 std::error_code error;
 for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
  if (!it->is_regular_file(error) || !IsOwnedFile(it->path().filename())) return false;
 }
 return !error;
}
inline bool WritableDir(const fs::path& dir) {
 std::error_code error;
 fs::create_directories(dir, error);
 if (error) return false;
 const auto probe = dir / ".ufc3mons-write-test";
 bool ok = false;
 { std::ofstream test(probe); ok = bool(test); }
 fs::remove(probe, error);
 return ok;
}
// Moves an existing HD textures pack into target, verifying size + SHA-256 of every file before removing old files.
// Only touches UFC3MONS-owned files, preserves disabled state, merges by newest valid pack, and resumes cleanly after interruption.
inline bool MigratePackVerified(const fs::path& old_dir, const fs::path& target) {
 std::error_code error;
 if (old_dir.empty() || target.empty() || !fs::is_regular_file(old_dir / "installed.json", error)) return false;
 if (fs::equivalent(old_dir, target, error)) return true;
 const bool target_valid = fs::is_regular_file(target / "installed.json", error);
 if (target_valid) {
  const auto t_old = fs::last_write_time(old_dir / "installed.json", error);
  std::error_code e2;
  const auto t_new = fs::last_write_time(target / "installed.json", e2);
  if (!error && !e2 && t_new >= t_old) {
   // Target already holds an equally new or newer valid pack: keep it without overwriting.
   return true;
  }
 }
 // Fast path: atomic directory rename on the same volume when target does not exist and old_dir has only owned files.
 if (!fs::exists(target, error) && AllOwnedEntries(old_dir)) {
  fs::create_directories(target.parent_path(), error);
  if (!error) {
   fs::rename(old_dir, target, error);
   if (!error && fs::is_regular_file(target / "installed.json", error)) return true;
  }
 }
 if (!WritableDir(target)) return false;

 // Collect only UFC3MONS-owned files from old_dir (installed.json last so interrupted runs stay resumable).
 std::vector<fs::path> files;
 const bool old_disabled = fs::exists(old_dir / "disabled", error);
 for (fs::directory_iterator it(old_dir, error), end; !error && it != end; it.increment(error)) {
  if (!it->is_regular_file(error)) continue;
  const auto name = it->path().filename();
  if (!IsOwnedFile(name) || name == "installed.json" || name.extension() == ".new") continue;
  files.push_back(it->path());
 }
 if (error) return false;
 files.push_back(old_dir / "installed.json");

 // Check free disk space on target volume before copying (only counting files not already identical at target).
 uintmax_t bytes_needed = 0;
 for (const auto& src : files) {
  const auto src_size = fs::file_size(src, error);
  if (error) return false;
  const auto dst = target / src.filename();
  std::error_code e2;
  if (!fs::is_regular_file(dst, e2) || fs::file_size(dst, e2) != src_size || e2) {
   bytes_needed += src_size;
  }
 }
 const auto sp = fs::space(target, error);
 constexpr uintmax_t kSafetyMargin = 32ULL * 1024ULL * 1024ULL;
 if (!error && sp.available < bytes_needed + kSafetyMargin) {
  return false;  // Not enough space: leave old_dir completely intact and retry next launch.
 }

 auto& progress = ProgressHook();
 const size_t total = files.size();
 size_t done = 0;
 std::vector<fs::path> migrated_sources;
 for (const auto& src : files) {
  const auto dst = target / src.filename();
  const auto src_size = fs::file_size(src, error);
  if (error) return false;
  const auto src_hash = Hash(src);
  if (src_hash.empty()) return false;

  // Resume support: if destination already has the exact same file (size + SHA-256), skip copying.
  std::error_code e2;
  bool already_matches = fs::is_regular_file(dst, e2) && !e2 && fs::file_size(dst, e2) == src_size && !e2 &&
                         Hash(dst) == src_hash;
  if (!already_matches) {
   auto tmp = dst; tmp += ".new";
   fs::copy_file(src, tmp, fs::copy_options::overwrite_existing, error);
   if (error || fs::file_size(tmp, error) != src_size || error || Hash(tmp) != src_hash) {
    fs::remove(tmp, error);
    return false;
   }
#ifdef _WIN32
   if (!MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    fs::remove(tmp, error);
    return false;
   }
#else
   fs::rename(tmp, dst, error);
   if (error) { fs::remove(tmp, error); return false; }
#endif
   if (fs::file_size(dst, error) != src_size || error || Hash(dst) != src_hash) return false;
  }
  migrated_sources.push_back(src);
  ++done;
  if (progress) progress(done, total, U8(src.filename()));
 }
 // Preserve enabled/disabled state of the winning pack.
 if (!old_disabled) fs::remove(target / "disabled", error);

 // Every file verified in target: safe to remove the migrated old copies now.
 for (const auto& src : migrated_sources) fs::remove(src, error);
 // Clean up stale temporary files created by previous interrupted runs inside old_dir.
 for (fs::directory_iterator it(old_dir, error), end; !error && it != end; it.increment(error)) {
  if (it->is_regular_file(error) && it->path().extension() == ".new") fs::remove(it->path(), error);
 }
 if (fs::is_empty(old_dir, error) && !error) fs::remove(old_dir, error);
 return fs::is_regular_file(target / "installed.json", error);
}
// Shared HD texture pack folder (1.15, Windows + Linux, Reborn + Original):
// - RecompLauncher: {data}/hd-textures
// - Standalone folder install: <game>/hd-textures (next to default.xex)
// - Standalone ISO install: <iso_dir>/hd-textures (next to the ISO)
// Automatically migrates packs from all previous 1.13/1.14 locations without re-downloading.
inline fs::path Folder(const fs::path& bundle) {
 std::error_code error;
 const auto managed_data = RecompLauncherData();
 const auto record = RegistryDirectory() / "config/hd-textures-folder.txt";
 const auto path_base = InstallRoot().empty() ? bundle.parent_path() : InstallRoot();
 const auto kept = ResolveStoredPath(ReadText(record), path_base);
 const fs::path legacy_bundle = bundle.parent_path() / "hd-textures";
 const auto installation = Discover(bundle);

 fs::path preferred;
 if (!managed_data.empty()) {
  preferred = managed_data / "hd-textures";
 } else if (Ready(installation)) {
  const auto game_norm = installation.game.lexically_normal();
  preferred = installation.iso.empty()
   ? (game_norm.has_filename() ? game_norm : game_norm.parent_path()) / "hd-textures"
   : installation.iso.lexically_normal().parent_path() / "hd-textures";
 } else {
  return !kept.empty() ? kept : legacy_bundle;
 }

 // If another edition (e.g. Reborn vs Original in separate folders) already has a valid pack next to its own
 // default.xex/ISO recorded in hd-textures-folder.txt, share it directly without duplicating the download.
 if (managed_data.empty() && !kept.empty() && fs::is_regular_file(kept / "installed.json", error)) {
  if (fs::equivalent(kept, preferred, error)) return kept;
  const bool kept_next_to_other_game = HasGame(kept.parent_path());
  if (kept_next_to_other_game) return kept;
 }

 // Gather every previous location used by 1.13/1.14 (Windows, Linux, AppImage, RecompLauncher, fallback).
 std::vector<fs::path> old_candidates;
 auto add_candidate = [&](const fs::path& p) {
  if (p.empty()) return;
  std::error_code e2;
  if (fs::equivalent(p, preferred, e2)) return;
  for (const auto& existing : old_candidates) {
   if (fs::equivalent(existing, p, e2) || existing == p) return;
  }
  old_candidates.push_back(p);
 };
 add_candidate(kept);
 add_candidate(legacy_bundle);
 if (Ready(installation)) {
  const auto game_norm = installation.game.lexically_normal();
  if (installation.iso.empty()) {
   add_candidate((game_norm.has_filename() ? game_norm : game_norm.parent_path()).parent_path() / "hd-textures");
  }
  add_candidate(Storage(installation.game) / "hd-textures");
 }
#ifndef _WIN32
 if (const auto* image = std::getenv("APPIMAGE"); image && *image) {
  add_candidate(fs::absolute(Path(image)).parent_path() / "hd-textures");
 }
#endif
 if (!managed_data.empty() && Ready(installation)) {
  const auto game_norm = installation.game.lexically_normal();
  add_candidate(installation.iso.empty()
   ? (game_norm.has_filename() ? game_norm : game_norm.parent_path()) / "hd-textures"
   : installation.iso.lexically_normal().parent_path() / "hd-textures");
 }

 fs::path chosen;
 if (WritableDir(preferred)) {
  chosen = preferred;
 } else if (Ready(installation)) {
  const fs::path fallback = Storage(installation.game) / "hd-textures";
  chosen = WritableDir(fallback) ? fallback : legacy_bundle;
 } else {
  chosen = legacy_bundle;
 }

 // Migrate any valid pack from old locations into chosen (merging by newest valid pack if chosen already has one).
 for (const auto& old_dir : old_candidates) {
  if (!fs::is_regular_file(old_dir / "installed.json", error)) continue;
  if (MigratePackVerified(old_dir, chosen)) continue;
  // Migration failed (disk full, permissions, interrupted): keep using old_dir intact and retry next launch.
  if (!fs::is_regular_file(chosen / "installed.json", error)) {
   chosen = old_dir;
   break;
  }
 }

 try { AtomicText(record, StorePortablePath(chosen, path_base) + "\n"); } catch (...) {}
 return chosen;
}
inline bool Installed(const fs::path& bundle) {
 std::error_code error;
 return fs::is_regular_file(Folder(bundle) / "installed.json", error);
}
inline bool Enabled(const fs::path& bundle) {
 std::error_code error;
 return Installed(bundle) && !fs::exists(Folder(bundle) / "disabled", error);
}
inline void Enable(const fs::path& bundle, bool on) {
 if (on) fs::remove(Folder(bundle) / "disabled");
 else AtomicText(Folder(bundle) / "disabled", "1\n");
}
inline void Remove(const fs::path& bundle) {
 const auto folder = Folder(bundle);
 fs::remove(folder / "installed.json");  // first, so an interrupted removal leaves the pack off
 for (const auto& file : fs::directory_iterator(folder)) {
  const auto name = file.path().filename();
  if (name.extension() == ".dds" || name == "download.zip" || name == "texture.new" ||
      name == "progress.txt" || name == "disabled" || name == "cancel" || name == "textures.lock")
   fs::remove(file.path());
 }
 std::error_code error;
 fs::remove(folder, error);  // kept when the player has other files there
}
}  // namespace ufc::hd_textures
