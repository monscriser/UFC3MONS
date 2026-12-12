#pragma once

#include "ufc_library.h"

#include <rex/cvar.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/runtime.h>

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

REXCVAR_DEFINE_BOOL(ufc_reborn_dlc_roster, true, "UFC", "Add the installed DLC fighters to the Reborn roster");

namespace ufc::reborn_dlc {
namespace detail {
struct Layout {
  std::string_view input_hash;
  std::string_view output_hash;
  size_t active_table;
};

inline constexpr Layout kLayouts[] = {
    {"e2e249d4dc6f30384b450ec469f78db4cbc0f85d5db5ca862195997c0e370477",
     "35d0c8c0889118990e9bd705f0ec39deff72151d8ee5ea461c112356d2b2a33d", 0x2268E0},
    {"e93f5081f5ec94fde568fcf25fc4930768e67b7ce270c375ab587e8a0cacf6d3",
     "8f2077bec5026a759415cda114941cb8a6ce1aea1e394b40467c06b56e069af3", 0x226980},
};

inline uint32_t ReadU32(std::string_view bytes, size_t offset) {
  uint32_t word = 0;
  for (size_t i = 0; i < 4; ++i) word = (word << 8) | static_cast<uint8_t>(bytes[offset + i]);
  return word;
}

inline void WriteU32(std::string& bytes, size_t offset, uint32_t word) {
  for (size_t i = 0; i < 4; ++i) bytes[offset + i] = static_cast<char>(word >> ((3 - i) * 8));
}

inline bool AddInstalledDlcDescriptors(std::string& bytes, const Layout& layout) {
  // The Reborn archive retains the original roster as unreferenced data. The
  // directory points to Reborn's extended roster near the end of the archive,
  // followed only by the "navi" entry.
  //
  // 1.10: the merged roster must not grow the archive. The game reads static_x.mpc
  // whole into its own memory; appending a second copy of the roster (about 234 KB)
  // left too little memory for the Career fight, which then retried the pause menu
  // package forever on the loading screen. The DLC rows are copied out of the
  // original table first, "navi" moves into that unreferenced space, and the merged
  // roster takes the room "plpm" and "navi" shared. The archive keeps its size.
  constexpr size_t kPayload = 0xE40, kDirectory = 0x20, kEntry = 40, kEntryOffset = 36;
  constexpr size_t kOriginalTable = 0xDE760, kRow = 276, kTableHeader = 16;
  constexpr uint32_t kFirstDlcId = 1300, kLastDlcId = 1314;
  constexpr uint32_t kOriginalCount = 547, kRebornCount = 847;
  constexpr size_t kDlcCount = kLastDlcId - kFirstDlcId + 1;
  constexpr size_t kRebornTableBytes = kTableHeader + kRebornCount * kRow;
  constexpr size_t kArchiveAlignment = 32;
  constexpr size_t kMergedBytes = (kRebornTableBytes + kDlcCount * kRow + kArchiveAlignment - 1) &
                                  ~(kArchiveAlignment - 1);

  if (bytes.size() < kPayload || bytes.size() % kArchiveAlignment != 0 || ReadU32(bytes, 12) != kPayload ||
      ReadU32(bytes, 4) != bytes.size() - kPayload || ReadU32(bytes, 0) % kEntry != 0 ||
      kDirectory + ReadU32(bytes, 0) > kPayload) {
    return false;
  }
  struct Entry {
    size_t directory, offset, size;
  };
  const size_t entries = ReadU32(bytes, 0) / kEntry;
  Entry plpm{}, navi{};
  size_t gap_start = 0, gap_end = bytes.size();
  for (size_t i = 0; i < entries; ++i) {
    const size_t at = kDirectory + i * kEntry;
    const Entry entry{at, kPayload + ReadU32(bytes, at + kEntryOffset),
                      (ReadU32(bytes, at) & 0x00FFFFFFu) * kArchiveAlignment};
    if (entry.offset > bytes.size() || entry.size > bytes.size() - entry.offset) return false;
    const std::string_view field(bytes.data() + at + 4, 32);
    const std::string_view name = field.substr(0, field.find('\0'));
    if (name == "plpm") plpm = entry;
    if (name == "navi") navi = entry;
    if (entry.offset <= kOriginalTable && entry.offset + entry.size > gap_start) gap_start = entry.offset + entry.size;
    if (entry.offset > kOriginalTable && entry.offset < gap_end) gap_end = entry.offset;
  }
  if (!plpm.directory || !navi.directory || plpm.offset != layout.active_table ||
      plpm.offset + plpm.size != navi.offset || navi.offset + navi.size != bytes.size() ||
      plpm.size < kRebornTableBytes || gap_start > kOriginalTable || gap_end - kOriginalTable < navi.size ||
      kOriginalTable + kTableHeader + kOriginalCount * kRow > gap_end ||
      kMergedBytes > plpm.size + navi.size || ReadU32(bytes, plpm.offset) != kRebornCount ||
      ReadU32(bytes, kOriginalTable) != kOriginalCount) {
    return false;
  }

  std::string merged = bytes.substr(plpm.offset, kRebornTableBytes);
  uint32_t expected_id = kFirstDlcId;
  for (size_t i = 0; i < kOriginalCount; ++i) {
    const size_t offset = kOriginalTable + kTableHeader + i * kRow;
    const uint32_t id = ReadU32(bytes, offset) >> 16;
    if (id < kFirstDlcId || id > kLastDlcId) continue;
    if (id != expected_id++) return false;
    merged.append(bytes, offset, kRow);
  }
  if (expected_id != kLastDlcId + 1) return false;
  WriteU32(merged, 0, kRebornCount + kDlcCount);
  merged.resize(plpm.size + navi.size, '\0');

  const std::string moved = bytes.substr(navi.offset, navi.size);
  bytes.replace(kOriginalTable, moved.size(), moved);
  WriteU32(bytes, navi.directory + kEntryOffset, static_cast<uint32_t>(kOriginalTable - kPayload));
  bytes.replace(plpm.offset, merged.size(), merged);
  WriteU32(bytes, plpm.directory, 0xFF000000u | static_cast<uint32_t>(kMergedBytes / kArchiveAlignment));
  return true;
}
}  // namespace detail

inline bool MountRoster(rex::Runtime* runtime, const fs::path& game) {
  try {
    if (!REXCVAR_GET(ufc_reborn_dlc_roster)) {
      REXLOG_INFO("[ufc-reborn-dlc] roster overlay disabled, original roster retained");
      return false;
    }
    const fs::path packages = runtime->user_data_root() / "0000000000000000" / "5451087D" / "00000002";
    if (!fs::is_directory(packages) || fs::is_empty(packages)) return false;

    auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
        runtime->file_system()->ResolvePath("game:\\DAT\\static_x.mpc"));
    if (!entry) return false;
    // If the shirt overlay is active, start from the file currently mounted.
    const fs::path source = entry->host_path();
    const std::string input_hash = Hash(source);
    for (const auto& layout : detail::kLayouts) {
      if (input_hash != layout.input_hash) continue;
      const fs::path target = Storage(game) / "compatibility" / "reborn-dlc-roster-v2" /
                              (std::string(layout.output_hash) + ".mpc");
      if (!fs::is_regular_file(target) || Hash(target) != layout.output_hash) {
        std::ifstream file(source, std::ios::binary);
        if (!file) return false;
        std::string bytes((std::istreambuf_iterator<char>(file)), {});
        if (!detail::AddInstalledDlcDescriptors(bytes, layout)) return false;
        AtomicText(target, bytes);
      }
      if (Hash(target) != layout.output_hash || !entry->OverrideReadOnlyFile(target)) return false;
      REXLOG_INFO("[ufc-reborn-dlc] verified roster overlay mounted");
      return true;
    }
    REXLOG_INFO("[ufc-reborn-dlc] unsupported source signature, original roster retained");
  } catch (const std::exception& error) {
    REXLOG_WARN("[ufc-reborn-dlc] could not mount roster: {}", error.what());
  }
  return false;
}
}  // namespace ufc::reborn_dlc
