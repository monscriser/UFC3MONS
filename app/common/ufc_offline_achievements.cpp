// Offline goals for the achievements that needed Xbox LIVE (texts in ufc_achievement_texts.h).
//
// sub_82B83D10 closes a fight and decides the game's own fight achievements; the mode comes from the last menu package
// opened (EXH_ Exhibition, TOU_ Tournament, EVE_ Event; TOU_rslt ends a tournament). The counts stay in
// "offline-progress.txt", next to the unlocks. Goals approved by the user on 05/12/2026.
// The code is the same in the Original and in Reborn.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/achievements.h>
#include <rex/system/kernel_state.h>
#include <atomic>
#include <filesystem>
#include <string>
#include <fstream>
#include <mutex>
#include <sstream>
#include "ufc_library.h"

extern "C" void __imp__sub_82B83D10(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_822FD7A0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82B43F60(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82B44070(PPCContext& ctx, uint8_t* base);

namespace {
constexpr uint32_t kResult = 0x83541EAC;  // winner's corner at +0 (2: draw), how it ended at +16
constexpr int kNoContest = 0;

// The mode of the next fight, from the last menu package opened (ufc_language.cpp calls OfflineNoteOpen).
enum class Mode { kOther, kExhibition, kTournament, kEvent };
std::atomic<Mode> mode{Mode::kOther};
std::atomic<bool> tournament_last_won{false};

// fights: every offline fight with a player; streak: wins in a row against the CPU in Exhibition;
// training: Career Training Games (kept for older files); exhibition: Exhibition fights with a player.
struct Progress { int fights = 0, streak = 0, training = 0, exhibition = 0; };
std::mutex mutex;

template <class Change>
void Update(Change change) {
  auto* kernel = rex::system::kernel_state();
  if (!kernel || !kernel->emulator()) return;
  std::lock_guard guard(mutex);
  const auto path = kernel->emulator()->user_data_root() / "achievements" / "offline-progress.txt";
  Progress progress;
  std::ifstream(path) >> progress.fights >> progress.streak >> progress.training >> progress.exhibition;
  change(progress);
  try {
    std::filesystem::create_directories(path.parent_path());
    ufc::AtomicText(path, std::to_string(progress.fights) + ' ' + std::to_string(progress.streak) + ' ' +
                              std::to_string(progress.training) + ' ' + std::to_string(progress.exhibition) + '\n');
  } catch (const std::exception& error) {
    REXLOG_WARN("[ufc-offline] progress not saved: {}", error.what());
  }
  const struct { uint32_t id; bool reached; } goals[] = {
      {61, progress.exhibition >= 10}, {62, progress.fights >= 100},
      {98, progress.streak >= 5},      {84, progress.streak >= 10},
  };
  for (const auto& goal : goals) {
    if (goal.reached) rex::system::UnlockAchievement(goal.id);  // the first time only
  }
}

int Ask(void (*function)(PPCContext&, uint8_t*), const PPCContext& ctx, uint8_t* base) {
  PPCContext copy = ctx;
  function(copy, base);
  return copy.r3.s32;
}

bool StartsWith(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }
}  // namespace

void UfcOfflineNoteOpen(const std::string& lower) {
  const auto folder = lower.find("\\menu\\mad\\");
  if (folder == std::string::npos) return;
  const std::string name = lower.substr(folder + 10);
  if (StartsWith(name, "tou_rslt")) {  // the end of a tournament: won when its last fight was
    if (mode == Mode::kTournament && tournament_last_won.exchange(false)) rex::system::UnlockAchievement(65);
    return;
  }
  if (StartsWith(name, "pause") || StartsWith(name, "trnstn") || StartsWith(name, "cmn_") || StartsWith(name, "top_bar") ||
      StartsWith(name, "help") || StartsWith(name, "menu_bg"))
    return;  // shared by every mode
  const Mode next = StartsWith(name, "exh_") ? Mode::kExhibition
                    : StartsWith(name, "tou_") ? Mode::kTournament
                    : StartsWith(name, "eve_") ? Mode::kEvent
                                               : Mode::kOther;
  if (mode.exchange(next) != next) REXLOG_INFO("[ufc-offline] mode {} ({})", int(next), name);
}

REX_HOOK_RAW(sub_82B83D10) {
  const int corner = Ask(__imp__sub_82B43F60, ctx, base);            // the player's, -1 without one
  const bool against_cpu = Ask(__imp__sub_82B44070, ctx, base) != 0;  // exactly one person in the fight
  uint8_t* result = base + kResult;
  const uint8_t before = result[0];
  result[0] = 0xFF;  // still there afterwards: the game did not close a fight
  __imp__sub_82B83D10(ctx, base);
  const int winner = int8_t(result[0]), how = int8_t(result[16]);
  if (winner == -1) {
    result[0] = before;
    return;
  }
  const Mode now = mode;
  REXLOG_INFO("[ufc-offline] fight over: player {} winner {} how {} against the CPU {} mode {}", corner, winner, how,
              against_cpu, int(now));
  if (corner < 0 || how == kNoContest) return;
  const bool won = against_cpu && winner == corner;
  const bool exhibition = now == Mode::kExhibition;
  if (now == Mode::kTournament) tournament_last_won = won;
  Update([&](Progress& progress) {
    ++progress.fights;
    if (exhibition) ++progress.exhibition;
    if (exhibition && against_cpu) progress.streak = won ? progress.streak + 1 : 0;
  });
  if (won && exhibition) rex::system::UnlockAchievement(75);
  if (now == Mode::kEvent) rex::system::UnlockAchievement(76);
  if (!against_cpu) rex::system::UnlockAchievement(83);  // two players on the same console
}

REX_HOOK_RAW(sub_822FD7A0) {
  __imp__sub_822FD7A0(ctx, base);
  Update([](Progress& progress) { ++progress.training; });
}
