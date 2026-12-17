// Reborn pre-fight card for created fighters: flag and "CITY, COUNTRY" when the name lookup misses (see
// ufc_reborn_caf_card.h). --ufc_reborn_caf_card=false leaves the lookup as Reborn has it.
//
// The hometown is resolved with the CAF editor's own tables, which the game fills at start-up:
//   sub_82EF3F78(id)   -> the hometown's 24-byte record (id, state, country, ...) or 0 (table at 0x83341030, 318
//                         cities: SALVADOR 325, HANNOVER 117, FORT COLLINS 98, LAS VEGAS 149)
//   sub_82EF3DC0(id)   -> the city's text identifier ("Gpch325")
//   sub_82EF3E60(state), sub_82EF3D20(country) -> the state's / country's text identifier
//   the identifier is ASCII; its generic.ytx key is FNV-1 (sub_82ECFA88), resolved in the host (see Text)
// The editor's panel shows "FORT COLLINS CO" from the same tables (sub_82EF4018). State 48 means none.
#include "ufc3_init.h"
#include "ufc_reborn_caf_card.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <algorithm>
#include <chrono>
#include <iterator>
#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

REXCVAR_DEFINE_BOOL(ufc_reborn_caf_card, true, "UFC",
                    "Reborn: flag, city and country on the pre-fight card of created fighters");

extern "C" void __imp__sub_83673000(PPCContext& ctx, uint8_t* base);
extern "C" void sub_82EF3F78(PPCContext& ctx, uint8_t* base);
extern "C" void sub_82EF3DC0(PPCContext& ctx, uint8_t* base);
extern "C" void sub_82EF3E60(PPCContext& ctx, uint8_t* base);
extern "C" void sub_82EF3D20(PPCContext& ctx, uint8_t* base);
extern "C" void sub_8235E210(PPCContext& ctx, uint8_t* base);
extern "C" void sub_8235E220(PPCContext& ctx, uint8_t* base);

