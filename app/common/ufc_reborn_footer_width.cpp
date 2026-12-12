// Reborn SELECT FIGHTER footer: the dark bar as wide as its text again with the Portuguese menu font
// (--ufc_reborn_footer_width, default on; false = the measure as the Reborn patch makes it).
//
// The Reborn patch builds the footer's two lines (0x83685200 and 0x83684E60) and sizes the bar from the longer one:
// sub_8367DC00(font, text) adds up the glyph widths (record +10) of the text element's font, counts each "<&...>" button
// tag as one font height, and returns sum * [0x83684E40] / height; two margins of [0x83684E58] follow. The text is
// drawn with IndustryMenu, but the font measured is one of TxtFnt00..03. Those are redrawn in the Portuguese typeface
// (ufc_reborn_font_everywhere), narrower than the Original's glyphs the patch was tuned for (TxtFnt03: 8% for this
// line), so the bar ended short of the text: "PULAR MÚSICA" ran past it with "TRAJE ALTERNATIVO", and the first fix
// abbreviated the label instead.
//
// Fix: after the patch measures, the difference between the Original's glyph widths and the redrawn ones (kept by
// MountUfcPtTxtFonts for the font of the same height) is added back, so the bar has the width the patch meant.
#include "ufc3_init.h"
#include "ufc_pt_txtfnt_width.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <bit>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_reborn_footer_width, true, "UFC",
                    "Reborn: size the selection footer's bar with the Original's glyph widths when the Portuguese "
                    "font replaces TxtFnt00..03");

extern "C" void __imp__sub_8367DC00(PPCContext& ctx, uint8_t* base);

namespace {
constexpr uint32_t kScale = 0x83684E40u;  // lis -31896; ori 20032: the patch's width factor
float g_logged_height = 0.0f;
}  // namespace

REX_HOOK_RAW(sub_8367DC00) {
  const uint32_t font = ctx.r3.u32, text = ctx.r4.u32;
  __imp__sub_8367DC00(ctx, base);
  if (!REXCVAR_GET(ufc_reborn_footer_width) || ufc_pt_txtfnt_width::fonts.empty() || font < 0x40000000u ||
      text < 0x40000000u)
    return;
  const auto load = [&](uint32_t a) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(a))); };
  const float height = load(font);
  const ufc_pt_txtfnt_width::Font* match = nullptr;
  for (const auto& f : ufc_pt_txtfnt_width::fonts)
    if (f.height == height) match = &f;
  if (!match || height <= 0.0f) return;
  // The patch's own walk: at most 512 characters, a "<&" tag up to its '>' counts no glyph.
  int32_t delta = 0;
  uint32_t at = text;
  for (int n = 512; n > 0; --n, at += 2) {
    uint16_t c = REX_LOAD_U16(at);
    if (c == 0) break;
    if (c == '<' && REX_LOAD_U16(at + 2) == '&') {
      while (n > 0 && (c = REX_LOAD_U16(at)) != 0 && c != '>') { at += 2; --n; }
      if (c == 0 || n == 0) break;
      continue;
    }
    if (c < match->delta.size()) delta += match->delta[c];
  }
  if (delta == 0) return;
  const float before = float(ctx.f1.f64);
  ctx.f1.f64 = double(before + float(delta) * load(kScale) / height);
  if (g_logged_height != height) {
    g_logged_height = height;
    REXLOG_INFO("[ufc-reborn-footer-width] font_height={} glyph_width_added={} width {} -> {}", height, delta, before,
                float(ctx.f1.f64));
  }
}
