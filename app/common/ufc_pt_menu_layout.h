#pragma once
// PT-BR layout adjustments for full unabbreviated Portuguese strings (no shortened labels):
// 1. DAT/menu/mad/MainMenu.pac (Reborn 1.2): widen the gold highlight boxes behind
//    MODO DE JOGO (159.8 -> 196), PERSONALIZADO (135.1 -> 212), and PROGRESSO NO JOGO (206.4 -> 248)
//    so the full Portuguese tab names sit completely inside their highlight boxes.
// 2. DAT/menu/mad/online_ticker.pac (Reborn 1.2): Reborn 1.2 narrowed the global bottom footer
//    prompt/ticker boxes and scissor masks from 820-848 px (Original/1.1) down to 480/528 px,
//    causing full PT-BR prompts (ACEITAR, VOLTAR, TRAJE ALTERNATIVO, PULAR MÚSICA, PASSE DE
//    TEMPORADA) to clip on the left and right. Widen them back to 760 px centered cleanly
//    between the left (-324) and right (+474) vertical dividers (798 px span).
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_pt_menu_layout, true, "UFC",
                    "Widen PT-BR main menu highlight boxes and footer bar so full Portuguese labels never clip");

namespace ufc_pt_menu_layout {
inline void PutBeFloat(std::string& bytes, size_t off, float val) {
  const uint32_t u = std::bit_cast<uint32_t>(val);
  bytes[off + 0] = char((u >> 24) & 0xFF);
  bytes[off + 1] = char((u >> 16) & 0xFF);
  bytes[off + 2] = char((u >> 8) & 0xFF);
  bytes[off + 3] = char(u & 0xFF);
}
inline float GetBeFloat(const std::string& bytes, size_t off) {
  const uint32_t u = (uint32_t(uint8_t(bytes[off])) << 24) | (uint32_t(uint8_t(bytes[off + 1])) << 16) |
                     (uint32_t(uint8_t(bytes[off + 2])) << 8) | uint32_t(uint8_t(bytes[off + 3]));
  return std::bit_cast<float>(u);
}

inline void PatchMainMenu(rex::Runtime* runtime, const std::filesystem::path& game) {
  static constexpr const char* kSourceSha = "80dc9beb6bba195381e8eba7f23d5a4b281371849a3483593536dd47baf891e7";
  auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
      runtime->file_system()->ResolvePath("game:\\DAT\\menu\\mad\\MainMenu.pac"));
  if (!entry) return;
  const auto source = entry->host_path();
  if (ufc::Hash(source) != kSourceSha) return;
  const auto target = ufc::Storage(game) / "compatibility/pt-layout-v1" / "MainMenu-pt-v1.pac";
  if (!std::filesystem::is_regular_file(target)) {
    std::ifstream in(source, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    if (bytes.size() < 0x1A000) return;
    // Widen Tab 1 (MODO DE JOGO), Tab 3 (PERSONALIZADO), Tab 5 (PROGRESSO NO JOGO) highlight quads.
    // Each quad is stored twice (+0x00 and +0x20): [x, y=-24, z=0, w, h=48].
    struct TabBox { size_t off; float w; };
    static constexpr TabBox kTabs[] = {
        {0x0F69Cu, 196.0f},  // MODO DE JOGO (was 159.80)
        {0x12E54u, 212.0f},  // PERSONALIZADO (was 135.07)
        {0x1660Cu, 248.0f},  // PROGRESSO NO JOGO (was 206.41)
    };
    for (const auto& t : kTabs) {
      for (size_t copy : {size_t(0), size_t(0x20)}) {
        const size_t base = t.off + copy;
        if (GetBeFloat(bytes, base + 4) != -24.0f || GetBeFloat(bytes, base + 16) != 48.0f) return;
        PutBeFloat(bytes, base + 0, -t.w * 0.5f);
        PutBeFloat(bytes, base + 12, t.w);
      }
    }
    ufc::AtomicText(target, bytes);
  }
  const bool ok = entry->OverrideReadOnlyFile(target);
  REXLOG_INFO("[ufc-pt-layout] MainMenu.pac widened highlight boxes applied={}", ok);
}

inline void PatchOnlineTicker(rex::Runtime* runtime, const std::filesystem::path& game) {
  static constexpr const char* kSourceSha = "3885062f6c5b4781229b03742c1ec043705216ccded7afa186fcebade5f5e4d3";
  auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
      runtime->file_system()->ResolvePath("game:\\DAT\\menu\\mad\\online_ticker.pac"));
  if (!entry) return;
  const auto source = entry->host_path();
  if (ufc::Hash(source) != kSourceSha) return;
  const auto target = ufc::Storage(game) / "compatibility/pt-layout-v1" / "online_ticker-pt-v4.pac";
  if (!std::filesystem::is_regular_file(target)) {
    std::ifstream in(source, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    if (bytes.size() < 0x3600) return;
    if (GetBeFloat(bytes, 0x3234) != 480.0f) return;
    // Fit the left-side button-prompt box & scissor mask cleanly between the left logo divider
    // and the center divider (width 516 px centered at x=82 -> [-176, +340]), eliminating both
    // left-edge clipping on the (A) icon and logo/ticker overlap on scrolling prompts.
    constexpr float kPromptWide = 516.0f;
    PutBeFloat(bytes, 0x31E8, 82.0f);
    PutBeFloat(bytes, 0x332C, 82.0f);
    for (size_t base : {size_t(0x3228), size_t(0x3344)}) {
      for (size_t copy : {size_t(0), size_t(0x20)}) {
        PutBeFloat(bytes, base + copy + 0, -kPromptWide * 0.5f);
        PutBeFloat(bytes, base + copy + 12, kPromptWide);
      }
    }
    ufc::AtomicText(target, bytes);
  }
  const bool ok = entry->OverrideReadOnlyFile(target);
  REXLOG_INFO("[ufc-pt-layout] online_ticker.pac aligned prompt box (516px @ x=82) applied={}", ok);
}
}  // namespace ufc_pt_menu_layout

inline void MountUfcPtMenuLayout(rex::Runtime* runtime, const std::filesystem::path& game, int language) {
  if (language != 1 || !REXCVAR_GET(ufc_pt_menu_layout)) return;
  try {
    ufc_pt_menu_layout::PatchMainMenu(runtime, game);
    ufc_pt_menu_layout::PatchOnlineTicker(runtime, game);
  } catch (const std::exception& e) {
    REXLOG_WARN("[ufc-pt-layout] skipped: {}", e.what());
  }
}
