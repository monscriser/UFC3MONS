#pragma once
// The mouse as the right stick (1.13): the stick points where the mouse points, as the submission struggle asks (turn
// the right stick around). The mouse movement comes straight from SDL (ufc_test_input.cpp), in fractions of a pixel;
// it moves a virtual stick, which goes back to the centre a moment after the mouse stops.
//
// 05/12/2026: the stick used to be rebuilt from the pad value the SDK writes (pixels x 200 x sensitivity) and told apart
// from a controller by being a whole multiple of that step. Relative motion arrives in fractions of a pixel, so most
// movements failed that test, reset the virtual stick and reached the game as a tiny raw push: the stick jumped between
// full, centre and almost nothing. The deflection was also always full, so the mouse could not ask for less.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace ufc {
class MouseStick {
 public:
  using Clock = std::chrono::steady_clock;
  // dx, dy: mouse movement in pixels since the last poll (y grows downwards). sensitivity: the launcher's.
  // x and y: the pad's right stick as the SDK wrote it (controller, stick keys and its own copy of the mouse).
  void Apply(int16_t& x, int16_t& y, double dx, double dy, double sensitivity, Clock::time_point now) {
    const bool mouse = dx != 0 || dy != 0;
    if (mouse) {
      moved_ = now;
      active_ = true;
      const double scale = std::max(sensitivity, 0.01) / kReach;
      const double mx = dx * scale, my = -dy * scale;
      // Moving against the stick takes it there at once instead of first undoing the way it came.
      const double dot = vx_ * mx + vy_ * my, step = mx * mx + my * my;
      if (dot < 0 && step > 0) vx_ -= dot / step * mx, vy_ -= dot / step * my;
      vx_ += mx;
      vy_ += my;
      const double length = std::hypot(vx_, vy_);
      if (length > 1) vx_ /= length, vy_ /= length;
    } else if (x || y) {
      // The SDK reads the mouse a moment before this poll does, so its copy of the last movement can come one poll
      // late. A non-zero stick right after the mouse is that copy; later it is a controller or the stick keys.
      if (active_ && now - moved_ < kEcho) {
        x = y = 0;
      } else {
        vx_ = vy_ = 0;
        active_ = false;
        return;
      }
    } else if (!active_) {
      return;
    }
    if (!mouse && now - moved_ > kHold) {
      vx_ = vy_ = 0;
      active_ = false;
    }
    const double length = std::hypot(vx_, vy_);
    if (length < kDead) {
      x = y = 0;
      return;
    }
    // Past the dead zone the push grows with the stick, starting where the game already reads a direction.
    const double push = (kMin + (1 - kMin) * (std::min(length, 1.0) - kDead) / (1 - kDead)) * 32767.0 / length;
    x = int16_t(std::clamp(vx_ * push, -32767.0, 32767.0));
    y = int16_t(std::clamp(vy_ * push, -32767.0, 32767.0));
  }

  static constexpr double kReach = 40;  // pixels, at sensitivity 1, from the centre to the edge
  static constexpr double kDead = 0.15;
  static constexpr double kMin = 0.45;  // above the XInput dead zone (7849 / 32767)
  static constexpr auto kHold = std::chrono::milliseconds(350);
  static constexpr auto kEcho = std::chrono::milliseconds(60);

 private:
  double vx_ = 0, vy_ = 0;
  bool active_ = false;
  Clock::time_point moved_{};
};
}  // namespace ufc
