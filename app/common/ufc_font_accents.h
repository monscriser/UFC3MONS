#pragma once
// 1.9 — Reborn PT-BR (and other languages): accents missing in the menus. Reborn 1.1 adds two fonts, DAT/fonts/
// IndustryMenu.xpr (caps-only: lowercase maps to the uppercase glyphs) and BroadcastDIN.xpr, sharing one 1024x512
// 4:4:4:4 texture. Its uppercase accented glyphs (À..Ý, glyphs 128..159) were drawn WITHOUT the accent, so
// "EXIBIÇÃO" showed as "EXIBICAO" (only Ç has its cedilla); the lowercase accented glyphs are correct. The patch
// (bancada/fonte-acentos, ufc_font_accents_data.h) draws each accent taken from the font's own lowercase vowels over
// the uppercase glyph, slightly shortened to fit the 40 px cell. Only the glyph channel (0xF000) changes.
#include "ufc_font_accents_data.h"
#include "ufc_pt_font_data.h"
#include "ufc_pt_txtfnt_data.h"
#include "ufc_pt_txtfnt_width.h"
#include "ufc_display_units.h"
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <fstream>
#include <iterator>
#include <string_view>

REXCVAR_DEFINE_BOOL(ufc_reborn_font_accents, true, "UFC", "Reborn: mount the corrected text atlas for the selected language");
// 1.13 (ROG Ally): the Portuguese font in every menu. The executable loads TxtFnt00..04.xpr (the Original's fonts) and
// IndustryMenu.xpr (Reborn's, here with the Portuguese glyphs); Reborn's menus write with IndustryMenu, but the
// screens it left as they were (Career > My Fighter, the fight's pause menu, the CAF editor's help line) still write
// with TxtFnt00..03, so the text changed font on entering them. Those four get the same typeface drawn at their own
// sizes (35, 33, 31 and 25 px, rebuild_pt_txtfnt.py). Pointing them at the 40 px IndustryMenu, as rc3 did, made that
// text up to 60% larger. TxtFnt04 stays: it holds the help bars' button icons (ufc_button_fonts.h).
REXCVAR_DEFINE_BOOL(ufc_reborn_font_everywhere, true, "UFC", "Reborn PT-BR: the Portuguese menu font also in the screens that use the Original's fonts");

// The generated data contains only new glyph coverage, never the game's texture bytes.
inline void ApplyUfcPtFontMasks(std::string& bytes, uint32_t offset_shift = 0) {
  using namespace ufc_pt_font_data;
  for (const auto& cell : cells) {
    uint32_t pixel = 0;
    for (uint32_t i = cell.offset; i < cell.offset + cell.length; ++i) {
      const auto run = masks[i];
      for (uint32_t n = 0; n <= (run & 0x0Fu); ++n, ++pixel) {
        const auto x = cell.x + pixel % cell.width;
        const auto y = cell.y + pixel / cell.width;
        const auto offset = texture_offset + offset_shift + 2 * (y * texture_width + x);
        // A4R4G4B4 in these atlases repeats the same coverage in every channel.
        const char coverage = char((run & 0xF0) | (run >> 4));
        bytes[offset] = coverage;
        bytes[offset + 1] = coverage;
      }
    }
  }
}