namespace {
constexpr uint32_t kNone = 0xFFFFFFFFu, kNoState = 48;

std::mutex g_lock;
std::map<uint32_t, uint32_t> g_records;  // name hash -> guest record
std::map<uint32_t, std::filesystem::path> g_careers;  // name hash -> CAFPRM.DAT
std::set<uint32_t> g_logged;             // hashes already logged
std::chrono::steady_clock::time_point g_checked{};
uint64_t g_signature = 0;

uint32_t Call(void (*function)(PPCContext&, uint8_t*), const PPCContext& ctx, uint8_t* base, uint32_t r3,
              uint32_t r4 = 0) {
  PPCContext call = ctx;
  call.r3.u64 = r3;
  call.r4.u64 = r4;
  call.r5.u64 = 0;
  function(call, base);
  return call.r3.u32;
}

// The text of an identifier, uppercased; empty when there is none. The game's own lookup (sub_82B29FE8 on the table
// at *0x8344A8AC) has no generic.ytx strings during the presentation (it answered nothing, 10/12/2026), so the key is
// computed as sub_82ECFA88 does (FNV-1 over the ASCII identifier, bytes sign-extended) and found in the texts made
// from Reborn's generic.ytx (ufc_reborn_caf_card_data.h).
std::u16string Text(uint8_t* base, uint32_t identifier) {
  if (!identifier) return {};
  uint32_t key = 0x811C9DC5u;
  for (uint32_t i = 0; i < 64; ++i) {
    const uint8_t c = REX_LOAD_U8(identifier + i);
    if (!c) break;
    key = (key * 0x01000193u) ^ uint32_t(int32_t(int8_t(c)));
  }
  const auto& places = ufc_reborn_caf_card_data::kPlaces;
  const auto* at = std::lower_bound(std::begin(places), std::end(places), key,
                                    [](const auto& p, uint32_t k) { return p.key < k; });
  if (at == std::end(places) || at->key != key) return {};
  std::u16string out;
  for (const char16_t* c = at->text; *c; ++c) out += ufc_reborn_caf_card::Upper(*c);
  return out;
}

// "CITY, ST" for a US hometown, "CITY, COUNTRY" otherwise; the nationality when the city or its country is unknown.
std::u16string Place(const PPCContext& ctx, uint8_t* base, const ufc_reborn_caf_card::Caf& caf) {
  const std::u16string nation(caf.nation.begin(), caf.nation.end());
  const uint32_t record = caf.town ? Call(sub_82EF3F78, ctx, base, caf.town) : 0;
  const uint32_t ident = record ? Call(sub_82EF3DC0, ctx, base, caf.town) : 0;
  const std::u16string city = Text(base, ident);
  if (city.empty()) {
    std::string id;
    for (uint32_t i = 0; ident && i < 48 && REX_LOAD_U8(ident + i); ++i) id += char(REX_LOAD_U8(ident + i));
    REXLOG_INFO("[ufc-reborn-caf-card] hometown {} not resolved (record {:08X}, identifier \"{}\")", caf.town, record, id);
    return nation;
  }
  const uint32_t state = REX_LOAD_U32(record + 4), country = REX_LOAD_U32(record + 8);
  std::u16string region;
  if (state != kNone && state != kNoState) region = Text(base, Call(sub_82EF3E60, ctx, base, state));
  if (region.empty() && country != kNone) region = Text(base, Call(sub_82EF3D20, ctx, base, country));
  if (region.empty()) region = nation;
  return region.empty() ? city : city + u", " + region;
}

std::string Ascii(const std::u16string& s) {
  std::string out;
  for (char16_t c : s) out += c == 10 ? '|' : (c >= 32 && c < 127 ? char(c) : '?');
  return out;
}

void Store16(uint8_t* base, uint32_t at, const std::u16string& s, uint32_t max) {
  uint32_t i = 0;
  for (; i < s.size() && i + 1 < max; ++i) REX_STORE_U16(at + 2 * i, uint16_t(s[i]));
  REX_STORE_U16(at + 2 * i, 0);
}

// The created fighter's three strengths, as the game gives them to its roster record (sub_822F6DB0, bytes 216-218,
// which the Original's select screen shows: sub_829A5F98, keys Ns0nn, 11/12/2026). A created fighter's base id is
// 1200 (CAFLIST entry + 0x76; the object is the entry + 0x40, base id at +54), and sub_8235E220(manager, 1200, out, 0)
// computes the strengths from the created fighter the game has loaded: in the Career (game mode 10) sub_823619B8, from
// the player's fighter; elsewhere sub_82362870, from the fighter in *0x83577438. Each of the three 12-byte entries
// holds the text key, ?, and the strength number 0..41; 0 is "Dummy Strength". Measured: mons 21, 12, 9 (FORÇA DE
// NOCAUTE, HABILIDADE DE FINALIZAÇÃO, COTOVELOS PERIGOSOS); ids 1300+ are the game's own records, not created fighters.
std::vector<uint32_t> Strengths(const PPCContext& ctx, uint8_t* base, uint32_t id, uint32_t mode) {
  const uint32_t out = ufc_reborn_caf_card::pool + ufc_reborn_caf_card::kScratch;
  for (uint32_t o = 0; o < 48; o += 4) REX_STORE_U32(out + o, 0);
  PPCContext call = ctx;
  sub_8235E210(call, base);
  const uint32_t manager = call.r3.u32;
  if (!manager) return {};
  call = ctx;
  call.r3.u64 = manager;
  call.r4.u64 = id;
  call.r5.u64 = out;
  call.r6.u64 = mode;
  sub_8235E220(call, base);
  std::vector<uint32_t> ids;
  for (uint32_t o = 8; o <= 32; o += 12) {
    const uint32_t n = REX_LOAD_U32(out + o);
    if (n > 0 && n < std::size(ufc_reborn_caf_card_data::kStrengths)) ids.push_back(n);
  }
  return ids;
}

size_t LanguageColumn();

// History methods (ufc_reborn_caf_card.h): 5 is a submission (two Career fights lost "Vencedor por finalização",
// 11/12/2026); 1 and 2 never end at 5:00, so they are the knockouts and technical knockouts; 7 is a decision.
constexpr std::initializer_list<uint8_t> kKnockouts = {1, 2}, kSubmissions = {5};

// The fight facts, written like the Reborn's own ("5 Vitórias por Nocaute"): singular and plural, EN PT ES FR IT DE.
struct Fact {
  const char16_t* one;
  const char16_t* many;
};
constexpr Fact kFactKnockouts[6] = {{u"Win by Knockout", u"Wins by Knockout"},
                                    {u"Vitória por Nocaute", u"Vitórias por Nocaute"},
                                    {u"Victoria por Nocaut", u"Victorias por Nocaut"},
                                    {u"Victoire par KO", u"Victoires par KO"},
                                    {u"Vittoria per KO", u"Vittorie per KO"},
                                    {u"Sieg durch K.O.", u"Siege durch K.O."}};
constexpr Fact kFactSubmissions[6] = {{u"Win by Submission", u"Wins by Submission"},
                                      {u"Vitória por Finalização", u"Vitórias por Finalização"},
                                      {u"Victoria por Sumisión", u"Victorias por Sumisión"},
                                      {u"Victoire par Soumission", u"Victoires par Soumission"},
                                      {u"Vittoria per Sottomissione", u"Vittorie per Sottomissione"},
                                      {u"Sieg durch Aufgabe", u"Siege durch Aufgabe"}};
constexpr Fact kFactFirstRound[6] = {{u"First-Round Win", u"First-Round Wins"},
                                     {u"Vitória no Primeiro Round", u"Vitórias no Primeiro Round"},
                                     {u"Victoria en el Primer Asalto", u"Victorias en el Primer Asalto"},
                                     {u"Victoire au Premier Round", u"Victoires au Premier Round"},
                                     {u"Vittoria al Primo Round", u"Vittorie al Primo Round"},
                                     {u"Sieg in der ersten Runde", u"Siege in der ersten Runde"}};
constexpr Fact kFactDecisions[6] = {{u"Win by Decision", u"Wins by Decision"},
                                    {u"Vitória por Decisão", u"Vitórias por Decisão"},
                                    {u"Victoria por Decisión", u"Victorias por Decisión"},
                                    {u"Victoire aux Points", u"Victoires aux Points"},
                                    {u"Vittoria ai Punti", u"Vittorie ai Punti"},
                                    {u"Punktsieg", u"Punktsiege"}};

std::u16string Counted(uint32_t n, const Fact (&fact)[6]) {
  std::u16string text;
  for (char c : std::to_string(n)) text += char16_t(c);
  return text + u' ' + (n == 1 ? fact[LanguageColumn()].one : fact[LanguageColumn()].many);
}

// The fighter's titles, the most important first (the user's rule, 11/12/2026: a title shows only once the fighter
// has really won it, and a more important one, won later, takes its place). The top fact becomes the title, as in the
// Reborn's Exhibition card. Where the save keeps the titles is not known yet (no save with a title to compare), so
// CareerTitle returns kNone until it is found: compare a save backup from before and after the fight that wins one.
enum class Title { kNone, kHallOfFame, kLegend, kThreeDivisions, kTwoDivisions, kChampion, kPride, kInterim, kFormer, kWfa };
constexpr const char16_t* kTitles[][6] = {
    {},
    {u"UFC Hall of Fame", u"Hall da Fama do UFC", u"Salón de la Fama de UFC", u"Temple de la renommée de l'UFC",
     u"Hall of Fame UFC", u"UFC Hall of Fame"},
    {u"Legend", u"Lenda", u"Leyenda", u"Légende", u"Leggenda", u"Legende"},
    {u"Three-Division Champion", u"Campeão de Três Categorias", u"Campeón de Tres Divisiones",
     u"Champion dans Trois Catégories", u"Campione in Tre Categorie", u"Champion in drei Gewichtsklassen"},
    {u"Two-Division Champion", u"Campeão de Duas Categorias", u"Campeón de Dos Divisiones",
     u"Champion dans Deux Catégories", u"Campione in Due Categorie", u"Champion in zwei Gewichtsklassen"},
    {u"UFC Champion", u"Campeão do UFC", u"Campeón de UFC", u"Champion de l'UFC", u"Campione UFC", u"UFC-Champion"},
    {u"PRIDE Grand Prix Champion", u"Campeão do GP do PRIDE", u"Campeón del GP de PRIDE",
     u"Champion du GP PRIDE", u"Campione del GP PRIDE", u"PRIDE-Grand-Prix-Champion"},
    {u"Interim UFC Champion", u"Campeão Interino do UFC", u"Campeón Interino de UFC", u"Champion intérimaire de l'UFC",
     u"Campione ad interim UFC", u"Interims-Champion der UFC"},
    {u"Former UFC Champion", u"Ex-Campeão do UFC", u"Excampeón de UFC", u"Ancien champion de l'UFC",
     u"Ex campione UFC", u"Ehemaliger UFC-Champion"},
    {u"WFA Champion", u"Campeão do WFA", u"Campeón de la WFA", u"Champion de la WFA", u"Campione WFA",
     u"WFA-Champion"}};

Title CareerTitle(const ufc_reborn_caf_card::Record& r) {
  if (r.ufc_divisions >= 3) return Title::kThreeDivisions;
  if (r.ufc_divisions == 2) return Title::kTwoDivisions;
  if (r.ufc_champion) return Title::kChampion;
  if (r.pride_gp_champion) return Title::kPride;
  if (r.ever_ufc_champion) return Title::kFormer;
  if (r.wfa_champion) return Title::kWfa;
  return Title::kNone;
}

// The fight record of a created fighter, read again only when its CAFPRM.DAT changes (after each Career fight).
ufc_reborn_caf_card::Record CareerRecord(const std::filesystem::path& file) {
  static std::map<std::filesystem::path, std::pair<std::filesystem::file_time_type, ufc_reborn_caf_card::Record>> cache;
  if (file.empty()) return {};
  std::error_code ec;
  const auto time = std::filesystem::last_write_time(file, ec);
  if (ec) return {};
  auto& entry = cache[file];
  if (entry.first != time) entry = {time, ufc_reborn_caf_card::History(file, kKnockouts, kSubmissions)};
  return entry.second;
}

// The record's three facts (pointers at +20, +24, +28; texts after the place): the fighter's wins by knockout, by
// submission, in the first round and by decision, as many as it has (a count of 0 is left out), then its strengths.
void Facts(const PPCContext& ctx, uint8_t* base, uint32_t record, const std::u16string& name,
           const std::filesystem::path& prm) {
  namespace card = ufc_reborn_caf_card;
  const card::Record r = CareerRecord(prm);
  std::vector<std::u16string> facts;
  if (const Title title = CareerTitle(r); title != Title::kNone)
    facts.push_back(kTitles[size_t(title)][LanguageColumn()]);
  if (r.knockouts) facts.push_back(Counted(r.knockouts, kFactKnockouts));
  if (r.submissions && facts.size() < 3) facts.push_back(Counted(r.submissions, kFactSubmissions));
  if (r.first_round && facts.size() < 3) facts.push_back(Counted(r.first_round, kFactFirstRound));
  if (r.decisions && facts.size() < 3) facts.push_back(Counted(r.decisions, kFactDecisions));
  if (facts.size() < 3)
    for (uint32_t n : Strengths(ctx, base, card::kCafBaseId, 0))
      if (facts.size() < 3) facts.push_back(ufc_reborn_caf_card_data::kStrengths[n][LanguageColumn()]);
  for (uint32_t i = 0; i < 3; ++i) {
    uint32_t text = 0;
    if (i < facts.size()) {
      text = record + card::kFacts + i * card::kFact;
      Store16(base, text, facts[i], card::kFact / 2);
    }
    REX_STORE_U32(record + 20 + i * 4, text);
  }
  if (g_logged.insert(card::NameHash(name) ^ 0x5A5A5A5Au).second)
    REXLOG_INFO("[ufc-reborn-caf-card] facts for \"{}\": title={} wins={} ko={} sub={} r1={} dec={} history={}",
                Ascii(name), int(CareerTitle(r)), r.wins, r.knockouts, r.submissions, r.first_round, r.decisions,
                prm.string());
}

// The column of kStrengths for the game's language (--user_language: EN 1, PT 9, ES 5, FR 4, IT 6, DE 3).
size_t LanguageColumn() {
  static const size_t column = [] {
    static constexpr int kIds[] = {1, 9, 5, 4, 6, 3};
    int id = 1;
    try {
      id = std::stoi(rex::cvar::GetFlagByName("user_language"));
    } catch (...) {
    }
    for (size_t i = 0; i < std::size(kIds); ++i)
      if (kIds[i] == id) return i;
    return size_t(0);
  }();
  return column;
}

// Rewrites the pool from the CAF lists: one slot per created fighter.
void Load(const PPCContext& ctx, uint8_t* base) {
  namespace card = ufc_reborn_caf_card;
  g_records.clear();
  g_careers.clear();
  uint32_t slot = 0;
  for (const auto& caf : card::Read()) {
    if (slot == card::kEntries) break;
    const uint32_t at = card::pool + slot++ * card::kSlot, hash = card::NameHash(caf.name);
    const std::u16string place = Place(ctx, base, caf);
    Store16(base, at + card::kName, caf.name, card::kText);
    Store16(base, at + card::kPlace, place, card::kText);
    REX_STORE_U32(at + 0, hash);
    REX_STORE_U32(at + 4, at + card::kName);
    REX_STORE_U32(at + 8, caf.flag);
    REX_STORE_U32(at + 12, place.empty() ? 0u : at + card::kPlace);
    for (uint32_t o = 16; o < 32; o += 4) REX_STORE_U32(at + o, 0);
    // When two CAFs share the same display name, prefer the one whose CAFPRM.DAT was saved most recently.
    bool keep_new = true;
    if (auto prev = g_careers.find(hash); prev != g_careers.end() && !prev->second.empty() && !caf.prm.empty()) {
      std::error_code e1, e2;
      const auto t_prev = std::filesystem::last_write_time(prev->second, e1);
      const auto t_new = std::filesystem::last_write_time(caf.prm, e2);
      if (!e1 && !e2 && t_new < t_prev) keep_new = false;
    }
    if (keep_new) {
      g_records[hash] = at;
      g_careers[hash] = caf.prm;
    }
    REXLOG_INFO("[ufc-reborn-caf-card] \"{}\" hometown={:08X} place=\"{}\" flag={}", Ascii(caf.name), caf.town,
                Ascii(place), caf.flag);
  }
  REXLOG_INFO("[ufc-reborn-caf-card] created fighters={}", g_records.size());
}
}  // namespace

