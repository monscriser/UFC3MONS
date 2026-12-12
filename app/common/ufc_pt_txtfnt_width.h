#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Reborn sizes the SELECT FIGHTER footer bar by adding up glyph widths of the text element's font, one of TxtFnt00..03
// (sub_8367DC00), while the text itself is drawn with IndustryMenu. Redrawn in the Portuguese typeface those fonts are
// narrower than the Original's, so the bar came out shorter than the line ("PULAR MÚSICA" past its end). For each
// mounted font this keeps, per character, the Original's glyph width minus the new one; ufc_reborn_footer_width.cpp
// adds it back to the measure.
namespace ufc_pt_txtfnt_width {
struct Font { float height; std::vector<int16_t> delta; };  // delta indexed by character
inline std::vector<Font> fonts;
inline bool Parse(const std::string& b, float& height, std::vector<uint16_t>& table, std::vector<int16_t>& widths) {
  const auto u16 = [&](size_t o) { return uint16_t((uint8_t(b[o]) << 8) | uint8_t(b[o + 1])); };
  const auto u32 = [&](size_t o) { return (uint32_t(u16(o)) << 16) | u16(o + 2); };
  if (b.size() < 16 || b.compare(0, 4, "XPR2") != 0) return false;
  for (uint32_t i = 0, n = u32(12); i < n && 32 + 16 * i <= b.size(); ++i) {
    if (b.compare(16 + 16 * i, 4, "USER") != 0) continue;
    const size_t user = size_t(u32(20 + 16 * i)) + 12, size = u32(24 + 16 * i);
    if (user + size > b.size()) return false;
    for (size_t entries : {size_t(512), size_t(1280)}) {
      const size_t records = user + 288 + 2 * entries + 4;
      if (records + 16 > user + size || records + 16 * size_t(u16(records - 2)) != user + size) continue;
      const uint32_t h = u32(user + 4);
      std::memcpy(&height, &h, 4);
      table.resize(entries);
      for (size_t c = 0; c < entries; ++c) table[c] = u16(user + 288 + 2 * c);
      widths.resize(u16(records - 2));
      for (size_t g = 0; g < widths.size(); ++g) widths[g] = int16_t(u16(records + 16 * g + 10));
      return true;
    }
    return false;
  }
  return false;
}
inline void Remember(const std::string& original, const std::string& redrawn) {
  float h0 = 0, h1 = 0;
  std::vector<uint16_t> t0, t1;
  std::vector<int16_t> w0, w1;
  if (!Parse(original, h0, t0, w0) || !Parse(redrawn, h1, t1, w1) || h0 != h1 || t0 != t1 || w0.size() != w1.size()) return;
  Font font{h0, std::vector<int16_t>(t0.size(), 0)};
  for (size_t c = 0; c < t0.size(); ++c)
    if (t0[c] < w0.size()) font.delta[c] = int16_t(w0[t0[c]] - w1[t0[c]]);
  fonts.push_back(std::move(font));
}
}  // namespace ufc_pt_txtfnt_width
