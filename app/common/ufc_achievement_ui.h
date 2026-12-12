#pragma once

#include "ufc_achievement_texts.h"
#include "ufc_library.h"
#include "ufc_ui_drawer.h"
#include <rex/runtime.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/user_module.h>
#include <rex/system/util/xdbf_utils.h>
#include <rex/ui/immediate_drawer.h>
#include <rex/ui/overlay/achievement_icon_cache.h>
#include <rex/ui/overlay/achievement_notification.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <chrono>
#include <deque>
#include <mutex>
#include <numbers>
#include <optional>
#include <utility>

REXCVAR_DECLARE(bool, ufc_trophy_notice);  // ufc_launcher_ui.cpp
REXCVAR_DECLARE(bool, ufc_trophy_sound);
REXCVAR_DECLARE(bool, ufc_trophy_xbox);

bool UfcMenuOpen();  // ufc_quit_panel.cpp

namespace ufc::achievements {
inline constexpr uint32_t kTitleId = 0x5451087D;
inline constexpr auto kCatalogFile = "ufc3-achievements.xdbf";
// The audited Original and Reborn XEX contain the same XDBF. Validate the
// locally cached resource before giving it to the SDK's XDBF reader.
inline constexpr auto kCatalogHash =
    "84a2077aed75b077512b3fb873fef35cec33d0c9e225e0f0f73dbdc64f37824a";

inline void CacheTitleCatalog(rex::Runtime& runtime) {
  auto* kernel = runtime.kernel_state();
  if (!kernel || kernel->title_id() != kTitleId || runtime.metadata_root().empty()) return;
  auto module = kernel->GetExecutableModule();
  if (!module) return;
  uint32_t address = 0, length = 0;
  if (module->GetSection("5451087D", &address, &length) != 0 || !address || length != 488986) return;
  const auto* bytes = reinterpret_cast<const char*>(kernel->memory()->TranslateVirtual(address));
  if (!bytes || std::string_view(bytes, 4) != "XDBF") return;
  const std::string_view resource(bytes, length);
  const auto path = runtime.metadata_root() / kCatalogFile;
  try {
    if (ReadText(path) != resource) AtomicText(path, std::string(resource));
  } catch (const std::exception& error) {
    REXLOG_WARN("Could not cache local achievement catalog: {}", error.what());
  }
}

void PlayUnlockSound();  // ufc_launcher_ui.cpp

class UnlockBanner final : public rex::ui::AchievementNotificationDialog {
 public:
  UnlockBanner(rex::ui::ImGuiDrawer* drawer, rex::Runtime* runtime)
      : AchievementNotificationDialog(drawer), drawer_(drawer), runtime_(runtime) {}

  void Push(const rex::system::AchievementEvent& event) override {
    std::lock_guard guard(mutex_);
    if (pending_.size() < 64) pending_.push_back(event.achievement);
  }

 protected:
  // A disc with the picture opens into a pill with the text, and closes the same way.
  void OnDraw(ImGuiIO& io) override {
    using Clock = std::chrono::steady_clock;
    const auto now = Clock::now();
    constexpr float duration = 5.f;
    const auto previous = std::exchange(drawn_, now);
    if (UfcMenuOpen()) {  // the notice waits behind the pause menu
      shown_ += now - previous;
      return;
    }
    if (current_ && std::chrono::duration<float>(now - shown_).count() >= duration) current_.reset();
    while (!current_) {
      std::lock_guard guard(mutex_);
      if (pending_.empty()) return;
      current_ = std::move(pending_.front());
      pending_.pop_front();
      shown_ = now;
      const auto language = rex::cvar::GetFlagByName("user_language");
      if (const auto* words = NewWords(current_->id, language == "9" ? 0 : language == "5" ? 2 : 1,
                                       rex::cvar::GetFlagByName("ufc_session_edition") != "original")) {
        current_->label = words->name;
      }
      if (REXCVAR_GET(ufc_trophy_sound)) PlayUnlockSound();
      if (!REXCVAR_GET(ufc_trophy_notice)) current_.reset();
    }
    const float age = std::chrono::duration<float>(now - shown_).count(), left = duration - age;
    const auto language = rex::cvar::GetFlagByName("user_language");
    const char* unlocked = language == "9" ? "Conquista desbloqueada" : language == "5" ? "Logro desbloqueado" : "Achievement unlocked";
    if (REXCVAR_GET(ufc_trophy_xbox)) {
      DrawToast(io, age, duration, unlocked, std::to_string(current_->gamerscore) + "G - " + current_->label);
      return;
    }
    const auto ease = [](float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); };
    const float alpha = ease(std::min(age, left) / .25f), open = ease((std::min(age, left) - .25f) / .35f);
    const float words = ease((std::min(age, left) - .5f) / .25f);

