#pragma once
// Achievement texts that replace the game's: the eight that needed Xbox LIVE now have offline goals
// (ufc_offline_achievements.cpp), in both editions, and Reborn's Portuguese follows docs/GLOSSARIO-UFC-BRASIL.md.
#include <cstdint>

namespace ufc::achievements {
struct Words { const char *name, *goal; };
struct Text { uint32_t id; Words pt, en, es; };

inline constexpr Text kOffline[] = {
    {61, {"Amador", "Jogue 10 lutas no Modo Exibição."}, {"Amateur", "Play 10 fights in Exhibition Mode."},
     {"Amateur", "Juega 10 peleas en el Modo Exhibición."}},
    {62, {"Lutador Rodado", "Jogue 100 lutas offline em qualquer modo."}, {"Journeyman", "Play 100 offline fights in any mode."},
     {"Veterano", "Juega 100 peleas sin conexión en cualquier modo."}},
    {65, {"Extracurricular", "Vença um torneio no Modo Torneio."}, {"Extracurricular", "Win a tournament in Tournament Mode."},
     {"Extracurricular", "Gana un torneo en el Modo Torneo."}},
    {75, {"A Primeira de Muitas!", "Vença a CPU pela primeira vez no Modo Exibição."},
     {"First of Many!", "Beat the CPU for the first time in Exhibition Mode."},
     {"¡La primera de muchas!", "Vence a la CPU por primera vez en el Modo Exhibición."}},
    {76, {"Todo Mundo É Crítico", "Crie um evento personalizado e lute nele no Modo Evento."},
     {"Everyone's a Critic", "Create a custom event and fight on it in Event Mode."},
     {"Todos son críticos", "Crea un evento personalizado y pelea en él en el Modo Evento."}},
    {83, {"A Prática Leva à Perfeição", "Jogue uma luta de dois jogadores no mesmo console."},
     {"Practice Makes Perfect", "Play a two-player fight on the same console."},
     {"La práctica hace al maestro", "Juega una pelea de dos jugadores en la misma consola."}},
    {84, {"Sequência Arrasadora", "Vença a CPU 10 vezes seguidas no Modo Exibição."},
     {"Winning Frenzy", "Beat the CPU 10 times in a row in Exhibition Mode."},
     {"Racha imparable", "Vence a la CPU 10 veces seguidas en el Modo Exhibición."}},
    {98, {"Excelência", "Vença a CPU 5 vezes seguidas no Modo Exibição."}, {"Excellence", "Beat the CPU 5 times in a row in Exhibition Mode."},
     {"Excelencia", "Vence a la CPU 5 veces seguidas en el Modo Exhibición."}},
};

struct Portuguese { uint32_t id; Words words; };
inline constexpr Portuguese kReborn[] = {
    {59, {"Marionetista", "Crie um lutador e modifique o rosto dele em Criar Lutador."}},
    {60, {"Quebrando Seus Brinquedos", "Vença a CPU na dificuldade Experiente com um lutador criado, no Modo Exibição."}},
    {64, {"Boa Vontade", "Selecione um tutorial."}},
    {66, {"Hall da Fama", "Entre para o Hall da Fama com um lutador no Modo Carreira."}},
    {67, {"Carreira Célebre", "Conclua o Modo Carreira com um lutador criado ou do elenco."}},
    {68, {"Minando as Pernas", "Vença por nocaute técnico com golpes nas pernas do adversário."}},
    {69, {"GOOOL!!!", "Nocauteie o adversário com um tiro de meta."}},
    {70, {"Quebrando Seus Melhores Brinquedos",
          "Vença um lutador criado que entrou para o Hall da Fama, no Modo Exibição, na dificuldade Especialista ou superior."}},
    {71, {"Orgulho de Campeão", "Vença 25 lutas seguidas no Modo Defesa de Título."}},
    {72, {"Campeão Determinado", "Conclua o Modo Título sem interrupção."}},
    {73, {"A História Tem Dois Lados", "Consiga 100% com os dois lutadores de uma luta do Modo Ultimate Fights."}},
    {74, {"Campeão de Duas Categorias", "Conquiste o cinturão do UFC em 2 categorias de peso com o mesmo lutador, no Modo Carreira."}},
    {77, {"Para Se Gabar", "Crie um vídeo de melhores momentos."}},
    {78, {"Artista", "Crie um logotipo e aplique-o como tatuagem em um lutador criado."}},
    {79, {"Tudo pelo Show", "Assista a uma entrada do PRIDE até o fim, no Modo Exibição."}},
    {80, {"Acabe com a Luta", "Após o nocaute, acerte mais 4 golpes no adversário caído e vença a luta."}},
    {81, {"Ameaça Tripla", "Leve um golpe ao nível 3 com um lutador no Modo Carreira."}},
    {82, {"Peso por Peso", "Vença em todas as categorias no Modo Exibição, na dificuldade Avançada ou superior."}},
    {85, {"Força Bruta", "Escape de uma finalização da CPU com um bate-estaca ou um pisão, no Modo Exibição, na dificuldade Avançada ou superior."}},
    {86, {"Socar Cansa", "Vença uma luta na dificuldade Ultimate, no Modo Exibição ou Torneio, com a energia em Simulação."}},
    {87, {"Chuva de Dinheiro", "Acumule 10.000 pontos de loja ou mais."}},
    {88, {"Pronto para Vencer!", "Jogue todos os jogos de treino com um lutador no Modo Carreira."}},
    {89, {"Especialista em Treino", "Ganhe 4 estrelas em um jogo de treino com um lutador no Modo Carreira."}},
    {90, {"Campeão de Tudo", "Conquiste os cinturões da WFA e do UFC e o PRIDE Grand Prix com o mesmo lutador, no Modo Carreira."}},
    {91, {"Dando Aula", "Faça a transição para todas as posições de solo."}},
    {92, {"Passando a Perna", "Vença a CPU com cada finalização de perna, no Modo Exibição ou Torneio, na dificuldade Avançada ou superior."}},
    {93, {"Dedicação", "Acumule 15 horas de luta."}},
    {94, {"Um Quarto Já Foi, Faltam Três", "Conclua 25% de todos os modos de jogo."}},
    {95, {"Luta no Horário Nobre", "Jogue um evento completo com 6, 7 ou 8 lutas no Modo Evento."}},
    {96, {"Rosto, Conheça o Pé", "Atordoe o adversário com um pisão na cabeça em uma luta do PRIDE."}},
    {97, {"Até o Rocky Teve uma Montagem", "Crie um vídeo de melhores momentos com 10 lutadores diferentes ou mais."}},
};

// language: 0 Portuguese, 1 English, 2 Spanish. Null: the game's own text stays.
inline const Words* NewWords(uint32_t id, int language, bool reborn) {
  for (const Text& text : kOffline) {
    if (text.id == id) return language == 0 ? &text.pt : language == 2 ? &text.es : &text.en;
  }
  if (language == 0 && reborn) {
    for (const Portuguese& text : kReborn) {
      if (text.id == id) return &text.words;
    }
  }
  return nullptr;
}
}  // namespace ufc::achievements
