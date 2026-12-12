#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace ufc_autosave_notice {
namespace fs = std::filesystem;

enum class SaveFile { missing, ready, unavailable };

inline SaveFile InspectSave(const fs::path& file) {
  std::error_code error;
  const auto status = fs::status(file, error);
  if (status.type() == fs::file_type::not_found &&
      (!error || error == std::errc::no_such_file_or_directory)) {
    return SaveFile::missing;
  }
  if (error || !fs::is_regular_file(status)) return SaveFile::unavailable;
  const auto size = fs::file_size(file, error);
  return !error && size != 0 ? SaveFile::ready : SaveFile::unavailable;
}

inline constexpr std::string_view kPending = "ufc3mons-autosave-notice-v1=waiting\n";
inline constexpr std::string_view kConfirmed = "ufc3mons-autosave-notice-v1=confirmed\n";

enum class Receipt { missing, pending, confirmed, unreadable };

inline Receipt ReadReceipt(const fs::path& path) {
  const auto state = InspectSave(path);
  if (state == SaveFile::missing) return Receipt::missing;
  if (state != SaveFile::ready) return Receipt::unreadable;
  std::ifstream input(path, std::ios::binary);
  char content[64];
  input.read(content, sizeof(content));
  if (!input.eof() || input.bad()) return Receipt::unreadable;
  const std::string_view text(content, static_cast<size_t>(input.gcount()));
  if (text == kPending) return Receipt::pending;
  if (text == kConfirmed) return Receipt::confirmed;
  return Receipt::unreadable;
}

struct Notice {
  fs::path save;
  fs::path receipt;
  bool skip = false;
  bool waiting = false;

  template <typename Write>
  void Begin(const fs::path& file, const fs::path& marker, Write write) {
    save = file;
    receipt = marker;
    const auto state = InspectSave(save);
    if (state == SaveFile::missing) {
      // Create the marker in metadata, outside the game's save package.
      waiting = write(receipt, kPending);
    } else if (state == SaveFile::ready) {
      const auto previous = ReadReceipt(receipt);
      waiting = previous == Receipt::pending;
      // Older installations with an existing save already passed this prompt.
      skip = previous == Receipt::missing || previous == Receipt::confirmed;
    }
  }

  template <typename Write>
  bool Acknowledge(Write write) {
    if (!waiting || InspectSave(save) != SaveFile::ready || !write(receipt, kConfirmed)) return false;
    waiting = false;
    skip = true;
    return true;
  }
};
}  // namespace ufc_autosave_notice
