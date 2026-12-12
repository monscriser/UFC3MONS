// TEMPORARY diagnostic (10/12/2026, not for release): which code asks for the fighters' strengths ("NsNNN" texts,
// generic.ytx group 0x050C5D71) on the Original's pre-fight card, to show a created fighter's strengths on Reborn's.
// Built only with UFC_STRENGTH_DIAG=1 (build.py).
#include "ufc3_init.h"
#include <rex/logging.h>
#include <map>
#include <mutex>
#include <cstdio>
#include <string>
extern "C" void __imp__sub_82ECFA88(PPCContext& ctx, uint8_t* base);
// TEMPORARY diagnostic (strengths): who asks for the "NsNNN" texts.
REX_HOOK_RAW(sub_82ECFA88) {
  const uint32_t text = ctx.r3.u32, size = ctx.r4.u32;
  if (text && size == 5 && base[text] == 'N' && base[text + 1] == 's') {
    std::string id(reinterpret_cast<const char*>(base + text), 5);
    uint32_t chain[6]{uint32_t(ctx.lr)};
    uint32_t frame = ctx.r1.u32;
    for (int i = 1; i < 6 && frame; ++i) {
      frame = REX_LOAD_U32(frame);
      if (!frame) break;
      chain[i] = REX_LOAD_U32(frame - 8);
    }
    static std::mutex m;
    static std::map<std::string, int> seen;
    std::lock_guard lock(m);
    if (seen[id]++ < 2)
      REXLOG_INFO("[ufc-caf-ns] {} lr={:08X} {:08X} {:08X} {:08X} {:08X} {:08X}", id, chain[0], chain[1], chain[2],
                  chain[3], chain[4], chain[5]);
  }
  __imp__sub_82ECFA88(ctx, base);
}


// The same texts asked for by their ready-made key (the table's lookup, r4 = key): Ns000..Ns043 are
// D3170580..D7170BCF (FNV-1 of "Ns0NN").
extern "C" void __imp__sub_82CC3268(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_82CC3268) {
  const uint32_t key = ctx.r4.u32;
  static const std::map<uint32_t, int> keys = [] {
    std::map<uint32_t, int> out;
    for (int i = 0; i < 44; ++i) {
      char id[6];
      std::snprintf(id, sizeof id, "Ns0%02d", i);
      uint32_t h = 0x811C9DC5u;
      for (const char* c = id; *c; ++c) h = (h * 0x01000193u) ^ uint32_t(int32_t(int8_t(*c)));
      out[h] = i;
    }
    return out;
  }();
  if (const auto it = keys.find(key); it != keys.end()) {
    uint32_t chain[8]{uint32_t(ctx.lr)};
    uint32_t frame = ctx.r1.u32;
    for (int i = 1; i < 8 && frame; ++i) {
      frame = REX_LOAD_U32(frame);
      if (!frame) break;
      chain[i] = REX_LOAD_U32(frame - 8);
    }
    static std::mutex m;
    static std::map<int, int> seen;
    std::lock_guard lock(m);
    if (seen[it->second]++ < 3)
      REXLOG_INFO("[ufc-caf-ns] key Ns0{:02d} lr={:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X}", it->second,
                  chain[0], chain[1], chain[2], chain[3], chain[4], chain[5], chain[6], chain[7]);
  }
  __imp__sub_82CC3268(ctx, base);
}
