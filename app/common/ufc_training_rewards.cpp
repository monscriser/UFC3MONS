// Cheat "Full Training Rewards (Auto Mode)": Career automatic training gets the
// grade the best Manual Training result would give. Default OFF.
//
// Guest code (same addresses in Reborn and Original):
//  sub_822FD7A0  training result: field 8 != 0 -> automatic branch, calls
//                sub_822FCF38 (return address 0x822FD7CC); otherwise manual.
//  sub_822FCF38  automatic: random 0..99 against the activity's probability row
//                (career_training.bin), stores grade at +16 and the grade's score
//                threshold at +20.
//  sub_822FCEB8  manual: score from the minigame, grade 0 = score >= threshold[0].
// The reward is applied later by the game from grade +16, exactly like manual.
//
// Cheat "Double Career Creds": Creds earned from a Career fight count twice. Default OFF.
//  sub_822F5590  only caller sub_822F8918 (fight result): creds(+168) = clamp(old + earned),
//                old kept at +172; clamp limits come from a game table (+28 max, +32 min).
//                Found with a hardware write breakpoint on the Creds field (0 -> 3600 after a fight).
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <cstdint>
#include <fstream>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_full_training_rewards, false, "Cheats",
                    "Career automatic training gets the best Manual Training grade; default OFF");
REXCVAR_DEFINE_BOOL(ufc_full_technique_rewards, false, "Cheats",
                    "Career automatic Camp Sessions technique results receive the maximum reward");
REXCVAR_DEFINE_STRING(ufc_cheats_file, "", "Cheats",
                      "Launcher cheats.ini, re-read at each automatic training so the Cheats tab works while the game runs");

namespace {
// The launcher rewrites cheats.ini as soon as the box changes; a missing or unreadable
// file falls back to the command-line value.
// key=1 in cheats.ini; -1 when the file or the key is missing.
int CheatFromFile(const std::string& key) {
  const std::string path = REXCVAR_GET(ufc_cheats_file);
  if (path.empty()) return -1;
  std::ifstream in(path);
  std::string line;
  while (in && std::getline(in, line)) {
    if (line.size() > key.size() && line.compare(0, key.size(), key) == 0 && line[key.size()] == '=')
      return line.size() > key.size() + 1 && line[key.size() + 1] == '1' ? 1 : 0;
  }
  return -1;
}
bool FullTrainingRewardsEnabled() {
  const int file = CheatFromFile("full_training_rewards");
  return file >= 0 ? file == 1 : REXCVAR_GET(ufc_full_training_rewards);
}
}  // namespace
REXCVAR_DEFINE_BOOL(ufc_training_reward_diagnostics, false, "Tests",
                    "Log each automatic training result (grade/score before and after); default OFF");

extern "C" void __imp__sub_822FCF38(PPCContext& ctx, uint8_t* base);

REX_HOOK_RAW(sub_822FCF38) {
  const uint32_t object = ctx.r3.u32;
  const bool automatic_call = uint32_t(ctx.lr) == 0x822FD7CCu;
  // The original always runs: random number use and register side effects stay intact.
  __imp__sub_822FCF38(ctx, base);
  if (!automatic_call) return;
  const bool enabled = FullTrainingRewardsEnabled();
  const bool diag = REXCVAR_GET(ufc_training_reward_diagnostics);
  const int32_t activity = int32_t(REX_LOAD_U32(object + 4));
  const uint32_t repeat = REX_LOAD_U32(object + 12);
  const uint32_t grade = REX_LOAD_U32(object + 16);
  const uint32_t score = REX_LOAD_U32(object + 20);
  const char* result = "off";
  if (enabled) {
    result = "unchanged";
    const uint32_t row = object + uint32_t(activity) * 52;
    const int16_t threshold = int16_t(REX_LOAD_U16(row + 74));
    const int16_t next = int16_t(REX_LOAD_U16(row + 76));
    const int16_t last = int16_t(REX_LOAD_U16(row + 78));
    // Only the 14 regular activities with a sane descending threshold table.
    if (REX_LOAD_U32(object + 8) == 1 && activity >= 0 && activity < 14 && repeat <= 1 &&
        threshold >= next && next >= last && last >= 0) {
      REX_STORE_U32(object + 16, 0);
      REX_STORE_U32(object + 20, uint32_t(threshold));
      result = "best";
    }
  }
  if (diag) {
    static unsigned events = 0;
    if (events < 64) {
      ++events;
      REXLOG_INFO("[ufc-training-reward] activity={} repeat={} grade={} score={} cheat={} new_grade={} new_score={}",
                  activity, repeat, grade, score, result, REX_LOAD_U32(object + 16),
                  REX_LOAD_U32(object + 20));
    }
  }
}

// Camp Sessions finalize a technique in sub_822FAD70. The Auto branch of
// sub_822F8EF0 rolls a grade, stores it at +92 and stores its score at +88.
// The caller then computes the new move XP and level from that grade.
extern "C" void __imp__sub_822F8EF0(PPCContext& ctx, uint8_t* base);

