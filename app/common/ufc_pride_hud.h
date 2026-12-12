#pragma once
// The fight's HUD package last opened is PRIDE's (hud\exh_pride.pac): its clock is another class, so Reborn's bar code
// (ufc_career_hud_p6.cpp) cannot tell the native stamina bars from the ones it draws itself under its own clock.
#include <atomic>
#include <string>

inline std::atomic<bool> g_ufc_pride_hud{false};

// lower: lowercase guest path of a file being opened.
inline void UfcPrideHudNoteOpen(const std::string& lower) {
  const size_t at = lower.find("\\hud\\exh_");
  if (at != std::string::npos) g_ufc_pride_hud.store(lower.compare(at + 9, 6, "pride.") == 0);
}
