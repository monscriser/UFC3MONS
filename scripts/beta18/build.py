#!/usr/bin/env python3
"""P14 launcher build: recompile ufc_launcher_ui + main (bigger fonts) + frontdoor, relink the 4 game exes.
Recipes come from P12 (Reborn win/linux, Original linux) and P13 (Original win). Usage: build.py [variant...] [--control]"""
import json, os, re, shlex, subprocess, sys, hashlib, shutil
from pathlib import Path
P14 = os.environ.get(
    "UFC3_BUILD_TREE",
    "/mnt/c/Users/Monscriser/Documents/Codex/2026-11-09/o-zip-inclui-o-c-digo/work/technique-cheat/build-tree",
)
P12 = "/mnt/e/PROJETOS ANTIGOS/UFC3MONS-trabalho/shirt-variety-p12-27-10/release"
P13O = os.environ.get(
    "UFC3_ORIGINAL_WIN_RECIPES",
    "/mnt/c/Users/Monscriser/Documents/Codex/2026-10-27/continue-a-investiga-o-da-faixa/work/p13-original",
)
WIN_CXX = os.environ.get("UFC3_WINDOWS_CXX")
SRC12, SRC14 = P12 + "/src", P14 + "/src"
REPO_CAF_SOURCE = Path(os.environ.get("UFC3_CAF_SOURCE") or Path(__file__).resolve().parents[2] / "app/common/ufc_caf_fast_build.cpp")
# BETA 1.8: Reborn chunk 229 = BETA 1.5 switch fix + issue #24 (jump table entry 7 ->
# sub_83669280). Built by work/beta18/build-fix24-objects.sh / build-fix24-linux.sh; the
# Windows object is the one validated in-game for #24, the Linux one was rebuilt with the
# archived recipe (its control object matches beta15-fix-switch/linux/fix.o byte for byte).
REBORN_SWITCH_FIX = Path(os.environ.get(
    "UFC3_REBORN_SWITCH_FIX", "/mnt/c/Users/Monscriser/Documents/Codex/2026-11-14/new-chat-3/work/beta18"))