// TxtFnt00..03 in the Portuguese typeface: glyph coverage in each glyph's own channel, then the glyph records.
inline void ApplyUfcPtTxtFont(const ufc_pt_txtfnt_data::Font& font, std::string& bytes) {
  for (uint32_t c = 0; c < font.cell_count; ++c) {
    const auto& cell = font.cells[c];
    const uint16_t keep = uint16_t(~(0xFu << cell.shift));
    uint32_t pixel = 0;
    for (uint32_t i = cell.offset; i < cell.offset + cell.length; ++i) {
      const auto run = font.masks[i];
      for (uint32_t n = 0; n <= (run & 0x0Fu); ++n, ++pixel) {
        const auto x = cell.x + pixel % cell.width;
        const auto y = cell.y + pixel / cell.width;
        const auto offset = font.texture_offset + 2 * (y * font.texture_width + x);
        uint16_t value = uint16_t((uint8_t(bytes[offset]) << 8) | uint8_t(bytes[offset + 1]));
        value = uint16_t((value & keep) | (uint16_t(run >> 4) << cell.shift));
        bytes[offset] = char(value >> 8);
        bytes[offset + 1] = char(value & 0xFF);
      }
    }
  }
  const auto put16 = [&](uint32_t offset, uint16_t value) {
    bytes[offset] = char(value >> 8);
    bytes[offset + 1] = char(value & 0xFF);
  };
  for (uint32_t r = 0; r < font.record_count; ++r) {
    const auto& record = font.records[r];
    put16(record.offset + 0, record.u0);  // a lowercase letter may point at its capital's cell
    put16(record.offset + 2, record.v0);
    put16(record.offset + 4, record.u1);
    put16(record.offset + 6, record.v1);
    put16(record.offset + 8, uint16_t(record.left));
    put16(record.offset + 10, uint16_t(record.width));
    put16(record.offset + 12, uint16_t(record.advance));
    put16(record.offset + 14, record.mask);
  }
}

inline void MountUfcPtTxtFonts(rex::Runtime* runtime, const std::filesystem::path& game) {
  for (const auto& font : ufc_pt_txtfnt_data::fonts) {
    try {
      const auto source = game / "DAT/fonts" / font.name;
      if (!std::filesystem::is_regular_file(source) || ufc::Hash(source) != font.source) {
        REXLOG_WARN("[ufc-pt-font] font={} applied=false reason=unrecognized_source preserving=true", font.name);
        continue;
      }
      const auto target = ufc::Storage(game) / "compatibility/font-pt-v2" / (std::string(font.target) + ".xpr");
      if (!std::filesystem::exists(target)) {
        std::ifstream in(source, std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), {});
        if (bytes.size() != font.file_size) { REXLOG_WARN("[ufc-pt-font] font={} applied=false reason=size", font.name); continue; }
        ApplyUfcPtTxtFont(font, bytes);
        ufc::AtomicText(target, bytes);
      }
      if (!std::filesystem::is_regular_file(target) || ufc::Hash(target) != font.target) {
        REXLOG_ERROR("[ufc-pt-font] font={} applied=false reason=signature_mismatch preserving=true", font.name);
        continue;
      }
      auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
          runtime->file_system()->ResolvePath(std::string("game:\\DAT\\fonts\\") + font.name));
      const bool ok = entry && entry->OverrideReadOnlyFile(target);
      if (ok) {
        std::ifstream original(source, std::ios::binary), redrawn(target, std::ios::binary);
        ufc_pt_txtfnt_width::Remember(std::string((std::istreambuf_iterator<char>(original)), {}),
                                      std::string((std::istreambuf_iterator<char>(redrawn)), {}));
      }
      REXLOG_INFO("[ufc-pt-font] font={} applied={} glyphs={}", font.name, ok, font.cell_count);
    } catch (const std::exception& e) {
      REXLOG_ERROR("[ufc-pt-font] font={} applied=false reason=exception error={}", font.name, e.what());
    }
  }
}

