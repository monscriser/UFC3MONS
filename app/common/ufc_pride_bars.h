#pragma once
// PRIDE's stamina bars (hud\exh_pride.pac) in the look of Reborn's HUD. Only the player's unmodified file is recognized,
// and a patched copy is mounted over it; the Original edition keeps its own bars.
#include "ufc_pride_bars_data.h"
#include "ufc_title_patch.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>

REXCVAR_DEFINE_BOOL(ufc_reborn_pride_bars, true, "UFC", "Reborn: PRIDE stamina bars in the look of Reborn's HUD");

inline void MountUfcPrideBars(rex::Runtime* runtime, const std::filesystem::path& game) {
  if (!REXCVAR_GET(ufc_reborn_pride_bars)) return;
  try {
    const auto target = ufc_title_patch::Prepare(game, ufc_pride_bars_data::Bars, ufc_pride_bars_data::Blob);
    auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
        runtime->file_system()->ResolvePath("game:\\DAT\\hud\\exh_pride.pac"));
    REXLOG_INFO("[ufc-pride-bars] applied={}", !target.empty() && entry && entry->OverrideReadOnlyFile(target));
  } catch (const std::exception& e) {
    REXLOG_ERROR("[ufc-pride-bars] applied=false error={}", e.what());
  }
}
