#pragma once
// Optional HD texture pack (Vulkan Native): the launcher downloads it with one click and the game reads it from its own
// folder next to the installation, shared by both editions. The game's files are never changed.
// The download itself is in ufc_update_launcher.h.
#include "ufc_library.h"

namespace ufc::hd_textures {
inline fs::path Folder(const fs::path& bundle) {
 if (auto data = RecompLauncherData(); !data.empty()) return data / "hd-textures";
#ifdef _WIN32
 return bundle.parent_path() / "hd-textures";
#else
 // ROG Ally, 11/12/2026: next to the AppImage meant the Downloads folder (where the AppImage usually stays), not next
 // to the game. The pack now goes next to the game folder (or its ISO); a pack already downloaded next to the AppImage
 // is moved there once. The game and the launcher find the game the same way (Discover), so both read this folder.
 // Both editions share one pack, so the folder is chosen once (next to the game selected then) and kept in the
 // preferences: choosing the other edition, or an ISO in another folder, does not move it.
 static fs::path cached;
 if (!cached.empty()) return cached;
 std::error_code error;
 const auto record = RegistryDirectory() / "config/hd-textures-folder.txt";
 if (const auto kept = Path(Trim(ReadText(record))); !kept.empty() && fs::is_directory(kept.parent_path(), error))
  return cached = kept;
 const auto* image = std::getenv("APPIMAGE");
 const fs::path old = (image && *image ? fs::absolute(Path(image)).parent_path() : bundle) / "hd-textures";
 const auto installation = Discover(bundle);
 const fs::path source = installation.iso.empty() ? installation.game : installation.iso;
 if (source.empty()) return old;  // no game yet: decided once there is one
 cached = source.lexically_normal().parent_path() / "hd-textures";
 if (cached != old && !fs::exists(cached, error) && fs::is_regular_file(old / "installed.json", error)) {
  fs::rename(old, cached, error);  // same disk; otherwise the pack stays where it is and is still used
  if (error) cached = old;
 }
 try { AtomicText(record, U8(cached) + "\n"); } catch (...) {}
 return cached;
#endif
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
