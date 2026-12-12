#pragma once
// Reborn "FIGHTER vs FIGHTER" plate (hud_matchup_ufn.pac): a dark strip over the left fighter's arm. Two 500x80
// rectangles of the retail layout stretch a transparent sliver of the atlas (u 0.847..0.856) that Reborn's new art
// covers. A copy of the package where both rectangles have no area is mounted, only over Reborn 1.1's file.
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <fstream>
#include <iterator>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_reborn_matchup_plate, true, "UFC",
                    "Reborn: remove the leftover dark strip of the fighter vs fighter plate");

inline void MountUfcMatchupPlate(rex::Runtime* runtime, const std::filesystem::path& game) {
  if (!REXCVAR_GET(ufc_reborn_matchup_plate)) return;
  constexpr char kFile[] = "hud_matchup_ufn.pac";
  constexpr char kSource[] = "d43e081acb60d2e88b0680bfa615754c505fdbc3cae5a398b4202eb563e4717f";
  constexpr char kTarget[] = "c610fd25e428f0ffa5fd76b9e61ec8fb627a431fcff2e87df4b9d7bf7f30bb74";
  constexpr size_t kSizes[] = {0x48d4 - 12, 0x4b8c - 12};  // width and height, two big-endian floats
  try {
    const auto source = game / "DAT/hud" / kFile;
    if (!std::filesystem::is_regular_file(source) || ufc::Hash(source) != kSource) {
      REXLOG_WARN("[ufc-matchup-plate] applied=false reason=unrecognized_source preserving=true");
      return;
    }
    const auto target = ufc::Storage(game) / "compatibility/matchup-v1" / kFile;
    if (!std::filesystem::is_regular_file(target) || ufc::Hash(target) != kTarget) {
      std::ifstream in(source, std::ios::binary);
      std::string bytes((std::istreambuf_iterator<char>(in)), {});
      for (const size_t at : kSizes) bytes.replace(at, 8, 8, '\0');
      ufc::AtomicText(target, bytes);
    }
    auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
        runtime->file_system()->ResolvePath(std::string("game:\\DAT\\hud\\") + kFile));
    const bool ok = ufc::Hash(target) == kTarget && entry && entry->OverrideReadOnlyFile(target);
    REXLOG_INFO("[ufc-matchup-plate] applied={}", ok);
  } catch (const std::exception& e) {
    REXLOG_ERROR("[ufc-matchup-plate] applied=false error={}", e.what());
  }
}
