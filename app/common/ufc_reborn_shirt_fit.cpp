// Reborn post-fight shirts: the shorts' waistband no longer shows through the shirt on the result screen
// (--ufc_reborn_shirt_fit, default on; false = the shirts as the files have them).
//
// 11/12/2026, user's report (Gilbert Burns, chara 031, Native; reproduced on Legacy too): the post-fight shirts the
// UFC3MONS gave to fighters that had none (ssmd.ymx and the variant sbmd.ymx in NNN_acce.mpc) sit too close to the body
// at the belly for some fighters, whose shorts' waistband rises above the shirt's hem: the waistband (yellow, with the
// UFC logo, on Burns) showed through the shirt in most full-body frames of the result screen. A scan of every fighter
// with a shirt (bancada/camisas-org/gerar_ajuste_camisas.py) found 12 fighters, 14 distinct shirt meshes.
//
// Fix: sub_827A4C50 (model from an archive entry) decompresses a YZLI entry into a temporary buffer and hands it to
// sub_827A49E0 (chunk parser), which copies it. Before the parser runs, a shirt is recognised by the FNV-1a 64 of its
// 673 vertices (28 bytes each at 0x2B8: position x, y, z in cm, normal, colour; y grows downwards, shoulders -161, hem
// -83) and the vertices below the chest are moved away from the body's axis, horizontally: 0 at y = -125, 2.5 cm from
// y = -112 down (the waistband's top). The normals point inwards on these meshes and moving along them shrank the
// shirt; the height is kept so the hem stays where it was. Validated with Burns on Legacy and Native (8 full-body frames
// each, C:\UFC3MONS-Teste\qa\camisa-legacy-mod4 and camisa-native-mod1). The game files are not changed.
#include "ufc3_init.h"
#include "ufc_reborn_shirt_fit_data.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_reborn_shirt_fit, true, "UFC",
                    "Reborn: move the post-fight shirts of the fighters whose shorts show through them away from the "
                    "body at the belly");

extern "C" void __imp__sub_827A49E0(PPCContext& ctx, uint8_t* base);

namespace {
constexpr uint32_t kMagic = 0x4A424F59u;  // "JBOY"
constexpr uint32_t kVertices = 673, kStride = 28, kAt = 0x2B8, kCountAt = 0xF0;
constexpr float kFrom = -125.0f, kFull = -112.0f, kCm = 2.5f, kAxisZ = -1.0f;
std::atomic<uint32_t> g_fitted{0};

bool Known(uint64_t h) {
  for (uint64_t k : ufc_shirt_fit_data::kShirts)
    if (k == h) return true;
  return false;
}

void Fit(uint8_t* base, uint32_t model) {
  if (model < 0x40000000u || model >= 0xC0000000u) return;
  if (REX_LOAD_U32(model) != kMagic || REX_LOAD_U32(model + kCountAt) != kVertices) return;
  const uint32_t first = model + kAt;
  uint64_t h = 0xCBF29CE484222325ull;
  for (uint32_t i = 0; i < kVertices * kStride; ++i) h = (h ^ REX_LOAD_U8(first + i)) * 0x100000001B3ull;
  if (!Known(h)) return;
  const auto get = [&](uint32_t a) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(a))); };
  const auto put = [&](uint32_t a, float v) { REX_STORE_U32(a, std::bit_cast<uint32_t>(v)); };
  uint32_t moved = 0;
  for (uint32_t i = 0; i < kVertices; ++i) {
    const uint32_t v = first + i * kStride;
    const float x = get(v), y = get(v + 4), z = get(v + 8);
    const float t = std::fmin(1.0f, (y - kFrom) / (kFull - kFrom));
    const float dz = z - kAxisZ, r = std::sqrt(x * x + dz * dz);
    if (t <= 0.0f || r < 1e-3f) continue;
    const float k = kCm * t / r;
    put(v, x + x * k);
    put(v + 8, z + dz * k);
    ++moved;
  }
  const uint32_t n = g_fitted.fetch_add(1) + 1;
  if (n <= 32) REXLOG_INFO("[ufc-reborn-shirt-fit] shirt {:016X} fitted: {} vertices moved (#{})", h, moved, n);
}
}  // namespace

REX_HOOK_RAW(sub_827A49E0) {
  if (REXCVAR_GET(ufc_reborn_shirt_fit)) Fit(base, ctx.r3.u32);
  __imp__sub_827A49E0(ctx, base);
}
