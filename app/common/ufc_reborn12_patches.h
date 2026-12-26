#pragma once
// Applies the 86 Reborn 1.2 Playtest patch groups to guest memory at boot when running the
// untouched Reborn 1.2 default.xex (SHA-256 6a8cdf67...). Combined with pass10 static
// recompilation of the patched XEX, this gives 100% parity with Reborn Client / Xenia
// (IBJJF 9 divisions, WBC/K-1/BKFC/WEC/ONE Exhibition options, commentary, scorecards, etc.)
// without ever modifying the user's default.xex on disk.
#include "ufc_library.h"
#include "ufc_reborn12_patches_data.h"
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <cstring>

namespace ufc {
inline void ApplyUfcReborn12PatchMemory(rex::Runtime* runtime, const std::filesystem::path& game) {
  if (!runtime || !runtime->memory()) return;
  if (Hash(game / "default.xex") != Reborn12SHA) return;
  auto* memory = runtime->memory();
  uint8_t* base = memory->virtual_membase();
  size_t applied_runs = 0, applied_bytes = 0, failed_runs = 0;
  for (size_t i = 0; i < reborn12_patches::kRunCount; ++i) {
    const auto& r = reborn12_patches::kRuns[i];
    auto* heap = memory->LookupHeap(r.addr);
    if (!heap) { ++failed_runs; continue; }
    uint32_t previous = 0;
    const bool ok = heap->Protect(r.addr, r.len,
                                  rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite,
                                  &previous);
    std::memcpy(base + r.addr, reborn12_patches::kBlob + r.off, r.len);
    if (ok) heap->Protect(r.addr, r.len, previous);
    ++applied_runs;
    applied_bytes += r.len;
  }
  REXLOG_INFO("[ufc-reborn12-patches] applied_runs={} applied_bytes={} failed_runs={}",
              applied_runs, applied_bytes, failed_runs);
}

inline void LocalizeUfcReborn12MemoryStrings(rex::Runtime* runtime, const std::filesystem::path& game, int language) {
  if (language != 1 || !runtime || !runtime->memory()) return;
  if (Hash(game / "default.xex") != Reborn12SHA) return;
  auto* memory = runtime->memory();
  uint8_t* base = memory->virtual_membase();
  auto utf8_to_u16be = [](const char* s) -> std::string {
    std::string out;
    const auto* p = reinterpret_cast<const unsigned char*>(s);
    while (*p) {
      uint32_t cp = 0;
      if (*p < 0x80) { cp = *p++; }
      else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
      else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); p += 3; }
      else { ++p; continue; }
      out.push_back(static_cast<char>((cp >> 8) & 0xFF));
      out.push_back(static_cast<char>(cp & 0xFF));
    }
    return out;
  };
  struct Entry { uint32_t addr; size_t cap_chars; const char* expected_en; const char* pt; };
  static constexpr Entry kEntries[] = {
      {0x83654180u, 63, "FLYWEIGHT", "PESO-MOSCA"},
      // WEC divisions
      {0x83D40680u, 63, "BANTAMWEIGHT", "PESO-GALO"},
      {0x83D40700u, 63, "FEATHERWEIGHT", "PESO-PENA"},
      {0x83D40780u, 63, "LIGHTWEIGHT", "PESO-LEVE"},
      {0x83D40800u, 63, "WELTERWEIGHT", "PESO-MEIO-MÉDIO"},
      {0x83D40880u, 63, "MIDDLEWEIGHT", "PESO-MÉDIO"},
      {0x83D40900u, 63, "LIGHT HEAVYWEIGHT", "PESO-MEIO-PESADO"},
      {0x83D40980u, 63, "RANDOM", "ALEATÓRIO"},
      // IBJJF 9 divisions
      {0x83D40B80u, 63, "LIGHT FEATHER", "PESO-PLUMA"},
      {0x83D40C00u, 63, "FEATHER", "PESO-PENA"},
      {0x83D40C80u, 63, "LIGHT", "PESO-LEVE"},
      {0x83D40D00u, 63, "MIDDLE", "PESO-MÉDIO"},
      {0x83D40D80u, 63, "MEDIUM HEAVY", "PESO-MEIO-PESADO"},
      {0x83D40E00u, 63, "HEAVY", "PESO-PESADO"},
      {0x83D40E80u, 63, "SUPER HEAVY", "PESO-SUPERPESADO"},
      {0x83D40F00u, 63, "ULTRA HEAVY", "PESO-PESADÍSSIMO"},
      {0x83D40F80u, 63, "OPEN CLASS", "PESO ABERTO"},
      {0x83D41000u, 63, "RANDOM", "ALEATÓRIO"},
      // ONE Championship divisions
      {0x83DCBC60u, 63, "FLYWEIGHT", "PESO-MOSCA"},
      {0x83DCBCE0u, 63, "BANTAMWEIGHT", "PESO-GALO"},
      {0x83DCBD60u, 63, "FEATHERWEIGHT", "PESO-PENA"},
      {0x83DCBDE0u, 63, "LIGHTWEIGHT", "PESO-LEVE"},
      {0x83DCBE60u, 63, "WELTERWEIGHT", "PESO-MEIO-MÉDIO"},
      {0x83DCBEE0u, 63, "MIDDLEWEIGHT", "PESO-MÉDIO"},
      {0x83DCBF60u, 63, "LIGHT HEAVYWEIGHT", "PESO-MEIO-PESADO"},
      {0x83DCBFE0u, 63, "HEAVYWEIGHT", "PESO-PESADO"},
      {0x83DCC060u, 63, "RANDOM", "ALEATÓRIO"},
      // K-1 divisions
      {0x83DCC670u, 63, "MIDDLEWEIGHT (MAX)", "PESO-MÉDIO (MÁXIMO)"},
      {0x83DCC6F0u, 63, "HEAVYWEIGHT", "PESO-PESADO"},
      {0x83DCC770u, 63, "SUPER HEAVYWEIGHT", "PESO-SUPERPESADO"},
      {0x83DCC7F0u, 63, "RANDOM", "ALEATÓRIO"},
      // BKFC divisions
      {0x83DCD080u, 63, "FLYWEIGHT", "PESO-MOSCA"},
      {0x83DCD100u, 63, "BANTAMWEIGHT", "PESO-GALO"},
      {0x83DCD180u, 63, "FEATHERWEIGHT", "PESO-PENA"},
      {0x83DCD200u, 63, "LIGHTWEIGHT", "PESO-LEVE"},
      {0x83DCD280u, 63, "WELTERWEIGHT", "PESO-MEIO-MÉDIO"},
      {0x83DCD300u, 63, "MIDDLEWEIGHT", "PESO-MÉDIO"},
      {0x83DCD380u, 63, "LIGHT HEAVYWEIGHT", "PESO-MEIO-PESADO"},
      {0x83DCD400u, 63, "CRUISERWEIGHT", "PESO-CRUZADOR"},
      {0x83DCD480u, 63, "IRONWEIGHT", "PESO-FERRO"},
      {0x83DCD500u, 63, "HEAVYWEIGHT", "PESO-PESADO"},
      {0x83DCD580u, 63, "RANDOM", "ALEATÓRIO"},
      // WBC Boxing divisions
      {0x83DCDA90u, 63, "FEATHERWEIGHT", "PESO-PENA"},
      {0x83DCDB10u, 63, "SUPER FEATHERWEIGHT", "PESO-SUPERPENA"},
      {0x83DCDB90u, 63, "LIGHTWEIGHT", "PESO-LEVE"},
      {0x83DCDC10u, 63, "SUPER LIGHTWEIGHT", "PESO-SUPERLEVE"},
      {0x83DCDC90u, 63, "WELTERWEIGHT", "PESO-MEIO-MÉDIO"},
      {0x83DCDD10u, 63, "SUPER WELTERWEIGHT", "PESO-SUPERMEIO-MÉDIO"},
      {0x83DCDD90u, 63, "MIDDLEWEIGHT", "PESO-MÉDIO"},
      {0x83DCDE10u, 63, "SUPER MIDDLEWEIGHT", "PESO-SUPERMÉDIO"},
      {0x83DCDE90u, 63, "LIGHT HEAVYWEIGHT", "PESO-MEIO-PESADO"},
      {0x83DCDF10u, 63, "CRUISERWEIGHT", "PESO-CRUZADOR"},
      {0x83DCDF90u, 63, "BRIDGERWEIGHT", "PESO-BRIDGER"},
      {0x83DCE010u, 63, "HEAVYWEIGHT", "PESO-PESADO"},
      {0x83DCE090u, 63, "RANDOM", "ALEATÓRIO"},
      // Rounds labels
      {0x83DECD40u, 63, "5 ROUNDS [CHAMPIONSHIP]", "5 ROUNDS [CAMPEONATO]"},
      {0x83DEF440u, 47, "12 ROUNDS [CHAMPIONSHIP]", "12 ROUNDS [CAMPEONATO]"},
      // Broadcast weight & championship titles
      {0x83E06000u, 63, "HEAVYWEIGHT", "PESO-PESADO"},
      {0x83E06080u, 63, "LIGHT HEAVYWEIGHT", "PESO-MEIO-PESADO"},
      {0x83E06100u, 63, "MIDDLEWEIGHT", "PESO-MÉDIO"},
      {0x83E06180u, 63, "WELTERWEIGHT", "PESO-MEIO-MÉDIO"},
      {0x83E06200u, 63, "LIGHTWEIGHT", "PESO-LEVE"},
      {0x83E06280u, 63, "FEATHERWEIGHT", "PESO-PENA"},
      {0x83E06300u, 63, "BANTAMWEIGHT", "PESO-GALO"},
      {0x83E06380u, 63, "FLYWEIGHT", "PESO-MOSCA"},
      {0x83E06500u, 63, "HEAVYWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-PESADO"},
      {0x83E06580u, 63, "LIGHT HEAVYWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-MEIO-PESADO"},
      {0x83E06600u, 63, "MIDDLEWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-MÉDIO"},
      {0x83E06680u, 63, "WELTERWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-MEIO-MÉDIO"},
      {0x83E06700u, 63, "LIGHTWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-LEVE"},
      {0x83E06780u, 63, "FEATHERWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-PENA"},
      {0x83E06800u, 63, "BANTAMWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-GALO"},
      {0x83E06880u, 63, "FLYWEIGHT WORLD CHAMPIONSHIP", "CAMPEONATO MUNDIAL PESO-MOSCA"},
      {0x83E0D000u, 127, "K-1 HEAVYWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-PESADO"},
      {0x83E0D100u, 127, "K-1 LIGHT HEAVYWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-MEIO-PESADO"},
      {0x83E0D200u, 127, "K-1 MIDDLEWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-MÉDIO"},
      {0x83E0D300u, 127, "K-1 WELTERWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-MEIO-MÉDIO"},
      {0x83E0D400u, 127, "K-1 LIGHTWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-LEVE"},
      {0x83E0D500u, 127, "K-1 FEATHERWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-PENA"},
      {0x83E0D600u, 127, "K-1 BANTAMWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-GALO"},
      {0x83E0D700u, 127, "K-1 FLYWEIGHT KICKBOXING", "K-1 KICKBOXING PESO-MOSCA"},
      {0x83E0D800u, 127, "K-1 HEAVYWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-PESADO"},
      {0x83E0D900u, 127, "K-1 LIGHT HEAVYWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-MEIO-PESADO"},
      {0x83E0DA00u, 127, "K-1 MIDDLEWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-MÉDIO"},
      {0x83E0DB00u, 127, "K-1 WELTERWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-MEIO-MÉDIO"},
      {0x83E0DC00u, 127, "K-1 LIGHTWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-LEVE"},
      {0x83E0DD00u, 127, "K-1 FEATHERWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-PENA"},
      {0x83E0DE00u, 127, "K-1 BANTAMWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-GALO"},
      {0x83E0DF00u, 127, "K-1 FLYWEIGHT KICKBOXING CHAMPIONSHIP", "CAMPEONATO K-1 KICKBOXING PESO-MOSCA"},
  };
  size_t localized = 0;
  for (const auto& e : kEntries) {
    auto* heap = memory->LookupHeap(e.addr);
    if (!heap) continue;
    const std::string en_be = utf8_to_u16be(e.expected_en);
    const std::string pt_be = utf8_to_u16be(e.pt);
    if (pt_be.size() / 2 > e.cap_chars) continue;
    if (std::memcmp(base + e.addr, en_be.data(), en_be.size()) != 0) continue;
    const size_t total_bytes = (e.cap_chars + 1) * 2;
    uint32_t previous = 0;
    const bool ok = heap->Protect(e.addr, static_cast<uint32_t>(total_bytes),
                                  rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite,
                                  &previous);
    std::memcpy(base + e.addr, pt_be.data(), pt_be.size());
    std::memset(base + e.addr + pt_be.size(), 0, 2);
    if (ok) heap->Protect(e.addr, static_cast<uint32_t>(total_bytes), previous);
    ++localized;
  }
  REXLOG_INFO("[ufc-reborn12-patches] localized_memory_strings={}/{}", localized, std::size(kEntries));
}
}  // namespace ufc
