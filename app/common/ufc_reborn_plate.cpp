// Reborn tale-of-the-tape plate (REC/HT/WT, CARTEL/ALTURA/PESO): the dark background under the first stat ends at its
// divider for every fighter (--ufc_reborn_plate_layout, default on; false = the Reborn patch as it is).
//
// The plate's background is one 668x64 rectangle (nodes 8 and 43 of the 50-node "RBINTRO" layout) showing texels
// 256..511 x 0..63 of the atlas P_c_parts. Every row is uniform along x, except that in the lower half the texels from
// 350 on are transparent: the dark part ends there. The Reborn patch (sub_83671400, called by sub_8366E000 before each
// node is drawn) narrows the rectangle to the width of the fighter's name by scaling it, so texel 350 moves with the
// name's width, while the dividers stay at fixed distances from the right edge. The dark part ended 8 to 17 px before
// the first divider. Extending it in the texture (the first 1.10 fix) was right for one name width only.
//
// Fix: after the patch, the rectangle's texture coordinates are set so that texel 350 lands on the divider.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_reborn_plate_layout, true, "UFC",
                    "Reborn: the tale-of-the-tape plate's dark background under REC/CARTEL as wide as its cell");

extern "C" void __imp__sub_83671400(PPCContext& ctx, uint8_t* base);

namespace {
constexpr uint32_t kNodeSize = 316;
constexpr float kWidth = 668.0f;          // the rectangle before the patch scales it
constexpr float kDividerToRight = 341.0f;  // REC/HT divider's center to the right edge
constexpr float kEdge = 350.0f / 512.0f;   // first transparent texel
constexpr float kLeft = 256.5f / 512.0f, kRight = 511.5f / 512.0f;
}  // namespace

REX_HOOK_RAW(sub_83671400) {
  const uint32_t node = ctx.r4.u32;  // the patch's copy of the node
  const auto load = [&](uint32_t a) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(a))); };
  const auto store = [&](uint32_t a, float v) { REX_STORE_U32(a, std::bit_cast<uint32_t>(v)); };
  const float before = load(node + 72);
  __imp__sub_83671400(ctx, base);
  const float after = load(node + 72);
  if (before == after || before == 0.0f || !REXCVAR_GET(ufc_reborn_plate_layout)) return;
  // Node -> definition -> shape (16: width, 20: height, 32: rectangle and the 4 corners' u, v, q).
  const uint32_t definition = REX_LOAD_U32(node + 4);
  const uint32_t shape = definition ? REX_LOAD_U32(definition + 4) : 0;
  if (!shape || load(shape + 16) != kWidth || load(shape + 20) != 64.0f) return;
  const uint32_t uv = REX_LOAD_U32(shape + 32);
  if (!uv || load(uv + 12) != kWidth || load(uv + 28) != 0.0f || load(uv + 52) != 0.25f) return;
  const float width = kWidth * after / before, divider = width - kDividerToRight;
  if (!(divider > 1.0f)) return;
  const float step = std::min((kRight - kEdge) / kDividerToRight, (kEdge - kLeft) / divider);
  const float left = kEdge - step * divider, right = kEdge + step * kDividerToRight;
  static float logged = 0;
  if (std::fabs(logged - width) > 0.5f) {
    logged = width;
    REXLOG_INFO("[ufc-reborn-plate] node={} width={:.1f} divider={:.1f} u={:.4f}..{:.4f}",
                (REX_LOAD_U32(ctx.r1.u32 + 84) - REX_LOAD_U32(REX_LOAD_U32(node) + 12)) / kNodeSize, width, divider,
                left, right);
  }
  store(uv + 24, left);
  store(uv + 36, right);
  store(uv + 48, right);
  store(uv + 60, left);
}
