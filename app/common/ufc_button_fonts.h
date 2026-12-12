#pragma once
// The help bars of the menus write their buttons with two of the game's fonts (1.13). The launcher draws the chosen
// icons (ufc_button_icons.h) and the game reads a copy of those fonts with them; the files of the game stay as they are.
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <fstream>
#include <iterator>

REXCVAR_DEFINE_STRING(ufc_button_fonts, "", "UFC", "Folder with the button icons of the game's fonts (empty: the game's own)");

inline void MountUfcButtonFonts(rex::Runtime* runtime, const std::filesystem::path& game) {
  const std::string folder = REXCVAR_GET(ufc_button_fonts);
  if (folder.empty()) return;
  constexpr struct { const char* name; const char* source; } fonts[] = {{"TxtFnt04", "0aeb7db4e6ca65ddd4e37d54b46e66b20ad9a3021095148e8ef1bd1b385c04d7"}, {"TxtFnt3", "f13f02a8be7a3303a3e2d1660759ba0954945858e355046e90a5d2540a642ca8"}};
  for (const auto& font : fonts) {
    try {
      const auto file = std::string(font.name) + ".xpr";
      const auto source = game / "DAT/fonts" / file;
      const auto read = [](const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), {});
      };
      std::string bytes = std::filesystem::is_regular_file(source) && ufc::Hash(source) == font.source ? read(source) : "";
      const std::string cells = read(std::filesystem::u8path(folder) / (std::string(font.name) + ".cells"));
      constexpr size_t kSide = 256, kBytes = kSide * kSide * 4;  // A8R8G8B8, at the end of the file but for the padding
      bool ok = bytes.size() > kBytes && !cells.empty();
      const size_t pixels = ok ? 12 + (size_t(uint8_t(bytes[6])) << 8 | uint8_t(bytes[7])) : 0;
      ok = ok && pixels + kBytes <= bytes.size();
      for (size_t at = 0; ok && at < cells.size();) {
        const size_t x = uint8_t(cells[at]), y = uint8_t(cells.at(at + 1)), w = uint8_t(cells.at(at + 2)), h = uint8_t(cells.at(at + 3));
        at += 4;
        ok = x + w <= kSide && y + h <= kSide && cells.size() - at >= w * h * 4;
        for (size_t row = 0; ok && row < h; ++row, at += w * 4) bytes.replace(pixels + ((y + row) * kSide + x) * 4, w * 4, cells, at, w * 4);
      }
      if (ok) {
        const auto target = std::filesystem::u8path(folder) / file;
        ufc::AtomicText(target, bytes);
        auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(runtime->file_system()->ResolvePath("game:\\DAT\\fonts\\" + file));
        ok = entry && entry->OverrideReadOnlyFile(target);
      }
      REXLOG_INFO("[ufc-button-fonts] font={} applied={}", font.name, ok);
    } catch (const std::exception& error) {
      REXLOG_WARN("[ufc-button-fonts] font={} applied=false error={}", font.name, error.what());
    }
  }
}