inline void MountUfcFontAccents(rex::Runtime* runtime, const std::filesystem::path& game, bool portuguese) {
  if (!REXCVAR_GET(ufc_reborn_font_accents)) { REXLOG_INFO("[ufc-font-accents] enabled=false"); return; }
  struct Font { const char* name; const char* source; const char* target; uint32_t file_size; uint32_t offset_shift; };
  const Font pt_fonts[] = {
      {"IndustryMenu.xpr", ufc_pt_font_data::IndustryMenu_source, ufc_pt_font_data::IndustryMenu_target, ufc_pt_font_data::file_size, 0u},
      {"IndustryMenu.xpr", "350918265f882b59715fd40c1d96672271aa85786531095f9c729a929420a066", "ea4c0143a34e52965852465253db078d063199b889f12ceca8cf6fbffff006ce", 1060876u, 4096u},
      {"BroadcastDIN.xpr", ufc_pt_font_data::BroadcastDIN_source, ufc_pt_font_data::BroadcastDIN_target, ufc_pt_font_data::file_size, 0u},
      {"BroadcastDIN.xpr", "dfee53d8fe96f17c7ce13e7202b5f77888611791a354c4d4f44e9c650dcfc2b0", "8c888b0abe64c40a7676a7b47a88ac2d007d1d97af2326830639650370bcc22f", 1060876u, 4096u}};
  const Font legacy_fonts[] = {
      {"IndustryMenu.xpr", ufc_font_accents::IndustrySource, ufc_font_accents::IndustryTarget, ufc_font_accents::FileSize, 0u},
      {"IndustryMenu.xpr", "350918265f882b59715fd40c1d96672271aa85786531095f9c729a929420a066", "0012935359f965f7fa15e8cdab95184a08d2511da4704dd8846d1361adc42f66", 1060876u, 4096u},
      {"BroadcastDIN.xpr", ufc_font_accents::BroadcastSource, ufc_font_accents::BroadcastTarget, ufc_font_accents::FileSize, 0u},
      {"BroadcastDIN.xpr", "dfee53d8fe96f17c7ce13e7202b5f77888611791a354c4d4f44e9c650dcfc2b0", "34df87b49d035e239065b5a1db89fe9055166b3d93d949c78a919433160ae7b7", 1060876u, 4096u}};
  const char* names[] = {"IndustryMenu.xpr", "BroadcastDIN.xpr"};
  for (const char* name : names) {
    try {
      const auto source = game / "DAT/fonts" / name;
      const auto src_hash = std::filesystem::is_regular_file(source) ? ufc::Hash(source) : std::string{};
      const Font* matched = nullptr;
      for (const auto& cand : portuguese ? pt_fonts : legacy_fonts) {
        if (std::string_view(cand.name) == name && src_hash == cand.source) { matched = &cand; break; }
      }
      if (!matched) {
        REXLOG_WARN("[ufc-font-accents] font={} applied=false reason=unrecognized_source preserving=true", name);
        continue;
      }
      const auto& f = *matched;
      const auto target = ufc::Storage(game) / (portuguese ? "compatibility/font-pt-v2" : "compatibility/font-accents-v1") / (std::string(f.target) + ".xpr");
      if (!std::filesystem::exists(target)) {
        std::ifstream in(source, std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), {});
        if (bytes.size() != f.file_size) { REXLOG_WARN("[ufc-font-accents] font={} applied=false reason=size", f.name); continue; }
        if (portuguese) {
          ApplyUfcPtFontMasks(bytes, f.offset_shift);
        } else {
          for (const auto& r : ufc_font_accents::Runs)
            bytes.replace(r.offset + f.offset_shift, r.size, reinterpret_cast<const char*>(r.data), r.size);
        }
        ufc::AtomicText(target, bytes);
      }
      if (!std::filesystem::is_regular_file(target) || ufc::Hash(target) != f.target) {
        REXLOG_ERROR("[ufc-font-accents] font={} applied=false reason=signature_mismatch preserving=true", f.name);
        continue;
      }
      auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
          runtime->file_system()->ResolvePath(std::string("game:\\DAT\\fonts\\") + f.name));
      const bool ok = entry && entry->OverrideReadOnlyFile(target);
      if (portuguese) {
        ufc_display_units::small_m_mounted = ok;
        REXLOG_INFO("[ufc-pt-font] font={} applied={} glyphs={}", f.name, ok, std::size(ufc_pt_font_data::cells));
        if (ok && REXCVAR_GET(ufc_reborn_font_everywhere) && std::string_view(f.name) == "IndustryMenu.xpr")
          MountUfcPtTxtFonts(runtime, game);
      } else {
        REXLOG_INFO("[ufc-font-accents] font={} applied={} runs={}", f.name, ok, std::size(ufc_font_accents::Runs));
      }
    } catch (const std::exception& e) {
      REXLOG_ERROR("[ufc-font-accents] font={} applied=false reason=exception error={}", name, e.what());
    }
  }
}
