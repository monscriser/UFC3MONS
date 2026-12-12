#pragma once

#include "ufc_build_identity.h"
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <chrono>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace ufc::settings_io {
namespace fs = std::filesystem;

// The launcher and the in-game menu (another process) read and write these files at the same time; the launcher
// also rereads them once a second. Settings test, 10/12/2026: with two processes saving together, the lock below
// gave up at once ("Não foi possível bloquear as preferências"), and on Windows replacing the file failed while
// the other process had it open for reading, so a save was lost. Each of these steps now tries again for up to
// two seconds before giving up.
template <class Step>
inline bool Retry(Step&& step) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (!step()) {
    if (std::chrono::steady_clock::now() >= deadline) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return true;
}

inline std::optional<std::string> Read(const fs::path& path) {
  std::error_code error;
  const auto status = fs::symlink_status(path, error);
  if (error == std::errc::no_such_file_or_directory || status.type() == fs::file_type::not_found)
    return std::nullopt;
  if (error || !fs::is_regular_file(status))
    throw std::runtime_error("Não foi possível ler o arquivo de preferências.");
  std::ifstream stream;
  Retry([&] {
    stream.clear();
    stream.open(path, std::ios::binary);
    return bool(stream) || !fs::exists(path, error);
  });
  if (!stream && !fs::exists(path, error)) return std::nullopt;
  if (!stream) throw std::runtime_error("Não foi possível abrir o arquivo de preferências.");
  std::string text;
  char buffer[4096];
  while (stream.read(buffer, sizeof(buffer))) text.append(buffer, sizeof(buffer));
  if (stream.bad() || !stream.eof())
    throw std::runtime_error("Leitura incompleta do arquivo de preferências.");
  text.append(buffer, static_cast<size_t>(stream.gcount()));
  return text;
}

// The lock file has a stable identity across atomic replacements of launcher.ini.
// Its OS lock is released even if the launcher exits before saving.
class WriteLock {
 public:
  explicit WriteLock(const fs::path& path) {
#ifdef _WIN32
    const bool locked = Retry([&] {
      handle_ = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
      return handle_ != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION;
    });
    if (locked && handle_ != INVALID_HANDLE_VALUE) return;
#else
    fd_ = open(path.c_str(), O_CREAT | O_WRONLY | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd_ >= 0) {
      if (Retry([&] { return flock(fd_, LOCK_EX | LOCK_NB) == 0; })) return;
      close(fd_);
    }
#endif
    throw std::runtime_error("Não foi possível bloquear as preferências para gravação.");
  }
  ~WriteLock() {
#ifdef _WIN32
    CloseHandle(handle_);
#else
    close(fd_);
#endif
  }
  WriteLock(const WriteLock&) = delete;
  WriteLock& operator=(const WriteLock&) = delete;

 private:
#ifdef _WIN32
  HANDLE handle_;
#else
  int fd_;
#endif
};

inline void Replace(const fs::path& target, const std::string& bytes) {
  // Stage beside the destination so the final rename stays on the same volume.
  const auto staging = target.parent_path() / ("launcher-stage-" + NewLogSessionId());
  if (!fs::create_directory(staging))
    throw std::runtime_error("Não foi possível preparar a gravação das preferências.");
  const auto file = staging / "launcher.ini";
  const auto cleanup = [&] {
    std::error_code ignored;
    fs::remove(file, ignored);
    fs::remove(staging, ignored);
  };
  try {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) throw std::runtime_error("Não foi possível gravar as preferências temporárias.");
#ifdef _WIN32
    if (!Retry([&] {
          if (MoveFileExW(file.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
          const auto error = GetLastError();
          return error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION;  // only a reader in the way waits
        }) || fs::exists(file))
      throw std::runtime_error("Não foi possível concluir a gravação das preferências.");
#else
    fs::rename(file, target);
#endif
  } catch (...) {
    cleanup();
    throw;
  }
  cleanup();
}

}  // namespace ufc::settings_io
