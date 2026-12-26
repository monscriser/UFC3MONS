#pragma once
#include "ufc_library.h"
#include <set>
#include <string_view>
#include "ufc_reborn_pt_overrides.h"
#include "ufc_reborn12_pt.h"
#include "ufc_pt_texts.h"
#include <unordered_map>
namespace ufc {
inline constexpr const char* LanguageCodes[]={"EN","PT","ES","FR","IT","DE"};
inline constexpr uint32_t LanguageIds[]={1,9,5,4,6,3};
namespace ytx {
struct Text {uint32_t id;std::string bytes;bool operator==(const Text&)const=default;};
struct Group{uint32_t id;std::vector<Text> strings;bool operator==(const Group&)const=default;};
inline uint32_t Get(const std::string& data,size_t p){if(p+4>data.size())throw std::runtime_error("Tabela de idioma incompleta.");return uint32_t(uint8_t(data[p]))<<24|uint32_t(uint8_t(data[p+1]))<<16|uint32_t(uint8_t(data[p+2]))<<8|uint8_t(data[p+3]);}
inline void Put(std::string& data,size_t p,uint32_t value){if(p+4>data.size())data.resize(p+4);for(int i=0;i<4;++i)data[p+i]=char(value>>(24-8*i));}
inline void Pad(std::string& data){while(data.size()%4)data+='\0';}
inline std::vector<Group> Parse(const std::string& file){
 if(file.size()<48||file.size()>8*1024*1024||file.substr(0,4)!="DUMY"||file.substr(24,4)!="POF0")throw std::runtime_error("Formato YTX de idioma nao reconhecido.");
 auto data=file.substr(32,Get(file,28));auto count=Get(data,0),directory=Get(data,4);if(!count||count>256||directory+size_t(count)*12>data.size())throw std::runtime_error("Diretorio YTX invalido.");
 std::vector<Group> groups;std::set<uint32_t> ids;
 for(uint32_t i=0;i<count;++i){auto p=directory+i*12;Group group{Get(data,p),{}};auto n=Get(data,p+4),off=Get(data,p+8);if(n>100000||off+size_t(n)*8>data.size()||!ids.insert(group.id).second)throw std::runtime_error("Grupo YTX invalido.");std::set<uint32_t> keys;
  for(uint32_t j=0;j<n;++j){auto at=off+j*8,id=Get(data,at),begin=Get(data,at+4);size_t end=begin;if(begin%2)throw std::runtime_error("Texto YTX desalinhado.");while(end+2<=data.size()&&data.substr(end,2)!=std::string(2,0))end+=2;if(end+2>data.size()||!keys.insert(id).second)throw std::runtime_error("Texto YTX invalido.");group.strings.push_back({id,data.substr(begin,end-begin)});}
  groups.push_back(std::move(group));
 }return groups;
}
inline std::string Serialize(const std::vector<Group>& groups){
 std::string data(8+groups.size()*12,0);std::vector<uint32_t> pointers{4};Put(data,0,uint32_t(groups.size()));Put(data,4,8);
 struct Slot{uint32_t at;const std::string* text;};std::vector<Slot> slots;
 for(size_t i=0;i<groups.size();++i){auto p=uint32_t(8+i*12);Put(data,p,groups[i].id);Put(data,p+4,uint32_t(groups[i].strings.size()));Put(data,p+8,uint32_t(data.size()));pointers.push_back(p+8);
  for(auto& text:groups[i].strings){auto at=uint32_t(data.size());data.resize(at+8);Put(data,at,text.id);slots.push_back({at+4,&text.bytes});pointers.push_back(at+4);}
 }
 for(auto& slot:slots){Pad(data);Put(data,slot.at,uint32_t(data.size()));data+=*slot.text;data.append(2,0);}Pad(data);
 std::sort(pointers.begin(),pointers.end());std::string relocation;uint32_t last=0;for(auto p:pointers){auto delta=(p-last)/4;if(delta<64)relocation+=char(0x40|delta);else if(delta<16384){relocation+=char(0x80|(delta>>8));relocation+=char(delta);}else{relocation+=char(0xc0|(delta>>24));relocation+=char(delta>>16);relocation+=char(delta>>8);relocation+=char(delta);}last=p;}Pad(relocation);
 std::string out="DUMY";out.resize(24,0);Put(out,4,16);out+="POF0";Put(out,28,uint32_t(data.size()));out+=data;auto p=out.size();out+="POF0";Put(out,p+4,uint32_t(relocation.size()));out+=relocation;return out;
}
inline std::string Utf16(const char16_t* text){std::string bytes;for(;*text;++text){bytes+=char(*text>>8);bytes+=char(*text&255);}return bytes;}
inline void LocalizePortuguesePauseMenu(std::vector<Group>& groups) {
 const auto group = std::find_if(groups.begin(), groups.end(), [](const Group& value) {
  return value.id == 0x617715D0u;
 });
 if (group == groups.end()) return;
 const auto previous = Utf16(u"MENU PAUSE");
 const auto translated = Utf16(u"MENU DE PAUSA");
 for (auto& text : group->strings) {
  if ((text.id == 0x76384BAAu || text.id == 0x643CAC42u) && text.bytes == previous)
   text.bytes = translated;
 }
}
// "PRIDE" "referee": first and last name of character 507 (Nf0507, Nl0507), used by nobody else.
inline void LocalizePortuguesePrideReferee(std::vector<Group>& groups) {
 struct Label { uint32_t key; const char16_t* text; };
 static constexpr Label referee[] = {{0xA3ED092F, u"Árbitro do"}, {0x650917D5, u"PRIDE"}};
 const auto group = std::find_if(groups.begin(), groups.end(), [](const Group& value) { return value.id == 0x050C5D71u; });
 if (group == groups.end()) return;
 for (const auto& [key, text] : referee) {
  const auto value = std::find_if(group->strings.begin(), group->strings.end(),
                                  [key = key](const Text& entry) { return entry.id == key; });
  if (value != group->strings.end()) value->bytes = Utf16(text);
 }
}
inline void LocalizePortugueseUfcRefereeLabel(std::vector<Group>& groups) {
 const auto group = std::find_if(groups.begin(), groups.end(), [](const Group& value) {
  return value.id == 0x687720ACu;
 });
 if (group == groups.end()) return;
 const auto previous = Utf16(u"REFEREE");
 const auto translated = Utf16(u"ÁRBITRO");
 for (auto& text : group->strings) {
  if (text.id == 0x385F9965u && text.bytes == previous) text.bytes = translated;
 }
}
// Rog Ally test, 10/12/2026: the pre-fight presentation also showed "BORN" under each fighter's city (generic.ytx,
// career.ytx), read from the English table in Reborn's Portuguese session. The game's own Portuguese tables say
// "ORIGEM" for these same keys. The "Referee" under the referee's name is a texture (ufc_pt_referee.h); on_contents.ytx's
// "Referee", patched here at first, is a highlight reel search tag (an EN table with it renamed left the card as it was).
inline void LocalizePortugueseEnglishPresentation(std::vector<Group>& groups, std::string_view file) {
 struct Label { uint32_t group, key; const char16_t* previous; const char16_t* value; };
 static constexpr Label labels[] = {
   {0x687720ACu, 0x375F97F5u, u"BORN", u"ORIGEM"}, {0x687720ACu, 0x3B61DC91u, u"BORN: ", u"ORIGEM: "},
   {0x6C772767u, 0x5779E00Au, u"BORN", u"ORIGEM"},
   {0x5A770ADDu, 0xF1520108u, u"OPEN CLASS", u"PESO ABERTO"},
   {0x687720ACu, 0x355F94AFu, u"HEAVYWEIGHT BOUT", u"LUTA PESO-PESADO"},
   {0x687720ACu, 0x355F94ACu, u"LIGHT HEAVYWEIGHT BOUT", u"LUTA PESO-MEIO-PESADO"},
   {0x687720ACu, 0x355F94ADu, u"MIDDLEWEIGHT BOUT", u"LUTA PESO-MÉDIO"},
   {0x687720ACu, 0x355F94AAu, u"WELTERWEIGHT BOUT", u"LUTA PESO-MEIO-MÉDIO"},
   {0x687720ACu, 0x355F94ABu, u"LIGHTWEIGHT BOUT", u"LUTA PESO-LEVE"},
   {0x687720ACu, 0x6775747Cu, u"HEAVYWEIGHT BOUT", u"LUTA PESO-PESADO"},
   {0x687720ACu, 0x6775747Du, u"LIGHT HEAVYWEIGHT BOUT", u"LUTA PESO-MEIO-PESADO"},
   {0x687720ACu, 0x6775747Eu, u"MIDDLEWEIGHT BOUT", u"LUTA PESO-MÉDIO"},
   {0x687720ACu, 0x6775747Fu, u"WELTERWEIGHT BOUT", u"LUTA PESO-MEIO-MÉDIO"},
   {0x687720ACu, 0x67757478u, u"LIGHTWEIGHT BOUT", u"LUTA PESO-LEVE"},
   {0x687720ACu, 0x687575EFu, u"HEAVYWEIGHT BOUT", u"LUTA PESO-PESADO"},
   {0x687720ACu, 0x687575EEu, u"LIGHT HEAVYWEIGHT BOUT", u"LUTA PESO-MEIO-PESADO"},
   {0x6C772767u, 0x5A79E4C5u, u"BANTAMWEIGHT BOUT", u"LUTA PESO-GALO"},
   {0x6C772767u, 0x5A79E4C6u, u"FEATHERWEIGHT BOUT", u"LUTA PESO-PENA"},
   {0x6C772767u, 0x5A79E4C7u, u"LIGHTWEIGHT BOUT", u"LUTA PESO-LEVE"},
   {0x6C772767u, 0x5A79E4C0u, u"WELTERWEIGHT BOUT", u"LUTA PESO-MEIO-MÉDIO"},
   {0x6C772767u, 0x5A79E4C1u, u"MIDDLEWEIGHT BOUT", u"LUTA PESO-MÉDIO"},
   {0x6C772767u, 0x5A79E4C2u, u"LIGHT HEAVYWEIGHT BOUT", u"LUTA PESO-MEIO-PESADO"},
   {0x6C772767u, 0x5A79E4C3u, u"HEAVYWEIGHT BOUT", u"LUTA PESO-PESADO"},
   {0x050C5D78u, 0x6796EB98u, u"REFEREE STOP", u"INTERRUPÇÃO DO ÁRBITRO"},
   {0x050C5D78u, 0xD25DA4DBu, u"SELECT VENUE & REFEREE ", u"SELECIONAR LOCAL E ÁRBITRO"},
   {0x617715D0u, 0x723A83D5u, u"REFEREE & VENUE SELECT", u"ÁRBITRO & SELEÇÃO DO LOCAL"},
   {0x69772238u, 0x1857E778u, u"SELECT REFEREE", u"SELECIONAR ÁRBITRO"},
 };
 static constexpr Label career[] = {{0x6E772A59u, 0x062258D1u, u"BORN", u"ORIGEM"}};
 const auto apply = [&groups](const auto& entries) {
  for (const auto& [id, key, previous, value] : entries) {
   const auto group = std::find_if(groups.begin(), groups.end(), [id = id](const Group& g) { return g.id == id; });
   if (group == groups.end()) continue;
   for (auto& text : group->strings)
    if (text.id == key && text.bytes == Utf16(previous)) text.bytes = Utf16(value);
  }
 };
 if (file == "generic.ytx") apply(labels);
 if (file == "career.ytx") apply(career);
}
// PRIDE fight card, ring rules, round panel and result. The stock Portuguese table left this whole block in English.
inline void LocalizePortuguesePride(std::vector<Group>& groups) {
 struct Label { uint32_t key; const char16_t* text; };
 static constexpr Label labels[] = {
   {0x305F8C8C, u"IDADE:"}, {0x305F8C8B, u"ALTURA:"}, {0x305F8C89, u"PESO:"}, {0x305F8C87, u"PAÍS:"},
   {0x305F8C86, u"CARTEL PRIDE:"}, {0x3D61DFFD, u"CARTEL MMA:"}, {0x3D61DFFC, u"CARTEL RANQUEADO:"},
   {0x3D61DFFF, u"KO:"}, {0x3D61DFFE, u"FINALIZAÇÃO:"}, {0x3D61DFF9, u"TKO:"},
   // "RULES" "OF" / "THE" "RING": the two middle words are small and stacked, so they stay blank.
   {0x3D61DFF8, u"REGRAS"}, {0x3D61DFFA, u" "}, {0x3D61DFF5, u" "}, {0x3D61DFFB, u"OFICIAIS"},
   {0x3D61DFF4, u"1º round: 10 min / 2º e 3º rounds: 5 min"},
   {0x3C61DE0A, u"VITÓRIA POR FINALIZAÇÃO, KO, TKO OU DECISÃO"},
   {0x3C61DE0B, u"Ataques aos olhos, à coluna e à virilha são proibidos"},
   {0x3C61DE0F, u"Falta:"},  // "Last" + minutes + "min"
   {0x3C61DE0D, u"VENCEDOR"}, {0x3C61DE02, u"POR"},
   {0x3B61DC93, u"FINALIZAÇÃO"}, {0x3B61DC92, u"DECISÃO"}, {0x905FBB3C, u"Novo recorde"},
 };
 const auto apply = [&groups](uint32_t id, const auto& entries) {
  const auto group = std::find_if(groups.begin(), groups.end(), [id](const Group& value) { return value.id == id; });
  if (group == groups.end()) return;
  for (const auto& [key, text] : entries) {
   const auto value = std::find_if(group->strings.begin(), group->strings.end(),
                                   [key = key](const Text& entry) { return entry.id == key; });
   if (value != group->strings.end()) value->bytes = Utf16(text);
  }
 };
 apply(0x687720ACu, labels);
 LocalizePortuguesePrideReferee(groups);
}
inline bool HasPortugueseExhibitionLabels(std::string_view file) {
 return file == "generic.ytx" || file == "exhibition.ytx";
}
inline void LocalizePortugueseExhibitionLabels(std::vector<Group>& groups, std::string_view file) {
 if (!HasPortugueseExhibitionLabels(file)) return;
 constexpr const char16_t* help =
     u"Use o direcional para escolher um canto. O jogo controla o canto vazio.";
 struct Label { uint32_t group, key; const char16_t* value; };
 const Label exhibition[] = {
   {0x5D770F19, 0x1319B405, help},
   {0x6C772776, 0x12AB7F8C, u"SELECIONE O CANTO"},
   {0x6C772776, 0x12AB7F8D, u"CANTO VERMELHO"},
   {0x6C772776, 0x12AB7F8A, u"CANTO AZUL"},
 };
 const Label generic[] = {
   {0x5D770F19, 0x5838E4EE, help},
   {0x050C5D78, 0xAF40DABD, u"SELECIONE O CANTO"},
   {0x050C5D78, 0xAF40DABF, u"CANTO VERMELHO"},
   {0x050C5D78, 0xAF40DABC, u"CANTO AZUL"},
 };
 for (const auto& [group, key, value] : file == "exhibition.ytx" ? exhibition : generic) {
  auto g = std::find_if(groups.begin(), groups.end(), [group](const Group& item) { return item.id == group; });
  if (g == groups.end()) continue;
  auto t = std::find_if(g->strings.begin(), g->strings.end(), [key](const Text& item) { return item.id == key; });
  if (t != g->strings.end()) t->bytes = Utf16(value);
 }
}

// These stock PT tables contain weight-class names and have no other overrides.
inline constexpr const char* PortugueseWeightClassTables[] = {
 "caf.ytx", "event.ytx", "on_camp.ytx", "practice.ytx", "system.ytx", "tournament.ytx",
};

inline bool IsPortugueseWeightClassTable(std::string_view file) {
 for (const auto* name : PortugueseWeightClassTables)
  if (file == name) return true;
 return file == "exhibition.ytx" || file == "on_comm.ytx" || file == "on_exhi.ytx";
}

inline void LocalizePortugueseWeightClasses(std::vector<Group>& groups) {
 constexpr std::u16string_view labels[] = {
  u"peso-mosca", u"peso-galo", u"peso-pena", u"peso-leve", u"peso-meio-médio",
  u"peso-médio", u"peso-meio-pesado", u"peso-pesado",
 };
 const auto fold = [](char16_t c) -> char16_t {
  if (c == u'É' || c == u'é') return u'e';
  if (c >= u'A' && c <= u'Z') return c + (u'a' - u'A');
  return c;
 };
 const auto is_word = [&](char16_t c) {
  return (fold(c) >= u'a' && fold(c) <= u'z') ||
         (c >= u'0' && c <= u'9') || (c >= 0x00C0 && c <= 0x02AF);
 };
 for (auto& group : groups) for (auto& entry : group.strings) {
  auto& bytes = entry.bytes;
  const auto read = [&](size_t offset) -> char16_t {
   return uint16_t(uint8_t(bytes[offset])) << 8 | uint8_t(bytes[offset + 1]);
  };
  for (size_t offset = 0; offset + 10 <= bytes.size(); offset += 2) {
   if ((offset >= 2 && is_word(read(offset - 2))) ||
       fold(read(offset)) != u'p' || fold(read(offset + 2)) != u'e' ||
       fold(read(offset + 4)) != u's' || fold(read(offset + 6)) != u'o') continue;
   for (const auto name : labels) {
    const size_t end = offset + name.size() * 2;
    if (end > bytes.size() || (end < bytes.size() && is_word(read(end)))) continue;
    size_t index = 4;
    for (; index < name.size(); ++index) {
     const auto c = fold(read(offset + index * 2));
     if (name[index] == u'-' ? c != u' ' && c != u'-' : c != fold(name[index])) break;
    }
    if (index != name.size()) continue;
    // Keep the capitalization of each source character and edit only hyphens and acute accents.
    for (index = 4; index < name.size(); ++index) {
     if (name[index] != u'-' && name[index] != u'é') continue;
     const size_t pos = offset + index * 2;
     const auto previous = read(pos);
     const char16_t corrected = name[index] == u'-' ? u'-' :
         previous == u'E' || previous == u'É' ? u'É' : u'é';
     bytes[pos] = char(corrected >> 8);
     bytes[pos + 1] = char(corrected & 255);
    }
    offset = end - 2;
    break;
   }
  }
 }
}

inline constexpr const char* PortugueseSupplementalAwardTables[] = {
 "defense.ytx", "guide.ytx", "shop.ytx", "ultimate.ytx",
};
inline bool IsPortugueseSupplementalAwardTable(std::string_view file) {
 for (const auto* name : PortugueseSupplementalAwardTables)
  if (file == name) return true;
 return false;
}
inline void ApplyPortugueseAwards(std::vector<Group>& groups, std::string_view file) {
 const bool is_career = file == "career.ytx";
 const bool has_annual_awards = is_career || file == "generic.ytx";
 if (!has_annual_awards && !IsPortugueseSupplementalAwardTable(file)) return;
 // The UFC's Portuguese name for this event bonus.
 const std::pair<std::string, std::string> bonuses[] = {
  {Utf16(u"SUBMISSÃO DA NOITE"), Utf16(u"FINALIZAÇÃO DA NOITE")},
  {Utf16(u"Submissão da Noite"), Utf16(u"Finalização da Noite")},
  {Utf16(u"submissão da noite"), Utf16(u"finalização da noite")},
 };
 for (auto& group : groups) {
  for (auto& text : group.strings) {
   for (const auto& [old_bonus, new_bonus] : bonuses) {
    size_t pos = 0;
    while ((pos = text.bytes.find(old_bonus, pos)) != std::string::npos) {
     if (pos % 2 != 0) {
      ++pos;
      continue;
     }
     text.bytes.replace(pos, old_bonus.size(), new_bonus);
     pos += new_bonus.size();
    }
   }
  }
 }
 if (!has_annual_awards) return;
 struct Award { uint32_t key; const char16_t* text; };
 static constexpr Award career[] = {
   {0xA0A7B23F, u"LUTADOR DO ANO"}, {0xD6FED939, u"LUTADOR DO ANO"},
   {0xA1A7B392, u"LUTA DO ANO"}, {0xD3FED460, u"LUTA DO ANO"},
   {0xA2A7B505, u"NOCAUTE DO ANO"}, {0xD4FED5D3, u"NOCAUTE DO ANO"},
   {0x9BA7AA00, u"FINALIZAÇÃO DO ANO"}, {0xD5FED746, u"FINALIZAÇÃO DO ANO"},
   {0x720C5B98, u"Novo favorito ao prêmio de Nocaute do Ano"},
   {0x2631EEB9, u"<#N_PLYR_LSTN> nocauteou <#N_FIGTR1_LSTN> no <#OTY_EVENT> <#OTY_EVENT_NUM> e se tornou favorito ao prêmio de Nocaute do Ano."},
 };
 static constexpr Award generic[] = {
   {0xD1CBA4F6, u"LUTA DO ANO"}, {0xD1CBA4FB, u"LUTA DO ANO"},
   {0xD1CBA4F4, u"FINALIZAÇÃO DO ANO"},
 };
 const uint32_t group_id = is_career ? 0x6E772A59u : 0x050C5D78u;
 const auto group = std::find_if(groups.begin(), groups.end(), [group_id](const Group& value) {
  return value.id == group_id;
 });
 if (group == groups.end()) return;
 auto apply = [&](const auto& awards) {
  for (const auto& [key, text] : awards) {
   auto value = std::find_if(group->strings.begin(), group->strings.end(), [key](const Text& entry) {
    return entry.id == key;
   });
   if (value != group->strings.end()) value->bytes = Utf16(text);
  }
 };
 if (is_career) apply(career);
 else apply(generic);
 // The same award also appears in headlines and news templates. Keep their
 // surrounding text and dynamic fields intact when translating its name.
 struct AwardName { const char16_t* english; const char16_t* portuguese; bool feminine = false; };
 constexpr AwardName names[] = {
   {u"KNOCKOUT OF THE YEAR", u"NOCAUTE DO ANO"},
   {u"Knockout Of The Year", u"Nocaute do Ano"},
   {u"Knockout of the Year", u"Nocaute do Ano"},
   {u"KO OF THE YEAR", u"NOCAUTE DO ANO"},
   {u"KO Of The Year", u"Nocaute do Ano"},
   {u"KO of the Year", u"Nocaute do Ano"},
   {u"FIGHTER OF THE YEAR", u"LUTADOR DO ANO"},
   {u"Fighter Of The Year", u"Lutador do Ano"},
   {u"Fighter of the Year", u"Lutador do Ano"},
   {u"FIGHT OF THE YEAR", u"LUTA DO ANO", true},
   {u"Fight Of The Year", u"Luta do Ano", true},
   {u"Fight of the Year", u"Luta do Ano", true},
   {u"SUBMISSION OF THE YEAR", u"FINALIZAÇÃO DO ANO", true},
   {u"Submission Of The Year", u"Finalização do Ano", true},
   {u"Submission of the Year", u"Finalização do Ano", true},
   {u"SUB OF THE YEAR", u"FINALIZAÇÃO DO ANO", true},
   {u"Sub Of The Year", u"Finalização do Ano", true},
   {u"Sub of the Year", u"Finalização do Ano", true},
 };
 const std::pair<std::string, std::string> agreement[] = {
   {Utf16(u"Anunciado o "), Utf16(u"Anunciada a ")},
   {Utf16(u"Decidido o "), Utf16(u"Decidida a ")},
   {Utf16(u"para "), Utf16(u"para a ")},
   {Utf16(u"Do "), Utf16(u"Da ")},
   {Utf16(u"do "), Utf16(u"da ")},
   {Utf16(u"no "), Utf16(u"na ")},
   {Utf16(u"ao "), Utf16(u"à ")},
   {Utf16(u"o "), Utf16(u"a ")},
   {Utf16(u"O "), Utf16(u"A ")},
 };
 for (const auto& [english, portuguese, feminine] : names) {
  const auto from = Utf16(english);
  const auto to = Utf16(portuguese);
  for (auto& entry : group->strings) {
   size_t pos = 0;
   while ((pos = entry.bytes.find(from, pos)) != std::string::npos) {
    if (pos % 2 != 0) {
     ++pos;
     continue;
    }
    if (feminine) {
     for (const auto& [before, after] : agreement) {
      if (pos < before.size()) continue;
      const auto start = pos - before.size();
      if (entry.bytes.compare(start, before.size(), before) != 0 ||
          (start != 0 && entry.bytes[start - 1] != ' ')) continue;
      entry.bytes.replace(start, before.size(), after);
      pos = start + after.size();
      break;
     }
    }
    entry.bytes.replace(pos, from.size(), to);
    pos += to.size();
   }
  }
 }
}
inline bool IsRosterNameGroup(uint32_t id) {
 return id == 0x050C5D71u || id == 0x3A97A3A9u;
}
inline void CopyRosterNames(const std::vector<Group>& reborn, std::vector<Group>& localized) {
 for (const auto& source : reborn) {
  if (!IsRosterNameGroup(source.id)) continue;
  auto dest = std::find_if(localized.begin(), localized.end(),
                           [&](const Group& group) { return group.id == source.id; });
  // Keep name keys, spelling, and empty entries identical to Reborn's English roster.
  if (dest == localized.end()) localized.push_back(source);
  else *dest = source;
 }
}
inline std::string MergeNames(const std::string& english,const std::string& translated,int language=1){
 auto names=Parse(english),target=Parse(translated);
 auto group=[](auto& groups,uint32_t id){return std::find_if(groups.begin(),groups.end(),[&](const Group& g){return g.id==id;});};
 auto source=group(names,0x050c5d71),dest=group(target,0x050c5d71);
 if(source==names.end()||dest==target.end()||source->strings.size()<1000)throw std::runtime_error("Tabela do elenco Reborn nao encontrada.");
 CopyRosterNames(names,target);
 auto put=[&](uint32_t gid,uint32_t key,const std::string& bytes){auto g=group(target,gid);if(g==target.end())throw std::runtime_error("Grupo de traducao ausente.");auto t=std::find_if(g->strings.begin(),g->strings.end(),[&](const Text& v){return v.id==key;});if(t==g->strings.end())g->strings.push_back({key,bytes});else t->bytes=bytes;};
 // Preserve only these proper-name edits in the mixed generic group.
 source=group(names,0x050c5d78);
 if(source!=names.end())for(uint32_t key:{0x05244A98u,0x0424492Bu,0x032447B5u,0x7629798Du,0xDE509F8Eu,0xDB509B3Cu,0xDB4E5C5Eu,0xD44E515Bu}){auto t=std::find_if(source->strings.begin(),source->strings.end(),[&](const Text& v){return v.id==key;});if(t!=source->strings.end())put(source->id,key,t->bytes);}
 // Reborn repurposes these keys: official translations describe the old actions.
 if(language>=1&&language<=5){const size_t i=size_t(language-1);
  static const char16_t* skip[]={u"PULAR SOM",u"SALTAR CANCIÓN",u"PASSER LA MUSIQUE",u"SALTA BRANO",u"LIED ÜBERSPRINGEN"};
  static const char16_t* attire[]={u"TRAJE ALT.",u"ATUENDO ALTERNATIVO",u"TENUE ALTERNATIVE",u"TENUTA ALTERNATIVA",u"ALTERNATIVE KLEIDUNG"};
  static const char16_t* id[]={u"ID ONLINE",u"ID ONLINE",u"ID EN LIGNE",u"ID ONLINE",u"ONLINE-ID"};
  static const char16_t* invite[]={u"<&L3_LS> Receber convites",u"<&L3_LS> Recibir invitaciones",u"<&L3_LS> Recevoir les invitations",u"<&L3_LS> Ricevi inviti",u"<&L3_LS> Einladungen empfangen"};
  static const char16_t* fly[]={u"PESO-MOSCA",u"PESO MOSCA",u"POIDS MOUCHES",u"PESI MOSCA",u"FLIEGENGEWICHT"};
  // BETA 1.8: the pre-fight tale of the tape labels the weight with key 0x335F914E of group 0x687720AC, which is
  // "STONE" in the English table; the official Portuguese table translated it literally as "PEDRA".
  if(language==1){
   put(0x687720AC,0x335F914E,Utf16(u"PESO"));
   put(0x687720AC,0x305F8C89,Utf16(u"PESO:"));
   ApplyPortugueseAwards(target,"generic.ytx");
   LocalizePortuguesePauseMenu(target);
   LocalizePortuguesePride(target);
   LocalizePortugueseExhibitionLabels(target,"generic.ytx");
   LocalizePortugueseWeightClasses(target);
  }
  put(0x69772238,0x00E3286E,Utf16(skip[i]));put(0x69772238,0x208BC8C7,Utf16(attire[i]));put(0x69772238,0x1A57EA5E,Utf16(id[i]));put(0x69772238,0x5AC63877,Utf16(invite[i]));put(0x5A770ADD,0xF17E0001,Utf16(fly[i]));
 }
 auto result=Serialize(target);if(Parse(result)!=target)throw std::runtime_error("Falha ao verificar os textos preservados.");return result;
}

}
// BETA 1.8.1: Reborn's own texts in the selected language. Reborn edited only its EN tables (fighter and CAF names,
// nicknames, arenas, Flyweight, renamed labels); the other languages keep the Original game's translation, so with
// the Reborn text kept the fighter select showed blank or mixed names (the Original roster names on Reborn fighters),
// the Original arena names and an empty Flyweight label. The table of the selected language gets every text Reborn
// added or changed (ufc_reborn_pt_overrides.h, built from Reborn EN vs Original EN): proper names copied from Reborn's
// EN table, labels translated (Portuguese); every other text keeps its translation.
inline std::string Utf8ToUtf16Be(const char* s){std::string out;const auto* u=reinterpret_cast<const unsigned char*>(s);
 while(*u){uint32_t c=*u++;if(c>=0xF0){c=(c&7)<<18|(u[0]&63)<<12|(u[1]&63)<<6|(u[2]&63);u+=3;}else if(c>=0xE0){c=(c&15)<<12|(u[0]&63)<<6|(u[1]&63);u+=2;}else if(c>=0xC0){c=(c&31)<<6|(u[0]&63);u+=1;}
  auto put=[&](uint32_t v){out+=char(v>>8);out+=char(v&255);};if(c>=0x10000){c-=0x10000;put(0xD800|(c>>10));put(0xDC00|(c&0x3FF));}else put(c);}
 return out;}
// Corrected Portuguese game texts (ufc_pt_texts.h), written over the stock table before every other label.
inline void ApplyPortugueseTexts(std::vector<ytx::Group>& groups,std::string_view file){
 for(const auto& table:pt_texts::kTables){
  if(file!=table.file)continue;
  std::unordered_map<uint64_t,const char*> texts;
  for(unsigned i=0;i<table.count;++i){
   const auto& entry=table.entries[i];
   texts.emplace(uint64_t(entry.group)<<32|entry.key,pt_texts::kTexts[entry.text]);
  }
  for(auto& group:groups)for(auto& text:group.strings){
   const auto found=texts.find(uint64_t(group.id)<<32|text.id);
   if(found!=texts.end())text.bytes=Utf8ToUtf16Be(found->second);
  }
 }
}
inline std::string PortugueseTextsFingerprint(){return std::string("portuguese-texts=")+pt_texts::kVersion+"\n";}
// Match the actual table, including on mixed installs. Never apply new IDs to 1.1.
inline const reborn12::Table* Reborn12Table(std::string_view file,const std::string& sha){
 for(const auto& table:reborn12::tables)
  if(file==table.file&&sha==table.sha)return &table;
 return nullptr;
}
inline void ApplyReborn12(const reborn12::Table& table,const std::vector<ytx::Group>& en,
                          std::vector<ytx::Group>& target){
 for(unsigned i=0;i<table.count;++i){
  const auto& row=table.rows[i];
  auto group=[&](const auto& g){return g.id==row.group;};
  auto key=[&](const auto& t){return t.id==row.key;};
  std::string bytes;
  if(row.pt)bytes=Utf8ToUtf16Be(row.pt);
  else{
   auto g=std::find_if(en.begin(),en.end(),group);
   if(g==en.end())throw std::runtime_error("Missing Reborn 1.2 group");
   auto t=std::find_if(g->strings.begin(),g->strings.end(),key);
   if(t==g->strings.end())throw std::runtime_error("Missing Reborn 1.2 key");
   bytes=t->bytes;
  }
  auto g=std::find_if(target.begin(),target.end(),group);
  if(g==target.end()){target.push_back({row.group,{}});g=target.end()-1;}
  auto t=std::find_if(g->strings.begin(),g->strings.end(),key);
  if(t==g->strings.end())g->strings.push_back({row.key,bytes});
  else t->bytes=bytes;
 }
}
inline fs::path PrepareRebornLanguageTable(const fs::path& game,int language,const std::string& file){
 auto code=LanguageCodes[language];auto english=game/"DAT/ytx/EN"/file,translated=game/"DAT/ytx"/code/file;
 auto output=Storage(game)/"localization"/code/("reborn-"+file);
 const auto source_hash=Hash(english);
 auto fingerprints=source_hash+"\n"+Hash(translated)+"\nreborn-language=17\n";auto metadata=output;metadata+=".sources";
 if(file=="generic.ytx"&&language==1)fingerprints+="portuguese-pause-menu=4\nportuguese-skip-song=1\n";
 const auto* delta=language==1?Reborn12Table(file,source_hash):nullptr;
 if(delta)fingerprints+="reborn12-pt=1\n";
 if(language==1)fingerprints+="portuguese-weight-classes=2\n"+PortugueseTextsFingerprint();
 if(language==1&&ytx::HasPortugueseExhibitionLabels(file))fingerprints+="portuguese-exhibition=1\n";
 if(language==1&&(file=="generic.ytx"||file=="career.ytx"))fingerprints+="portuguese-awards=5\n";
 const bool exhibition_arenas=file=="exhibition.ytx"&&language==1;
 const auto arena_names=game/"DAT/ytx/EN/generic.ytx";
 if(exhibition_arenas)fingerprints+="reborn-exhibition-arenas=1\n"+Hash(arena_names)+"\n";
 if(fs::is_regular_file(output)&&ReadText(metadata)==fingerprints)return output;
 auto en=ytx::Parse(ReadText(english));auto target=ytx::Parse(ReadText(translated));
 if(language==1)ApplyPortugueseTexts(target,file);
 if(file=="generic.ytx")ytx::CopyRosterNames(en,target);
 auto find=[](std::vector<ytx::Group>& groups,uint32_t id){return std::find_if(groups.begin(),groups.end(),[&](const ytx::Group& g){return g.id==id;});};
 unsigned copied=0,translated_n=0;
 for(const auto& o:reborn_pt::kOverrides){
  if(file!=o.file||(o.pt_only&&language!=1))continue;
  if(file=="generic.ytx"&&ytx::IsRosterNameGroup(o.group))continue;
  std::string bytes;
  if(o.copy||language!=1){
   auto g=find(en,o.group);
   if(g==en.end())continue;
   auto t=std::find_if(g->strings.begin(),g->strings.end(),[&](const ytx::Text& v){return v.id==o.key;});
   if(t==g->strings.end())continue;
   bytes=t->bytes;
   ++copied;
  }
  else{bytes=Utf8ToUtf16Be(o.text);++translated_n;}
  auto g=find(target,o.group);if(g==target.end()){target.push_back({o.group,{}});g=target.end()-1;}
  auto t=std::find_if(g->strings.begin(),g->strings.end(),[&](const ytx::Text& v){return v.id==o.key;});
  if(t==g->strings.end())g->strings.push_back({o.key,bytes});else t->bytes=bytes;
 }
 if(language==1){ytx::ApplyPortugueseAwards(target,file);ytx::LocalizePortugueseExhibitionLabels(target,file);ytx::LocalizePortugueseWeightClasses(target);}
 if(file=="generic.ytx"&&language==1){ytx::LocalizePortuguesePauseMenu(target);ytx::LocalizePortuguesePride(target);}
 if(exhibition_arenas){
  // The arena selector uses exhibition.ytx. Reborn replaced the arenas and
  // updated their names in the English generic table, using different keys.
  struct Arena {uint32_t exhibition_key, generic_key;};
  constexpr Arena arenas[]={
    {0xE736ED70,0x267CAD82}, {0xE736ED71,0x267CAD83},
    {0xE736ED72,0x267CAD84}, {0xE736ED7D,0x267CAD87},
    {0xE836EEE7,0x267CAD88}, {0xE836EEE6,0x267CAD89},
  };
  auto canonical=ytx::Parse(ReadText(arena_names));
  auto source=find(canonical,0x5E771170);
  auto destination=find(target,0x6C772776);
  if(source==canonical.end()||destination==target.end())
   throw std::runtime_error("Grupo de nomes das arenas do Reborn ausente.");
  for(const auto& [exhibition_key,generic_key]:arenas){
   auto name=std::find_if(source->strings.begin(),source->strings.end(),[generic_key](const ytx::Text& text){return text.id==generic_key;});
   auto label=std::find_if(destination->strings.begin(),destination->strings.end(),[exhibition_key](const ytx::Text& text){return text.id==exhibition_key;});
   if(name==source->strings.end()||label==destination->strings.end())
    throw std::runtime_error("Nome de arena do Reborn ausente.");
   label->bytes=name->bytes;
  }
 }
 if(delta)ApplyReborn12(*delta,en,target);
 auto result=ytx::Serialize(target);if(ytx::Parse(result)!=target)throw std::runtime_error("Falha ao verificar os textos do Reborn.");
 AtomicText(output,result);AtomicText(metadata,fingerprints);return output;
}
// 1.13: Reborn keeps the console language English to pick its roster records, and the pre-fight presentation
// reads the UFC referee label and the generic PRIDE referee name from that English table.
// These two entries are localized only in Reborn's Portuguese session.
inline fs::path PrepareRebornEnglishReferee(const fs::path& game,const fs::path& english,const std::string& file="generic.ytx"){
 auto output=Storage(game)/"localization"/"PT"/("reborn-en-"+file);
 auto fingerprints=Hash(english)+"\nportuguese-referee=2\nportuguese-presentation=2\n";
 auto metadata=output;metadata+=".sources";
 if(fs::is_regular_file(output)&&ReadText(metadata)==fingerprints)return output;
 auto groups=ytx::Parse(ReadText(english));
 if(file=="generic.ytx"){
  ytx::LocalizePortuguesePrideReferee(groups);
  ytx::LocalizePortugueseUfcRefereeLabel(groups);
 }
 ytx::LocalizePortugueseEnglishPresentation(groups,file);
 auto result=ytx::Serialize(groups);if(ytx::Parse(result)!=groups)throw std::runtime_error("Falha ao verificar o nome do árbitro.");
 AtomicText(output,result);AtomicText(metadata,fingerprints);return output;
}
// Preserve the native Portuguese tables and mount a corrected copy.
inline fs::path PreparePortugueseLabels(const fs::path& game,const std::string& file,
                                        const fs::path& translated,bool corrected_texts=true){
 auto output=Storage(game)/"localization"/"PT"/("original-"+file);
 auto fingerprints=Hash(translated)+"\noriginal-portuguese-labels=6\n";
 fingerprints+="portuguese-awards=5\n"+(corrected_texts?PortugueseTextsFingerprint():std::string());
 if(file=="generic.ytx")fingerprints+="portuguese-pause-menu=4\n";
 if(ytx::HasPortugueseExhibitionLabels(file))fingerprints+="portuguese-exhibition=1\n";
 auto metadata=output;metadata+=".sources";
 if(fs::is_regular_file(output)&&ReadText(metadata)==fingerprints)return output;
 auto groups=ytx::Parse(ReadText(translated));
 if(corrected_texts)ApplyPortugueseTexts(groups,file);  // the Original keeps its own translation
 struct Label {uint32_t group,key; const char16_t* text;};
 constexpr Label labels[]={
   {0x687720AC,0x335F914E,u"PESO"},
   {0x687720AC,0x305F8C89,u"PESO:"},
   {0x69772238,0x8C5D1B22,u"PAUSA"},
   {0x69772238,0x00E3286E,u"LOJA DO XBOX LIVE"},
 };
 if(file=="generic.ytx")for(const auto& [group,key,text]:labels){
  auto g=std::find_if(groups.begin(),groups.end(),[group](const ytx::Group& x){return x.id==group;});
  if(g==groups.end())throw std::runtime_error("Grupo da tradução PT-BR ausente.");
  auto t=std::find_if(g->strings.begin(),g->strings.end(),[key](const ytx::Text& v){return v.id==key;});
  if(t==g->strings.end())throw std::runtime_error("Rótulo da tradução PT-BR ausente.");
  t->bytes=ytx::Utf16(text);
 }
 ytx::ApplyPortugueseAwards(groups,file);
 ytx::LocalizePortugueseExhibitionLabels(groups,file);
 ytx::LocalizePortugueseWeightClasses(groups);
 if(file=="generic.ytx"){ytx::LocalizePortuguesePauseMenu(groups);ytx::LocalizePortuguesePride(groups);}
 auto result=ytx::Serialize(groups);if(ytx::Parse(result)!=groups)throw std::runtime_error("Falha ao verificar os rótulos PT-BR.");
 AtomicText(output,result);AtomicText(metadata,fingerprints);return output;
}
inline fs::path PrepareLocalizedNames(const fs::path& game,int language){if(language<=0||language>=6)return {};auto code=LanguageCodes[language];auto english=game/"DAT/ytx/EN/generic.ytx",translated=game/"DAT/ytx"/code/"generic.ytx";auto output=Storage(game)/"localization"/code/"generic.ytx";
 auto fingerprints=Hash(english)+"\n"+Hash(translated)+"\nformat=13\n";if(language==1)fingerprints+="portuguese-pause-menu=4\nportuguese-awards=5\nportuguese-exhibition=1\n"+PortugueseTextsFingerprint();auto metadata=output;metadata+=".sources";if(fs::is_regular_file(output)&&ReadText(metadata)==fingerprints)return output;
 auto source=ReadText(translated);
 if(language==1){auto groups=ytx::Parse(source);ApplyPortugueseTexts(groups,"generic.ytx");source=ytx::Serialize(groups);}
 auto result=ytx::MergeNames(ReadText(english),source,language);AtomicText(output,result);AtomicText(metadata,fingerprints);return output;
}
}