REBORN_SWITCH_OBJECTS = {
    "win-reborn": REBORN_SWITCH_FIX / "win/fix24-validated.obj",
    "linux-reborn": REBORN_SWITCH_FIX / "linux/fix24.o",
}
V = {
 "win-reborn":  dict(dir=P12+"/apps/windows/reborn", main=P12+"/apps/windows/reborn/main.command.json", ui=P12+"/apps/windows/reborn/ufc_launcher_ui.command.json", link=P12+"/apps/windows/reborn/link.command.json", cwd="/mnt/e/UFC3-RexGlue-Lab/build/native-r9-sdk", ext=".obj", exe="ufc3-launcher-l1.exe"),
 "win-original":dict(dir=P13O, main=P13O+"/compile.command.json", ui=P12+"/apps/windows/original/ufc_launcher_ui.command.json", link=P13O+"/link-new.command.json", cwd="/mnt/e/UFC3-RexGlue-Lab/build/original-v48", ext=".obj", exe="ufc3-original-v48.exe"),
 "linux-reborn":dict(dir=P12+"/apps/linux/reborn", main=P12+"/apps/linux/reborn/main.command.json", ui=P12+"/apps/linux/reborn/ufc_launcher_ui.command.json", link=P12+"/apps/linux/reborn/link.command.json", cwd="/", ext=".o", exe="ufc3-launcher-l1"),
 "linux-original":dict(dir=P12+"/apps/linux/original", main=P12+"/apps/linux/original/main.command.json", ui=P12+"/apps/linux/original/ufc_launcher_ui.command.json", link=P12+"/apps/linux/original/link.command.json", cwd="/", ext=".o", exe="ufc3-original-v48"),
}
FONT_OLD = "atlas->AddFontFromFileTTF(ufc::U8(file).c_str(),16.f);}"
FONT_NEW = "atlas->AddFontFromFileTTF(ufc::U8(file).c_str(),16.f);atlas->AddFontFromFileTTF(ufc::U8(file).c_str(),21.f);atlas->AddFontFromFileTTF(ufc::U8(file).c_str(),28.f);}"
# P14.7: window close on Windows. ReXApp::OnClosing ends with std::_Exit(0), which in the UCRT still calls
# ExitProcess -> DLL_PROCESS_DETACH -> static destructors in librexruntime/libc++ while title threads were just
# killed -> std::terminate ([ufc-crash] in the 2x repro log). Same steps, but TerminateProcess (no DLL teardown).
CLASS_OLD = "class Ufc3App : public rex::ReXApp {"
CLASS_NEW = """#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall TerminateProcess(void*, unsigned);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
REXCVAR_DEFINE_BOOL(ufc_exit_terminate_process, true, "UFC", "Window close: end with TerminateProcess instead of std::_Exit (no DLL teardown)");
#endif
void MountUfcMods(rex::Runtime*);  // P14.9 Mods tab (ufc_mods_mount.cpp)
void UfcUnlinkOwnGuestMemory();  // Ally: ufc_shm_unlink.cpp
REXCVAR_DEFINE_BOOL(ufc_precompile_only, false, "UFC", "Launcher Pre-compile shaders: close right after the stored pipelines were created");
// P14.10: the pre-compile run must not show a black game window. The SDK window is SDL (created hidden,
// shown by Open); SDL3 is already linked for the launcher, declared here because main.cpp does not include it.
struct SDL_Window;
extern "C" SDL_Window** SDL_GetWindows(int* count);
extern "C" bool SDL_HideWindow(SDL_Window* window);
extern "C" bool SDL_SetWindowPosition(SDL_Window* window, int x, int y);
extern "C" bool SDL_SetWindowSize(SDL_Window* window, int w, int h);
extern "C" void SDL_free(void* mem);
#ifdef _WIN32
// The SDK shows and resizes the window again right before creating the pipelines; a watcher thread hides
// any visible window of this process at once until the run ends (ShowWindow is safe from another thread).
// While the UI thread is blocked creating pipelines a hide request waits in its queue, so the window is also made
// fully transparent, without a taskbar button and off-screen: even if the SDK shows it again nothing appears.
static BOOL CALLBACK UfcGhostOwnWindow(HWND window, LPARAM) {
  DWORD pid = 0;
  GetWindowThreadProcessId(window, &pid);
  if (pid != GetCurrentProcessId()) return TRUE;
  SetWindowLongPtrW(window, GWL_EXSTYLE, (GetWindowLongPtrW(window, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TOOLWINDOW) & ~WS_EX_APPWINDOW);
  SetLayeredWindowAttributes(window, 0, 0, LWA_ALPHA);
  SetWindowPos(window, nullptr, -32000, -32000, 1, 1, SWP_NOZORDER | SWP_NOACTIVATE);
  ShowWindow(window, SW_HIDE);
  return TRUE;
}
// Measured 29/10: SDL shows the window ~60 ms before the first app hook after Open. A CBT hook installed in
// OnPreSetup (before the window exists) makes every window of the pre-compile run born transparent and off-screen.
// (SDL later resets the extended style, so a taskbar button may still flash for a few ms; the window stays off-screen.)
static LRESULT CALLBACK UfcPrecompileCbt(int code, WPARAM wparam, LPARAM lparam) {
  if (code == HCBT_CREATEWND) {
    HWND window = reinterpret_cast<HWND>(wparam);
    auto* create = reinterpret_cast<CBT_CREATEWNDW*>(lparam)->lpcs;
    if (!create->hwndParent) {
      create->x = -32000; create->y = -32000;
      SetWindowLongPtrW(window, GWL_EXSTYLE, (GetWindowLongPtrW(window, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TOOLWINDOW) & ~WS_EX_APPWINDOW);
      SetLayeredWindowAttributes(window, 0, 0, LWA_ALPHA);
    }
  }
  return CallNextHookEx(nullptr, code, wparam, lparam);
}
static BOOL CALLBACK UfcHideOwnWindow(HWND window, LPARAM) {
  DWORD pid = 0;
  GetWindowThreadProcessId(window, &pid);
  if (pid == GetCurrentProcessId() && IsWindowVisible(window)) ShowWindowAsync(window, SW_HIDE);
  return TRUE;
}
#endif
static void UfcPrecompileHideWindow() {
  if (!REXCVAR_GET(ufc_precompile_only)) return;
#ifdef _WIN32
  static bool watcher = false;
  if (!watcher) {
    watcher = true;
    std::thread([] { for (;;) { EnumWindows(UfcHideOwnWindow, 0); std::this_thread::sleep_for(std::chrono::milliseconds(2)); } }).detach();
  }
  EnumWindows(UfcGhostOwnWindow, 0);  // UI thread: applied at once
#endif
  int count = 0;
  if (SDL_Window** windows = SDL_GetWindows(&count)) {
    // Also off-screen and tiny: the SDK may show the window again later (seen once for ~100 ms).
    for (int i = 0; i < count; ++i) { SDL_SetWindowSize(windows[i], 1, 1); SDL_SetWindowPosition(windows[i], -32000, -32000); SDL_HideWindow(windows[i]); }
    SDL_free(windows);
  }
  REXLOG_INFO("[ufc-precompile] game window hidden ({} window(s))", count);
}
// Called from OnPreSetup, before the SDK creates the window.
static void UfcPrecompileEarly() {
  if (!REXCVAR_GET(ufc_precompile_only)) return;
#ifdef _WIN32
  SetWindowsHookExW(WH_CBT, UfcPrecompileCbt, nullptr, GetCurrentThreadId());
#endif
}
class Ufc3App : public rex::ReXApp {"""
CLOSE_OLD = "  bool OnWindowCloseRequested() override { return !ufc::LauncherRunning(launcher_.get()); }"
CLOSE_NEW = CLOSE_OLD + """
#ifdef _WIN32
  void OnClosing(rex::ui::UIEvent& e) override {
    (void)e;
    REXLOG_INFO("Window closing, shutting down...");
    if (runtime() && runtime()->kernel_state()) runtime()->kernel_state()->TerminateTitle();
    const bool hard = REXCVAR_GET(ufc_exit_terminate_process);
    REXLOG_INFO("Title terminated; hard-exiting process ({}).", hard ? "TerminateProcess" : "_Exit");
    rex::FlushLogging();
    if (hard) TerminateProcess(GetCurrentProcess(), 0);
    std::_Exit(0);
  }
#endif
  // P14.8: optional pre-compile run. ReXApp::LaunchModule creates every pipeline of the shader storage
  // (blocking, with this GPU's driver) right before this call; stop here, before the title starts.
  // P14.10: last UI-thread point before the blocking pipeline creation; hide again (the SDK restores the window).
  void OnPreLaunchModule() override { UfcPrecompileHideWindow(); }
  std::unique_ptr<rex::ui::AchievementNotificationDialog> CreateAchievementNotificationDialog() override {
    if (!imgui_drawer() || !immediate_drawer() || !runtime()) return nullptr;
    return std::make_unique<ufc::achievements::UnlockBanner>(imgui_drawer(), runtime());
  }
  void OnPostLaunchModule(rex::system::XThread* thread) override {
    (void)thread;
    if (!REXCVAR_GET(ufc_precompile_only)) {
      if (runtime()) ufc::achievements::CacheTitleCatalog(*runtime());
      return;
    }
    REXLOG_INFO("[ufc-precompile] done; closing before the game starts.");
    rex::FlushLogging();
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), 0);
#endif
    std::_Exit(0);
  }"""

# P14.9: mods replace game files before anything else reads them.
POST_OLD = "void OnPostLoadXexImage() override {"
POST_NEW = POST_OLD + "UfcPrecompileHideWindow();MountUfcMods(runtime());UfcUnlinkOwnGuestMemory();"  # Ally: /dev/shm
# P14.10: first app hook after ReXApp::SetupPresentation opened the window.
FIN_OLD = "std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& paths,std::function<void(rex::PathConfig)>) override {"
FIN_NEW = FIN_OLD + "UfcPrecompileHideWindow();"
PRE_OLD = "void OnPreSetup(rex::RuntimeConfig& config) override {"
PRE_NEW = PRE_OLD + ('UfcPrecompileEarly();'
    # BETA1.1: never tear. Mailbox if the driver has it, otherwise FIFO. UFC_PRESENT_MODE=immediate|fifo = A/B tests only.
    '{const char* ufc_pm=std::getenv("UFC_PRESENT_MODE");const std::string_view ufc_pmv=ufc_pm?ufc_pm:"";'
    'if(ufc_pmv!="immediate"){rex::cvar::SetFlagByName("vulkan_allow_present_mode_immediate","false");'
    'rex::cvar::SetFlagByName("vulkan_allow_present_mode_fifo_relaxed","false");}'
    'if(ufc_pmv=="fifo")rex::cvar::SetFlagByName("vulkan_allow_present_mode_mailbox","false");}')