    const std::string title = std::string(unlocked) +
                              " \xC2\xB7 " + std::to_string(current_->gamerscore) + " G";
    ImFont *body = ImGui::GetFont(), *strong = body;
    for (auto* font : io.Fonts->Fonts) {
      if (std::string_view(font->GetDebugName()) == "UFC3MONS Body") body = font;
      if (std::string_view(font->GetDebugName()) == "UFC3MONS Controls") strong = font;
    }
    const float scale = std::clamp(std::min(io.DisplaySize.x / 1280.f, io.DisplaySize.y / 720.f), .7f, 3.f);
    const float height = 64 * scale, pad = 8 * scale, small = 17 * scale, big = 22 * scale;
    const ImVec2 top = body->CalcTextSizeA(small, FLT_MAX, 0, title.c_str());
    const ImVec2 name = strong->CalcTextSizeA(big, FLT_MAX, 0, current_->label.c_str());
    const float text = std::min(std::max(top.x, name.x), io.DisplaySize.x * .8f - height * 1.5f);
    const float width = height + (text + height * .5f) * open;
    const float x = (io.DisplaySize.x - width) * .5f, y = 26 * scale;
    const auto colour = [&](int r, int g, int b, float a) { return IM_COL32(r, g, b, int(255 * a * alpha)); };
    auto* draw = ImGui::GetForegroundDrawList();
    const ImVec2 from(x, y), to(x + width, y + height);
    draw->AddRectFilled(from, to, colour(14, 15, 19, .94f), height * .5f);
    draw->AddRect(from, to, colour(216, 28, 40, 1.f), height * .5f, 0, std::max(1.5f, 2 * scale));
    if (!icons_) icons_.emplace(UiDrawer(*drawer_), runtime_);
    if (auto* icon = icons_->GetIcon(*current_)) {
      draw->AddImageRounded(reinterpret_cast<ImTextureID>(icon), ImVec2(x + pad, y + pad), ImVec2(x + height - pad, y + height - pad),
                            ImVec2(0, 0), ImVec2(1, 1), colour(255, 255, 255, 1), height * .5f - pad);
    }
    if (words > 0) {
      const float left_edge = x + height + 4 * scale, line = (height - small - big) * .5f;
      draw->PushClipRect(from, ImVec2(to.x - height * .25f, to.y), true);
      draw->AddText(body, small, ImVec2(left_edge, y + line - scale), colour(255, 128, 136, words), title.c_str());
      draw->AddText(strong, big, ImVec2(left_edge, y + line + small), colour(244, 245, 248, words), current_->label.c_str());
      draw->PopClipRect();
    }
  }

 private:
  // The Xbox 360 notice, drawn here: a disc with a trophy and a green ring opens into a pill with two lines of text.
  static void DrawToast(const ImGuiIO& io, float age, float duration, const char* title, const std::string& name) {
    constexpr float pi = std::numbers::pi_v<float>;
    const auto ease = [](float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); };
    const float edge = std::min(age, duration - age);
    const float grow = std::clamp(edge / .3f, 0.f, 1.f), alpha = ease(edge / .2f);
    const float bounce = 1 + 2.7f * std::pow(grow - 1, 3.f) + 1.7f * std::pow(grow - 1, 2.f);  // a little past its size, then back
    const float open = ease((edge - .55f) / .4f), words = ease((edge - .85f) / .2f);

    ImFont* font = ImGui::GetFont();
    for (auto* each : io.Fonts->Fonts) {
      if (std::string_view(each->GetDebugName()) == "UFC3MONS Body") font = each;
    }
    const float scale = std::clamp(std::min(io.DisplaySize.x / 1280.f, io.DisplaySize.y / 720.f), .7f, 3.f);
    const float radius = 35 * scale, size = 21 * scale;
    const float text = std::min(std::max(font->CalcTextSizeA(size, FLT_MAX, 0, title).x, font->CalcTextSizeA(size, FLT_MAX, 0, name.c_str()).x),
                                io.DisplaySize.x * .8f - radius * 3);
    const float width = radius * 2 + (text + radius * .95f) * open;
    const float x = (io.DisplaySize.x - width) * .5f, y = io.DisplaySize.y * .8f - radius;
    const ImVec2 centre(x + radius, y + radius), end(x + width, y + radius * 2);
    const auto colour = [&](int r, int g, int b, float a) { return IM_COL32(r, g, b, int(255 * a * alpha)); };
    auto* draw = ImGui::GetForegroundDrawList();
    // The vertices since `first` fade from one gray to the other, top to bottom.
    const auto shade = [&](int first, float top, float bottom, int from, int to) {
      for (int i = first; i < draw->VtxBuffer.Size; ++i) {
        auto& vertex = draw->VtxBuffer[i];
        const int gray = from + int(float(to - from) * std::clamp((vertex.pos.y - top) / (bottom - top), 0.f, 1.f));
        vertex.col = IM_COL32(gray, gray, gray, 0) | (vertex.col & IM_COL32_A_MASK);
      }
    };

