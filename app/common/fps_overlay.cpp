#include "ufc3_init.h"
#include "fps_overlay.h"
#include "ufc_frame_limiter.h"
#include "ufc_profiler.h"
REXCVAR_DEFINE_INT32(ufc_fps_limit,60,"Display","Guest submission ceiling: 60, 120, 240, or 0 (Unlimited)");
#include <rex/cvar.h>
#include <rex/logging.h>
#include <atomic>
#include <chrono>
#include <mutex>
#include <cstdlib>
#include <string>
#include <imgui.h>

REXCVAR_DEFINE_BOOL(ufc_show_fps, false, "Display", "Show UFC guest swap FPS");
REXCVAR_DEFINE_BOOL(ufc_swap_cadence_diagnostics, false, "Tests",
                    "Log time outside and inside each guest swap in one-second windows");
// 1.11: the match load advances one step per guest frame (about 630 frames: 10.5 s at 60 FPS, 5.2 s
// unlimited), like the WWE SvR loader budget. While it runs, the swap ceiling is lifted.
REXCVAR_DEFINE_BOOL(ufc_load_uncap, true, "Display",
                    "Lift the FPS ceiling while a match loads (stage\\common.pac until the pre-fight card)");
namespace {
std::atomic<uint64_t> swaps{0};
using Clock = std::chrono::steady_clock;
// Steady-clock deadline (ns) until which the match load is considered active; 0 = inactive.
std::atomic<int64_t> load_uncap_until{0};
constexpr auto kLoadUncapLimit = std::chrono::seconds(25);  // safety cap if no end marker is seen
// The guest also paces on the emulated 60 Hz vblank (GPU VSync thread reads the vsync cvar each loop),
// so the load turns vsync off and restores the user's value when it ends.
std::mutex load_uncap_mutex;
std::string load_uncap_saved_vsync;  // empty = not overridden
void LoadUncapBegin() {
  std::lock_guard lock(load_uncap_mutex);
  if (!load_uncap_saved_vsync.empty()) return;
  load_uncap_saved_vsync = rex::cvar::GetFlagByName("vsync");
  if (load_uncap_saved_vsync.empty()) load_uncap_saved_vsync = "true";
  rex::cvar::SetFlagByName("vsync", "false");
  REXLOG_INFO("[ufc-load-uncap] begin vsync_was={}", load_uncap_saved_vsync);
}
void LoadUncapEnd(const std::string& reason) {
  std::lock_guard lock(load_uncap_mutex);
  if (load_uncap_saved_vsync.empty()) return;
  rex::cvar::SetFlagByName("vsync", load_uncap_saved_vsync);
  load_uncap_saved_vsync.clear();
  REXLOG_INFO("[ufc-load-uncap] end {}", reason);
}
using Milliseconds = std::chrono::duration<double, std::milli>;

struct SwapCadence {
  void Record(Clock::time_point start, Clock::time_point paced,
              Clock::time_point submitted, Clock::time_point finished) {
    if (previous_finish != Clock::time_point{}) {
      const auto gap = start - previous_finish;
      guest_gap += gap;
      if (gap > guest_gap_max) guest_gap_max = gap;
      limiter += paced - start;
      swap += submitted - paced;
      capture += finished - submitted;
      ++frames;
      const double real_ms = Milliseconds(finished - window_start).count();
      if (real_ms >= 1000.0) {
        REXLOG_INFO("[ufc-swap-cadence] frames={} fps={:.2f} outside_swap_ms={:.3f} "
                    "outside_swap_max_ms={:.3f} limiter_ms={:.3f} vd_swap_ms={:.3f} capture_ms={:.3f}",
                    frames, frames * 1000.0 / real_ms, Milliseconds(guest_gap).count() / frames,
                    Milliseconds(guest_gap_max).count(), Milliseconds(limiter).count() / frames,
                    Milliseconds(swap).count() / frames, Milliseconds(capture).count() / frames);
        window_start = finished;
        frames = 0;
        guest_gap = guest_gap_max = limiter = swap = capture = Clock::duration::zero();
      }
    } else {
      window_start = finished;
    }
    previous_finish = finished;
  }