QUIT_PATCHES = (
    ("class Ufc3App : public rex::ReXApp {",
     "std::unique_ptr<rex::ui::ImGuiDialog> CreateUfcQuitPanel(rex::ui::ImGuiDrawer*, rex::ui::Window*);\n"
     "void UfcToggleQuitPanel();\n"
     "class Ufc3App : public rex::ReXApp {"),
    ("    fps_overlay_ = CreateUfcFpsOverlay(drawer);",
     "    fps_overlay_ = CreateUfcFpsOverlay(drawer);\n"
     "    quit_panel_ = CreateUfcQuitPanel(drawer, window());\n"
     "    rex::ui::RegisterBind(\"bind_ufc_quit\", \"F1\", \"Menu do jogo\", [] { UfcToggleQuitPanel(); });"),
    ("    fps_overlay_.reset();",
     "    rex::ui::UnregisterBind(\"bind_ufc_quit\");\n    quit_panel_.reset();\n    fps_overlay_.reset();"),
    ("  std::unique_ptr<rex::ui::ImGuiDialog> fps_overlay_;",
     "  std::unique_ptr<rex::ui::ImGuiDialog> fps_overlay_;\n  std::unique_ptr<rex::ui::ImGuiDialog> quit_panel_;"),
)
REPO_QUIT_SOURCE = Path(__file__).resolve().parents[2] / "app/common/ufc_quit_panel.cpp"
# Ally fixes: these units come from the repository app/common (not from the P14 tree).
REPO_UNITS = {u: Path(__file__).resolve().parents[2] / f"app/common/{u}.cpp" for u in ("ufc_caf_fast_build", "ufc_quit_panel", "ufc_shm_unlink", "ufc_cutscene_60", "ufc_caf_thumb", "ufc_pgo_dump", "ufc_model_guard", "ufc_native_hooks", "ufc_rex_first_boot_save", "ufc_reborn_caf_page", "ufc_cpu_sampler", "ufc_select_confirm_diag", "ufc_reborn_select_gate", "ufc_reborn_plate", "ufc_reborn_footer_width", "ufc_wait_diag", "ufc_havok_lookup", "ufc_table_bake", "ufc_ticker_speed", "ufc_ui_flipbook", "ufc_menu_guard", "ufc_offline_achievements", "ufc_strength_diag", "ufc_shirt_fit")}

# BETA 1.8 PGO: extra flags for every compile (UFC_EXTRA_CXXFLAGS) and link (UFC_EXTRA_LDFLAGS) this script runs.
EXTRA_CXX = shlex.split(os.environ.get("UFC_EXTRA_CXXFLAGS", "")) if "shlex" in globals() else []
EXTRA_LD = shlex.split(os.environ.get("UFC_EXTRA_LDFLAGS", "")) if "shlex" in globals() else []

# Separate generated image bounds, registration and fixed switch for Reborn 1.2.
REBORN12 = os.environ.get("UFC_REBORN12_CASE")
def run(args, cwd, log):
    if REBORN12 and "-c" in args:
        args = [args[0], "-I" + REBORN12 + "/generated", *args[1:]]
    reuse = os.environ.get("UFC_REPEAT_GUARD_DIAG_OBJECTS")
    if reuse and "-c" in args:
        target = Path(args[args.index("-o") + 1])
        rebuild = {unit + target.suffix for unit in ("ufc_model_guard", "fps_overlay", "ufc_caf_diagnostics", "ufc_native_hooks", "ufc_test_input", "ufc_rex_first_boot_save", "ufc_reborn_caf_page", "ufc_havok_lookup", "ufc_table_bake", "ufc_ticker_speed", "ufc_ui_flipbook", "ufc_menu_guard", "ufc_offline_achievements", "ufc_reborn_plate", "ufc_career_hud", "ufc_quit_panel")}
        if os.environ.get("UFC_REPEAT_GUARD_DIAG_MAIN") == "1":
            rebuild.add("main" + target.suffix)
        if os.environ.get("UFC_REPEAT_GUARD_DIAG_LANGUAGE") == "1":
            rebuild.add("ufc_language" + target.suffix)
        if os.environ.get("UFC_REPEAT_GUARD_DIAG_UI") == "1":
            # main shares the launcher's Settings: an old object with another layout crashes at the start.
            rebuild |= {"ufc_launcher_ui" + target.suffix, "main" + target.suffix}
        if os.environ.get("UFC_REPEAT_GUARD_DIAG_CUTSCENE") == "1":
            rebuild.add("ufc_cutscene_60" + target.suffix)
        # 1.10: units new since the reused object set (e.g. ufc_native_hooks) are compiled, not copied.
        if target.name not in rebuild and (Path(reuse) / target.name).exists():
            shutil.copyfile(Path(reuse) / target.name, target)
            return
    if args and args[0].endswith("clang++") and (EXTRA_CXX or EXTRA_LD):
        args = list(args) + (EXTRA_CXX if "-c" in args else EXTRA_LD)
    with open(log, "w") as f:
        r = subprocess.run(args, cwd=cwd, stdout=f, stderr=subprocess.STDOUT)
    if r.returncode:
        print(open(log).read()[-4000:]); sys.exit(f"failed: {log}")

def sha(p): return hashlib.sha256(open(p, "rb").read()).hexdigest()

def swap(args, old, new):
    out = [new if a == old else a for a in args]
    if out == args: sys.exit(f"not found in recipe: {old}")
    return out

def load_recipe(path):
    with open(path, encoding="utf-8") as recipe:
        args = json.load(recipe)
    if WIN_CXX and args[0].endswith("/x86_64-w64-mingw32-clang++"):
        args[0] = WIN_CXX
    original = "/mnt/c/Users/Monscriser/Documents/Codex/"
    archive = os.environ.get("UFC3_CODEX_ARCHIVE")
    if not archive:
        return args
    archive = archive.rstrip("/") + "/"
    for i, arg in enumerate(args):
        prefix = "-I" if arg.startswith("-I") else ""
        source = arg[len(prefix):]
        if source.startswith(original) and not Path(source).exists():
            recovered = archive + source[len(original):]
            if Path(recovered).exists():
                args[i] = prefix + recovered
    return args

# UFC_RECOMP_FULL=1: UFC_RECOMP_OBJS_<VARIANT> is a complete regenerated set whose chunk count differs from the recipes.
RECOMP_FULL = os.environ.get("UFC_RECOMP_FULL") == "1"

