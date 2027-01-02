#include <thread>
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
#include <mutex>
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

// The game steps its physics world on a worker thread (sub_82253E90): sub_82253C00 starts a step every
// frame and sub_82253C58 waits for it. The teardown of a fighter's cloth and bodies (sub_82B5B7B8)
// removes them from that world without waiting, so a step still running corrupts both sides: seen as
// a null entry in sub_825BD7B0 (and probably the invalid free in sub_822538C0). Wait for it first.
// Worker object: +16 stop request, +28 "step done" event.
REXCVAR_DEFINE_BOOL(ufc_physics_teardown_wait, true, "UFC", "Wait for the physics worker before removing a fighter's bodies");
REXCVAR_DEFINE_INT32(ufc_physics_step_delay_test, 0, "Tests", "Delay each physics step by N ms to expose missing waits");
extern "C" void __imp__sub_823C3010(PPCContext&, uint8_t*);
extern "C" void __imp__sub_82B5B7B8(PPCContext&, uint8_t*);
REX_HOOK_RAW(sub_82B5B7B8) {
  const uint32_t worker = REX_LOAD_U32(0x833564A0u);
  const uint32_t done = worker && !REX_LOAD_U32(worker + 16) ? REX_LOAD_U32(worker + 28) : 0;
  if (done) {
    auto wait = [&](uint32_t ms) {
      PPCContext call = ctx;
      call.r3.u64 = done;
      call.r4.u64 = ms;
      __imp__sub_823C3010(call, base);
      return call.r3.u32;
    };
    if (wait(0) != 0) {
      const bool enabled = REXCVAR_GET(ufc_physics_teardown_wait);
      const uint32_t result = enabled ? wait(2000) : 0x102;
      REXLOG_INFO("[ufc-physics] teardown during a physics step: wait={} result={:X}", enabled, result);
    }
  }
  __imp__sub_82B5B7B8(ctx, base);
}
extern "C" void __imp__sub_8224E4D0(PPCContext&, uint8_t*);
REX_HOOK_RAW(sub_8224E4D0) {
  if (const int ms = REXCVAR_GET(ufc_physics_step_delay_test); ms > 0)
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
  __imp__sub_8224E4D0(ctx, base);
}

// The arena's shared object (singleton 0x83356208, +36) is filled by the main thread while a fight loads
// (sub_82BD4E00: create, load, build its eight models), and a loader task (sub_82CC6E90, then sub_82CC7490) deletes
// and builds it again shortly after. The game locks only the deletion, so on a slow machine it lands in the middle
// of the main thread's work and the game calls a method of a deleted model (pure virtual call, lr=0x82F017CC).
// The same lock now covers the other three steps; each already copes with the object being absent or present.
REXCVAR_DEFINE_BOOL(ufc_arena_load_lock, true, "UFC", "Never delete the arena's models while another thread builds them");
REXCVAR_DEFINE_INT32(ufc_arena_load_delay_test, 0, "Tests", "Delay each arena model by N ms to expose the missing lock");
extern "C" void __imp__sub_82BD4120(PPCContext&, uint8_t*);
extern "C" void __imp__sub_82BD40A0(PPCContext&, uint8_t*);
extern "C" void __imp__sub_82BD36F8(PPCContext&, uint8_t*);
extern "C" void __imp__sub_82BD36B0(PPCContext&, uint8_t*);
extern "C" void __imp__sub_82EAD308(PPCContext&, uint8_t*);
namespace {
void WithArenaLock(const char* step, GuestFunction function, PPCContext& ctx, uint8_t* base) {
  static std::recursive_timed_mutex mutex;
  static const bool enabled = REXCVAR_GET(ufc_arena_load_lock);
  if (!enabled) return function(ctx, base);
  std::unique_lock lock(mutex, std::try_to_lock);
  if (!lock) {
    const auto start = std::chrono::steady_clock::now();
    const bool got = lock.try_lock_for(std::chrono::seconds(10));  // never hang the game over this
    REXLOG_INFO("[ufc-arena] {} waited {} ms for the other thread, locked={}", step,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count(), got);
  }
  function(ctx, base);
}
}  // namespace
REX_HOOK_RAW(sub_82BD4120) { WithArenaLock("delete", __imp__sub_82BD4120, ctx, base); }
REX_HOOK_RAW(sub_82BD40A0) { WithArenaLock("create", __imp__sub_82BD40A0, ctx, base); }
REX_HOOK_RAW(sub_82BD36F8) { WithArenaLock("load", __imp__sub_82BD36F8, ctx, base); }
REX_HOOK_RAW(sub_82BD36B0) { WithArenaLock("reload", __imp__sub_82BD36B0, ctx, base); }
REX_HOOK_RAW(sub_82EAD308) {
  if (const int ms = REXCVAR_GET(ufc_arena_load_delay_test); ms > 0)
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
  __imp__sub_82EAD308(ctx, base);
}
