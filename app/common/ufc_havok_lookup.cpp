// 1.12: fight hitches of 130-260 ms (fight transitions, ~10 s and ~35 s into every bench fight). The CPU sampler shows the
// game's main thread inside Havok 7.0's asset loading (about 0.5 s per fight), about 40% of it in look-ups by name:
// strcmp, the class-name hash map and hkClass member searches. The member searches recount the class's members for every
// member they test, so they cost members x parents.
//
// The same look-ups are written here without the recount. They only read guest memory and return the same value as
// the game's code; nothing is cached, so they cannot go stale. The Original has the same code at the same addresses.
// ufc_havok_lookup_verify also runs the game's code and logs every difference.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_havok_fast_lookup, true, "UFC", "Faster name look-ups while Havok assets load (shorter fight hitches)");
REXCVAR_DEFINE_BOOL(ufc_havok_lookup_verify, false, "Tests", "Compare the fast Havok look-ups with the game's own code");
REXCVAR_DEFINE_BOOL(ufc_havok_diagnostics, false, "Tests", "Log Havok asset loads that take over 2 ms, with their guest callers");

extern "C" void __imp__sub_824C0620(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_824DA430(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_824B66E8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_824B67B0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_824F0AB8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_824F12F8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_824F1350(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8253D6B8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8253D740(PPCContext& ctx, uint8_t* base);

namespace {
bool Fast() { static const bool on = REXCVAR_GET(ufc_havok_fast_lookup); return on; }
bool Verify() { static const bool on = REXCVAR_GET(ufc_havok_lookup_verify); return on; }
bool Diagnose() { static const bool on = REXCVAR_GET(ufc_havok_diagnostics); return on; }

// hkString::strCmp: the difference of the first bytes that differ, 0 at a common end.
int32_t Compare(uint8_t* base, uint32_t a, uint32_t b) {
  for (;; ++a, ++b) {
    const int32_t x = REX_LOAD_U8(a), y = REX_LOAD_U8(b);
    if (x != y || !x) return x - y;
  }
}

// hkClass: +4 parent class, +24 members (24 bytes each, name first), +28 member count. The members of the root class
// come first. Returns false if the class is not laid out as expected (the game's code then runs).
bool FindMember(uint8_t* base, uint32_t cls, uint32_t name, uint32_t& member, int32_t& index) {
  constexpr uint32_t kMaxDepth = 32;
  uint32_t chain[kMaxDepth], depth = 0;
  for (uint32_t c = cls; c; c = REX_LOAD_U32(c + 4)) {
    if (depth == kMaxDepth || int32_t(REX_LOAD_U32(c + 28)) < 0) return false;
    chain[depth++] = c;
  }
  member = 0;
  index = 0;
  while (depth) {
    const uint32_t c = chain[--depth], members = REX_LOAD_U32(c + 24);
    const int32_t count = int32_t(REX_LOAD_U32(c + 28));
    for (int32_t i = 0; i < count; ++i, ++index) {
      const uint32_t address = members + uint32_t(i) * 24;
      if (!Compare(base, REX_LOAD_U32(address), name)) {
        member = address;
        return true;
      }
    }
  }
  index = -1;
  return true;
}

// Open addressing over 12-byte entries (hash, name, value): the entry's index, or the capacity if there is none.
uint32_t FindName(uint8_t* base, uint32_t map, uint32_t name) {
  uint32_t hash = 0;
  for (uint32_t p = name; const int8_t c = int8_t(REX_LOAD_U8(p)); ++p) hash = hash * 31 + uint32_t(int32_t(c));
  hash &= 0x7FFFFFFFu;
  const uint32_t mask = REX_LOAD_U32(map + 8), entries = REX_LOAD_U32(map);
  if (Verify()) {  // how long the probes get
    static std::atomic<uint64_t> calls{0}, probes{0};
    uint32_t length = 1;
    for (uint32_t i = hash & mask; REX_LOAD_U32(entries + i * 12) != 0xFFFFFFFFu && REX_LOAD_U32(entries + i * 12) != hash;
         i = (i + 1) & mask)
      ++length;
    probes += length;
    if (++calls % 20000 == 0)
      REXLOG_INFO("[ufc-havok-verify] name map calls={} probes={} capacity={}", calls.load(), probes.load(), mask + 1);
  }
  for (uint32_t i = hash & mask;; i = (i + 1) & mask) {
    const uint32_t entry = entries + i * 12, stored = REX_LOAD_U32(entry);
    if (stored == 0xFFFFFFFFu) return mask + 1;
    if (stored == hash && !Compare(base, name, REX_LOAD_U32(entry + 4))) return i;
  }
}

void Check(const char* what, uint32_t fast, uint32_t game) {
  static std::atomic<uint64_t> checked{0}, different{0};
  const uint64_t n = ++checked;
  if (fast != game && ++different <= 50)
    REXLOG_WARN("[ufc-havok-verify] DIFFERENT {} fast={:08X} game={:08X}", what, fast, game);
  if (n == 1000 || n % 200000 == 0) REXLOG_INFO("[ufc-havok-verify] checked={} different={}", n, different.load());
}

using GuestFunction = void (*)(PPCContext&, uint8_t*);
void Measure(const char* what, GuestFunction function, PPCContext& ctx, uint8_t* base) {
  static thread_local int depth = 0;
  if (!Diagnose() || depth) return function(ctx, base);
  std::string chain;
  char hex[12];
  std::snprintf(hex, sizeof(hex), "%08X", uint32_t(ctx.lr));
  chain = hex;
  // Xbox 360 back chain; a frame keeps its return address 8 bytes below the caller's frame.
  for (uint32_t sp = ctx.r1.u32, i = 0; i < 12 && sp; ++i) {
    const uint32_t back = REX_LOAD_U32(sp);
    if (back <= sp || back - sp > 0x10000u) break;
    std::snprintf(hex, sizeof(hex), " %08X", REX_LOAD_U32(back - 8));
    chain += hex;
    sp = back;
  }
  ++depth;
  const auto start = std::chrono::steady_clock::now();
  function(ctx, base);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  --depth;
  if (ms > 2) REXLOG_INFO("[ufc-havok-load] {} ms={:.1f} result={:08X} chain={}", what, ms, ctx.r3.u32, chain);
}
}  // namespace

REX_HOOK_RAW(sub_824C0620) {
  if (!Fast()) return __imp__sub_824C0620(ctx, base);
  const int32_t result = Compare(base, ctx.r3.u32, ctx.r4.u32);
  if (Verify()) {
    __imp__sub_824C0620(ctx, base);
    Check("strcmp", uint32_t(result), ctx.r3.u32);
    return;
  }
  ctx.r3.s64 = result;
}

REX_HOOK_RAW(sub_824DA430) {
  if (!Fast()) return __imp__sub_824DA430(ctx, base);
  const uint32_t result = FindName(base, ctx.r3.u32, ctx.r4.u32);
  if (Verify()) {
    __imp__sub_824DA430(ctx, base);
    Check("name map", result, ctx.r3.u32);
    return;
  }
  ctx.r3.u64 = result;
}

REX_HOOK_RAW(sub_824B66E8) {
  uint32_t member;
  int32_t index;
  if (!Fast() || !FindMember(base, ctx.r3.u32, ctx.r4.u32, member, index)) return __imp__sub_824B66E8(ctx, base);
  if (Verify()) {
    __imp__sub_824B66E8(ctx, base);
    Check("member", member, ctx.r3.u32);
    return;
  }
  ctx.r3.u64 = member;
}

REX_HOOK_RAW(sub_824B67B0) {
  uint32_t member;
  int32_t index;
  if (!Fast() || !FindMember(base, ctx.r3.u32, ctx.r4.u32, member, index)) return __imp__sub_824B67B0(ctx, base);
  if (Verify()) {
    __imp__sub_824B67B0(ctx, base);
    Check("member index", uint32_t(index), ctx.r3.u32);
    return;
  }
  ctx.r3.s64 = index;
}

REX_HOOK_RAW(sub_824F0AB8) { Measure("824F0AB8", __imp__sub_824F0AB8, ctx, base); }
REX_HOOK_RAW(sub_824F12F8) { Measure("824F12F8", __imp__sub_824F12F8, ctx, base); }
REX_HOOK_RAW(sub_824F1350) { Measure("824F1350", __imp__sub_824F1350, ctx, base); }
REX_HOOK_RAW(sub_8253D6B8) { Measure("8253D6B8", __imp__sub_8253D6B8, ctx, base); }
REX_HOOK_RAW(sub_8253D740) { Measure("8253D740", __imp__sub_8253D740, ctx, base); }
