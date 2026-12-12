#pragma once
// Nintendo Switch controllers (1.13): each button does what its letter says, in menus and in the fight, as on the Switch.
// The game's controller driver goes by position, where A/B and X/Y are the other way around. The keyboard never changes.
#include <rex/cvar.h>
#include <rex/input/input_system.h>
#include <rex/runtime.h>
#include <cstdint>

REXCVAR_DECLARE(bool, ufc_switch_controller);

namespace ufc {
// Call inside the input lock. True when the player's last input came from a controller.
inline bool ControllerInHand(uint32_t user) {
  if (user) return true;  // the keyboard only plays as the first player
  auto* runtime = rex::Runtime::instance();
  auto* input = runtime ? static_cast<rex::input::InputSystem*>(runtime->input_system()) : nullptr;
  rex::input::X_INPUT_CAPABILITIES caps{};
  // The keyboard driver reports 0x7FFF here, a controller -1.
  return input && input->GetCapabilities(0, 0, &caps) == rex::X_RESULT(0) && int16_t(caps.gamepad.thumb_lx) != 0x7FFF;
}
// A (0x1000) with B (0x2000), X (0x4000) with Y (0x8000).
inline uint16_t SwitchButtons(uint16_t buttons, uint32_t user = 0) {
  if (!(buttons & 0xF000) || !REXCVAR_GET(ufc_switch_controller) || !ControllerInHand(user)) return buttons;
  return uint16_t((buttons & 0x0FFF) | (buttons & 0x5000) << 1 | (buttons & 0xA000) >> 1);
}
}  // namespace ufc