  Clock::time_point previous_finish{}, window_start{};
  Clock::duration guest_gap{}, guest_gap_max{}, limiter{}, swap{}, capture{};
  unsigned frames = 0;
};

class FpsOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit FpsOverlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}
 private:
  void OnDraw(ImGuiIO&) override {
    const auto now = Clock::now();
    const double seconds = std::chrono::duration<double>(now - last_time_).count();
    const auto count = swaps.load(std::memory_order_relaxed);
    if (seconds >= 1.0) {
      fps_ = static_cast<double>(count - last_count_) / seconds;
      measured_ = true;
      REXLOG_INFO("[ufc-fps] guest_swaps={} delta={} seconds={:.3f} fps={:.2f}",
                  count, count - last_count_, seconds, fps_);
      last_count_ = count;
      last_time_ = now;
    }
    if (rex::cvar::GetFlagByName("ufc_show_fps") != "true") return;
    ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.72f);
    constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##ufc_fps", nullptr, flags)) {
      if (measured_) ImGui::Text("%.1f FPS | jogo", fps_);
      else ImGui::TextUnformatted("FPS | aguardando quadros");
      // Frame generation: frames drawn and generated per second, as the renderer reports them.
      const std::string rates = rex::cvar::GetFlagByName("native_x_renderer_frame_rates");
      if (const auto plus = rates.find(" + "); plus != std::string::npos)
        ImGui::Text("Quadros: %s reais + %s gerados", rates.substr(0, plus).c_str(), rates.substr(plus + 3).c_str());
      const int cap = GetUfcFrameLimit();
      // The game simulation advances one step per frame, so it stays at 60.
      if (cap) ImGui::Text("Limite: %d FPS", cap);
      else ImGui::TextUnformatted("Limite: desligado (teste)");
    }
    ImGui::End();
  }
  Clock::time_point last_time_ = Clock::now();
  uint64_t last_count_ = 0;
  double fps_ = 0;
  bool measured_ = false;
};
}
// Linker wrapping intercepts both the direct import and the function table.
// Forward the unchanged context once; count completed guest swap submissions.
// This does not count interpolated frames, host UI redraws or physical scanout.
extern void ShadowCaptureTick();
void UfcNativeNoteSwapIssued();  // ufc_native_hooks.cpp
bool UfcMenuHoldGame();          // ufc_quit_panel.cpp: waits while the in-game menu is open
extern "C" void __real___imp__VdSwap(PPCContext& ctx, uint8_t* base);
extern "C" void __wrap___imp__VdSwap(PPCContext& ctx, uint8_t* base) {
  static thread_local ufc::FrameLimiter limiter;
  if (UfcMenuHoldGame()) limiter.Pace(0);
  static const bool profile = REXCVAR_GET(ufc_profiler);
  static const bool trace_cadence = REXCVAR_GET(ufc_swap_cadence_diagnostics) || profile;
  const auto started = trace_cadence ? Clock::now() : Clock::time_point{};
  // Registry reads share the setter mutex; direct cvar storage is a plain int.
  const auto requested_text = rex::cvar::GetFlagByName("ufc_fps_limit");
  const int requested = std::atoi(requested_text.c_str());
  int cap = ufc::NormalizeFrameCap(requested);
  if (cap != 0) {
    int64_t until = load_uncap_until.load(std::memory_order_relaxed);
    if (until != 0) {
      if (Clock::now().time_since_epoch().count() < until) {
        cap = 0;
      } else if (load_uncap_until.compare_exchange_strong(until, 0)) {
        LoadUncapEnd("reason=timeout");
      }
    }
  }
  static thread_local int previous_cap = -1;
  if (cap != previous_cap) {
    REXLOG_INFO("[ufc-fps-limit] requested={} effective={} unlimited={} cadence=absolute", requested, cap, cap == 0);
    previous_cap = cap;
  }
  limiter.Pace(cap);
  const auto paced = trace_cadence ? Clock::now() : Clock::time_point{};
  __real___imp__VdSwap(ctx, base);
  const auto submitted = trace_cadence ? Clock::now() : Clock::time_point{};
  swaps.fetch_add(1, std::memory_order_relaxed);
  UfcNativeNoteSwapIssued();  // 1.10: Vulkan Native bridge (no-op without rexgpu-native)
  ShadowCaptureTick();
  if (trace_cadence) {
    const auto finished = Clock::now();
    static const bool log_cadence = REXCVAR_GET(ufc_swap_cadence_diagnostics);
    if (log_cadence) {
      static thread_local SwapCadence cadence;
      cadence.Record(started, paced, submitted, finished);
    }
    if (profile) ufc_profiler::Profiler::Get().Submit(started, paced, submitted, finished, cap);
  }
}
std::unique_ptr<rex::ui::ImGuiDialog> CreateUfcFpsOverlay(rex::ui::ImGuiDrawer* drawer) {
  return std::make_unique<FpsOverlay>(drawer);
}

