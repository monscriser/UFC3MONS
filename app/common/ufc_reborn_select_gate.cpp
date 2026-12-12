// Reborn SELECT FIGHTER: the screen no longer stays on the selection after both fighters are confirmed
// (--ufc_reborn_select_gate_timeout, default on; false = the Reborn patch as it is).
//
// The Reborn executable (not the original game: absent from Original v48) routes the parent screen's
// "ready to leave" check (select->vfn44, sub_829A0688: select+3480 == 2) through patch code at
// sub_8367AC20, called from sub_829C3478. Once both cursors are confirmed it waits for the two 3D
// previews to hold a recorded pose, in phases kept at 0x836858D0:
//   +8  phase 0 -> 1 -> 2 -> 3 (3 = let the screen leave)
//   +12 frames the check held in the current phase (18 in phase 0, 150 in phase 1, 96 in phase 2)
//   +24 frames the check failed in phase 0 (180 -> phase 3, the patch's own fallback)
// In phases 1 and 2 a failed check only zeroes +12 and nothing else moves the phase. When the blue side
// is confirmed ~3.6-4.5 s after its preview appeared, the check holds only for stretches shorter than
// 150 frames in phase 1 (measured: phase 1 reached, phase 2 never), so the screen waits forever: the A
// was taken (cursor state 3, select+3480 = 2) but the arena screen never opens.
//
// Fix: the same fallback for phases 1 and 2. When a phase lasts kFallbackFrames gate calls beyond the
// frames it needs, phase 3 is written and the patch returns the game's own answer (both confirmed).
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <cstdint>

REXCVAR_DEFINE_BOOL(ufc_reborn_select_gate_timeout, true, "UFC",
                    "Reborn SELECT FIGHTER: leave the selection when the confirm pose wait stops progressing "
                    "(the Reborn patch could wait forever after both fighters were confirmed)");

extern "C" void __imp__sub_8367AC20(PPCContext& ctx, uint8_t* base);

namespace {
constexpr uint32_t kGate = 0x836858D0u;  // Reborn patch state (lis -31896; ori 22736)
constexpr uint32_t kPhase = 8, kHeld = 12;
constexpr uint32_t kFallbackFrames = 180;  // the patch's phase 0 fallback
uint32_t g_calls = 0, g_last_phase = ~0u;  // gate calls in the current phase
}  // namespace

REX_HOOK_RAW(sub_8367AC20) {
  const uint32_t select = ctx.r3.u32;
  __imp__sub_8367AC20(ctx, base);
  if (!REXCVAR_GET(ufc_reborn_select_gate_timeout) || ctx.r3.u32 != 0 || select < 0x40000000u ||
      REX_LOAD_U32(select + 3480) != 2) {
    g_calls = 0;
    g_last_phase = ~0u;
    return;
  }
  const uint32_t phase = REX_LOAD_U32(kGate + kPhase);
  if (phase != g_last_phase) {
    REXLOG_INFO("[ufc-reborn-select-gate] phase {}", phase);
    g_last_phase = phase;
    g_calls = 0;
  }
  const uint32_t needed = phase == 1 ? 150 : phase == 2 ? 96 : 0;
  if (!needed || ++g_calls < needed + kFallbackFrames) return;
  REXLOG_WARN("[ufc-reborn-select-gate] confirm pose wait stuck in phase {} for {} frames (held {}); leaving the "
              "selection",
              phase, g_calls, REX_LOAD_U32(kGate + kHeld));
  REX_STORE_U32(kGate + kPhase, 3);
  g_calls = 0;
  ctx.r3.u64 = 1;  // sub_829A0688: select+3480 == 2, checked above
}
