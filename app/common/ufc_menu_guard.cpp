// 1.12 (crash in a UFC fight with the pause menu open, v112hdufc): sub_82B4D938 walks the menu layouts and calls
// sub_82B4D098 with only the object; the second argument is whatever the previous call left in r4. With -1 there the
// game reads guest 7 and crashes. The method skips that read for a null argument, so a value that cannot be an address
// counts as null. The code is the same in the Original and in Reborn.
#include "ufc3_init.h"
#include <rex/logging.h>
#include <atomic>
#include <cstdint>

extern "C" void __imp__sub_82B4D098(PPCContext& ctx, uint8_t* base);

REX_HOOK_RAW(sub_82B4D098) {
  const uint32_t argument = ctx.r4.u32;
  if (argument && (argument < 0x10000u || argument >= 0xFFFF0000u)) {
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true))
      REXLOG_INFO("[ufc-menu-guard] caller={:08X} argument={:08X} ignored", uint32_t(ctx.lr), argument);
    ctx.r4.u64 = 0;
  }
  __imp__sub_82B4D098(ctx, base);
}