// Called from the NtCreateFile wrapper with the lowercase guest path.
void UfcLoadUncapNoteOpen(const std::string& lower) {
  static const bool enabled = REXCVAR_GET(ufc_load_uncap);
  if (!enabled) return;
  // 1.13 (PC): Career > My Fighter opens its menu packages (menu\mad\car_mf_*.pac) and menu\structure.mpc *before*
  // stage\common.pac, then loads the fighter's preview (stage\3000.pac, the two fighters, ai_script) and opens nothing
  // that ends the uncap: 150 FPS for 25 s with a 60 FPS limit (Windows, Native). The CAF editor (caf_*.pac) does the
  // same. A stage\common.pac right after one of those menus is that preview, not a match: the ceiling stays.
  // help.pac (the help bar, opened over any menu) leaves the mark as it was.
  // 1.13 (10/12/2026, user's report): Career > "Team training" also opened stage\common.pac for its preview and lifted the
  // ceiling. Every match load of the QA runs (exhibition, career, PPV and Fight Night) opens a transition screen
  // (menu\mad\trnstn_*.pac) right before stage\common.pac; menus with a fighter preview do not. So only that counts.
  static std::atomic<bool> transition{false};
  if (lower.find("\\menu\\mad\\") != std::string::npos && lower.ends_with(".pac") &&
      !lower.ends_with("\\menu\\mad\\help.pac"))
    transition.store(lower.find("\\menu\\mad\\trnstn_") != std::string::npos, std::memory_order_relaxed);
  if (lower.ends_with("\\stage\\common.pac")) {
    if (!transition.load(std::memory_order_relaxed)) return;
    const auto until = (Clock::now() + kLoadUncapLimit).time_since_epoch().count();
    if (load_uncap_until.exchange(until) == 0) LoadUncapBegin();
    return;
  }
  if (load_uncap_until.load(std::memory_order_relaxed) == 0) return;
  // End markers: the pre-fight card, any video, or a fight HUD package.
  // 1.13 (ROG Ally): or the menu structure. Career > My Fighter (and the CAF editor) also open stage\common.pac, for
  // the fighter's preview, but no match follows: the ceiling stayed lifted until the 25 s limit (230 FPS on the
  // Native renderer, 122 on Legacy, 60 with ufc_load_uncap=false). Match loads never open menu\structure.mpc
  // between stage\common.pac and the pre-fight card (all fights of the 1.13 benchmark).
  const bool end = lower.find("\\hud\\hud_matchup") != std::string::npos || lower.ends_with(".bik") ||
                   lower.ends_with("_ppv.pac") || lower.ends_with("_ufn.pac") ||
                   lower.ends_with("\\menu\\structure.mpc");
  if (end && load_uncap_until.exchange(0) != 0) LoadUncapEnd("path=" + lower);
}

int GetUfcFrameLimit() {
  const auto value = rex::cvar::GetFlagByName("ufc_fps_limit");
  return ufc::NormalizeFrameCap(std::atoi(value.c_str()));
}
void CycleUfcFrameLimit() {
  const int cap = ufc::NextFrameCap(GetUfcFrameLimit());
  rex::cvar::SetFlagByName("ufc_fps_limit", std::to_string(cap));
  REXLOG_INFO("[ufc-fps-limit-selection] selected={} unlimited={}", cap, cap == 0);
}