REX_HOOK_RAW(sub_822F8EF0) {
  constexpr uint32_t kFinalizeTechniqueCaller = 0x822FAD84u;
  constexpr uint32_t kCareerManager = 0x8335D4A0u;
  constexpr uint32_t kMaximumTechniqueScore = 1000;
  constexpr uint32_t kBestGrade = 0;
  constexpr uint32_t kGradeExperienceTable = 697 * 4;

  const uint32_t session = ctx.r3.u32;
  const uint32_t auto_mode = ctx.r4.u32;
  const bool finalizing = uint32_t(ctx.lr) == kFinalizeTechniqueCaller;
  __imp__sub_822F8EF0(ctx, base);

  if (!finalizing || !auto_mode || !session) return;
  const uint32_t manager = REX_LOAD_U32(kCareerManager);
  if (!manager || REX_LOAD_U32(manager + 60) != session) return;

  const int from_file = CheatFromFile("full_technique_rewards");
  const bool enabled =
      from_file >= 0 ? from_file == 1 : REXCVAR_GET(ufc_full_technique_rewards);
  if (!enabled) return;

  const uint32_t table = REX_LOAD_U32(manager + 220);
  const uint32_t grade = REX_LOAD_U32(session + 92);
  const uint32_t score = REX_LOAD_U32(session + 88);
  if (!table || grade > 3 || score > kMaximumTechniqueScore) return;

  // Use the game's reward table and let the caller calculate XP and level,
  // including its existing cap and commit behavior.
  const uint32_t base_xp =
      REX_LOAD_U32(table + kGradeExperienceTable + grade * 4) & 0xFFFFu;
  const uint32_t best_xp = REX_LOAD_U32(table + kGradeExperienceTable) & 0xFFFFu;
  if (best_xp < base_xp) return;
  REX_STORE_U32(session + 92, kBestGrade);
  REX_STORE_U32(session + 88, kMaximumTechniqueScore);

  REXLOG_INFO("[ufc-technique-reward] technique={} mode={} score={}->{} grade={}->{} table_xp={}->{}",
              REX_LOAD_U16(session + 6), auto_mode, score, kMaximumTechniqueScore,
              grade, kBestGrade, base_xp, best_xp);
}

REXCVAR_DEFINE_BOOL(ufc_double_career_creds, false, "Cheats",
                    "Creds earned from a Career fight count twice; default OFF");

extern "C" void __imp__sub_822F5590(PPCContext& ctx, uint8_t* base);

REX_HOOK_RAW(sub_822F5590) {
  const uint32_t career = ctx.r3.u32;
  const int32_t before = int32_t(REX_LOAD_U32(career + 168));
  __imp__sub_822F5590(ctx, base);
  const int file = CheatFromFile("double_career_creds");
  const bool enabled = file >= 0 ? file == 1 : REXCVAR_GET(ufc_double_career_creds);
  const int32_t after = int32_t(REX_LOAD_U32(career + 168));
  if (!enabled || after <= before) return;
  // Same table and maximum the original clamps to: *(*(0x8335D4A0) + 220) + 28.
  const uint32_t settings = REX_LOAD_U32(0x8335D4A0u);
  const uint32_t table = settings ? REX_LOAD_U32(settings + 220) : 0;
  if (!table) return;
  const int32_t maximum = int32_t(REX_LOAD_U32(table + 28));
  int64_t doubled = int64_t(after) + (int64_t(after) - before);
  if (doubled > maximum) doubled = maximum;
  if (doubled <= after) return;
  REX_STORE_U32(career + 168, uint32_t(int32_t(doubled)));
  if (REXCVAR_GET(ufc_training_reward_diagnostics))
    REXLOG_INFO("[ufc-creds-cheat] before={} game_result={} doubled={} max={}", before, after, int32_t(doubled), maximum);
}

// Cheats "Max Skill Training" and "Multi-Skill Training" (Career training sessions). Default OFF.
//
// Guest code (same addresses in Reborn and Original), found on the ROG Ally:
//  sub_822FD550  applies a finished session: for the 4 attributes and the 18 skills (offense and
//                defense of 9 areas) it reads the current value, asks sub_822FD048 for the gain and
//                calls the fighter's setter (vtable +36 attributes, +44 skills).
//  sub_822FD048  (session, column 0..21, current, cap level) -> gain. The base gain comes from the
//                session's table (career_training.bin): s16 at session + 2 * (((column * 14 + activity)
//                * 4 + grade) + 378), or + 1610 for a repeated activity. 999 means "this activity does
//                not train this column" (gain 0); negative values are penalties. sub_822FCBE0 adds a
//                bonus from the level bracket of the current value.
//  The setters clamp current + gain to the game's own [min, max] for the fighter (sub_822EA518 and
//  sub_822E9E60), the "DEPOIS/MÁX" column of the result screen, and the result screen preview
//  (sub_82B0DA80, sub_82B0DB10, sub_82B0DEA0) calls sub_822FD048 too, so it shows the same values.
//
// Max Skill Training: every column the activity trains (a positive table gain) gets a gain of 120,
//  the largest skill value the game stores (sub_822F3600 clamps to 120); the setter then stops it at
//  the fighter's maximum, so a single session takes all of the activity's skills to their maximum.
//  Penalties and untrained columns stay as the game computes them.
// Multi-Skill Training: the columns the activity does not train (999) or penalizes get the gain of
//  the activity that trains that column best, computed by the game's own function at the same grade
//  and repeat state, so one session raises all 22 values. With Max Skill Training on as well, all of
//  them reach their maximum. The game's table has no grouping above the activity, so the "category"
//  of a session is the activity's own column set (fully covered by Max Skill Training alone).
REXCVAR_DEFINE_BOOL(ufc_max_skill_training, false, "Cheats",
                    "Career training: one session takes the activity's skills to their maximum; default OFF");
