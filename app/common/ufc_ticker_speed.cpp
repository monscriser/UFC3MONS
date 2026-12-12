// Footer ticker (tips at the bottom of the menus and of the match load): same speed at any frame rate
// (--ufc_ticker_real_time, default on; false = the game's step).
//
// sub_82967920 scrolls the ticker and sub_82968210 runs its 300-frame message timer. Both take their step from
// sub_82748ED8, which nothing else calls: 1 per presented frame at 60 (2 in the 30 FPS form), with a minimum of 1.
// Above 60 FPS, and while ufc_load_uncap lifts the ceiling of the match load, the text ran 2 to 3 times faster.
//
// The step is now limited by the time that has passed, in 60ths of a second: every call site keeps a credit that grows
// with real time and the step spends it. At 60 FPS the credit always covers the game's own step, so nothing changes
// (frame time jitter included); above 60 each frame moves the text by the fraction of a 60th it lasted.
// The code is the same in the Original and in Reborn.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_ticker_real_time, true, "UFC",
                    "Footer ticker at the same speed at any frame rate (menus above 60 FPS and the fast match load)");
REXCVAR_DEFINE_BOOL(ufc_ticker_log, false, "Tests", "Log the footer ticker's step once per second ([ufc-ticker])");

extern "C" void __imp__sub_82748ED8(PPCContext& ctx, uint8_t* base);

namespace {
using Clock = std::chrono::steady_clock;
constexpr double kMaxCredit = 2.0;  // steps saved up, so a late frame is made up for without a jump
struct Site {
  uint64_t caller = 0;
  Clock::time_point last{};
  double credit = kMaxCredit;
  // ufc_ticker_log
  Clock::time_point logged{};
  double game = 0, used = 0;
  unsigned calls = 0;
};
}  // namespace

REX_HOOK_RAW(sub_82748ED8) {
  const uint64_t caller = ctx.lr;
  __imp__sub_82748ED8(ctx, base);
  if (!REXCVAR_GET(ufc_ticker_real_time)) return;
  static thread_local Site sites[2];
  Site& site = sites[0].caller == caller || !sites[0].caller ? sites[0] : sites[1];
  const auto now = Clock::now();
  if (site.caller != caller) site = Site{caller, now};
  const double step = ctx.f1.f64;
  const double passed = std::chrono::duration<double>(now - site.last).count() * 60.0;
  site.last = now;
  site.credit = std::min(site.credit + passed, std::max(kMaxCredit, 2.0 * step));
  const double used = std::min(step, site.credit);
  site.credit -= used;
  ctx.f1.f64 = float(used);
  if (!REXCVAR_GET(ufc_ticker_log)) return;
  site.game += step;
  site.used += used;
  ++site.calls;
  const double seconds = std::chrono::duration<double>(now - site.logged).count();
  if (seconds < 1.0) return;
  if (seconds < 2.0)
    REXLOG_INFO("[ufc-ticker] caller={:08X} calls={:.1f}/s game={:.1f}/s used={:.1f}/s", uint32_t(caller),
                site.calls / seconds, site.game / seconds, site.used / seconds);
  site.logged = now;
  site.game = site.used = 0;
  site.calls = 0;
}

// A message of its own (text at +20404) scrolls in the same line as the queue of tips. sub_82966E90 starts it and clears the
// tips' three texts only when another message was already showing: otherwise the tip on screen stopped and the message ran
// over it. With the "message showing" flag (+20120) already set, the game clears them; the function sets it at its end anyway.
REXCVAR_DEFINE_BOOL(ufc_ticker_clear_tips, true, "UFC", "Footer: clear the tip on screen when a message starts, instead of scrolling over it");
extern "C" void __imp__sub_82966E90(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_82966E90) {
  if (REXCVAR_GET(ufc_ticker_clear_tips)) REX_STORE_U32(ctx.r3.u32 + 20120, 1);
  __imp__sub_82966E90(ctx, base);
}

// While that message scrolls, sub_82967920 still counts down the hidden tip's width (+20072, one float per tip, the current
// tip at +20392). When it ran out, a new tip was written over the message. The count now waits; the game places the tips
// again from the start when the message ends.
extern "C" void __imp__sub_82967920(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_82967920) {
  const uint32_t ticker = ctx.r3.u32, tip = REX_LOAD_U32(ticker + 20392);
  if (!REXCVAR_GET(ufc_ticker_clear_tips) || REX_LOAD_U32(ticker + 20120) != 1 || tip > 2) {
    __imp__sub_82967920(ctx, base);
    return;
  }
  const uint32_t width = ticker + 20072 + tip * 4, saved = REX_LOAD_U32(width);
  REX_STORE_U32(width, std::bit_cast<uint32_t>(1e6f));
  __imp__sub_82967920(ctx, base);
  REX_STORE_U32(width, saved);
}

// When the message ends, the game places the tips again but leaves the message's text (id 2) in the line. It stayed still at
// the right edge and the tips ran over it. Both functions that place the tips again now empty it first, with the game's own
// "set text" method and empty string.
static void ClearMessage(PPCContext& ctx, uint8_t* base) {
  if (!REXCVAR_GET(ufc_ticker_clear_tips) || REX_LOAD_U32(ctx.r3.u32 + 20120) != 1) return;
  const PPCContext saved = ctx;
  ctx.r4.u64 = 2;
  ctx.r5.u64 = 0x82004128;
  REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(ctx.r3.u32) + 124));
  ctx = saved;
}
extern "C" void __imp__sub_829672A0(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_829672A0) {
  ClearMessage(ctx, base);
  __imp__sub_829672A0(ctx, base);
}
extern "C" void __imp__sub_82967AC0(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_82967AC0) {
  ClearMessage(ctx, base);
  __imp__sub_82967AC0(ctx, base);
}
