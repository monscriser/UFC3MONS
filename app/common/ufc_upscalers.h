#pragma once
// DLSS, FSR 3.1 and XeSS: the renderer's option for the launcher's choice, and whether this PC can use each one. Each is
// the vendor's library next to the game. The renderer makes the final check and uses SMAA when one cannot start.
#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <string>
#ifdef _WIN32
#include <windows.h>
#elif !defined(UFC_FRONTDOOR)
#include <SDL3/SDL.h>
#endif

namespace upscalers {
// Settings::antialiasing: 0 off, 1 FXAA, 2 SMAA, then these.
enum { kDlss = 3, kFsr = 4, kXess = 5, kMsaa2 = 6, kMsaa4 = 7, kCount = 8 };
inline bool Upscales(int antialiasing) { return antialiasing >= kDlss && antialiasing <= kXess; }

// Settings::upscaling: 0 native (the chosen resolution), 1 quality, 2 balanced, 3 performance, 4 ultra performance.
inline std::string Argument(int antialiasing, int upscaling) {
  static const char* const kNames[] = {"off", "fxaa", "smaa", "dlss", "fsr", "xess", "msaa2", "msaa4"};
  static const char* const kModes[] = {"native", "quality", "balanced", "performance", "ultra_performance"};
  antialiasing = std::clamp(antialiasing, 0, kCount - 1);
  upscaling = std::clamp(upscaling, 0, 4);
  if (!Upscales(antialiasing)) return kNames[antialiasing];
  if (antialiasing == kDlss && upscaling == 0) return "dlaa";
  return std::string(kNames[antialiasing]) + "_" + kModes[upscaling];
}

// Settings::frame_generation: 0 off, 1 half (30 drawn, 60 shown), 2 double (60 drawn, 120 shown).
inline const char* FrameGenerationArgument(int mode) { return mode == 1 ? "half" : mode == 2 ? "double" : "off"; }

// The main display's refresh rate in Hz, 0 when not known.
inline int RefreshRate() {
#ifdef _WIN32
  DEVMODEW mode{};
  mode.dmSize = sizeof mode;
  if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) return int(mode.dmDisplayFrequency);
  return 0;
#elif defined(UFC_FRONTDOOR)
  return 0;  // the front door (UFC3) has no SDL; the renderer then reads "unknown" (0) and keeps its default
#else
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
  return mode ? int(mode->refresh_rate + .5f) : 0;
#endif
}

enum class Support { kYes, kNoLibrary, kNoRtx };

// The NVIDIA RTX card's model number (5060 for a GeForce RTX 5060 Ti), 1 for an RTX card without one, 0 for none.
inline int RtxModel() {
#ifdef _WIN32
  static const int found = [] {
    int best = 0;
    DISPLAY_DEVICEW device{};
    device.cb = sizeof device;
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &device, 0); ++i) {
      const std::wstring name = device.DeviceString;
      const size_t rtx = name.find(L"RTX ");
      if (name.find(L"NVIDIA") != std::wstring::npos && rtx != std::wstring::npos) {
        best = std::max({best, 1, int(std::wcstol(name.c_str() + rtx + 4, nullptr, 10))});
      }
    }
    return best;
  }();
  return found;
#else
  return 0;
#endif
}

inline Support Check(const std::filesystem::path& bundle, int antialiasing) {
#ifdef _WIN32
  if (!Upscales(antialiasing)) return Support::kYes;
  if (antialiasing == kDlss && !RtxModel()) return Support::kNoRtx;
  const char* library = antialiasing == kDlss  ? "nvngx_dlss.dll"
                        : antialiasing == kFsr ? "amd_fidelityfx_vk.dll"
                                               : "libxess.dll";
  std::error_code error;
  return std::filesystem::is_regular_file(bundle / library, error) ? Support::kYes : Support::kNoLibrary;
#else
  std::error_code error;
  return !Upscales(antialiasing) || (antialiasing == kFsr && std::filesystem::is_regular_file(
                                                                 bundle / "libamd_fidelityfx_vk.so", error))
             ? Support::kYes
             : Support::kNoLibrary;
#endif
}

// Settings::generation_by: 0 AMD FSR, 1 NVIDIA DLSS (GeForce RTX 40 or newer).
inline Support CheckGeneration(const std::filesystem::path& bundle, int by) {
  if (by == 0) return Check(bundle, kFsr);
#ifdef _WIN32
  if (RtxModel() < 4000) return Support::kNoRtx;
  std::error_code error;
  return std::filesystem::is_regular_file(bundle / "nvngx_dlssg.dll", error) ? Support::kYes : Support::kNoLibrary;
#else
  return Support::kNoLibrary;
#endif
}
}  // namespace upscalers
