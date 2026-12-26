#pragma once
// 1.9 — Reborn category titles. The pre-fight card (DAT/hud/hud_tailoftape_ppv.pac, hud_tailoftape_fn.pac) and the
// in-fight scoreboard (exh_ppv.pac, exh_ufn.pac) draw the weight class from images. Reborn 1.1 has no flyweight
// image for the card: sub_82D3DE28 reads the class from guest byte 0x83574903 and its jump table (0x82D3DEB0) has no
// frame for flyweight (7), so the bantamweight frame stays. The titles are also English in every language.
// bancada/titulos/gerar_titulos.py redraws only the DXT5 blocks of the titles (ufc_titles_data.h):
//   card EN_FLY: the bantamweight images say FLYWEIGHT; card PT / PT_FLY: all titles in Portuguese;
//   scoreboard PT: all titles in Portuguese (the scoreboard already has a flyweight image).
// The card package is opened for every fight after the class is chosen; on that open the matching variant is mounted
// (flyweight → *_FLY, otherwise the base: original file in English, PT in Portuguese).
#include "ufc_titles_data.h"
#include "ufc_titles_12_data.h"
#include "ufc_title_patch.h"
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <atomic>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_reborn_titles, true, "UFC", "Reborn: flyweight title on the pre-fight card and translated category titles");

namespace ufc_titles {
inline constexpr uint32_t kWeightClassAddress = 0x83574903;  // 0x83541FE0 + 0x32923, read by sub_82D3DE28
inline constexpr uint8_t kFlyweight = 7;

struct Card {
  const char* file = nullptr;
  rex::filesystem::HostPathEntry* entry = nullptr;
  std::filesystem::path base, fly;
  int current = 0;  // 0 = base mounted, 1 = flyweight variant mounted
};
struct State {
  std::mutex mutex;
  Card cards[6];
  int card_count = 2;
};
inline State& Get() { static State s; return s; }
inline std::atomic<bool> g_ready{false};

inline std::filesystem::path PrepareR12Card(const std::filesystem::path& game,
                                            const ufc_titles_12_data::Pac& pac,
                                            const ufc_titles_12_data::Patch* patches,
                                            const char* tag) {
  const auto source = game / "DAT/hud" / pac.file;
  if (!std::filesystem::is_regular_file(source)) return {};
  if (std::filesystem::file_size(source) != pac.file_size || ufc::Hash(source) != pac.source) return {};
  const auto out = ufc::Storage(game) / "compatibility/titles-r12-v1" / (std::string(tag) + "-" + pac.file);
  std::error_code ec;
  if (std::filesystem::is_regular_file(out, ec) && std::filesystem::file_size(out, ec) == pac.file_size) return out;
  std::ifstream in(source, std::ios::binary);
  std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), {});
  if (data.size() != pac.file_size) return {};
  for (uint32_t i = 0; i < pac.count; ++i) {
    const auto& pt = patches[i];
    const auto& sp = ufc_titles_12_data::Sprites[pt.sprite];
    const size_t n_pix = size_t(pt.w) * size_t(pt.h);
    if (size_t(pt.pix_off) + n_pix * 4u > data.size()) return {};
    uint8_t* dst = data.data() + pt.pix_off;
    const uint8_t* src = ufc_titles_12_data::Blob + sp.off;
    size_t si = 0, di = 0;
    while (si < sp.len && di < n_pix) {
      const uint8_t hdr = src[si++];
      if (hdr & 0x80u) {
        const size_t cnt = hdr & 0x7Fu;
        for (size_t k = 0; k < cnt && si < sp.len && di < n_pix; ++k, ++di) {
          const uint8_t a = src[si++];
          uint8_t* px = dst + di * 4u;
          if (pt.bgra) { px[0] = pt.b; px[1] = pt.g; px[2] = pt.r; px[3] = a; }
          else         { px[0] = pt.r; px[1] = pt.g; px[2] = pt.b; px[3] = a; }
        }
      } else {
        const size_t cnt = hdr;
        const uint8_t a = (si < sp.len) ? src[si++] : 0u;
        for (size_t k = 0; k < cnt && di < n_pix; ++k, ++di) {
          uint8_t* px = dst + di * 4u;
          if (pt.bgra) { px[0] = pt.b; px[1] = pt.g; px[2] = pt.r; px[3] = a; }
          else         { px[0] = pt.r; px[1] = pt.g; px[2] = pt.b; px[3] = a; }
        }
      }
    }
  }
  std::filesystem::create_directories(out.parent_path(), ec);
  const auto tmp = out.parent_path() / (out.filename().string() + ".tmp");
  std::ofstream fout(tmp, std::ios::binary | std::ios::trunc);
  fout.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  fout.close();
  if (!fout) return {};
  std::filesystem::rename(tmp, out, ec);
  if (ec) { std::filesystem::remove(out, ec); std::filesystem::rename(tmp, out, ec); }
  return std::filesystem::is_regular_file(out, ec) ? out : std::filesystem::path{};
}

