#pragma once
// Reborn pre-fight facts in Portuguese ("17 Wins By Submission", "UFC Debut: ...", shown for a moment before the
// tale of the tape). They are built into the Reborn executable: a table of 32-byte records (one per fighter: id,
// name, -, country, @handle, 3 facts) pointing to UTF-16 strings. The translated strings are longer than the English
// ones, so they are written to a block of their own and the table points to them; the English strings stay as they are.
// Any fact without a translation keeps its English text.
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

REXCVAR_DEFINE_BOOL(ufc_reborn_facts_localization, true, "UFC",
                    "Portuguese: translate Reborn's pre-fight facts (wins, UFC debut, fighting style, titles)");

namespace ufc_reborn_facts {
constexpr uint32_t kTable = 0x836E0010u, kTableEnd = 0x836E4590u, kRecord = 32, kFirstFact = 20;
constexpr uint32_t kTextBegin = 0x836E4590u, kTextEnd = 0x836F2000u, kMaxText = 64;

// English text -> Portuguese (UTF-16), or empty when it is not a known fact.
inline std::u16string Translate(const std::string& s) {
  int n = 0, day = 0, year = 0, used = 0;
  char word[32] = {}, number[8] = {};
  const auto wide = [](const std::string& ascii) { return std::u16string(ascii.begin(), ascii.end()); };
  const auto all = [&] { return used == int(s.size()); };
  const std::u16string wins = u" Vit\u00F3ria";
  if (used = 0, std::sscanf(s.c_str(), "%d Win%*[s] By %31[A-Za-z]%n", &n, word, &used) == 2 ||
                    (used = 0, std::sscanf(s.c_str(), "%d Win By %31[A-Za-z]%n", &n, word, &used)) == 2) {
    if (!all()) return {};
    const std::string how = word;
    const std::u16string count = wide(std::to_string(n)) + wins + (n == 1 ? u"" : u"s") + u" por ";
    if (how == "Knockout") return count + u"Nocaute";
    if (how == "Submission") return count + u"Finaliza\u00E7\u00E3o";
    return {};
  }
  if (used = 0, std::sscanf(s.c_str(), "%d First Round Finishes%n", &n, &used) == 1 && all())
    return wide(std::to_string(n)) + wins + (n == 1 ? u"" : u"s") + u" no Primeiro Round";
  if (used = 0, std::sscanf(s.c_str(), "Professional Since %d%n", &year, &used) == 1 && all())
    return u"Profissional desde " + wide(std::to_string(year));
  if (used = 0, std::sscanf(s.c_str(), "UFC Debut: %3[A-Za-z]. %d, %d%n", word, &day, &year, &used) == 3 && all()) {
    static const char* const months = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* at = std::strstr(months, word);
    if (!at || (at - months) % 3) return {};
    char date[16];
    std::snprintf(date, sizeof(date), "%02d/%02d/%04d", day, int(at - months) / 3 + 1, year);
    return u"Estreia no UFC: " + wide(date);
  }
  if (used = 0, std::sscanf(s.c_str(), "Won UFC %31[A-Za-z] Title\nAt UFC %7[0-9]%n", word, number, &used) == 2 && all()) {
    static const std::map<std::string, std::u16string> divisions{
        {"Flyweight", u"dos Moscas"},   {"Bantamweight", u"dos Galos"},         {"Featherweight", u"dos Penas"},
        {"Lightweight", u"dos Leves"},  {"Welterweight", u"dos Meio-M\u00E9dios"}, {"Middleweight", u"dos M\u00E9dios"},
        {"Heavyweight", u"dos Pesados"}, {"Bmf", u"BMF"}};
    const auto it = divisions.find(word);
    if (it == divisions.end()) return {};
    return u"Cintur\u00E3o " + it->second + u" do UFC\nConquistado no UFC " + wide(number);
  }
  static const std::map<std::string, std::u16string> fixed{
      {"Brazilian Jiu-Jitsu Black Belt", u"Faixa-Preta de Jiu-Jitsu"},
      {"Fighting Style: Jiu-Jitsu", u"Estilo de Luta: Jiu-Jitsu"},
      {"Fighting Style: Boxing", u"Estilo de Luta: Boxe"},
      {"Fighting Style: Grappler", u"Estilo de Luta: Grappling"},
      {"Fighting Style: Freestyle", u"Estilo de Luta: Livre"},
      {"Fighting Style: Muay Thai", u"Estilo de Luta: Muay Thai"},
      {"Fighting Style: Karate", u"Estilo de Luta: Carat\u00EA"}};
  const auto it = fixed.find(s);
  return it == fixed.end() ? std::u16string{} : it->second;
}

inline void Localize(rex::Runtime* runtime, int language) {
  if (language != 1 || !REXCVAR_GET(ufc_reborn_facts_localization)) return;
  auto* memory = runtime->memory();
  auto* base = memory->virtual_membase();
  const auto word = [&](uint32_t a) {
    return uint32_t(base[a]) << 24 | uint32_t(base[a + 1]) << 16 | uint32_t(base[a + 2]) << 8 | base[a + 3];
  };
  std::map<uint32_t, uint32_t> moved;                     // English string -> offset of its translation
  std::vector<std::pair<uint32_t, uint32_t>> pointers;    // table field -> offset
  std::string block;
  unsigned kept = 0;
  for (uint32_t record = kTable; record + kRecord <= kTableEnd; record += kRecord) {
    for (uint32_t field = record + kFirstFact; field < record + kRecord; field += 4) {
      const uint32_t text = word(field);
      if (text < kTextBegin || text + 2 * kMaxText > kTextEnd || text & 1) continue;
      auto it = moved.find(text);
      if (it == moved.end()) {
        std::string ascii;
        for (uint32_t a = text; ascii.size() < kMaxText && (base[a] || base[a + 1]); a += 2)
          ascii += base[a] ? '?' : char(base[a + 1]);
        const auto target = Translate(ascii);
        if (target.empty()) {
          ++kept;
          continue;
        }
        it = moved.emplace(text, uint32_t(block.size())).first;
        for (const char16_t c : target) block += {char(c >> 8), char(c & 0xFF)};
        block.append(block.size() % 4 ? 2 : 4, '\0');
      }
      pointers.emplace_back(field, it->second);
    }
  }
  if (pointers.empty()) {
    REXLOG_WARN("[ufc-reborn-facts] localized=false reason=unrecognized_table");
    return;
  }
  const uint32_t strings = memory->SystemHeapAlloc(uint32_t(block.size()));
  auto* heap = memory->LookupHeap(kTable);
  uint32_t previous = 0;
  if (!strings || !heap ||
      !heap->Protect(kTable, kTableEnd - kTable, rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite,
                     &previous)) {
    REXLOG_ERROR("[ufc-reborn-facts] localized=false reason=memory");
    return;
  }
  std::memcpy(base + strings, block.data(), block.size());
  for (const auto& [field, offset] : pointers) {
    const uint32_t v = strings + offset;
    const uint8_t bytes[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)};
    std::memcpy(base + field, bytes, 4);
  }
  heap->Protect(kTable, kTableEnd - kTable, previous);
  REXLOG_INFO("[ufc-reborn-facts] localized=true texts={} fields={} kept={}", moved.size(), pointers.size(), kept);
}
}  // namespace ufc_reborn_facts
