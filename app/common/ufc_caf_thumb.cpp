// Reborn: created fighter (CAF) portraits on SELECT FIGHTER.
// Root cause: sub_82AA5D60 loads each CAF's real 128x128 DXT1 portrait from CAFLIST.DAT
// into mgr+384 but skips writing the 16-byte texture name ("fcNNNN.dds") at tex+16.
// Reborn's 2x8 grid renderer (sub_8367B500) validates *(uint16_t*)(tex+16) == 0x6663 ("fc"),
// rejecting every CAF portrait and falling back to the cached grey silhouette (mgr+392).
#include "ufc3_init.h"
#include "ufc_display_units.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_caf_thumb_fix, true, "UFC",
                    "Reborn: tag loaded CAF portrait textures with 'fc' name so the 2x8 SELECT FIGHTER grid displays real CAF portraits");
REXCVAR_DEFINE_BOOL(ufc_caf_thumb_diag, false, "Tests", "Log portrait name formatting and CAF portrait lookups");

extern "C" void __imp__sub_827A0878(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82AA50B8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82AA5D60(PPCContext& ctx, uint8_t* base);

namespace {
bool ValidGuestPtr(uint32_t a) { return a >= 0x40000000u && a < 0xFFFF0000u && (a & 3u) == 0u; }
}  // namespace

REX_HOOK_RAW(sub_82AA5D60) {
  const uint32_t mgr = ctx.r3.u32;
  __imp__sub_82AA5D60(ctx, base);
  if (!REXCVAR_GET(ufc_caf_thumb_fix) && !REXCVAR_GET(ufc_caf_thumb_diag)) return;
  if (!ValidGuestPtr(mgr)) return;
  const uint32_t count = REX_LOAD_U32(mgr + 372);
  const uint32_t ids = REX_LOAD_U32(mgr + 380);
  const uint32_t entries = REX_LOAD_U32(mgr + 384);
  const uint32_t states = REX_LOAD_U32(mgr + 388);
  if (count == 0 || count > 64 || !ValidGuestPtr(ids) || !ValidGuestPtr(entries) || !ValidGuestPtr(states)) return;
  uint32_t tagged = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t id = REX_LOAD_U32(ids + i * 4u);
    const uint32_t state = REX_LOAD_U32(states + i * 4u);
    if (id < 1200u || id >= 1240u || state != 2u) continue;
    const uint32_t tex = REX_LOAD_U32(entries + i * 8u + 4u);
    if (!ValidGuestPtr(tex)) continue;
    const uint32_t vt = REX_LOAD_U32(tex + 0u);
    const uint16_t tag = REX_LOAD_U16(tex + 16u);
    const uint32_t idx = REX_LOAD_U32(tex + 32u);
    const uint32_t w = REX_LOAD_U32(tex + 36u);
    const uint32_t h = REX_LOAD_U32(tex + 40u);
    bool applied = false;
    if (REXCVAR_GET(ufc_caf_thumb_fix) && vt == 0x820EB4D8u && w == 128u && h == 128u && tag != 0x6663u) {
      char name[16] = {};
      std::snprintf(name, sizeof(name), "fc%04u.dds", id);
      std::memcpy(base + tex + 16u, name, sizeof(name));
      applied = true;
      ++tagged;
    }
    if (applied || REXCVAR_GET(ufc_caf_thumb_diag)) {
      REXLOG_INFO("[ufc-caf-thumb] caf slot={}/{} id={} tex={:08X} vt={:08X} tag={:04X}->fc idx={} {}x{} applied={}",
                  i, count, id, tex, vt, tag, idx, w, h, applied ? "true" : "false");
    }
  }
  if (tagged > 0) {
    REXLOG_INFO("[ufc-caf-thumb] tagged={} caf portraits in mgr={:08X} (count={})", tagged, mgr, count);
  }
}

REX_HOOK_RAW(sub_827A0878) {
  if (ufc_display_units::ReplaceNarrow(ctx, base)) return;
  const uint32_t fmt = ctx.r5.u32, dst = ctx.r3.u32, lr = uint32_t(ctx.lr), v = ctx.r6.u32, v2 = ctx.r7.u32;
  __imp__sub_827A0878(ctx, base);
  if (!REXCVAR_GET(ufc_caf_thumb_diag) || fmt < 0x82000000u || fmt >= 0x84000000u || dst < 0x40000000u) return;
  const char* f = reinterpret_cast<const char*>(base + fmt);
  if (!std::strstr(f, "fc") && !std::strstr(f, "face") && !std::strstr(f, ".dds")) return;
  static int n = 0;
  if (++n > 600) return;
  REXLOG_INFO("[ufc-caf-thumb] fmt lr=0x{:08X} r1={:08X} fmt='{}' v={} v2={} -> '{}'", lr, ctx.r1.u32, f, v, v2,
              std::string(reinterpret_cast<const char*>(base + dst), strnlen(reinterpret_cast<const char*>(base + dst), 96)));
}

REXCVAR_DEFINE_INT32(ufc_caf_thumb_test_id, 0, "Tests", "Test: CAF ids (1200-1239) get the portrait of this fighter id");
REXCVAR_DEFINE_INT32(ufc_caf_thumb_swap_id, 0, "Tests", "Test: this fighter id gets the CAF 1201 portrait");
REX_HOOK_RAW(sub_82AA50B8) {
  const uint32_t mgr = ctx.r3.u32, r4 = ctx.r4.u32, id = ctx.r5.u32, lr = uint32_t(ctx.lr);
  const int test = REXCVAR_GET(ufc_caf_thumb_test_id);
  if (test > 0 && id >= 1200 && id < 1240) { ctx.r4.u64 = uint32_t(test); ctx.r5.u64 = uint32_t(test); }
  const int swap = REXCVAR_GET(ufc_caf_thumb_swap_id);
  if (swap > 0 && int(id) == swap) { ctx.r4.u64 = 1201; ctx.r5.u64 = 1201; }
  __imp__sub_82AA50B8(ctx, base);
  if (!REXCVAR_GET(ufc_caf_thumb_diag)) return;
  static int n = 0;
  if (++n > 300) return;
  REXLOG_INFO("[ufc-caf-thumb] portrait lr=0x{:08X} mgr={:08X} r4={:08X} id={} -> {:08X}", lr, mgr, r4, id, ctx.r3.u32);
}

// Grid refresh of SELECT FIGHTER (r3 = screen object): log its vtable and the image setter (vtable+0xE8).
extern "C" void __imp__sub_829AADF0(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_829AADF0) {
  if (REXCVAR_GET(ufc_caf_thumb_diag)) {
    static int n = 0;
    const uint32_t obj = ctx.r3.u32, vt = REX_LOAD_U32(obj);
    if (++n <= 6)
      REXLOG_INFO("[ufc-caf-thumb] grid obj={:08X} vt={:08X} set_image={:08X} r4={} r5={}", obj, vt, REX_LOAD_U32(vt + 0xE8),
                  ctx.r4.u32, ctx.r5.u32);
  }
  __imp__sub_829AADF0(ctx, base);
}