inline const ufc_titles_data::Variant* Find(const char* file, const char* name) {
  for (const auto& v : ufc_titles_data::Variants)
    if (std::string_view(v.file) == file && std::string_view(v.name) == name) return &v;
  return nullptr;
}

inline rex::filesystem::HostPathEntry* Entry(rex::Runtime* runtime, const char* file) {
  return dynamic_cast<rex::filesystem::HostPathEntry*>(
      runtime->file_system()->ResolvePath(std::string("game:\\DAT\\hud\\") + file));
}

// language: index in ufc::LanguageCodes (1 = PT). Other languages keep the English art (with the flyweight card).
inline void Mount(rex::Runtime* runtime, const std::filesystem::path& game, int language) {
  if (!REXCVAR_GET(ufc_reborn_titles)) { REXLOG_INFO("[ufc-titles] enabled=false"); return; }
  const bool pt = language == 1;
  try {
    if (pt) {
      struct Scoreboard12 { const char* file; const char* source; const char* target; uint32_t size; uint32_t shift; };
      constexpr Scoreboard12 r12_boards[] = {
          {"exh_ppv.pac", "20aec753d5ccffbbcadf6377365aed0d747f6f7c92e079b7bd0e408db7306cfb",
           "626063e22441c54cb2e5f7ec353ab1e063300632f50f61d4d38dc7001845c380", 4954688u, 0u},
          {"exh_ufn.pac", "a71adfc1183af1a8a0f249eb372df3e0cda066b597c44341b0d9f1e3b5ce5de6",
           "73649f7d06de625c1a46b9a099e8af117e8e83b9b7b776f4ccb4a0f4094a7e9d", 4954688u, 6144u},
      };
      for (const auto& b12 : r12_boards) {
        const auto* v = Find(b12.file, "PT"); auto* entry = Entry(runtime, b12.file);
        std::filesystem::path target;
        if (v) {
          const auto src = game / "DAT/hud" / b12.file;
          if (std::filesystem::is_regular_file(src) && ufc::Hash(src) == b12.source) {
            ufc_titles_data::Variant v12 = *v;
            v12.source = b12.source; v12.target = b12.target; v12.file_size = b12.size;
            target = ufc_title_patch::Prepare(game, v12, ufc_titles_data::Blob, b12.shift);
          } else {
            target = ufc_title_patch::Prepare(game, *v, ufc_titles_data::Blob);
          }
        }
        const bool ok = entry && !target.empty() && entry->OverrideReadOnlyFile(target);
        REXLOG_INFO("[ufc-titles] file={} variant=PT applied={}", b12.file, ok);
      }
    }
    auto& s = Get();
    std::lock_guard lock(s.mutex);
    const char* cards[6] = {"hud_tailoftape_ppv.pac", "hud_tailoftape_fn.pac", "208.pac", "207.pac", "608.pac", "607.pac"};
    s.card_count = 6;
    for (int i = 0; i < 6; ++i) {
      auto& c = s.cards[i];
      c.file = cards[i]; c.entry = Entry(runtime, cards[i]);
      if (!c.entry) {
        if (i < 2) REXLOG_WARN("[ufc-titles] file={} applied=false reason=no_entry", cards[i]);
        continue;
      }
      // Try Reborn 1.2 RGBA8 Tale of the Tape first (UFC, ONE, WEC)
      bool r12_matched = false;
      if (pt) {
        for (const auto& p12 : ufc_titles_12_data::Pacs) {
          if (std::string_view(p12.file) != cards[i]) continue;
          auto b12 = PrepareR12Card(game, p12, p12.base, "PT");
          if (!b12.empty()) {
            c.base = b12;
            c.fly = PrepareR12Card(game, p12, p12.fly, "PT_FLY");
            if (c.entry->OverrideReadOnlyFile(c.base)) {
              c.current = 0;
              r12_matched = true;
              REXLOG_INFO("[ufc-titles] file={} base=PT_R12 flyweight={} applied=true", cards[i], !c.fly.empty());
            }
          }
          break;
        }
      }
      if (r12_matched) continue;
      if (i >= 2) { c.entry = nullptr; continue; }
      const auto* fly = Find(cards[i], pt ? "PT_FLY" : "EN_FLY");
      c.fly = fly ? ufc_title_patch::Prepare(game, *fly, ufc_titles_data::Blob) : std::filesystem::path{};
      if (pt) {
        const auto* base = Find(cards[i], "PT");
        c.base = base ? ufc_title_patch::Prepare(game, *base, ufc_titles_data::Blob) : std::filesystem::path{};
        if (c.base.empty() || !c.entry->OverrideReadOnlyFile(c.base)) { c.entry = nullptr; continue; }
      } else {
        c.base = c.entry->host_path();
      }
      if (c.fly.empty()) { REXLOG_WARN("[ufc-titles] file={} flyweight=unavailable", cards[i]); }
      c.current = 0;
      REXLOG_INFO("[ufc-titles] file={} base={} flyweight={}", cards[i], pt ? "PT" : "original", !c.fly.empty());
    }
    g_ready.store(true);
  } catch (const std::exception& e) {
    REXLOG_ERROR("[ufc-titles] applied=false reason=exception error={}", e.what());
  }
}

