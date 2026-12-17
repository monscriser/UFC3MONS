#pragma once
// 1.13 — Reborn pre-fight card for created fighters (CAF). Reborn's presentation looks each fighter up by name in a
// table built into its executable (sub_83673000: FNV-1a of the displayed name -> 32-byte record: id, name, flag,
// "CITY, COUNTRY", @handle, 3 facts). A created fighter is never in it, so its card showed the name alone. On a miss,
// ufc_reborn_caf_card.cpp answers with a record made from the profile's CAFLIST.DAT: the nationality gives the flag,
// the hometown id the place, resolved as the CAF editor resolves it (see the .cpp), and the three facts are the
// fighter's strengths, as the Original shows them on its select screen (see the .cpp). @handle stays empty.
//
// CAFLIST.DAT (UFC2012_SYSTEM_DATA): 40 entries of 0x22A0 bytes; first name (ASCII) at +0x80, last name at +0xB2,
// and the CAF block at +0x140 (the same 32 bytes as CAFPRM.DAT 0x2BCC0): nationality (generic.ytx key) at +8. The
// hometown id is bits 14-22 of the word at entry +0x194 (found on 10/12/2026 against the game's own city table, dumped
// in game: mons SALVADOR 325, William HANNOVER 117, Aaron LAS VEGAS 149; the CAF editor showed SALVADOR and HANNOVER).
// Not the packed word at block +0x14 (age - 18 in bits 27-31 and two other places, DETROIT and RUEIL MALMAISON).
#include "ufc_reborn_caf_card_data.h"
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <rex/logging.h>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace ufc_reborn_caf_card {
constexpr uint32_t kEntries = 40, kEntrySize = 0x22A0, kSlot = 384, kName = 32, kPlace = 112, kText = 40;
constexpr uint32_t kFacts = 192, kFact = 64, kCafBaseId = 1200;  // the three strengths (32 units each); a CAF's base id
constexpr uint32_t kScratch = kEntries * kSlot;                   // 48 bytes after the slots: sub_8235E220's output
constexpr const char* kList = "5451087D/00000001/UFC2012_SYSTEM_DATA/CAFLIST.DAT";

struct Caf {
  std::u16string name;
  uint32_t town;       // hometown id (sub_82EF3F78's table)
  uint32_t flag;       // Reborn flag, 0 = none
  std::string nation;  // nationality name, the place when the city has no state or country of its own
  std::filesystem::path prm;  // its CAFPRM.DAT (career data: fight history), empty when not found
};

// The created fighter's fight history (CAFPRM.DAT, found 11/12/2026 by comparing the save before and after a Career
// fight): from 0x1D43C, 28-byte entries until one starts with FF FF: fighter A (u16), fighter B (u16; 1000 is the
// Career fighter), organisation (0 WFA, 2 UFC), round (1-5), event (u16), result for this fighter (1 won, 2 lost),
// method, four flags, 0, year (u16), ..., weight class at +19, minutes at +20, seconds at +21. Methods seen: 1 and 2
// (knockouts), 5 (submission, seen on the result screen) and 7 (decision, always 5:00, all in round 3).
constexpr uint32_t kHistory = 0x1D43C, kHistoryEntry = 28, kHistoryMax = 400;
// Career title flags in CAFPRM.DAT (confirmed 16/12/2026 comparing saves before/after winning titles):
// 0x554 = UFC title held, 0x555 = WFA title, 0x556 = PRIDE GP title; fight history e[13] = 0x01 (title bout),
// 0x02 (title defense), 0x0A (PRIDE GP final), e[4] = org (0 WFA, 2 UFC, 3 PRIDE), e[19] = weight class.
constexpr uint32_t kTitleFlags = 0x554;
struct Record {
  uint32_t wins = 0, knockouts = 0, submissions = 0, decisions = 0, first_round = 0;
  uint32_t ufc_divisions = 0;  // distinct weight classes where a UFC title/defense was won
  bool ufc_champion = false;
  bool ever_ufc_champion = false;
  bool pride_gp_champion = false;
  bool wfa_champion = false;
};


inline uint32_t pool = 0;             // guest memory: kEntries slots of kSlot bytes (record, name, place)
inline std::filesystem::path root;    // the Reborn content root (Reborn-static-r9), profiles below it

// The executable's name hash: FNV-1a over UTF-16 units, a-z uppercased, '\n' read as a space, at most 64 units.
inline uint32_t NameHash(const std::u16string& s) {
  uint32_t h = 0x811C9DC5u;
  for (size_t i = 0; i < s.size() && i < 64 && s[i]; ++i) {
    uint32_t c = s[i];
    if (c == 10) c = 32;
    else if (c >= 97 && c <= 122) c -= 32;
    h = (h ^ c) * 0x01000193u;
  }
  return h;
}

// Uppercase as Reborn's records are written: ASCII and Latin-1 letters.
inline char16_t Upper(char16_t c) {
  return (c >= u'a' && c <= u'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) ? char16_t(c - 32) : c;
}

inline uint32_t Be32(const std::string& d, size_t at) {
  return uint32_t(uint8_t(d[at])) << 24 | uint32_t(uint8_t(d[at + 1])) << 16 | uint32_t(uint8_t(d[at + 2])) << 8 |
         uint8_t(d[at + 3]);
}

// Changes whenever a profile's CAF list is written (sizes and write times).
inline uint64_t Signature() {
  uint64_t s = 0;
  std::error_code ec;
  for (const auto& profile : std::filesystem::directory_iterator(root, ec)) {
    const auto file = profile.path() / kList;
    std::error_code e;
    const auto t = std::filesystem::last_write_time(file, e);
    if (!e) s = s * 1000003u + uint64_t(t.time_since_epoch().count()) + std::filesystem::file_size(file, e);
  }
  return s;
}

// The CAFPRM.DAT of CAF list entry k: UFC2012_CAF_<k+1>, confirmed by its copy of the entry's 32-byte CAF block at
// 0x2BCC0; otherwise the folder whose copy matches.
inline std::filesystem::path Career(const std::filesystem::path& profile, const std::string& block, uint32_t k) {
  const auto folder = profile / "5451087D/00000001";
  const auto matches = [&](const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::string copy(32, '\0');
    return in.seekg(0x2BCC0) && in.read(copy.data(), 32) && copy == block;
  };
  char name[32];
  std::snprintf(name, sizeof name, "UFC2012_CAF_%03u/CAFPRM.DAT", k + 1);
  if (matches(folder / name)) return folder / name;
  std::error_code ec;
  for (const auto& item : std::filesystem::directory_iterator(folder, ec))
    if (item.path().filename().string().rfind("UFC2012_CAF_", 0) == 0 && matches(item.path() / "CAFPRM.DAT"))
      return item.path() / "CAFPRM.DAT";
  return {};
}

inline Record History(const std::filesystem::path& file, std::initializer_list<uint8_t> knockouts,
                      std::initializer_list<uint8_t> submissions) {
  Record r;
  std::ifstream in(file, std::ios::binary);
  if (!in) return r;
  uint8_t flags[3] = {0, 0, 0};
  if (in.seekg(kTitleFlags) && in.read(reinterpret_cast<char*>(flags), 3)) {
    r.ufc_champion = flags[0] != 0;
    r.wfa_champion = flags[1] != 0;
    r.pride_gp_champion = flags[2] != 0;
  }
  if (!in.seekg(kHistory)) return r;
  std::string e(kHistoryEntry, '\0');
  uint32_t div_mask = 0;
  bool lost_last_ufc_title = false;
  for (uint32_t i = 0; i < kHistoryMax && in.read(e.data(), kHistoryEntry); ++i) {
    if (uint8_t(e[0]) == 0xFF && uint8_t(e[1]) == 0xFF) break;
    const uint8_t org = uint8_t(e[4]);
    const uint8_t res = uint8_t(e[8]);
    const uint8_t method = uint8_t(e[9]);
    const uint8_t bout = uint8_t(e[13]);
    const uint8_t wc = uint8_t(e[19]);
    if (org == 2 && (bout == 1 || bout == 2)) {
      if (res == 1) {
        r.ever_ufc_champion = true;
        lost_last_ufc_title = false;
        if (wc < 32) div_mask |= (1u << wc);
      } else if (res == 2) {
        lost_last_ufc_title = true;
      }
    } else if (org == 3 && bout == 0x0A && res == 1) {
      r.pride_gp_champion = true;
    } else if (org == 0 && bout == 1 && res == 1) {
      r.wfa_champion = true;
    }
    if (res != 1) continue;
    ++r.wins;
    r.first_round += e[5] == 1;
    r.decisions += method == 7;
    for (uint8_t m : knockouts) r.knockouts += method == m;
    for (uint8_t m : submissions) r.submissions += method == m;
  }
  if (r.ever_ufc_champion && !lost_last_ufc_title) r.ufc_champion = true;
  if (r.ufc_champion) r.ever_ufc_champion = true;
  for (uint32_t m = div_mask; m; m &= (m - 1)) ++r.ufc_divisions;
  return r;
}

// Every created fighter of every profile under the content root.
inline std::vector<Caf> Read() {
  namespace data = ufc_reborn_caf_card_data;
  std::vector<Caf> out;
  std::error_code ec;
  for (const auto& profile : std::filesystem::directory_iterator(root, ec)) {
    std::ifstream in(profile.path() / kList, std::ios::binary);
    if (!in) continue;
    const std::string d((std::istreambuf_iterator<char>(in)), {});
    for (uint32_t k = 0; k < kEntries && size_t(k + 1) * kEntrySize <= d.size(); ++k) {
      const size_t e = size_t(k) * kEntrySize;
      const std::string first(d.c_str() + e + 0x80, strnlen(d.c_str() + e + 0x80, 0x32));
      const std::string last(d.c_str() + e + 0xB2, strnlen(d.c_str() + e + 0xB2, 0x19));
      if (first.empty() && last.empty()) continue;
      Caf caf{{}, Be32(d, e + 0x194) >> 14 & 0x1FFu, 0, {}, Career(profile.path(), d.substr(e + 0x140, 32), k)};
      for (char c : first) caf.name += Upper(char16_t(static_cast<unsigned char>(c)));
      caf.name += u'\n';
      for (char c : last) caf.name += Upper(char16_t(static_cast<unsigned char>(c)));
      for (const auto& c : data::kCountries)
        if (c.key == Be32(d, e + 0x140 + 8)) caf.flag = c.flag, caf.nation = c.name;
      out.push_back(std::move(caf));
    }
  }
  return out;
}

inline void Prepare(rex::Runtime* runtime) {
  root = runtime->user_data_root();
  if (pool) return;
  pool = runtime->memory()->SystemHeapAlloc(kEntries * kSlot + 48);
  if (pool) std::memset(runtime->memory()->virtual_membase() + pool, 0, kEntries * kSlot + 48);
  REXLOG_INFO("[ufc-reborn-caf-card] pool={:08X} root={}", pool, root.string());
}
}  // namespace ufc_reborn_caf_card