def rebuild_original_inputs(name, variant, link, output):
    # The link recipes predate in-tree builds. Keep the platform-specific source
    # for each inherited object, but build the app objects with the current flags.
    windows = name == "win-original"
    extension = variant["ext"]
    archive = Path(os.environ["UFC3_CODEX_ARCHIVE"])
    master = archive / "2026-10-20/de/work/master-update"
    linux = archive / "2026-10-20/de/work/linux-update/pre"
    r8 = archive / "2026-10-21/continue-o-projeto-ufc3mons-port-nativo/work/r8-input-lock"
    present = Path("/mnt/e/PROJETOS ANTIGOS/UFC3MONS-trabalho/optimization-p10-25-10/present-path")
    sdk = Path("/mnt/e/UFC3-RexGlue-Lab/build") / ("sdk-installed" if windows else "sdk-linux-installed")
    edition_recipe = master / "logs" if windows else linux / "logs"
    edition_app = master / "original" if windows else linux / "src-original"
    sources = {
        "ufc_r8_fixes" + extension: r8 / "src/ufc_r8_fixes.cpp",
        "params" + extension: present / "ufc_present_params_p10.cpp",
        ("model-helper" if windows else "ufc_offline_models") + extension: Path(SRC14) / "ufc_offline_models.cpp",
        ("ufc_visual_fidelity.cpp" if windows else "ufc_visual_fidelity") + extension: Path(SRC14) / "ufc_visual_fidelity.cpp",
        ("windowed_app_main_sdl.cpp" if windows else "windowed_app_main_sdl") + extension:
            sdk / "share/rexglue/windowed_app_main_sdl.cpp",
        ("original-rex_app" if windows else "rex_app") + extension: edition_app / "rex_app.cpp",
    }
    recipes = {
        ("original-rex_app" if windows else "rex_app") + extension: edition_recipe / "original-rex_app.command.json",
    }
    if windows:
        for unit in ("native_lock_check", "native_jmpbuf"):
            sources[unit + ".cpp.obj"] = Path(SRC14) / (unit + ".cpp")
        if RECOMP_FULL:  # the regenerated sources already carry the chunk 68 fix
            link = [arg for arg in link if Path(arg).name != "original-68.obj"]
        else:
            sources["original-68.obj"] = master / "original-generated/ufc3_recomp.68.cpp"
        recipes["original-68.obj"] = master / "logs/original-generated68.command.json"
    for object_name, source in sources.items():
        old, = [arg for arg in link if Path(arg).name == object_name]
        command = load_recipe(recipes.get(object_name, variant["main"]))
        if object_name == "original-68.obj":
            # Include the same preamble textually when using a newer compiler.
            pch = command.index("-include-pch")
            del command[pch - 1:pch + 3]
        command[command.index("-c") + 1] = str(source)
        target = f"{output}/{object_name}"
        command[command.index("-o") + 1] = target
        command.insert(1, "-I" + SRC14)
        print(f"[{name}] compile inherited {source.name}")
        run(command, variant["cwd"], f"{output}/{object_name}.log")
        link = swap(link, old, target)
    return link

