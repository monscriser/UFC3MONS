// First-boot answers are saved (--ufc_rex_first_boot_save, default on; false = the original,
// which asks the grappling-controls and tutorial questions again on every boot).
//
// Guest code (identical in Original v48 and Reborn r9):
//  sub_82975280(self)   first-boot prompt machine, state at self+8 (0..22, jump table), frame of
//                       9392 bytes. Only state 0 saves the system data, and only once ever (when
//                       bit 0x80 of byte sys+200 is clear); that is before any question is shown.
//                       State 17 asks the grappling question only while bit 0x20 of the word at
//                       sys+128 is set (otherwise straight to 22); state 19 clears that bit in
//                       memory; 20/21 are the tutorial question; 22 is the end (+12 = 1, +4 = -1)
//                       and stays 22. Nothing after state 0 asks for a save, so SYSTEM.DAT keeps
//                       bit 0x20 set and the questions come back on the next boot.
//  sub_82933BF0         saves the system data at 0x82933D6C with this sequence (frame 9392):
//                       zero the descriptor at sp+80..sp+203, +80 = sys, +188 = 7;
//                       sub_8234E5F0(sp+208)            params object constructor
//                       sub_82A22CE8(sp+208, sp+80)     params from the descriptor
//                       sub_82EE9128(wrapper, 0, sp+208) request, kind 0 = system data
//                       [sp+208] = 0x82011B1C; sub_82259088(sp+208)   destructor
//                       wrapper = [0x83574A00], sys = [0x83577434]. (State 0 of the prompt
//                       machine uses the same sequence.)
//
// Fix: the word at sys+128 is noted the first time the machine is seen before its end state.
// When the machine then enters state 22 and the word differs, this hook issues that same
// system-data save on a frame of the same size below the caller's stack pointer (the machine
// itself uses 9392 bytes at this depth). The "saving" message (sub_82EE8D30) is not shown.
// Once bit 0x20 is saved clear, state 17 goes straight to 22 and nothing is saved again.
#include "ufc3_init.h"
#include "ufc_autosave_notice_state.h"
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <cstdint>
#include <cstring>
#include <mutex>

REXCVAR_DEFINE_BOOL(ufc_rex_first_boot_save, true, "UFC",
                    "Save the system data when the first-boot questions (grappling controls, tutorial) are "
                    "answered, so they are not asked again on every boot");

REXCVAR_DEFINE_BOOL(ufc_rex_autosave_notice_trace, false, "Tests",
                    "Trace the initial informational autosave dialog and the matching save package");

