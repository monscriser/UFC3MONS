#pragma once

#include <SDL3/SDL.h>
#include <imgui.h>
#include <array>
#include <chrono>

namespace ufc {

class LauncherGamepad {
 public:
  LauncherGamepad() = default;
  LauncherGamepad(const LauncherGamepad&) = delete;
  LauncherGamepad& operator=(const LauncherGamepad&) = delete;
  ~LauncherGamepad() {
    if (gamepad_) SDL_CloseGamepad(gamepad_);
    if (initialized_) SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
  }

  void Update(ImGuiIO& io, bool enabled) {
    if (!enabled || !SDL_GetKeyboardFocus()) {
      Clear(io);
      return;
    }
    if (!attempted_) {
      attempted_ = true;
      initialized_ = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    }
    if (!initialized_) return;

    if (gamepad_ && !SDL_GamepadConnected(gamepad_)) {
      SDL_CloseGamepad(gamepad_);
      gamepad_ = nullptr;
      Clear(io);
      next_scan_ = {};
    }
    if (!gamepad_) {
      const auto now = Clock::now();
      if (now < next_scan_) return;
      next_scan_ = now + std::chrono::seconds(1);
      int count = 0;
      auto* devices = SDL_GetGamepads(&count);
      for (int i = 0; devices && i < count && !gamepad_; ++i)
        gamepad_ = SDL_OpenGamepad(devices[i]);
      SDL_free(devices);
      if (!gamepad_) return;
    }

    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    std::array<bool, kButtons.size()> down{};
    bool any_pressed = false;
    for (size_t i = 0; i < kButtons.size(); ++i) {
      down[i] = SDL_GetGamepadButton(gamepad_, kButtons[i].button);
      any_pressed |= down[i];
    }
    // Never activate a focused item from an earlier input on connect or focus gain.
    if (waiting_for_release_) {
      waiting_for_release_ = any_pressed;
      return;
    }
    Publish(io, down);
  }

 private:
  using Clock = std::chrono::steady_clock;
  struct Mapping { SDL_GamepadButton button; ImGuiKey key; };
  static constexpr std::array<Mapping, 6> kButtons{{
      {SDL_GAMEPAD_BUTTON_DPAD_UP, ImGuiKey_GamepadDpadUp},
      {SDL_GAMEPAD_BUTTON_DPAD_DOWN, ImGuiKey_GamepadDpadDown},
      {SDL_GAMEPAD_BUTTON_DPAD_LEFT, ImGuiKey_GamepadDpadLeft},
      {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ImGuiKey_GamepadDpadRight},
      {SDL_GAMEPAD_BUTTON_SOUTH, ImGuiKey_GamepadFaceDown},
      {SDL_GAMEPAD_BUTTON_EAST, ImGuiKey_GamepadFaceRight},
  }};

  void Publish(ImGuiIO& io, const std::array<bool, kButtons.size()>& current) {
    for (size_t i = 0; i < kButtons.size(); ++i)
      if (current[i] != previous_[i]) io.AddKeyEvent(kButtons[i].key, current[i]);
    previous_ = current;
  }

  void Clear(ImGuiIO& io) {
    Publish(io, {});
    io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    waiting_for_release_ = true;
  }

  SDL_Gamepad* gamepad_ = nullptr;
  Clock::time_point next_scan_{};
  std::array<bool, kButtons.size()> previous_{};
  bool attempted_ = false;
  bool initialized_ = false;
  bool waiting_for_release_ = true;
};

}  // namespace ufc
