// In-game menu (1.13): F1 on the keyboard, or Back + Start held for three seconds on the controller. This file opens
// and closes it, stops the game while it is open and keeps the buttons away from the game; the pages are the
// launcher's own (ufc_game_menu.h).
//
// The game stops at its swap (UfcMenuHoldGame, called by the VdSwap wrapper): fight, clock and animations advance one
// step per swap, so nothing moves. The renderer shows the last picture again under the menu.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <thread>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/audio/audio_system.h>
#include <rex/input/input.h>
#include <rex/input/input_system.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include "ufc_switch_pad.h"
#include "ufc_ui_drawer.h"
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xtypes.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/window.h>

#include "ufc_launcher_ui.h"

REXCVAR_DEFINE_BOOL(ufc_quit_panel, true, "UFC",
                    "F1 or Back + Start (held 3 s) opens the in-game menu");

namespace {
using Clock = std::chrono::steady_clock;
constexpr uint16_t kBack = rex::input::X_INPUT_GAMEPAD_BACK, kStart = rex::input::X_INPUT_GAMEPAD_START;
constexpr auto kComboHold = std::chrono::milliseconds(3000);  // 3 s: a quick bump of Back + Start must not open it

bool g_toggle_request = false;       // set by the F1 bind (UI thread, like OnDraw)
std::atomic<int> g_test_seconds{0};  // "menu N" test command: open now, close after N seconds
std::atomic<bool> g_open{false}, g_filter{false}, g_audio_busy{false};

// Controller buttons of user 0 as the game itself last read them (XamInputGetState).
// The panel must NOT call InputSystem::GetState from the UI thread: InputSystem is not thread-safe
// and the game polls it at the same time (that is why guest input calls go through
// UfcInputLockedCall). Measured on the ROG Ally (Linux, 18/11/2026): the UI thread (QuitPanel::OnDraw)
// and a game thread (XamInputGetState) both ended inside InputSystem::RefreshDevices, each at 100% CPU,
// so no frame was ever presented ("no image"). It is a race, so some runs start fine.
std::atomic<uint16_t> g_pad_buttons{0};
std::atomic<bool> g_pad_observed{false};  // true once the XamInputGetState wrapper reports buttons
}  // namespace
struct PPCContext;
void UfcInputLockedCall(void (*real)(PPCContext&, uint8_t*), PPCContext& ctx, uint8_t* base, const char* name);
namespace {
// Fallback while the wrapper does not report (an older ufc_test_input object): read the pad inside the
// same input lock the game's XamInput calls take (UfcInputLockedCall, ufc_r8_fixes.cpp), so the two
// threads never run InputSystem at the same time.
uint16_t g_locked_read = 0;
// Test command "menu N T keys": buttons pressed one after the other (u d l r: D-pad, a b, L R), after a second.
std::string g_test_keys;
Clock::time_point g_test_start;
uint16_t TestKeys() {
  if (g_test_keys.empty()) return 0;
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - g_test_start).count() - 1000;
  if (elapsed < 0) return 0;
  const size_t step = size_t(elapsed / 300);
  if (step >= g_test_keys.size() || elapsed % 300 > 150) return 0;
  switch (g_test_keys[step]) {
    case 'u': return 0x0001;
    case 'd': return 0x0002;
    case 'l': return 0x0004;
    case 'r': return 0x0008;
    case 'a': return 0x1000;
    case 'b': return 0x2000;
    case 'L': return 0x0100;
    case 'R': return 0x0200;
  }
  return 0;
}
void LockedRead(PPCContext&, uint8_t*) {
  g_locked_read = 0;
  auto* runtime = rex::Runtime::instance();
  if (!runtime || !runtime->input_system()) return;
  auto* input = static_cast<rex::input::InputSystem*>(runtime->input_system());
  rex::input::X_INPUT_STATE state{};
  if (input->GetState(0, &state) != rex::X_RESULT(0)) return;
  g_locked_read = uint16_t(state.gamepad.buttons);
  g_locked_read = ufc::SwitchButtons(g_locked_read);
  // The left stick moves through the menu as the D-pad does.
  constexpr int kPushed = 16000;
  const int x = state.gamepad.thumb_lx, y = state.gamepad.thumb_ly;
  if (y > kPushed) g_locked_read |= 0x0001;
  if (y < -kPushed) g_locked_read |= 0x0002;
  if (x < -kPushed) g_locked_read |= 0x0004;
  if (x > kPushed) g_locked_read |= 0x0008;
}
uint16_t PadButtons(bool direct) {
  if (const uint16_t pressed = TestKeys(); pressed || !g_test_keys.empty()) return pressed;
  if (!direct && g_pad_observed.load(std::memory_order_relaxed)) return g_pad_buttons.load(std::memory_order_relaxed);
  alignas(64) static unsigned char dummy[64];
  UfcInputLockedCall(LockedRead, *reinterpret_cast<PPCContext*>(dummy), nullptr, "GameMenu");
  return g_locked_read;
}

class GameMenu final : public rex::ui::ImGuiDialog {
 public:
  GameMenu(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window) : ImGuiDialog(drawer), drawer_(drawer), window_(window) {}
  ~GameMenu() override { g_open = false; ufc::DestroyLauncher(pages_); }

