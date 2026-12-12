// UI flipbooks (the waving flags of the fight card and others): whole pictures only (--ufc_ui_flipbook, default on;
// false = the game's interpolation).
//
// sub_82B2B590 samples a layout node's animation tracks at a time counted in 60ths of a second. Between two keys it
// interpolates, texture coordinates included. A flipbook is a texture-coordinate track that jumps to the next picture
// between two keys one frame apart, so any time that is not a whole frame showed a texture coordinate halfway between
// two pictures: part of each, with the line between them. On the console the time was always whole; it is fractional
// here whenever a frame is late or a 30 FPS scene runs at 60 (and in the game's own slow-downs).
//
// Between two keys one frame apart the earlier one is now held. Nothing else in the layout changes, and neither does
// the animation's speed. The code is the same in the Original and in Reborn.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <bit>
#include <cmath>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_ui_flipbook, true, "UFC",
                    "Waving flags and other UI flipbooks: never show a picture halfway between two frames");

extern "C" void __imp__sub_82B2B590(PPCContext& ctx, uint8_t* base);

REX_HOOK_RAW(sub_82B2B590) {
  // r3: state (+0 time, +4 direction, +44 flags), r5: six track pointers (4: texture coordinates), r6: result.
  const uint32_t state = ctx.r3.u32, tracks = ctx.r5.u32, out = ctx.r6.u32;
  const double step = ctx.f1.f64;
  __imp__sub_82B2B590(ctx, base);
  const uint32_t track = REX_LOAD_U32(tracks + 16);
  if (!track || !REXCVAR_GET(ufc_ui_flipbook)) return;
  const int32_t direction = int32_t(REX_LOAD_U32(state + 4));
  double time = std::bit_cast<float>(uint32_t(REX_LOAD_U32(state)));
  if (!(REX_LOAD_U32(state + 44) & 0x3FFC)) time += direction * step;
  if (!direction || time == std::floor(time)) return;
  const uint32_t count = REX_LOAD_U16(track), keys = REX_LOAD_U32(track + 4);  // keys: frame, u, v
  for (uint32_t i = 1, key = keys + 12; i < count; ++i, key += 12) {
    const int32_t next = int32_t(REX_LOAD_U32(key));
    if (next < time) continue;
    const int32_t previous = int32_t(REX_LOAD_U32(key - 12));
    if (previous < time && next - previous == 1) {
      REX_STORE_U32(out + 40, REX_LOAD_U32(key - 8));
      REX_STORE_U32(out + 44, REX_LOAD_U32(key - 4));
    }
    return;
  }
}
