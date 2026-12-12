#pragma once

#include "ufc3_init.h"
#include <rex/cvar.h>

#include <array>
#include <cstdint>
#include <cstdio>

namespace ufc_display_units {

struct Text {
  std::array<char, 16> buffer{};
  int length = 0;
};

inline Text Format(uint32_t value, uint32_t scale, const char* unit, const char* prefix = "") {
  Text text;
  text.length = std::snprintf(text.buffer.data(), text.buffer.size(), "%s%u,%0*u%s%s",
                              prefix, value / scale, scale == 10 ? 1 : 2, value % scale,
                              *unit ? " " : "", unit);
  return text;
}

// Model weights and reaches are stored in tenths of a pound and tenths of an inch.
inline Text Weight(uint32_t tenths_pounds, const char* prefix = "", bool show_unit = true) {
  const auto tenths_kg = uint32_t((uint64_t(tenths_pounds) * 45359237 + 50000000) / 100000000);
  return Format(tenths_kg, 10, show_unit ? "kg" : "", prefix);
}

inline Text Length(uint32_t tenths_inches, bool show_unit = true) {
  const auto centimeters = uint32_t((uint64_t(tenths_inches) * 254 + 500) / 1000);
  return Format(centimeters, 100, show_unit ? "m" : "");
}

inline Text Height(uint32_t feet, uint32_t inches, bool show_unit = true) {
  return Length((feet * 12 + inches) * 10, show_unit);
}

inline Text MinutesLeft(uint32_t minutes) {
  Text text;
  text.length = std::snprintf(text.buffer.data(), text.buffer.size(), "%s: %u min", minutes == 1 ? "Falta" : "Faltam",
                              minutes);
  return text;
}

inline uint32_t PackedHeight(uint32_t model) { return model >> 22; }
inline uint32_t PackedWeight(uint32_t model) { return (model >> 10) & 0xfff; }
inline uint32_t PackedReach(uint32_t model) { return model & 0x3ff; }

inline Text HeightFromModel(uint32_t model, bool show_unit = true) {
  const auto height = PackedHeight(model);
  // The guest packs a one-digit inch value as FI and a two-digit value as FII.
  const auto place = height < 100 ? 10u : 100u;
  return Height(height / place, height % place, show_unit);
}

inline Text WeightFromModel(uint32_t model, bool show_unit = true) {
  return Weight(PackedWeight(model), "", show_unit);
}
inline Text ReachFromModel(uint32_t model, bool show_unit = true) {
  return Length(PackedReach(model), show_unit);
}

inline bool Portuguese() { return rex::cvar::GetFlagByName("user_language") == "9"; }

inline uint32_t FighterData(uint8_t* base, uint32_t slot) {
  const auto fighter = REX_LOAD_U32(slot);
  return REX_LOAD_U32(fighter + 180);
}

inline bool Fits(const PPCContext& ctx, const Text& text) {
  return text.length > 0 && static_cast<uint32_t>(text.length) < text.buffer.size() &&
         ctx.r3.u32 && static_cast<uint32_t>(text.length) < ctx.r4.u32;
}

inline bool WriteWide(PPCContext& ctx, uint8_t* base, const Text& text) {
  if (!Fits(ctx, text)) return false;
  for (int i = 0; i <= text.length; ++i) {
    REX_STORE_U16(ctx.r3.u32 + uint32_t(i * 2), uint8_t(text.buffer[i]));
  }
  ctx.r3.s64 = text.length;
  return true;
}

inline bool WriteNarrow(PPCContext& ctx, uint8_t* base, const Text& text) {
  if (!Fits(ctx, text)) return false;
  for (int i = 0; i <= text.length; ++i) {
    REX_STORE_U8(ctx.r3.u32 + uint32_t(i), uint8_t(text.buffer[i]));
  }
  ctx.r3.s64 = text.length;
  return true;
}

inline bool ReplaceCareerWeight(PPCContext& ctx, uint8_t* base) {
  if (!Portuguese() || !ctx.r5.u32 || ctx.r6.u32 < 9) return false;
  const auto profile = REX_LOAD_U32(0x8335D4A0);
  const auto roster = REX_LOAD_U32(profile + 20);
  const auto index = ctx.r4.u32;
  const auto fighter = index == 1000 ? REX_LOAD_U32(roster + 4)
                                    : REX_LOAD_U32(roster + 8) + index * 144;
  const auto vtable = REX_LOAD_U32(fighter);
  const auto get_tenths_of_a_pound = REX_LOAD_U32(vtable + 100);
  if (!get_tenths_of_a_pound) return false;

  // Use the existing visual getter before the guest rounds the display to whole pounds.
  const PPCContext original = ctx;
  ctx.r3.u64 = fighter;
  ctx.r4.u64 = 0;
  ctx.ctr.u64 = get_tenths_of_a_pound;
  ctx.lr = 0x828FF91C;
  REX_CALL_INDIRECT_FUNC(get_tenths_of_a_pound);
  const auto weight = Weight(ctx.r3.u32);
  ctx = original;

  PPCContext output = ctx;
  output.r3.u64 = ctx.r5.u32;
  output.r4.u64 = ctx.r6.u32;
  if (!WriteWide(output, base, weight)) return false;
  ctx.r3.u64 = 1;
  return true;
}

inline bool HasRebornBroadcastKg(uint8_t* base, uint32_t intro) {
  const auto layout = REX_LOAD_U32(intro + 308);
  if (layout != 0x5050565F && layout != 0x55464E5F) return false;  // PPV_, UFN_
  const auto canvas = REX_LOAD_U32(intro + 292);
  const auto caption = REX_LOAD_U32(canvas + 824);
  if (!caption || REX_LOAD_U16(canvas + 828) < 3) return false;
  return (REX_LOAD_U16(caption) | 0x20) == 'k' &&
         (REX_LOAD_U16(caption + 2) | 0x20) == 'g';
}

inline bool small_m_mounted = false;  // set by MountUfcFontAccents

// The plates where Reborn writes the weight's "KG" as a small caption: the height's "M" takes the same size, with the
// small M drawn at U+00A4 in the Portuguese font (ufc_font_accents.h).
inline Text BroadcastHeight(uint8_t* base, uint32_t intro, uint32_t model, bool reborn) {
  Text text = HeightFromModel(model);
  const auto layout = REX_LOAD_U32(intro + 308);
  if (reborn && small_m_mounted && (layout == 0x5050565F || layout == 0x55464E5F))
    text.buffer[text.length - 1] = char(0xA4);
  return text;
}

// Return addresses identify visual formatters in the retail guest code shared by both editions.
// Both initial and later O2 writes format the same canonical weight in pounds.
inline bool ReplaceWide(PPCContext& ctx, uint8_t* base, bool reborn = false) {
  switch (ctx.lr) {
    // The PT-BR broadcast graphics identify each field with its label.
    // Omit the suffix only in the comparison card, not in the introduction bar.
    case 0x82D3D94C:
      return Portuguese() && WriteWide(ctx, base, HeightFromModel(FighterData(base, ctx.r1.u32 + 128 + ctx.r31.u32), false));
    case 0x82D3DB44:
    case 0x82D3DB54:
    case 0x82D3E420:
    case 0x82D3E42C:
      return Portuguese() && WriteWide(ctx, base, WeightFromModel(FighterData(base, ctx.r31.u32), false));
    case 0x82D3DCCC:
    case 0x82D3DCDC:
      return Portuguese() && WriteWide(ctx, base, ReachFromModel(FighterData(base, ctx.r30.u32), false));

    // PRIDE round clock: the minutes left, as two digits or one ("Falta: 1 min", "Faltam: 7 min").
    case 0x82D13F34:
      return Portuguese() && WriteWide(ctx, base, MinutesLeft(ctx.r7.u32 * 10 + ctx.r8.u32));
    case 0x82D13F4C:
      return Portuguese() && WriteWide(ctx, base, MinutesLeft(ctx.r7.u32));

    // Fighter introductions and arena-specific weight refresh.
    case 0x82D11E38:
      return Portuguese() && WriteWide(ctx, base, BroadcastHeight(base, ctx.r22.u32, REX_LOAD_U32(ctx.r25.u32 + 180), reborn));
    case 0x82D11FE4:
    case 0x82D11FF8:
      return Portuguese() &&
             WriteWide(ctx, base, Weight(PackedWeight(REX_LOAD_U32(ctx.r25.u32 + 180)), reborn ? "" : " "));
    case 0x82D10D28:
    case 0x82D10D44:
      return Portuguese() &&
             WriteWide(ctx, base, Weight(PackedWeight(REX_LOAD_U32(ctx.r30.u32 + 180)), reborn ? "" : " ",
                                         !reborn || !HasRebornBroadcastKg(base, ctx.r29.u32)));

    // Career and fighter comparison panels format the stored tenths as whole pounds.
    case 0x82A6D558:
      return Portuguese() && WriteWide(ctx, base, WeightFromModel(REX_LOAD_U32(ctx.r1.u32 + 388)));
    case 0x82AFAB20:
      return Portuguese() && WriteWide(ctx, base, Weight(REX_LOAD_U16(ctx.r31.u32 + 8)));

    // Fighter information panels and selection statistics.
    case 0x829A3C74:
    case 0x829A3CA8:
    case 0x829A3F5C:
    case 0x82A69140:
    case 0x82A69254:
      return Portuguese() && WriteWide(ctx, base, WeightFromModel(REX_LOAD_U32(ctx.r1.u32 + 372)));
    case 0x829A3D00:
    case 0x829A3D10:
    case 0x82A6917C:
    case 0x82A69264:
      return Portuguese() && WriteWide(ctx, base, ReachFromModel(REX_LOAD_U32(ctx.r1.u32 + 372)));
    case 0x829A3EF0:
    case 0x82A690E4:
      return Portuguese() && WriteWide(ctx, base, HeightFromModel(REX_LOAD_U32(ctx.r1.u32 + 372)));
    case 0x8298BD78:
    case 0x8298BD88:
      return Portuguese() && WriteWide(ctx, base, WeightFromModel(REX_LOAD_U32(ctx.r8.u32 + 180)));
    case 0x82990048:
    case 0x82990058:
      return Portuguese() && WriteWide(ctx, base, Weight(ctx.r6.u32 * 10));

    // Alternate fighter statistics layout.
    case 0x82ED3D64:
      return Portuguese() && WriteWide(ctx, base, HeightFromModel(REX_LOAD_U32(ctx.r1.u32 + 356)));
    case 0x82ED3DA8:
    case 0x82ED3E50:
      return Portuguese() && WriteWide(ctx, base, WeightFromModel(REX_LOAD_U32(ctx.r1.u32 + 356)));
  }

  switch (ctx.r5.u32) {
    case 0x820F9AE0:  // %d'%d" in the other fighter information panels.
      return Portuguese() && WriteWide(ctx, base, Height(ctx.r6.u32, ctx.r7.u32));
    case 0x820F9AF0:  // %02d".
      return Portuguese() && WriteWide(ctx, base, Length(ctx.r6.u32 * 10));
    case 0x820F9AFC:  // %02d.%01d".
      return Portuguese() && WriteWide(ctx, base, Length(ctx.r6.u32 * 10 + ctx.r7.u32));
  }
  return false;
}

inline bool ReplaceNarrow(PPCContext& ctx, uint8_t* base) {
  switch (ctx.lr) {
    case 0x82A3E364:  // Create a Fighter, height.
      return Portuguese() && WriteNarrow(ctx, base, Height(ctx.r6.u32, ctx.r7.u32));
    case 0x82A3E3AC:  // Create a Fighter, weight.
      return Portuguese() && WriteNarrow(ctx, base, Weight(ctx.r6.u32 * 10));
  }
  return false;
}

}  // namespace ufc_display_units