def build(name, control):
    v = V[name]; out = f"{P14}/build/{name}" + os.environ.get("UFC_OUT_SUFFIX", "") + ("-control" if control else "") + ("-medicao" if MEASURE else "") + ("-selectdiag" if os.environ.get("UFC_SELECT_PREVIEW_DIAG") == "1" else ""); os.makedirs(out, exist_ok=True)
    if REBORN12:
        if name not in ("win-reborn", "linux-reborn") or control or not os.environ.get("UFC_OUT_SUFFIX"):
            sys.exit("Reborn 1.2 requires win-reborn or linux-reborn with a dedicated build suffix")
        case = Path(REBORN12)
        if not json.loads((case / "generation-audit.json").read_text())["accepted_for_build"]:
            sys.exit("Reborn 1.2 generation failed")
        if not (case / "integration.json").is_file() or os.environ.get("UFC_REPEAT_GUARD_DIAG_OBJECTS"):
            sys.exit("Reborn 1.2 requires integrated sources and fresh app objects")
        is_std = "-standard" in os.environ.get("UFC_OUT_SUFFIX", "") or os.environ.get("UFC_OUT_SUFFIX") == "-reborn12"
        exe_base = "ufc3-reborn12-standard" if is_std else "ufc3-reborn12"
        v = dict(v, exe=exe_base + (".exe" if name.startswith("win") else ""))
        if os.environ.get("UFC_REBORN12_OUT_IN_BUILD") != "1":
            out = str(case / "app")
            os.makedirs(out, exist_ok=True)
    link = load_recipe(v["link"])
    if "original" in name and not control:
        link = rebuild_original_inputs(name, v, link, out)
    elif name == "linux-reborn" and not control:
        # Rebuild rex_app.o against the current sdk-linux-installed headers so its ReXApp vtable matches main.o.
        archive = Path(os.environ["UFC3_CODEX_ARCHIVE"])
        rex_src = archive / "2026-10-20/de/work/linux-update/pre/src-reborn/rex_app.cpp"
        old_rex = next(a for a in link if Path(a).name == "rex_app.o")
        cmd = load_recipe(v["main"])
        cmd[cmd.index("-c") + 1] = str(rex_src)
        cmd[cmd.index("-o") + 1] = f"{out}/rex_app.o"
        cmd.insert(1, "-I" + SRC14)
        print(f"[{name}] compile inherited {rex_src.name}")
        run(cmd, v["cwd"], f"{out}/rex_app.o.log")
        link = swap(link, old_rex, f"{out}/rex_app.o")
    elif name == "win-reborn" and not control:
        # Issue #72: the prebuilt object had AchievementManager 8 bytes off, so every unlock crashed.
        old_rex = next(a for a in link if Path(a).name == "rex_app.cpp.obj")
        cmd = load_recipe(v["main"])
        cmd[cmd.index("-c") + 1] = "/mnt/e/UFC3-RexGlue-Lab/build/sdk-installed/share/rexglue/rex_app.cpp"
        cmd[cmd.index("-o") + 1] = f"{out}/rex_app.cpp.obj"
        cmd.insert(1, "-I" + SRC14)
        print(f"[{name}] compile inherited rex_app.cpp")
        run(cmd, v["cwd"], f"{out}/rex_app.cpp.obj.log")
        link = swap(link, old_rex, f"{out}/rex_app.cpp.obj")
    old_ui = next(a for a in link if a.endswith("ufc_launcher_ui" + v["ext"]))
    old_main = next(a for a in link if a.endswith("/main" + v["ext"]))
    exe_index = link.index("-o") + 1
    if not control:
        # launcher UI from the P14 sources
        ui = [a.replace(SRC12, SRC14) for a in load_recipe(v["ui"])]
        ui[ui.index("-o") + 1] = f"{out}/ufc_launcher_ui{v['ext']}"
        print(f"[{name}] compile ui"); run(ui, v["cwd"], f"{out}/ui.log")
        # main with the extra font sizes (headers stay on P12 sources)
        main = load_recipe(v["main"]); src = next(a for a in main if a.endswith("/main.cpp"))
        text = open(src, encoding="utf-8").read()
        if text.count(FONT_OLD) != 1: sys.exit(f"font line not found once in {src}")
        for old in (CLASS_OLD, CLOSE_OLD, POST_OLD, FIN_OLD, PRE_OLD):
            if text.count(old) != 1: sys.exit(f"anchor not found once in {src}: {old[:40]}")
        text = text.replace(FONT_OLD, FONT_NEW).replace(CLASS_OLD, CLASS_NEW).replace(CLOSE_OLD, CLOSE_NEW).replace(POST_OLD, POST_NEW).replace(FIN_OLD, FIN_NEW).replace(PRE_OLD, PRE_NEW)
        text = '#include "ufc_achievement_ui.h"\n' + text
        # 1.13: register the display font in the generated launcher's existing atlas callback.
        text = text.replace(FONT_NEW, FONT_NEW + "\n    ufc::ConfigureLauncherDisplayFont(atlas,file.parent_path());")
        # 1.10: Vulkan Native bridge (ufc_native_hooks.cpp), only with --gpu_plugin=native.
        NATIVE_ANCHOR = "  void OnPreSetup(rex::RuntimeConfig& config) override {"
        if text.count(NATIVE_ANCHOR) != 1: sys.exit(f"OnPreSetup anchor not found once in {src}")
        text = text.replace(NATIVE_ANCHOR, "  void OnPostSetup() override { UfcNativeOnPostSetup(runtime(), window(), cache_root()); }\n" + NATIVE_ANCHOR)
        text = ("#include <filesystem>\nnamespace rex { class Runtime; } namespace rex::ui { class Window; }\n"
                "void UfcNativeOnPostSetup(rex::Runtime*, rex::ui::Window*, const std::filesystem::path&);\n" + text)
        cache_paths_old = '    paths.metadata_root=root/"metadata";paths.update_data_root.clear();\n    paths.config_path=root/"config"/"ufc3.toml";'
        if text.count(cache_paths_old) != 1: sys.exit(f"cache paths anchor not found once in {src}")
        text = text.replace(cache_paths_old, '    if(rex::cvar::GetFlagByName("gpu_plugin")=="native") paths.cache_root+="-native";\n    paths.metadata_root=root/"metadata";paths.update_data_root.clear();\n    paths.config_path=root/"config"/(rex::cvar::GetFlagByName("gpu_plugin")=="native"?"ufc3-native.toml":"ufc3.toml");')
        if "reborn" in name:
            isolated_paths = 'if(!rex::cvar::GetFlagByName("ufc_test_input_file").empty()) {'
            if text.count(isolated_paths) != 1:
                sys.exit(f"isolated save path anchor not found once in {src}")
            text = text.replace(isolated_paths, 'if(REXCVAR_GET(ufc_local_test_saves)||!rex::cvar::GetFlagByName("ufc_test_input_file").empty()) {')
            # 1.10, issue #31: register Reborn's virtual function 82B4E120 (app/common/ufc_vtable_entry_fix.h).
            vt_old = "ApplyUfcOfflineMemory(runtime()->memory());"
            if text.count(vt_old) != 1 or text.count('#include "ufc3_init.h"\n') != 1:
                sys.exit(f"vtable entry anchors not found once in {src}")
            vt_header = Path(__file__).resolve().parents[2] / "app/common/ufc_vtable_entry_fix.h"
            text = text.replace(vt_old, vt_old + "UfcInstallVtableEntryFix(runtime()->memory());")
            text = text.replace('#include "ufc3_init.h"\n', f'#include "ufc3_init.h"\n#include "{vt_header}"\n')
            text = ('#include <rex/cvar.h>\n'
                    'REXCVAR_DEFINE_BOOL(ufc_local_test_saves, false, "Tests", '
                    '"Use saves next to the executable independently of input mode");\n' + text)
        # 1.14: ReXApp::OnDestroy frees the window before the runtime, whose keyboard driver then detached from the freed
        # window (0xC0000374 when the app ends without its window being closed). End the input drivers first.
        shutdown = "  void OnShutdown() override {\n"
        if text.count(shutdown) != 1: sys.exit(f"OnShutdown anchor not found once in {src}")
        text = text.replace(shutdown, shutdown + "    if (runtime() && runtime()->input_system()) runtime()->input_system()->Shutdown();\n")
        # BETA 1.8: in-game quit panel (app/common/ufc_quit_panel.cpp): F4, or Back + Start held 1 s.
        for old, new in QUIT_PATCHES:
            if text.count(old) != 1: sys.exit(f"quit panel anchor not found once in {src}: {old[:40]}")
            text = text.replace(old, new)
        # 1.13: the in-game menu uses the launcher's fonts, after the ones the game window already has.
        fonts = "  void OnConfigureFonts(ImFontAtlas* atlas) override {\n    if(!REXCVAR_GET(ufc_configurator))return;"
        if text.count(fonts) != 1: sys.exit(f"font callback anchor not found once in {src}")
        text = text.replace(fonts, fonts.replace("return;", '{ufc::ConfigureLauncherDisplayFont(atlas,rex::filesystem::GetExecutableFolder()/"ui",true);return;}'))
        # 1.13: exclusive fullscreen, or a game window that fits the screen (ufc_launcher_ui.cpp).
        overlay = "    fps_overlay_ = CreateUfcFpsOverlay(drawer);"
        if text.count(overlay) != 1: sys.exit(f"overlay anchor not found once in {src}")
        text = text.replace(overlay, '    ufc::ApplyDisplayMode(std::atoi(rex::cvar::GetFlagByName("window_width").c_str()),'
                                     'std::atoi(rex::cvar::GetFlagByName("window_height").c_str()));\n' + overlay)
        # BETA1.0: Hydro direct resolve (source-image compute, no EDRAM dump) on by default.
        # UFC_DIRECT_RESOLVE=0 = old path (A/B); UFC_DRES_VERIFY=1 = word-by-word proof; UFC_DRES_BREAK=1 = positive control.
        dres = ('{const char* e=std::getenv("UFC_DIRECT_RESOLVE");rex::cvar::SetFlagByName("ht_direct_resolve",(e&&std::string_view(e)=="0")?"false":"true");'
                'if(const char* v=std::getenv("UFC_DRES_VERIFY");v&&std::string_view(v)=="1")rex::cvar::SetFlagByName("ht_direct_resolve_verify","true");'
                'if(const char* b=std::getenv("UFC_DRES_BREAK");b&&std::string_view(b)=="1")rex::cvar::SetFlagByName("ht_direct_resolve_verify_break","true");}')
        text, n1 = re.subn(r'if\(!rex::cvar::SetFlagByName\("ht_direct_resolve","false"\) \|\|\s*rex::cvar::GetFlagByName\("ht_direct_resolve"\)!="false"\)\s*throw std::runtime_error\("Cannot disable the rejected direct-resolve path"\);', lambda m: dres, text)
        text, n2 = re.subn(r'rex::cvar::SetFlagByName\("ht_direct_resolve","false"\);', lambda m: dres, text)
        if n1 != 1: sys.exit(f"direct-resolve block not found once in {src}")
        # U1 (BETA 1.2+): the Original forced readback_resolve=none, so the CPU never saw the GPU-baked CAF
        # skin/clothing textures: the created fighter was saved with stale bytes (black silhouette, noisy shirt
        # and beanie in the fight presentation). Same as Reborn: full readback, made cheap by the exact on-demand
        # readback (copies only what the guest really reads). UFC_ORIGINAL_READBACK=none = old behaviour (A/B).
        RB_OLD = 'if(!REXCVAR_GET(ufc_configurator)) rex::cvar::SetFlagByName("readback_resolve","none");'
        RB_NEW = ('if(!REXCVAR_GET(ufc_configurator)){const char* rb=std::getenv("UFC_ORIGINAL_READBACK");'
                  'const bool old_rb=rb&&std::string_view(rb)=="none";'
                  'rex::cvar::SetFlagByName("readback_resolve",old_rb?"none":"full");'
                  # BETA 1.2 fix: at 2x/3x the scaled resolves cannot be deferred and the eager copy waited on the
                  # GPU (59 -> 20-29 FPS at 3x). Read back only native-size resolves, as BETA 1.0 read none.
                  # UFC_ORIGINAL_SKIP_SCALED=0 = read every scaled resolve (A/B).
                  '{const char* sk=std::getenv("UFC_ORIGINAL_SKIP_SCALED");'
                  'rex::cvar::SetFlagByName("ufc_readback_skip_scaled",(!old_rb&&!(sk&&std::string_view(sk)=="0"))?"true":"false");}'
                  'if(!old_rb&&!std::getenv("UFC_ONDEMAND_READBACK")){'
                  '\n#ifdef _WIN32\n_putenv_s("UFC_ONDEMAND_READBACK","1");_putenv_s("UFC_ONDEMAND_MIN","1");'
                  '\n#else\nsetenv("UFC_ONDEMAND_READBACK","1",1);setenv("UFC_ONDEMAND_MIN","1",1);\n#endif\n}'
                  'REXLOG_INFO("[ufc-u1] original readback_resolve={} skip_scaled={} ondemand={}",rex::cvar::GetFlagByName("readback_resolve"),rex::cvar::GetFlagByName("ufc_readback_skip_scaled"),std::getenv("UFC_ONDEMAND_READBACK")?std::getenv("UFC_ONDEMAND_READBACK"):"0");}')
        if "original" in name:
            if text.count(RB_OLD) != 1: sys.exit(f"Original readback line not found once in {src}")
            text = text.replace(RB_OLD, RB_NEW)
        open(f"{out}/main.cpp", "w", encoding="utf-8").write(text)
        main = swap(main, src, f"{out}/main.cpp"); main[main.index("-o") + 1] = f"{out}/main{v['ext']}"
        # P14.5: main.cpp must see the same ufc_library.h (Settings layout) as the launcher UI, or the
        # inline Settings code from the older header leaves new fields uninitialized. P14 headers first,
        # the P12 copy stays as fallback.
        i12 = main.index("-I" + SRC12) if "-I" + SRC12 in main else next(i for i, a in enumerate(main) if a.startswith("-I"))
        main.insert(i12, "-I" + SRC14)
        print(f"[{name}] compile main"); run(main, v["cwd"], f"{out}/main.log")
        link = swap(swap(link, old_ui, f"{out}/ufc_launcher_ui{v['ext']}"), old_main, f"{out}/main{v['ext']}")
        old_overlay = next(a for a in link if re.search(r"fps_overlay(?:\.cpp)?\.(obj|o)$", a))
        overlay = swap(load_recipe(v["main"]), src, f"{SRC14}/fps_overlay.cpp")
        overlay_object = f"{out}/fps_overlay{v['ext']}"
        overlay[overlay.index("-o") + 1] = overlay_object
        first_include = next(i for i, arg in enumerate(overlay) if arg.startswith("-I"))
        overlay.insert(first_include, "-I" + SRC14)
        print(f"[{name}] compile fps_overlay"); run(overlay, v["cwd"], f"{out}/fps_overlay.log")
        link = swap(link, old_overlay, overlay_object)
        # 1.10: ufc_caf_diagnostics (its DrawIndexedVertices hook also dispatches to the Vulkan Native bridge).
        old_cafd = next((a for a in link if re.search(r"ufc_caf_diagnostics(?:\.cpp)?\.(obj|o)$", a)), None)
        if old_cafd:
            cafd = swap(load_recipe(v["main"]), src, str(Path(__file__).resolve().parents[2] / "app/common/ufc_caf_diagnostics.cpp"))
            cafd[cafd.index("-o") + 1] = f"{out}/ufc_caf_diagnostics{v['ext']}"
            cafd.insert(next(i for i, arg in enumerate(cafd) if arg.startswith("-I")), "-I" + SRC14)
            print(f"[{name}] compile ufc_caf_diagnostics"); run(cafd, v["cwd"], f"{out}/ufc_caf_diagnostics.log")
            link = swap(link, old_cafd, f"{out}/ufc_caf_diagnostics{v['ext']}")
        else:
            print(f"[{name}] ufc_caf_diagnostics not in the link (Native DrawIndexedVertices dispatch unavailable)")
        # 1.10: the QA test controller from source/app/common (Native captures: capture / capture_seq); the link
        # recipes held a prebuilt object (launcher-ui-p6). Not with UFC_SELECT_PREVIEW_DIAG (its own variant above).
        old_ti = next((a for a in link if re.search(r"ufc_test_input(?:\.cpp)?\.(obj|o)$", a)), None)
        if old_ti and os.environ.get("UFC_SELECT_PREVIEW_DIAG") != "1":
            ti = swap(load_recipe(v["main"]), src, str(Path(__file__).resolve().parents[2] / "app/common/ufc_test_input.cpp"))
            ti[ti.index("-o") + 1] = f"{out}/ufc_test_input{v['ext']}"
            ti.insert(next(i for i, arg in enumerate(ti) if arg.startswith("-I")), "-I" + SRC14)
            print(f"[{name}] compile ufc_test_input"); run(ti, v["cwd"], f"{out}/ufc_test_input.log")
            link = swap(link, old_ti, f"{out}/ufc_test_input{v['ext']}")
        # P14.4: Cheats tab hook (automatic training reward); P14.5: native memcpy/memset.
        # Both compiled with the main recipe and added to the link.
        # ufc_native_crt (native memcpy/memset) was measured on 28/10: no CPU/FPS gain -> left out.
        units = ("ufc_training_rewards", "ufc_crash_report", "ufc_adaptive_rate", "ufc_mods_mount", "ufc_caf_fast_build", "ufc_cutscene_60", "ufc_rex_caf_preview_hold", "ufc_rex_announcer_lines", "ufc_rex_first_boot_save", "ufc_rex_position_guard", "ufc_rex_steady_skin_light", "ufc_quit_panel", "ufc_shm_unlink", "ufc_native_hooks", "ufc_cpu_sampler", "ufc_havok_lookup", "ufc_table_bake", "ufc_ticker_speed", "ufc_ui_flipbook", "ufc_menu_guard", "ufc_offline_achievements", "ufc_shirt_fit") + (("ufc_model_guard", "ufc_reborn_caf_page", "ufc_caf_thumb", "ufc_reborn_select_gate", "ufc_reborn_plate", "ufc_reborn_footer_width", "ufc_reborn_caf_card") if "reborn" in name else ()) + (("ufc_select_preview_diag",) if os.environ.get("UFC_SELECT_PREVIEW_DIAG") == "1" else ("ufc_select_confirm_diag",)) + (("ufc_measure_faults",) if MEASURE else ()) + (("ufc_strength_diag",) if os.environ.get("UFC_STRENGTH_DIAG") == "1" else ()) + (("ufc_pgo_dump",) if os.environ.get("UFC_PGO_GEN") == "1" else ())
        if MEASURE and name.startswith("linux"): link.insert(link.index("-o"), "-Wl,--export-dynamic-symbol=mprotect")
        # 1.11 diagnostic: guest kernel waits on the game's frame thread (UFC_WAIT_DIAG_UNIT=1; not in candidates).
        if os.environ.get("UFC_WAIT_DIAG_UNIT") == "1":
            units += ("ufc_wait_diag",)
            for imp in ("KeDelayExecutionThread", "KeWaitForMultipleObjects", "KeWaitForSingleObject",
                        "NtWaitForMultipleObjectsEx", "NtWaitForSingleObjectEx", "NtSetEvent", "KeSetEvent", "NtCreateTimer", "NtSetTimerEx", "NtReleaseSemaphore", "NtCreateEvent", "NtCreateSemaphore"):
                link.insert(link.index("-o"), f"-Wl,--wrap=__imp__{imp}")
        for unit in units:
            unit_source = str(REPO_UNITS[unit]) if unit in REPO_UNITS and REPO_UNITS[unit].is_file() else f"{SRC14}/{unit}.cpp"
            tr = swap(load_recipe(v["main"]), src, unit_source)
            tr[tr.index("-o") + 1] = f"{out}/{unit}{v['ext']}"
            if unit == "ufc_native_hooks":  # 1.10: Profile definition shared with rexgpu-native (header only)
                tr.insert(next(i for i, a in enumerate(tr) if a.startswith("-I")), "-I/mnt/e/UFC3-RexGlue-Lab/sources/nxr-ufc3/include")
            if unit == "ufc_shirt_fit" and "reborn" in name:  # 1.15.2: each game has its own list of shirts
                tr.insert(1, "-DUFC_SHIRT_FIT_REBORN=1")
            if not (os.environ.get("UFC_FAST_LINK") == "1" and Path(f"{out}/{unit}{v['ext']}").is_file()):
                print(f"[{name}] compile {unit}"); run(tr, v["cwd"], f"{out}/{unit}.log")
            link.insert(link.index("-o"), f"{out}/{unit}{v['ext']}")
        # Reborn: ufc_language (NtCreateFile wrapper) from the P14 sources, for the career
        # magazine readback window. The Original keeps its own language unit (readback is on there).
        if "reborn" in name:
            lang = load_recipe(v["dir"] + "/ufc_language.command.json")
            lsrc = next(a for a in lang if a.endswith("/ufc_language.cpp"))
            language_source = Path(__file__).resolve().parents[2] / "app/common/ufc_language.cpp"
            lang = swap(lang, lsrc, str(language_source if language_source.is_file()
                                        else Path(SRC14) / language_source.name))
            lang[lang.index("-o") + 1] = f"{out}/ufc_language{v['ext']}"
            first_inc = next(i for i, a in enumerate(lang) if a.startswith("-I"))
            lang.insert(first_inc, "-I" + SRC14)
            print(f"[{name}] compile ufc_language"); run(lang, v["cwd"], f"{out}/ufc_language.log")
            link = swap(link, v["dir"] + "/ufc_language" + v["ext"], f"{out}/ufc_language{v['ext']}")
        else:
            # Prefer the maintained Original localization source over the staged P14 copy.
            odir = P12 + "/apps/" + ("windows" if name.startswith("win") else "linux") + "/original"
            lang = load_recipe(odir + "/ufc_language.command.json")
            lsrc = next(a for a in lang if a.endswith("/ufc_language_original.cpp"))
            language_source = Path(__file__).resolve().parents[2] / "app/common/ufc_language_original.cpp"
            lang = swap(lang, lsrc, str(language_source if language_source.is_file()
                                        else Path(SRC14) / language_source.name))
            lang[lang.index("-o") + 1] = f"{out}/ufc_language{v['ext']}"
            first_inc = next(i for i, a in enumerate(lang) if a.startswith("-I"))
            lang.insert(first_inc, "-I" + SRC14)
            print(f"[{name}] compile ufc_language (original)"); run(lang, v["cwd"], f"{out}/ufc_language.log")
            link = swap(link, odir + "/ufc_language" + v["ext"], f"{out}/ufc_language{v['ext']}")
    # Diagnostic Windows Reborn build: test controller with trigger support (LT/RT pages).
    if name == "win-reborn" and os.environ.get("UFC_SELECT_PREVIEW_DIAG") == "1":
        p6 = "/mnt/e/PROJETOS ANTIGOS/UFC3MONS-trabalho/launcher-ui-p6/apps/windows/reborn"
        ti = load_recipe(p6 + "/input.command.json")
        tsrc = next(a for a in ti if a.endswith("/ufc_test_input.cpp"))
        ti = swap(ti, tsrc, f"{SRC14}/testinput-reborn/ufc_test_input.cpp")
        ti[ti.index("-o") + 1] = f"{out}/ufc_test_input{v['ext']}"
        print(f"[{name}] compile ufc_test_input (triggers)"); run(ti, v["cwd"], f"{out}/ufc_test_input.log")
        link = swap(link, p6 + "/ufc_test_input.obj", f"{out}/ufc_test_input{v['ext']}")
    # 1.10, issue #31: the P6 Career HUD unit (prebuilt in the P12 link) gains the sub_83658800 guard; rebuilt
    # from the repo source with the main recipe flags (same SDK headers as the rest of the launcher).
    if "reborn" in name and not control:
        old_hud = next((a for a in link if re.search(r"/ufc_career_hud\.(obj|o)$", a)), None)
        if old_hud:
            has_r11_hud = not REBORN12 or "sub_8325ED20" in (Path(REBORN12) / "generated/ufc3_funcs.h").read_text(encoding="latin-1")
            if has_r11_hud:
                hud = swap(load_recipe(v["main"]), src, str(Path(__file__).resolve().parents[2] / "app/common/ufc_career_hud_p6.cpp"))
                hud[hud.index("-o") + 1] = f"{out}/ufc_career_hud{v['ext']}"
                print(f"[{name}] compile ufc_career_hud (issue #31 guard)"); run(hud, v["cwd"], f"{out}/ufc_career_hud.log")
                link = swap(link, old_hud, f"{out}/ufc_career_hud{v['ext']}")
            else:
                link = [a for a in link if a != old_hud and not re.search(r"/ufc_hud_state_trace\.(obj|o)$", a)]
    # A13 test (off by default): UFC_A13_OBJS=<dir> swaps every recompiled chunk for that directory's objects
    # (register options stage A, with the P6 hand edits of chunk 76 reapplied), win-reborn only.
    # BETA 1.8 PGO: UFC_RECOMP_OBJS_<VARIANT>=<dir> does the same for any variant (objects from pgo_recomp.py,
    # which keeps the base names, so the chunk 229 swap below still finds its object).
    a13 = os.environ.get("UFC_A13_OBJS") if name == "win-reborn" else None
    a13 = os.environ.get("UFC_RECOMP_OBJS_" + name.replace("-", "_").upper()) or a13
    if REBORN12:
        if not a13:
            a13 = str(case / ("win" if name.startswith("win") else "linux"))
        expected = {f.name + v["ext"] for f in (case / "generated").glob("*.cpp")}
        if not expected or expected != {f.name for f in Path(a13).glob("*" + v["ext"])}:
            sys.exit(f"Reborn 1.2 recomp objects missing or stale in {a13}")
    if a13:
        olds = [a for a in link if re.search(r"ufc3_(recomp\.\d+|init|register)(\.cpp)?\.(obj|o)$", a)]
        news = sorted(os.path.join(a13, f) for f in os.listdir(a13) if f.endswith(v["ext"]))
        if not REBORN12 and not RECOMP_FULL and len(news) != len(olds): sys.exit(f"[{name}] {a13}: {len(news)} objects for {len(olds)} recompiled chunks")
        if REBORN12 and len(news) < 270: sys.exit(f"[{name}] {a13}: {len(news)} objects < 270 recompiled chunks")
        at = link.index(olds[0])
        link = [a for a in link if a not in olds]
        link[at:at] = news
        if not os.environ.get("UFC_OUT_SUFFIX"):
            out = out + "-a13"; os.makedirs(out, exist_ok=True)
        print(f"[{name}] recompiled chunks: {len(olds)} objects -> {len(news)} from {a13}")
    # BETA 1.5 fix: UFC_SWAP_OBJ_<VARIANT>="old=new" swaps one object (Reborn recomp chunk 229, switch fix).
    sw = os.environ.get("UFC_SWAP_OBJ_" + name.replace("-", "_").upper())
    if REBORN12:
        if sw: sys.exit("Refusing a foreign switch replacement for Reborn 1.2")
    elif sw:
        old, new = sw.split("=", 1)
        assert old in link, old
        link[link.index(old)] = new
        print(f"[{name}] swap {old} -> {new}")
    elif name in REBORN_SWITCH_OBJECTS:
        # The inherited P12 recipes list the original chunk, which predates BETA 1.5.
        # Require its corrected object so a normal Reborn build cannot regress the fix.
        suffix = "ufc3_recomp.229.cpp.obj" if name == "win-reborn" else "ufc3_recomp.229.o"
        matches = [i for i, arg in enumerate(link) if Path(arg).name == suffix]
        fixed = REBORN_SWITCH_OBJECTS[name]
        if len(matches) != 1 or not fixed.is_file():
            sys.exit(f"[{name}] Missing BETA 1.8 switch replacement (#24) for {suffix}: {fixed}")
        print(f"[{name}] swap {link[matches[0]]} -> {fixed}")
        link[matches[0]] = str(fixed)
    if name.startswith("win") and not control:
        resource_dir = Path(__file__).resolve().parents[2] / "app/common"
        linker = Path(link[0])
        windres = linker.with_name(linker.name.removesuffix("clang++") + "windres")
        manifest_object = f"{out}/ufc3_windows{v['ext']}"
        print(f"[{name}] compile Windows manifest")
        run([str(windres), "-O", "coff", "-i", "ufc3_windows.rc", "-o", manifest_object],
            resource_dir, f"{out}/windows_manifest.log")
        link.insert(link.index("-o"), manifest_object)
    exe_index = link.index("-o") + 1
    link[exe_index] = f"{out}/{v['exe']}"
    print(f"[{name}] link"); run(link, v["cwd"], f"{out}/link.log")
    print(f"[{name}] {sha(out + '/' + v['exe'])} {out}/{v['exe']}")