    if (open > 0) {
      const float inset = 3 * scale;
      const ImVec2 from(x + inset, y + inset), to(end.x, end.y - inset);
      draw->AddRectFilled(ImVec2(from.x, from.y + 4 * scale), ImVec2(to.x + scale, to.y + 4 * scale), colour(0, 0, 0, .3f), radius);
      const int first = draw->VtxBuffer.Size;
      draw->AddRectFilled(from, to, colour(255, 255, 255, .95f), radius);
      shade(first, from.y, to.y, 107, 46);
      draw->AddRect(from, to, colour(168, 171, 174, .8f), radius, 0, 1.2f * scale);
      if (words > 0) {
        draw->PushClipRect(from, ImVec2(to.x - radius * .4f, to.y), true);
        const float left = centre.x + radius * 1.25f, line = size * 1.12f;
        draw->AddText(font, size, ImVec2(left, centre.y - line), colour(255, 255, 255, words), title);
        draw->AddText(font, size, ImVec2(left, centre.y), colour(255, 255, 255, words), name.c_str());
        draw->PopClipRect();
      }
    }

    const float r = radius * bounce;
    draw->AddCircleFilled(centre, r, colour(30, 32, 33, 1), 64);
    int first = draw->VtxBuffer.Size;
    draw->AddCircleFilled(centre, r * .97f, colour(255, 255, 255, 1), 64);
    shade(first, centre.y - r, centre.y + r, 240, 132);
    // The ring's four lights turn while the notice opens, then the first player's stays on.
    const int turn = int(age / .09f) % 4;
    for (int i = 0; i < 4; ++i) {
      const bool lit = age < 1.f ? i == turn : i == 0;
      const float start = pi + i * pi / 2 + .1f;
      draw->PathArcTo(centre, r * .84f, start, start + pi / 2 - .2f, 24);
      draw->PathStroke(lit ? colour(126, 214, 30, 1) : colour(150, 154, 157, 1), 0, r * .13f);
      if (lit) {
        draw->PathArcTo(centre, r * .84f, start, start + pi / 2 - .2f, 24);
        draw->PathStroke(colour(176, 255, 70, .28f), 0, r * .26f);
      }
    }
    first = draw->VtxBuffer.Size;
    draw->AddCircleFilled(centre, r * .7f, colour(255, 255, 255, 1), 48);
    shade(first, centre.y - r * .7f, centre.y + r * .7f, 116, 42);
    // The trophy, in units of the disc.
    const auto at = [&](float px, float py) { return ImVec2(centre.x + px * r, centre.y + py * r); };
    const ImU32 cup = colour(250, 251, 252, 1);
    for (float side : {-1.f, 1.f}) {
      draw->AddBezierCubic(at(side * .22f, -.27f), at(side * .45f, -.3f), at(side * .42f, .02f), at(side * .12f, .04f), cup, r * .055f, 20);
    }
    draw->PathLineTo(at(-.25f, -.37f));
    draw->PathLineTo(at(.25f, -.37f));
    draw->PathBezierCubicCurveTo(at(.25f, -.05f), at(.16f, .08f), at(0, .12f), 16);
    draw->PathBezierCubicCurveTo(at(-.16f, .08f), at(-.25f, -.05f), at(-.25f, -.37f), 16);
    draw->PathFillConvex(cup);
    draw->AddRectFilled(at(-.045f, .08f), at(.045f, .28f), cup);
    draw->AddRectFilled(at(-.18f, .26f), at(.18f, .37f), cup, r * .03f);
  }

  std::mutex mutex_;
  std::deque<rex::system::AchievementInfo> pending_;
  std::optional<rex::system::AchievementInfo> current_;
  std::chrono::steady_clock::time_point shown_, drawn_;
  rex::ui::ImGuiDrawer* drawer_;
  rex::Runtime* runtime_;
  std::optional<rex::ui::AchievementIconCache> icons_;
};
}  // namespace ufc::achievements