 private:
  void Show(bool open) {
    if (open == g_open) return;
    if (open && !pages_) {
      pages_ = ufc::CreateGameMenu(drawer_, ufc::UiDrawer(*drawer_), {[this] { Show(false); },
                                                        [this] {
                                                          Show(false);
                                                          REXLOG_INFO("[ufc-game-menu] quit requested");
                                                          rex::FlushLogging();
                                                          if (window_) window_->RequestClose();
                                                        },
                                                        [] { return PadButtons(true); }});
    }
    if (open) g_filter = true;
    g_open = open;
    if (open) mouse_look_ = rex::input::mnk::IsMouseLookActive();
    rex::input::mnk::SetMouseLookActive(!open && mouse_look_);  // the menu needs the cursor
    ufc::ShowGameMenu(pages_.get(), open);
    REXLOG_INFO("[ufc-game-menu] {}", open ? "opened" : "closed");
  }

  void OnDraw(ImGuiIO&) override {
    if (!REXCVAR_GET(ufc_quit_panel)) { g_toggle_request = false; return; }
    const uint16_t pad = PadButtons(g_open);
    const auto now = Clock::now();
    const bool combo = (pad & kBack) && (pad & kStart);
    if (!combo) { combo_since_.reset(); combo_fired_ = false; }
    else if (!combo_since_) combo_since_ = now;
    else if (!combo_fired_ && now - *combo_since_ >= kComboHold) { combo_fired_ = true; g_toggle_request = true; }
    if (const int seconds = g_test_seconds.exchange(0)) { g_toggle_request = true; test_until_ = now + std::chrono::seconds(seconds); }
    if (test_until_ && now >= *test_until_) { test_until_.reset(); Show(false); }
    if (std::exchange(g_toggle_request, false)) Show(!g_open);
    // With ufc_present_on_guest_frame (ufc_r8_fixes) the ImGui drawer is detached from the presenter and drawn only
    // when the game delivers a frame. The menu holds the game at its swap, so no frame came after the first one: the
    // menu stayed on screen without reading the pad or the keyboard again (ROG Ally, Linux, 10/12/2026: log shows
    // "[ufc-game-menu] opened" and no paint until the window was closed). While it is open the menu asks for the
    // next paint itself.
    // Rog Ally test, 10/12/2026: asking for every next paint at once drew the menu as fast as the GPU could (the
    // FPS counter went far past 60 while F1 was open, with the fan and battery to match). The next paint is asked
    // for on a 60 Hz beat instead.
    if (g_open && window_) {
      constexpr auto kFrame = std::chrono::nanoseconds(16'666'667);
      const auto moment = Clock::now();
      if (next_paint_ > moment && next_paint_ - moment <= kFrame) std::this_thread::sleep_until(next_paint_);
      next_paint_ = std::max(next_paint_ + kFrame, Clock::now());
      window_->RequestPaint();
    }
  }

  rex::ui::ImGuiDrawer* drawer_;
  rex::ui::Window* window_;
  std::shared_ptr<ufc::Launcher> pages_;
  std::optional<Clock::time_point> combo_since_, test_until_;
  Clock::time_point next_paint_{};
  bool combo_fired_ = false, mouse_look_ = true;
};

// Pausing waits for the audio thread, which may itself wait for the stopped game: never on the game's thread.
void PauseAudio() {
  if (g_audio_busy.exchange(true)) return;
  std::thread([] {
    auto* runtime = rex::Runtime::instance();
    auto* audio = runtime ? static_cast<rex::audio::AudioSystem*>(runtime->audio_system()) : nullptr;
    if (audio) {
      audio->Pause();
      while (g_open) std::this_thread::sleep_for(std::chrono::milliseconds(5));
      audio->Resume();
    }
    g_audio_busy = false;
  }).detach();
}
}  // namespace

std::unique_ptr<rex::ui::ImGuiDialog> CreateUfcQuitPanel(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window) {
  return std::make_unique<GameMenu>(drawer, window);
}
void UfcToggleQuitPanel() { g_toggle_request = true; }
void UfcMenuTest(int seconds, const char* keys) {
  g_test_keys = keys;
  g_test_start = Clock::now();
  g_test_seconds = seconds;
}

bool UfcMenuOpen() { return g_open.load(std::memory_order_relaxed); }

// Called by __wrap___imp__VdSwap before each swap. Returns true when the game was held, so the frame limiter restarts.
bool UfcMenuHoldGame() {
  if (!g_open.load(std::memory_order_relaxed)) return false;
  const auto start = Clock::now();
  rex::cvar::SetFlagByName("native_x_renderer_paused", "true");
  PauseAudio();
  while (g_open) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  rex::cvar::SetFlagByName("native_x_renderer_paused", "false");
  REXLOG_INFO("[ufc-game-menu] game held for {} ms",
              std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
  return true;
}
// Called by __wrap___imp__XamInputGetState (inside UfcInputLockedCall's lock) after a successful
// read for user index 0, with the host-order wButtons the wrapper already decodes. True = the game must see a
// released pad: the menu is open, or the buttons that closed it are still down.
bool UfcQuitPanelObservePad(uint16_t buttons) {
  g_pad_buttons.store(buttons, std::memory_order_relaxed);
  g_pad_observed.store(true, std::memory_order_relaxed);
  if (!g_open && !buttons) g_filter = false;
  return g_filter;
}