REXCVAR_DEFINE_BOOL(ufc_multi_skill_training, false, "Cheats",
                    "Career training: one session also raises the skills the activity does not train; default OFF");

extern "C" void __imp__sub_822FD048(PPCContext& ctx, uint8_t* base);

namespace {
constexpr int kTrainingActivities = 14, kTrainingColumns = 22, kTrainingGrades = 4;
constexpr int16_t kUntrained = 999;
constexpr int32_t kLargestSkillGain = 120;

bool CheatEnabled(const char* key, bool cvar) {
  const int file = CheatFromFile(key);
  return file >= 0 ? file == 1 : cvar;
}
int16_t TableGain(uint8_t* base, uint32_t session, int column, int activity, int grade, bool repeat) {
  const uint32_t index = uint32_t((column * kTrainingActivities + activity) * kTrainingGrades + grade);
  return int16_t(REX_LOAD_U16(session + 2 * (index + (repeat ? 1610u : 378u))));
}
}  // namespace

REX_HOOK_RAW(sub_822FD048) {
  const uint32_t session = ctx.r3.u32;
  const int column = int(int32_t(ctx.r4.u32));
  const PPCRegister current = ctx.r5, cap = ctx.r6;
  // The original always runs first; with both cheats off nothing else happens.
  __imp__sub_822FD048(ctx, base);
  const bool max_skill = CheatEnabled("max_skill_training", REXCVAR_GET(ufc_max_skill_training));
  const bool multi_skill = CheatEnabled("multi_skill_training", REXCVAR_GET(ufc_multi_skill_training));
  if ((!max_skill && !multi_skill) || !session) return;
  const int activity = int(int32_t(REX_LOAD_U32(session + 4)));
  const uint32_t repeat_flag = REX_LOAD_U32(session + 12);
  const int grade = int(int32_t(REX_LOAD_U32(session + 16)));
  if (activity < 0 || activity >= kTrainingActivities || grade < 0 || grade >= kTrainingGrades ||
      column < 0 || column >= kTrainingColumns || repeat_flag > 1)
    return;
  const bool repeat = repeat_flag != 0;
  const int32_t game_gain = int32_t(ctx.r3.u32);
  const int16_t own = TableGain(base, session, column, activity, grade, repeat);
  int32_t gain = game_gain;
  const char* why = nullptr;
  if (own != kUntrained && own > 0) {
    if (max_skill) gain = kLargestSkillGain, why = "max";
  } else if (multi_skill) {
    int best_activity = -1;
    int16_t best = 0;
    for (int a = 0; a < kTrainingActivities; ++a) {
      const int16_t g = TableGain(base, session, column, a, grade, repeat);
      if (g != kUntrained && g > best) best = g, best_activity = a;
    }
    if (best_activity >= 0) {
      if (max_skill) {
        gain = kLargestSkillGain;
      } else {
        // The game's own gain for that activity (level bracket and clamps included): a second
        // ordinary call, which preserves the non-volatile registers like the first one.
        REX_STORE_U32(session + 4, uint32_t(best_activity));
        ctx.r3.u64 = session;
        ctx.r4.u64 = uint64_t(int64_t(column));
        ctx.r5 = current;
        ctx.r6 = cap;
        __imp__sub_822FD048(ctx, base);
        gain = int32_t(ctx.r3.u32);
        REX_STORE_U32(session + 4, uint32_t(activity));
      }
      why = "multi";
    }
  }
  if (!why) return;
  ctx.r3.u64 = uint64_t(int64_t(gain));
  if (REXCVAR_GET(ufc_training_reward_diagnostics)) {
    static unsigned events = 0;
    if (events < 256) {
      ++events;
      REXLOG_INFO("[ufc-skill-training] activity={} grade={} repeat={} column={} current={} game_gain={} gain={} ({})",
                  activity, grade, repeat_flag, column, int32_t(current.u32), game_gain, gain, why);
    }
  }
}
