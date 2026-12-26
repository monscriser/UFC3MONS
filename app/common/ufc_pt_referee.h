#pragma once
// 1.13 — Reborn PT-BR: the referee card in the pre-fight presentation (UFC | name | label) said "Referee". The label
// is not text: it is a 256x128 A8R8G8B8 texture baked into DAT/hud/pmov_ppv(_pre).pac and pmov_ufn(_pre).pac, so
// translating the text tables (generic.ytx's REFEREE, on_contents.ytx's Referee) never reached it. The Portuguese
// session mounts copies of these four files with the label redrawn as "Árbitro" (bancada/arbitro/gerar_arbitro.py,
// ufc_pt_referee_data.h). A file that is not the known Reborn 1.1 file is left as it is.
#include "ufc_pt_referee_data.h"
#include "ufc_library.h"
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace ufc {
inline void MountRebornPtRefereeLabel(rex::Runtime* runtime, const std::filesystem::path& game) {
  namespace data = ufc_pt_referee_data;
  const char* names[] = {"pmov_ppv.pac", "pmov_ppv_pre.pac", "pmov_ufn.pac", "pmov_ufn_pre.pac",
                         "214.pac", "218.pac", "614.pac", "618.pac"};
  for (const char* name : names) {
    try {
      const auto source = game / "DAT/hud" / name;
      if (!std::filesystem::is_regular_file(source)) continue;
      const auto src_hash = ufc::Hash(source);
      const data::File* matched = nullptr;
      for (const auto& f : data::kFiles) {
        if (std::string_view(f.name) == name && src_hash == f.source) { matched = &f; break; }
      }
      if (!matched) {
        REXLOG_WARN("[ufc-pt-referee] file={} applied=false reason=unrecognized_source preserving=true", name);
        continue;
      }
      const auto& file = *matched;
      const auto target = ufc::Storage(game) / "compatibility/referee-pt-v1" / (std::string(file.target) + ".pac");
      if (!std::filesystem::exists(target)) {
        std::ifstream in(source, std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), {});
        if (bytes.size() != file.file_size) { REXLOG_WARN("[ufc-pt-referee] file={} applied=false reason=size", file.name); continue; }
        // Rows kRow0..kRow1-1 from column kLeft: B=G=R=255 with the new alpha, or fully transparent.
        size_t i = 0;
        for (uint32_t y = data::kRow0; y < data::kRow1; ++y)
          for (uint32_t x = data::kLeft; x < data::kWidth; ++x, ++i) {
            const uint8_t a = data::kAlpha[i];
            char* p = bytes.data() + file.pixels + (size_t(y) * data::kWidth + x) * 4;
            p[0] = p[1] = p[2] = char(a ? 255 : 0);
            p[3] = char(a);
          }
        ufc::AtomicText(target, bytes);
      }
      if (!std::filesystem::is_regular_file(target) || ufc::Hash(target) != file.target) {
        REXLOG_ERROR("[ufc-pt-referee] file={} applied=false reason=signature_mismatch preserving=true", file.name);
        continue;
      }
      auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(
          runtime->file_system()->ResolvePath(std::string("game:\\DAT\\hud\\") + file.name));
      const bool ok = entry && entry->OverrideReadOnlyFile(target);
      REXLOG_INFO("[ufc-pt-referee] file={} applied={}", file.name, ok);
    } catch (const std::exception& e) {
      REXLOG_ERROR("[ufc-pt-referee] file={} applied=false reason=exception error={}", name, e.what());
    }
  }
}
}  // namespace ufc
