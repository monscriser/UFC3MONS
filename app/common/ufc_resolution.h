#pragma once
#include <algorithm>
#include <string>
#include <vector>
namespace ufc {
inline constexpr const char* NativeInternalLabels[] = {
    "540p", "720p", "900p", "1080p", "1440p", "2160p",
};
inline constexpr const char* NativeInternalScales[] = {"0.75", "1", "1.25", "1.5", "2", "3"};
inline constexpr int NativeInternalCount = sizeof(NativeInternalScales) / sizeof(NativeInternalScales[0]);

inline constexpr int NativeInitializationFailed = 86;

struct Resolution {
 int width, height, scale;
};
inline Resolution NativeResolution(int selection) {
 constexpr Resolution modes[]={{960,540,1},{1280,720,1},{1600,900,1},{1920,1080,1},{2560,1440,1},{3840,2160,1}};
 return modes[std::clamp(selection,0,NativeInternalCount-1)];
}
inline Resolution SelectedResolution(int selection) {
 constexpr Resolution modes[]={{1280,720,1},{1920,1080,2},{2560,1440,2},{3840,2160,3}};
 return modes[std::clamp(selection,0,3)];
}
// fsr1: the game renders at 1x (720p) and AMD FSR 1 (EASU, runtime option ufc_fsr1) enlarges the
// final image to the window, instead of rendering at 2x/3x.
inline void AppendResolutionArguments(std::vector<std::string>& args,int selection,bool fsr1) {
 auto mode=SelectedResolution(selection);
 if(fsr1)mode.scale=1;
 args.push_back(std::string("--ufc_fsr1=")+(fsr1?"true":"false"));
 // SDK raster scaling is integer-only. 1080p uses 2x and is downsampled.
 // Keep the emulated display at 720p/60 Hz: output must not alter simulation.
 for(auto value:{"--video_mode_width=1280","--video_mode_height=720","--video_mode_refresh_rate=60"})args.emplace_back(value);
 // Set shared and per-axis values, including 1x, to override saved SDK cvars.
 args.push_back("--resolution_scale="+std::to_string(mode.scale));
 args.push_back("--draw_resolution_scale_x="+std::to_string(mode.scale));
 args.push_back("--draw_resolution_scale_y="+std::to_string(mode.scale));
 args.push_back("--window_width="+std::to_string(mode.width));
 args.push_back("--window_height="+std::to_string(mode.height));
}

inline void AppendNativeResolutionArguments(std::vector<std::string>& args, int internal, bool fsr1, int present_mode) {
 // The SDK only supplies the 720p guest mode. Native owns internal rendering and presentation.
 const auto window = NativeResolution(internal);
 for (const auto* flag : {"--ufc_fsr1=false", "--video_mode_width=1280", "--video_mode_height=720",
                         "--video_mode_refresh_rate=60", "--resolution_scale=1",
                         "--draw_resolution_scale_x=1", "--draw_resolution_scale_y=1"}) {
  args.emplace_back(flag);
 }
 args.push_back("--window_width=" + std::to_string(window.width));
 args.push_back("--window_height=" + std::to_string(window.height));
 args.emplace_back("--native_x_renderer=true");
 args.emplace_back("--ufc_native_strict=true");
 args.emplace_back("--native_x_renderer_fill_screen=false");
 args.emplace_back("--native_x_renderer_trace=false");
 args.emplace_back("--native_x_renderer_verify=false");
 args.push_back(std::string("--native_x_renderer_resolution_scale=") +
                NativeInternalScales[std::clamp(internal, 0, NativeInternalCount - 1)]);
 args.emplace_back(fsr1 ? "--native_x_renderer_scaling=fsr" : "--native_x_renderer_scaling=bilinear");
 constexpr const char* modes[] = {"mailbox", "vsync", "immediate"};
 args.push_back(std::string("--native_x_renderer_present_mode=") + modes[std::clamp(present_mode, 0, 2)]);
}
}