extern "C" void __imp__sub_82EE8D30(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82EE8DB0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82975280(PPCContext& ctx, uint8_t* base);

namespace {
std::filesystem::path SystemSave() {
  const auto* kernel = REX_KERNEL_STATE();
  if (!kernel || !kernel->emulator() || !kernel->user_profile()) return {};
  const auto& root = kernel->emulator()->user_data_root();
  if (root.empty()) return {};
  return root / fmt::format("{:016X}", kernel->user_profile()->xuid()) /
         fmt::format("{:08X}", kernel->title_id()) / "00000001" /
         "UFC2012_SYSTEM_DATA" / "SYSTEM.DAT";
}

bool SystemSaveExists() {
  const auto file = SystemSave();
  std::error_code error;
  return !file.empty() && std::filesystem::is_regular_file(file, error);
}

// The common startup routine asks this specific informational question in
// state 15 even after an existing system save has been loaded.
constexpr uint32_t kReplayWarningCaller = 0x8297591C;
constexpr uint32_t kReplayWarningCheck = 0x82975948;
constexpr uint32_t kReplayWarning = 2026;
constexpr uint32_t kShowNotice = 15, kWaitForNotice = 16, kNextPrompt = 17;
constexpr uint32_t kCurrentDialogOffset = 212;

ufc_autosave_notice::Notice g_notice;
thread_local bool g_notice_skipped = false;
thread_local bool g_notice_acknowledged = false;
thread_local int32_t g_information_dialog = -1;

bool WriteReceipt(const std::filesystem::path& path, std::string_view value) {
  try {
    ufc::AtomicText(path, std::string(value));
    return true;
  } catch (const std::exception& error) {
    REXLOG_WARN("[ufc-autosave-notice] receipt write failed: {}", error.what());
    return false;
  }
}

constexpr uint32_t kSaveWrapper = 0x83574A00;
constexpr uint32_t kSystemData = 0x83577434;
constexpr uint32_t kFlagWord = 128;  // sys + 128, bit 0x20 = grappling question still to ask
constexpr uint32_t kParamsVtable = 0x82011B1C;
constexpr uint32_t kStateOffset = 8;
constexpr uint32_t kEndState = 22;
constexpr uint32_t kFrame = 9392;  // the frame sub_82933BF0 / sub_82975280 use for this
constexpr uint32_t kDescriptor = 80, kParams = 208;

bool g_noted = false;
uint32_t g_flags_before = 0;

bool GuestPointer(uint32_t a) { return a >= 0x40000000u && a < 0xFFFF0000u; }

PPCContext Callee(const PPCContext& ctx, uint32_t sp, uint32_t r3, uint32_t r4 = 0, uint32_t r5 = 0) {
  PPCContext c = ctx;
  c.r1.u64 = sp;
  c.r3.u64 = r3;
  c.r4.u64 = r4;
  c.r5.u64 = r5;
  return c;
}

bool SaveSystemData(PPCContext& ctx, uint8_t* base) {
  const uint32_t wrapper = REX_LOAD_U32(kSaveWrapper);
  const uint32_t sys = REX_LOAD_U32(kSystemData);
  if (!GuestPointer(wrapper) || !GuestPointer(sys)) return false;
  const uint32_t sp = (ctx.r1.u32 - kFrame) & ~0xFu;
  REX_STORE_U32(sp, ctx.r1.u32);  // back chain, as a stwu would leave it
  for (uint32_t off = kDescriptor; off < kParams; off += 4) REX_STORE_U32(sp + off, 0u);
  REX_STORE_U32(sp + kDescriptor, sys);
  REX_STORE_U32(sp + 188, 7u);
  PPCContext c = Callee(ctx, sp, sp + kParams);
  sub_8234E5F0(c, base);
  c = Callee(ctx, sp, sp + kParams, sp + kDescriptor);
  sub_82A22CE8(c, base);
  c = Callee(ctx, sp, wrapper, 0, sp + kParams);
  sub_82EE9128(c, base);
  REX_STORE_U32(sp + kParams, kParamsVtable);
  c = Callee(ctx, sp, sp + kParams);
  sub_82259088(c, base);
  return true;
}
}  // namespace

void UfcPrepareAutosaveNotice() {
  static std::once_flag prepare;
  std::call_once(prepare, [] {
    const auto save = SystemSave();
    if (save.empty()) return;
    // Scope the metadata to this title and user. The console save package
    // stays untouched, and the marker travels with the runtime user root.
    const auto title = save.parent_path().parent_path().parent_path();
    const auto receipt = title / ".ufc3mons" / "UFC2012_SYSTEM_DATA.autosave-notice";
    g_notice.Begin(save, receipt, WriteReceipt);
    if (REXCVAR_GET(ufc_rex_autosave_notice_trace)) {
      REXLOG_INFO("[ufc-autosave-notice] startup snapshot existing={} waiting={} skip={}",
                  SystemSaveExists(), g_notice.waiting, g_notice.skip);
    }
  });
}

REX_HOOK_RAW(sub_82975280) {
  const uint32_t self = ctx.r3.u32;
  const uint32_t before = GuestPointer(self) ? REX_LOAD_U32(self + kStateOffset) : kEndState;
  const uint32_t sys = REX_LOAD_U32(kSystemData);
  if (before < kEndState && !g_noted && GuestPointer(sys)) {
    g_flags_before = REX_LOAD_U32(sys + kFlagWord);
    g_noted = true;
  }
  const bool trace = REXCVAR_GET(ufc_rex_autosave_notice_trace);
  static bool seen_initial = false;
  if (trace && !seen_initial && before < kEndState) {
    seen_initial = true;
    REXLOG_INFO("[ufc-autosave-notice] first state={} system_save_exists={}", before, SystemSaveExists());
  }
  if (before == kShowNotice) {
    g_notice_skipped = false;
    g_notice_acknowledged = false;
    g_information_dialog = -1;
  }
  __imp__sub_82975280(ctx, base);
  if (GuestPointer(self) && before == kShowNotice && g_notice_skipped &&
      REX_LOAD_U32(self + kStateOffset) == kWaitForNotice) {
    REX_STORE_U32(self + kCurrentDialogOffset, 0xFFFFFFFFu);
    REX_STORE_U32(self + kStateOffset, kNextPrompt);
    g_notice_skipped = false;
    REXLOG_INFO("[ufc-autosave-notice] skipped confirmed or preexisting save");
  }
  if (GuestPointer(self) && before == kWaitForNotice &&
      REX_LOAD_U32(self + kStateOffset) == kNextPrompt) {
    if (g_notice_acknowledged && g_notice.Acknowledge(WriteReceipt)) {
      REXLOG_INFO("[ufc-autosave-notice] OK persisted for current save");
    }
    g_information_dialog = -1;
    g_notice_acknowledged = false;
  }
  if (trace && (before == 15 || before == 16) && GuestPointer(self)) {
    const auto after = REX_LOAD_U32(self + kStateOffset);
    if (before != after) {
      REXLOG_INFO("[ufc-autosave-notice] state={}->{} system_save_exists={}", before, after, SystemSaveExists());
    }
  }
  if (!GuestPointer(self) || before == kEndState || REX_LOAD_U32(self + kStateOffset) != kEndState) return;
  if (!g_noted || !GuestPointer(sys)) return;
  g_noted = false;  // the machine may run again later in the session
  const uint32_t flags = REX_LOAD_U32(sys + kFlagWord);
  if (flags == g_flags_before || !REXCVAR_GET(ufc_rex_first_boot_save)) return;
  if (SaveSystemData(ctx, base))
    REXLOG_INFO("[ufc-rex-first-boot] answers saved (system flags 0x{:08X} -> 0x{:08X})", g_flags_before, flags);
  else
    REXLOG_WARN("[ufc-rex-first-boot] system data save skipped: no save wrapper or system data");
}

REX_HOOK_RAW(sub_82EE8D30) {
  static unsigned traced = 0;
  if (REXCVAR_GET(ufc_rex_autosave_notice_trace) && traced < 24) {
    ++traced;
    REXLOG_INFO("[ufc-autosave-notice] guest_prompt={} caller={:08X} system_save_exists={}",
                ctx.r4.u32, ctx.lr, SystemSaveExists());
  }
  const bool information = ctx.lr == kReplayWarningCaller && ctx.r4.u32 == kReplayWarning;
  if (information) {
    UfcPrepareAutosaveNotice();
    if (g_notice.skip && SystemSaveExists()) {
      g_notice_skipped = true;
      ctx.r3.s64 = -1;
      return;
    }
  }
  __imp__sub_82EE8D30(ctx, base);
  if (information && g_notice.waiting && ctx.r3.s32 >= 0 && ctx.r3.s32 < 32) {
    g_information_dialog = ctx.r3.s32;
  }
}

REX_HOOK_RAW(sub_82EE8DB0) {
  // The guest's dialog poll treats a freed or invalid entry as complete as
  // well. Only state 3 of the active informational entry records the OK.
  const bool information = ctx.lr == kReplayWarningCheck &&
                           g_information_dialog >= 0 && ctx.r4.s32 == g_information_dialog;
  bool accepted = false;
  if (information && GuestPointer(ctx.r3.u32)) {
    const auto manager = REX_LOAD_U32(ctx.r3.u32 + 24);
    if (GuestPointer(manager)) {
      accepted = REX_LOAD_U32(manager + uint32_t(g_information_dialog) * 80 + 40) == 3;
    }
  }
  __imp__sub_82EE8DB0(ctx, base);
  if (accepted && ctx.r3.u32 == 1) g_notice_acknowledged = true;
}