REX_HOOK_RAW(sub_83673000) {
  const uint32_t text = ctx.r10.u32;  // the displayed name (UTF-16BE), read again only on a miss
  const PPCContext entry = ctx;
  __imp__sub_83673000(ctx, base);
  if (ctx.r11.u32 || !text || !ufc_reborn_caf_card::pool || !REXCVAR_GET(ufc_reborn_caf_card)) return;
  std::u16string name;
  for (uint32_t i = 0; i < 64; ++i) {
    const uint16_t c = REX_LOAD_U16(text + 2 * i);
    if (!c) break;
    name += char16_t(c);
  }
  const uint32_t hash = ufc_reborn_caf_card::NameHash(name);
  std::lock_guard<std::mutex> lock(g_lock);
  auto it = g_records.find(hash);
  if (it == g_records.end() && std::chrono::steady_clock::now() - g_checked > std::chrono::seconds(2)) {
    g_checked = std::chrono::steady_clock::now();
    if (const uint64_t s = ufc_reborn_caf_card::Signature(); s != g_signature) {
      g_signature = s;
      Load(entry, base);  // the first lookup, or a fighter created or edited during this session
      it = g_records.find(hash);
    }
  }
  if (it != g_records.end()) {
    Facts(entry, base, it->second, name, g_careers[hash]);
    ctx.r11.u32 = it->second;
    if (g_logged.insert(hash).second) REXLOG_INFO("[ufc-reborn-caf-card] record for \"{}\"", Ascii(name));
  } else if (g_logged.insert(hash).second) {
    REXLOG_INFO("[ufc-reborn-caf-card] no record for \"{}\" hash={:08X}", Ascii(name), hash);
  }
}