def frontdoor(platform=None):
    out = f"{P14}/build/frontdoor{os.environ.get('UFC_FRONTDOOR_SUFFIX', '')}"; os.makedirs(out, exist_ok=True)
    for plat, exe in (("windows", "UFC3.exe"), ("linux", "UFC3")):
        if platform and plat != platform:
            continue
        a = [x.replace(SRC12, SRC14) for x in load_recipe(f"{P12}/{plat}/frontdoor.command.json")]
        a[a.index("-o") + 1] = f"{out}/{exe}"
        # 1.13: the session code the front door shares with the launcher now reads the achievements (toml++, in the
        # SDK's headers) and, on Linux, the display rate through SDL, which the front door does not have.
        sdk = "/mnt/e/UFC3-RexGlue-Lab/build/" + ("sdk-installed" if plat == "windows" else "sdk-linux-installed")
        a[1:1] = ["-DUFC_FRONTDOOR=1", "-isystem", f"{sdk}/include"]
        cwd = "/mnt/e/UFC3-RexGlue-Lab/build/native-r9-sdk" if plat == "windows" else "/"
        if plat == "windows":  # the same identity as the games
            identity = f"{out}/ufc3_windows.res"
            run([a[0].removesuffix("clang++") + "windres", "-O", "coff", "-i", "ufc3_windows.rc", "-o", identity],
                Path(__file__).resolve().parents[2] / "app/common", f"{out}/identity.log")
            a.insert(a.index("-o"), identity)
            a.append("-lgdi32")  # the shaders' progress window (launcher_entry.cpp)
        print(f"[frontdoor {plat}]"); run(a, cwd, f"{out}/{plat}.log"); print(sha(f"{out}/{exe}"), exe)

args = [a for a in sys.argv[1:] if not a.startswith("--")]; control = "--control" in sys.argv
MEASURE = "--medicao" in sys.argv  # Linux measurement build: memory-watch fault/mprotect counters
for n in args or list(V):
    if n == "frontdoor": frontdoor()
    elif n in ("frontdoor-linux", "frontdoor-windows"): frontdoor(n.split("-", 1)[1])
    else: build(n, control)
