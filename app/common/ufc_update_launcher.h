#pragma once

#include "ufc_session.h"

namespace ufc {
// confirmed: the player said yes in the launcher, which then closes; the updater waits for it and opens the new one.
inline void OpenUpdater(const fs::path& bundle, const fs::path& game, const char* version, const char* operation,
                        bool confirmed = false) {
 if(ManagedByRecompLauncher())throw std::runtime_error("Updates are managed by RecompLauncher.");
  const auto script = bundle / "ufc_update.py";
  if (!fs::is_regular_file(script)) throw std::runtime_error("Update helper is missing from this installation.");
  std::vector<std::string> arguments{U8(script), operation, "--current", version, "--pause"};
  if (confirmed) arguments.push_back("--yes");
#ifdef _WIN32
  const auto root = bundle.parent_path();
  arguments.insert(arguments.end(), {"--target", "windows-x86_64-compat",
                                     "--launcher-pid", std::to_string(GetCurrentProcessId())});
#else
  const auto* image = std::getenv("APPIMAGE");
  if (!image || !*image) throw std::runtime_error("Open the installed AppImage to use the updater.");
  const auto appimage = fs::absolute(Path(image));
  const auto root = appimage.parent_path();
  arguments.insert(arguments.end(), {"--target", "linux-x86_64-compat", "--entry", U8(appimage.filename()),
                                     "--launcher-pid", std::to_string(getpid())});
#endif
  arguments.insert(arguments.end(), {"--root", U8(root)});
  if (!game.empty()) arguments.insert(arguments.end(), {"--game-lock", U8(Storage(game) / "game.lock")});
#ifdef _WIN32
  auto python = bundle / "update-runtime/python.exe";
  if (!fs::is_regular_file(python)) throw std::runtime_error("The bundled update runtime is unavailable.");
  std::wstring command = Quote(python.wstring());
  for (const auto& argument : arguments) command += L" " + Quote(Wide(argument));
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(python.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                      nullptr, root.c_str(), &startup, &process))
    throw std::runtime_error("Could not open the updater console.");
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
#else
  for (const auto& [terminal, option] : {std::pair{"x-terminal-emulator", "-e"},
                                          std::pair{"konsole", "-e"}, std::pair{"gnome-terminal", "--"}}) {
    std::vector<std::string> command{terminal, option, "python3"};
    command.insert(command.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv;
    for (auto& argument : command) argv.push_back(argument.data());
    argv.push_back(nullptr);
    pid_t child = -1;
    if (posix_spawnp(&child, terminal, nullptr, nullptr, argv.data(), environ) == 0) {
      std::thread([child] { int status; while (waitpid(child, &status, 0) < 0 && errno == EINTR) {} }).detach();
      return;
    }
  }
  throw std::runtime_error("No desktop terminal is available for the updater.");
#endif
}
#ifndef _WIN32
// The running AppImage (Linux release), or {} (RecompLauncher, a source build, or $APPIMAGE left by another program).
inline fs::path RunningAppImage() {
 if (ManagedByRecompLauncher()) return {};
 const char* image = std::getenv("APPIMAGE");
 const char* mount = std::getenv("APPDIR");
 if (!image || !*image || !mount || !*mount) return {};
 std::error_code e;
 const auto self = fs::canonical("/proc/self/exe", e);
 const auto root = fs::canonical(Path(mount), e);
 if (e || U8(self).rfind(U8(root), 0) != 0) return {};  // this program is not the one inside that AppImage
 const auto file = fs::canonical(Path(image), e);
 return e ? fs::absolute(Path(image)) : file;
}
// After the update (user, 11/12/2026, as SavageWindRecomp): this process becomes the new AppImage, which opens its
// launcher. What this AppImage's runtime and AppRun set for its own mount is left out. Returns only if it failed.
inline void RelaunchAppImage(const fs::path& image) {
 const std::string mount = std::getenv("APPDIR") ? std::getenv("APPDIR") : "";
 std::vector<std::string> keep;
 for (char** e = environ; *e; ++e) {
  std::string entry = *e;
  const auto eq = entry.find('=');
  const auto key = entry.substr(0, eq);
  if (key == "APPDIR" || key == "APPIMAGE" || key == "ARGV0" || key == "OWD") continue;
  if (key == "LD_LIBRARY_PATH" || key == "VK_ADD_LAYER_PATH" || key == "VK_INSTANCE_LAYERS") {
   std::string out;
   std::istringstream parts(entry.substr(eq + 1));
   for (std::string part; std::getline(parts, part, ':');)
    if (!part.empty() && (mount.empty() || part.rfind(mount, 0) != 0) && part != "VK_LAYER_UFC_resolve_shape")
     out += (out.empty() ? "" : ":") + part;
   if (out.empty()) continue;
   entry = key + "=" + out;
  }
  keep.push_back(entry);
 }
 std::vector<char*> env;
 for (auto& entry : keep) env.push_back(entry.data());
 env.push_back(nullptr);
 const auto path = U8(image);
 if (!image.parent_path().empty()) chdir(image.parent_path().c_str());
 char* argv[] = {const_cast<char*>(path.c_str()), nullptr};
 execve(path.c_str(), argv, env.data());
}
#endif
}  // namespace ufc

namespace ufc::hd_textures {
// Downloads the pack in ufc_update.py ("textures"), without a window; progress.txt says how far it is.
class Download {
#ifdef _WIN32
 HANDLE process_ = nullptr;
#else
 pid_t process_ = -1;
#endif
 fs::path folder_;

