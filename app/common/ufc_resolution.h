#pragma once
#include <algorithm>
#include <cstdio>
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

inline constexpr int NativeAspectCount = 8;

inline Resolution NativeWindowResolution(int internal, int aspect, int custom_w = 2560, int custom_h = 1080) {
 const auto base = NativeResolution(internal);
 switch (std::clamp(aspect, 0, NativeAspectCount - 1)) {
  case 2: return { (base.height * 16 + 5) / 10, base.height, 1 }; // 16:10
  case 3: return { (base.height * 21 + 4) / 9,  base.height, 1 }; // 21:9
  case 4: return { (base.height * 32 + 4) / 9,  base.height, 1 }; // 32:9
  case 5: return { (base.height * 4  + 1) / 3,  base.height, 1 }; // 4:3
  case 6: return { (base.height * 5  + 2) / 4,  base.height, 1 }; // 5:4
  case 7: return { std::clamp(custom_w, 320, 15360), std::clamp(custom_h, 240, 15360), 1 }; // Custom
  default: return base; // 16:9 or Automatic
 }
}

inline std::string NativeAspectArgument(int aspect, int custom_w = 2560, int custom_h = 1080) {
 switch (std::clamp(aspect, 0, NativeAspectCount - 1)) {
  case 1: return "0";          // Automatic (output aspect)
  case 2: return "1.6";        // 16:10
  case 3: return "2.333333";   // 21:9
  case 4: return "3.555556";   // 32:9
  case 5: return "1.333333";   // 4:3
  case 6: return "1.25";       // 5:4
  case 7: {
   const double w = double(std::clamp(custom_w, 320, 15360));
   const double h = double(std::clamp(custom_h, 240, 15360));
   char buf[32];
   std::snprintf(buf, sizeof(buf), "%.6f", w / h);
   return buf;
  }
  default: return {}; // 16:9 (fill_screen=false)
 }
}

inline void AppendNativeResolutionArguments(std::vector<std::string>& args, int internal, bool fsr1, int present_mode,
                                            int aspect = 0, int custom_w = 2560, int custom_h = 1080) {
 // The SDK only supplies the 720p guest mode. Native owns internal rendering and presentation.
 const auto window = NativeWindowResolution(internal, aspect, custom_w, custom_h);
 for (const auto* flag : {"--ufc_fsr1=false", "--video_mode_width=1280", "--video_mode_height=720",
                         "--video_mode_refresh_rate=60", "--resolution_scale=1",
                         "--draw_resolution_scale_x=1", "--draw_resolution_scale_y=1"}) {
  args.emplace_back(flag);
 }
 args.push_back("--window_width=" + std::to_string(window.width));
 args.push_back("--window_height=" + std::to_string(window.height));
 args.emplace_back("--native_x_renderer=true");
 args.emplace_back("--ufc_native_strict=true");
 const auto aspect_arg = NativeAspectArgument(aspect, custom_w, custom_h);
 if (aspect_arg.empty()) {
  args.emplace_back("--native_x_renderer_fill_screen=false");
 } else {
  args.emplace_back("--native_x_renderer_fill_screen=true");
  args.push_back("--native_x_renderer_aspect=" + aspect_arg);
 }
 args.emplace_back("--native_x_renderer_trace=false");
 args.emplace_back("--native_x_renderer_verify=false");
 args.push_back(std::string("--native_x_renderer_resolution_scale=") +
                NativeInternalScales[std::clamp(internal, 0, NativeInternalCount - 1)]);
 args.emplace_back(fsr1 ? "--native_x_renderer_scaling=fsr" : "--native_x_renderer_scaling=bilinear");
 constexpr const char* modes[] = {"mailbox", "vsync", "immediate"};
 args.push_back(std::string("--native_x_renderer_present_mode=") + modes[std::clamp(present_mode, 0, 2)]);
}
}
