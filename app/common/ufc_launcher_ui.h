#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <filesystem>
#include <rex/ui/imgui_dialog.h>
struct ImFontAtlas;
namespace ufc {class Launcher;
void ConfigureLauncherDisplayFont(ImFontAtlas*,const std::filesystem::path&,bool keep_fonts=false);
// In-game menu: the launcher's pages over the paused game. pad returns the controller's buttons.
struct GameMenuHost{std::function<void()> close,quit;std::function<uint16_t()> pad;};
std::shared_ptr<Launcher> CreateGameMenu(rex::ui::ImGuiDrawer*,rex::ui::ImmediateDrawer*,GameMenuHost);
void ShowGameMenu(Launcher*,bool visible);
std::shared_ptr<Launcher> CreateLauncher(rex::ui::ImGuiDrawer*,rex::ui::ImmediateDrawer*,const std::filesystem::path&);
bool LauncherRunning(const Launcher*);
void DestroyLauncher(std::shared_ptr<Launcher>&);
// UFC icon on the game/launcher window (native Windows icon / SDL Linux icon).
void ApplyDisplayMode(int width,int height);
void ApplyWindowIcon(void* native_window);
}