 bool Alive() {
#ifdef _WIN32
  if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) return true;
  CloseHandle(process_);
  process_ = nullptr;
#else
  int status;
  if (waitpid(process_, &status, WNOHANG) == 0) return true;
  process_ = -1;
#endif
  return false;
 }

public:
 double done = 0, total = 0;  // bytes
 std::string stage = "download";  // download, extract (step of steps files) or clean (the zip deleted)
 int step = 0, steps = 0;
 bool Running() const {
#ifdef _WIN32
  return process_ != nullptr;
#else
  return process_ > 0;
#endif
 }
 void Start(const fs::path& bundle) {
  const auto script = bundle / "ufc_update.py";
  if (!fs::is_regular_file(script)) throw std::runtime_error("Update helper is missing from this installation.");
  folder_ = Folder(bundle);
  fs::create_directories(folder_);
  fs::remove(folder_ / "progress.txt");
  done = total = 0;stage = "download";step = steps = 0;
#ifdef _WIN32
  const auto python = bundle / "update-runtime/python.exe";
  if (!fs::is_regular_file(python)) throw std::runtime_error("The bundled update runtime is unavailable.");
  std::wstring command = Quote(python.wstring());
  for (const auto& argument : {script.wstring(), std::wstring(L"textures"), folder_.wstring(),
                               std::to_wstring(GetCurrentProcessId())})
   command += L" " + Quote(argument);
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(python.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                      folder_.parent_path().c_str(), &startup, &process))
   throw std::runtime_error("Could not start the download.");
  CloseHandle(process.hThread);
  process_ = process.hProcess;
#else
  std::vector<std::string> command{"python3", U8(script), "textures", U8(folder_), std::to_string(getpid())};
  std::vector<char*> argv;
  for (auto& argument : command) argv.push_back(argument.data());
  argv.push_back(nullptr);
  pid_t child = -1;
  if (posix_spawnp(&child, "python3", nullptr, nullptr, argv.data(), environ) != 0)
   throw std::runtime_error("Could not start the download.");
  process_ = child;
#endif
 }
 void Cancel() { AtomicText(folder_ / "cancel", "1\n"); }
 // Call while Running(). Returns "" during the download, then "ok" or the error.
 std::string Poll() {
  const bool alive = Alive();
  const auto text = Trim(ReadText(folder_ / "progress.txt"));
  if (alive) {
   std::istringstream line(text);std::string next;int a = 0, b = 0;
   if (line >> done >> total) { if (line >> next) { stage = next; step = (line >> a) ? a : 0; steps = (line >> b) ? b : 0; } }
   return {};
  }
  if (text == "ok") return text;
  return text.starts_with("error ") ? text.substr(6) : "The download stopped.";
 }
};
}  // namespace ufc::hd_textures

namespace ufc {
// The update button beside the version: ufc_update.py probe, without a window. The file it writes says "current",
// "update <version>" or "error <text>".
class UpdateCheck {
#ifdef _WIN32
 HANDLE process_ = nullptr;
#else
 pid_t process_ = -1;
#endif
 fs::path file_;

public:
 bool Running() const {
#ifdef _WIN32
  return process_ != nullptr;
#else
  return process_ > 0;
#endif
 }
 void Start(const fs::path& bundle, const fs::path& file, const char* version) {
#ifdef _WIN32
  Run(bundle, file, {"probe", U8(file), version, "windows-x86_64-compat"});
#else
  Run(bundle, file, {"probe", U8(file), version, "linux-x86_64-compat"});
#endif
 }
 // The HD texture pack's check (texture_probe): "none", "current", "update" or "error <text>".
 void StartTextures(const fs::path& bundle, const fs::path& folder, const fs::path& file) {
  Run(bundle, file, {"textures-probe", U8(folder), U8(file)});
 }
 // ufc_update.py <arguments>, hidden; its answer goes to `file`.
 void Run(const fs::path& bundle, const fs::path& file, const std::vector<std::string>& arguments) {
  const auto script = bundle / "ufc_update.py";
  if (!fs::is_regular_file(script)) throw std::runtime_error("Update helper is missing from this installation.");
  file_ = file;
  fs::create_directories(file_.parent_path());
  std::error_code ignored;
  fs::remove(file_, ignored);
#ifdef _WIN32
  const auto python = bundle / "update-runtime/python.exe";
  if (!fs::is_regular_file(python)) throw std::runtime_error("The bundled update runtime is unavailable.");
  std::wstring command = Quote(python.wstring());
  command += L" " + Quote(script.wstring());
  for (const auto& argument : arguments) command += L" " + Quote(Wide(argument));
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(python.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                      file_.parent_path().c_str(), &startup, &process))
   throw std::runtime_error("Could not check for updates.");
  CloseHandle(process.hThread);
  process_ = process.hProcess;
#else
  std::vector<std::string> command{"python3", U8(script)};
  command.insert(command.end(), arguments.begin(), arguments.end());
  std::vector<char*> argv;
  for (auto& argument : command) argv.push_back(argument.data());
  argv.push_back(nullptr);
  pid_t child = -1;
  if (posix_spawnp(&child, "python3", nullptr, nullptr, argv.data(), environ) != 0)
   throw std::runtime_error("Could not check for updates.");
  process_ = child;
#endif
 }
 // What the file says now, while it still runs (the AppImage update writes its progress there).
 std::string Peek() const { return Trim(ReadText(file_)); }
 // Call while Running(). Returns "" until the check ends, then what the file says.
 std::string Poll() {
#ifdef _WIN32
  if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) return {};
  CloseHandle(process_);
  process_ = nullptr;
#else
  int status;
  if (waitpid(process_, &status, WNOHANG) == 0) return {};
  process_ = -1;
#endif
  const auto text = Trim(ReadText(file_));
  return text.empty() ? std::string("error The check stopped.") : text;
 }
};
}  // namespace ufc
