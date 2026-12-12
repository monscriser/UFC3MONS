// 1.11 diagnostic: SELECT FIGHTER state while a confirm (A) can be ignored on the blue side.
// Log only (--ufc_select_confirm_diag, default off). Each select frame update (sub_829ABD80) compares
// the select object's state words, both side cursor objects (select+3448/+3452) and the preview
// manager's side slots (select+4536, side*96+52) with the previous frame and logs what changed.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_select_confirm_diag, false, "Tests",
                    "Log SELECT FIGHTER select/cursor/preview state changes per frame (log only)");

extern "C" void __imp__sub_829ABD80(PPCContext& ctx, uint8_t* base);

namespace {
using Clock = std::chrono::steady_clock;
constexpr uint32_t kSelLo = 0, kSelHi = 4608;       // whole select object (cursors embedded at +224/+1836)
constexpr uint32_t kSel2Lo = 3440, kSel2Hi = 3620;  // side cursors, 3468, 3480, 3504, 3596
constexpr uint32_t kCursorBytes = 128;
constexpr uint32_t kPreviewLo = 0, kPreviewHi = 52 + 2 * 96;

struct Snap {
  uint32_t select = 0;
  std::array<uint32_t, (kSelHi - kSelLo) / 4> a{};
  std::array<uint32_t, (kSel2Hi - kSel2Lo) / 4> b{};
  std::array<uint32_t, kCursorBytes / 4> c[2]{};
  std::array<uint32_t, (kPreviewHi - kPreviewLo) / 4> p{};
  uint32_t vfn = 0;
};
Snap g_last;
std::atomic<uint32_t> g_lines{0};
Clock::time_point g_origin = Clock::now();

bool GuestPointer(uint32_t a) { return a >= 0x40000000u && a < 0xFFFF0000u; }

template <size_t N>
void Read(std::array<uint32_t, N>& out, uint32_t addr, uint8_t* base) {
  for (size_t i = 0; i < N; ++i) out[i] = GuestPointer(addr) ? REX_LOAD_U32(addr + uint32_t(i) * 4) : 0;
}

template <size_t N>
void Diff(std::string& s, const char* tag, uint32_t off, const std::array<uint32_t, N>& now,
          const std::array<uint32_t, N>& was) {
  for (size_t i = 0; i < N; ++i)
    if (now[i] != was[i]) s += fmt::format(" {}+{}={:X}(was {:X})", tag, off + i * 4, now[i], was[i]);
}
}  // namespace

REX_HOOK_RAW(sub_829ABD80) {
  const uint32_t select = ctx.r3.u32;
  __imp__sub_829ABD80(ctx, base);
  if (!REXCVAR_GET(ufc_select_confirm_diag) || !GuestPointer(select) || g_lines.load() > 20000) return;
  // Only from the first confirm on (select+3480 != 0): the whole object changes too much while browsing.
  if (REX_LOAD_U32(select + 3480) == 0 && g_last.select == select) { g_last.select = 0; return; }
  Snap s;
  s.select = select;
  Read(s.a, select + kSelLo, base);
  Read(s.b, select + kSel2Lo, base);
  for (int side = 0; side < 2; ++side) Read(s.c[side], REX_LOAD_U32(select + 3448 + side * 4), base);
  Read(s.p, REX_LOAD_U32(select + 4536) + kPreviewLo, base);
  s.vfn = REX_LOAD_U32(REX_LOAD_U32(select) + 308);
  std::string out;
  if (s.select != g_last.select) out += fmt::format(" select={:08X} vfn308={:08X} new", select, s.vfn);
  else {
    Diff(out, "s", kSelLo, s.a, g_last.a);
    Diff(out, "c0", 0, s.c[0], g_last.c[0]);
    Diff(out, "c1", 0, s.c[1], g_last.c[1]);
    Diff(out, "p", kPreviewLo, s.p, g_last.p);
  }
  g_last = s;
  if (out.empty()) return;
  if (out.size() > 3000) out.resize(3000);
  ++g_lines;
  REXLOG_INFO("[ufc-select-confirm] t={}{}",
              std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - g_origin).count(), out);
}

// Parent screen update (sub_829C3478, owner->vfn84 = select): proceeds (select+4540 = 0x829C2DB8, next
// screen) when select+136 != 0, select+3472 == 0 (back) and select->vfn44() != 0. Log those and the vtable.
extern "C" void __imp__sub_829C3478(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_829C3478) {
  const uint32_t owner = ctx.r3.u32;
  __imp__sub_829C3478(ctx, base);
  const uint32_t select = g_last.select;
  if (!REXCVAR_GET(ufc_select_confirm_diag) || !GuestPointer(select) || REX_LOAD_U32(select + 3480) != 2) return;
  const uint32_t ready = REX_LOAD_U32(select + 136), back = REX_LOAD_U32(select + 3472);
  const uint32_t vt = REX_LOAD_U32(select);
  static uint32_t last = ~0u;
  const uint32_t key = (ready ? 1 : 0) | (back ? 2 : 0) | (REX_LOAD_U32(select + 4540) ? 4 : 0);
  if (key == last) return;
  last = key;
  REXLOG_INFO("[ufc-select-confirm] parent owner={:08X} select={:08X} ready={} back={} next={:08X} vt={:08X} "
              "vfn44={:08X}",
              owner, select, ready, back, REX_LOAD_U32(select + 4540), vt, REX_LOAD_U32(vt + 44));
}

// Exhibition select outro (clears select+3500, plays the leave animations). Virtual: log who calls it.
extern "C" void __imp__sub_829A0C10(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_829A0C10) {
  if (REXCVAR_GET(ufc_select_confirm_diag)) {
    std::string chain = fmt::format("{:08X}", uint32_t(ctx.lr));
    uint32_t sp = ctx.r1.u32;
    for (int i = 0; i < 6 && GuestPointer(sp); ++i) {
      const uint32_t back = REX_LOAD_U32(sp);
      if (!GuestPointer(back) || back <= sp || back - sp > 0x10000) break;
      chain += fmt::format(" {:08X}", REX_LOAD_U32(back - 8));
      sp = back;
    }
    REXLOG_INFO("[ufc-select-confirm] outro select={:08X} chain={}", ctx.r3.u32, chain);
  }
  __imp__sub_829A0C10(ctx, base);
}