// lower: lowercase guest path of a file being opened; base: guest memory base.
inline void OnOpen(const std::string& lower, const uint8_t* base) {
  if (!g_ready.load(std::memory_order_relaxed)) return;
  int index = -1;
  if (lower.ends_with("\\hud\\hud_tailoftape_ppv.pac")) index = 0;
  else if (lower.ends_with("\\hud\\hud_tailoftape_fn.pac")) index = 1;
  else if (lower.ends_with("\\hud\\208.pac")) index = 2;
  else if (lower.ends_with("\\hud\\207.pac")) index = 3;
  else if (lower.ends_with("\\hud\\608.pac")) index = 4;
  else if (lower.ends_with("\\hud\\607.pac")) index = 5;
  else return;
  const uint8_t weight = base[kWeightClassAddress];
  auto& s = Get();
  std::lock_guard lock(s.mutex);
  auto& c = s.cards[index];
  if (!c.entry) return;
  const int want = (weight == kFlyweight && !c.fly.empty()) ? 1 : 0;
  bool ok = true;
  if (want != c.current) { ok = c.entry->OverrideReadOnlyFile(want ? c.fly : c.base); if (ok) c.current = want; }
  REXLOG_INFO("[ufc-titles] card={} weight_class={} flyweight={} switched={}", c.file, weight, want == 1, ok);
}
}  // namespace ufc_titles
