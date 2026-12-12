#pragma once
// 1.10 phase 0 — QA events for bancada/qa/qa_runner.py. Off by default (ufc_qa_events=false).
// Logs each guest open of a game data package (menus, stages, HUD, fighters, videos) as
//   [ufc-qa] open=<lowercase guest path>
// so the runner can wait for observable states (menu screen, arena load, pre-fight card, fight HUD, results)
// instead of fixed sleeps. Read-only: it only reads the path the game is already opening.
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/xio.h>
#include <cctype>
#include <cstdint>
#include <string>

REXCVAR_DEFINE_BOOL(ufc_qa_events, false, "Tests", "Log guest package opens as [ufc-qa] events for the QA runner");

namespace ufc_qa_events {
inline void OnOpen(const uint8_t* base, uint32_t attributes) {
  static const bool enabled = REXCVAR_GET(ufc_qa_events);
  if (!enabled || !attributes) return;
  const auto* attr = reinterpret_cast<const rex::system::X_OBJECT_ATTRIBUTES*>(base + attributes);
  const uint32_t name_addr = attr->name_ptr;
  if (!name_addr) return;
  const auto* name = reinterpret_cast<const rex::system::X_ANSI_STRING*>(base + name_addr);
  const uint32_t data = name->pointer;
  const uint16_t length = name->length;
  if (!data || !length || length >= 1024) return;
  std::string lower(reinterpret_cast<const char*>(base + data), length);
  for (auto& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
  if (!(lower.ends_with(".pac") || lower.ends_with(".mpc") || lower.ends_with(".bik") || lower.ends_with(".wmv") ||
        lower.ends_with(".xpr")))
    return;
  REXLOG_INFO("[ufc-qa] open={}", lower);
}
}  // namespace ufc_qa_events
