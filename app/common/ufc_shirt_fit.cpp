// Post-fight shirts, Reborn and Original: the shorts' waistband no longer shows through the shirt at the end of the fight
// (--ufc_shirt_fit, default on; false = the shirts as the files have them).
//
// 11/12/2026, user's report (Gilbert Burns, chara 031, Reborn; Native and Legacy): the post-fight shirts (ssmd.ymx and
// sbmd.ymx in NNN_acce.mpc) sit too close to the body at the belly for some fighters, and the waistband showed through
// in most full-body frames of the result screen. 1.13 fixed the 12 Reborn fighters found by a scan.
// 18/12/2026, report of the same defect in the Original (1.15): that scan had read one of the two meshes, one of the
// three vertex layouts and Reborn only. bancada/camisas-org/varrer_camisas.py now measures every fighter of both games,
// how far the shorts stick out of each shirt, and writes ufc_shirt_fit_data.h with how far each shirt must move.
//
// Fix: sub_827A4C50 (model from an archive entry) decompresses a YZLI entry into a temporary buffer and hands it to
// sub_827A49E0 (chunk parser), which copies it; both are the same code at the same address in the two games. Before the
// parser runs, a shirt is recognised by the FNV-1a 64 of its vertices (28 bytes each: position x, y, z in cm, normal,
// colour; y grows downwards, shoulders -161, hem -83) and the vertices below the chest are moved away from the body's
// axis, horizontally: 0 at y = -125, the shirt's distance from y = -112 down (the waistband's top). The normals point
// inwards on these meshes and moving along them shrank the shirt; the height is kept so the hem stays where it was.
// The game files are not changed.
#include "ufc3_init.h"
#include "ufc_shirt_fit_data.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_shirt_fit, true, "UFC",
                    "Move the post-fight shirts that the fighter's shorts show through away from the body at the belly");

extern "C" void __imp__sub_827A49E0(PPCContext& ctx, uint8_t* base);

namespace {
using ufc_shirt_fit_data::Shirt;
#ifdef UFC_SHIRT_FIT_REBORN  // build.py
constexpr const auto& kShirts = ufc_shirt_fit_data::kReborn;
#else
constexpr const auto& kShirts = ufc_shirt_fit_data::kOriginal;
#endif
constexpr uint32_t kMagic = 0x4A424F59u;  // "JBOY"
constexpr uint32_t kStride = 28, kCountAt = 0xF0;
constexpr float kFrom = -125.0f, kFull = -112.0f, kAxisZ = -1.0f;
struct Layout { uint32_t at, count; };
constexpr Layout kLayouts[] = {{0x2B8, 673}, {0x29C, 673}, {0x370, 659}, {0x370, 658}, {0x370, 654}};
std::atomic<uint32_t> g_fitted{0};

const Shirt* Find(uint8_t* base, uint32_t model, uint32_t count) {
  for (const Layout& layout : kLayouts) {
    if (layout.count != count) continue;
    const uint32_t first = model + layout.at;
    uint64_t h = 0xCBF29CE484222325ull;
    for (uint32_t i = 0; i < count * kStride; ++i) h = (h ^ REX_LOAD_U8(first + i)) * 0x100000001B3ull;
    for (const Shirt& shirt : kShirts)
      if (shirt.hash == h && shirt.at == layout.at && shirt.count == count) return &shirt;
  }
  return nullptr;
}

void Fit(uint8_t* base, uint32_t model) {
  if (model < 0x40000000u || model >= 0xC0000000u) return;
  if (REX_LOAD_U32(model) != kMagic) return;
  const uint32_t count = REX_LOAD_U32(model + kCountAt);
  if (count < 654 || count > 673) return;
  const Shirt* shirt = Find(base, model, count);
  if (!shirt) return;
  const uint32_t first = model + shirt->at;
  const auto get = [&](uint32_t a) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(a))); };
  const auto put = [&](uint32_t a, float v) { REX_STORE_U32(a, std::bit_cast<uint32_t>(v)); };
  uint32_t moved = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t v = first + i * kStride;
    const float x = get(v), y = get(v + 4), z = get(v + 8);
    const float t = std::fmin(1.0f, (y - kFrom) / (kFull - kFrom));
    const float dz = z - kAxisZ, r = std::sqrt(x * x + dz * dz);
    if (t <= 0.0f || r < 1e-3f) continue;
    const float k = shirt->cm * t / r;
    put(v, x + x * k);
    put(v + 8, z + dz * k);
    ++moved;
  }
  const uint32_t n = g_fitted.fetch_add(1) + 1;
  if (n <= 32)
    REXLOG_INFO("[ufc-shirt-fit] shirt {:016X} fitted: {} vertices moved up to {:.1f} cm (#{})", shirt->hash, moved,
                shirt->cm, n);
}
}  // namespace

REX_HOOK_RAW(sub_827A49E0) {
  if (REXCVAR_GET(ufc_shirt_fit)) Fit(base, ctx.r3.u32);
  __imp__sub_827A49E0(ctx, base);
}
