#pragma once
// 1.10, issue #31: a virtual function of Reborn's image the code generation left unregistered.
//
// 0x82B4E120 is a vtable slot target (EXP-016 found it with three others; they were left out of the entry hints
// because, added alone, it absorbed the registered sub_82B4E138). In 1.9 the game closed in Career while showing
// another fight ("Call to invalid or unregistered function at guest address 0x82B4E120"). Its four instructions,
// checked here word by word against the loaded image, are
//   82B4E120 lwz r10,28(r3) / clrlwi r11,r4,16 / cmplwi cr6,r10,0 / bne cr6,0x82B4E138
// and fall through into 82B4E130 (li r3,0 / blr, sub_82B4E130); the branch target is sub_82B4E138, which takes r10,
// r11 and cr6 from here. Registered only when the image matches and the address has no function yet: on another
// image (Original) or once a generation registers it, nothing changes.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_BOOL(ufc_vtable_entry_82B4E120, true, "UFC",
                    "Register Reborn's unregistered virtual function at 82B4E120 (issue #31: Career closed while "
                    "showing another fight)");

static void UfcVirtual82B4E120(PPCContext& ctx, uint8_t* base) {
  REX_FUNC_PROLOGUE();
  // lwz r10,28(r3)
  ctx.r10.u64 = REX_LOAD_U32(ctx.r3.u32 + 28);
  // clrlwi r11,r4,16
  ctx.r11.u64 = ctx.r4.u32 & 0xFFFF;
  // cmplwi cr6,r10,0
  ctx.cr6.compare<uint32_t>(ctx.r10.u32, 0, ctx.xer);
  // bne cr6,0x82b4e138
  if (!ctx.cr6.eq) {
    sub_82B4E138(ctx, base);
    return;
  }
  // 82B4E130: li r3,0 / blr
  sub_82B4E130(ctx, base);
}

inline void UfcInstallVtableEntryFix(rex::memory::Memory* memory) {
  if (!REXCVAR_GET(ufc_vtable_entry_82B4E120)) {
    REXLOG_INFO("[ufc-vtable-entry] enabled=false entry=82B4E120");
    return;
  }
  auto* dispatcher = rex::Runtime::instance()->function_dispatcher();
  const uint8_t* base = memory->virtual_membase();
  static constexpr uint32_t kCode[] = {0x8143001C, 0x548B043E, 0x2B0A0000, 0x409A000C,   // 82B4E120..2C
                                       0x38600000, 0x4E800020,                           // 82B4E130 (sub_82B4E130)
                                       0xA1230018, 0x556B043E};                          // 82B4E138 (sub_82B4E138)
  for (unsigned i = 0; i < 8; ++i) {
    const uint8_t* p = base + 0x82B4E120 + i * 4;
    const uint32_t actual = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    if (actual != kCode[i]) {
      REXLOG_INFO("[ufc-vtable-entry] skipped=true entry=82B4E120 reason=other_image instruction={} actual={:08X}", i,
                  actual);
      return;
    }
  }
  if (!dispatcher->GetFunction(0x82B4E130) || !dispatcher->GetFunction(0x82B4E138)) {
    REXLOG_WARN("[ufc-vtable-entry] skipped=true entry=82B4E120 reason=neighbours_not_registered");
    return;
  }
  if (dispatcher->GetFunction(0x82B4E120)) {
    REXLOG_INFO("[ufc-vtable-entry] skipped=true entry=82B4E120 reason=already_registered");
    return;
  }
  if (!dispatcher->SetFunction(0x82B4E120, UfcVirtual82B4E120)) {
    REXLOG_ERROR("[ufc-vtable-entry] registration failed entry=82B4E120");
    return;
  }
  REXLOG_INFO("[ufc-vtable-entry] enabled=true entry=82B4E120 signature=8_words_verified");
}
