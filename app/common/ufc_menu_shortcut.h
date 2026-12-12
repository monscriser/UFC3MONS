#pragma once

#include <chrono>
#include <optional>

namespace ufc {

class MenuShortcut {
 public:
  using Clock = std::chrono::steady_clock;

  struct Result {
    bool toggle = false;
    bool suppress_start_select = false;
  };

  // Use the buttons from the active controller's raw sample before guest filtering.
  Result Sample(Clock::time_point now, bool connected, bool start, bool select) {
    if (!connected || (!start && !select)) {
      chord_.reset();
      suppress_ = false;
      return {};
    }
    if (!suppress_ && start && select) {
      chord_ = now;
      suppress_ = true;
    }
    if (!start || !select) chord_.reset();
    if (chord_ && now - *chord_ >= std::chrono::seconds(3)) {
      chord_.reset();
      return {true, true};
    }
    return {false, suppress_};
  }

 private:
  std::optional<Clock::time_point> chord_;
  bool suppress_ = false;
};

}  // namespace ufc
