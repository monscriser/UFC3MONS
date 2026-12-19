// 1.10 — Vulkan Native (experimental): the executable's side of the rexgpu-native plugin.
//
// * The D3D hooks: the XDK Direct3D library of UFC Undisputed 3 (XDK 2.0.20500, the same addresses in the Original
//   and in Reborn; docs/ufc3mons-planejamento/historico/1.10-FASE1-MAPEAMENTO.md). Each hook runs the original
//   function; only when the Native plugin registered its bridge and a consumer (trace, observer, renderer) is on,
//   NativeXRenderer's Enter/Leave run around it. With the Legacy plugin the bridge stays null: one test per call.
// * The game's Profile for NativeXRenderer (device layout; incomplete during the mapping: unknown fields stay kUnknown).
// * UfcNativeOnPostSetup: looks the bridge up in rexgpu-native (only when --gpu_plugin=native) and initializes
//   NativeXRenderer before the guest starts.
// Only entry points identified with evidence are hooked; candidates are listed below and added after the trace.
#include "ufc_native_bridge.h"

#include <native_x_renderer/native_x_renderer.h>
#include <rex/filesystem.h>
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/ui/window.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include "ufc_resolution.h"
#include <string>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

REXCVAR_DEFINE_BOOL(ufc_native_strict, false, "UFC", "Require Vulkan Native for this session");

REXCVAR_DEFINE_STRING(ufc_graphics_ready_file, "", "UFC", "Launcher startup marker");
REXCVAR_DEFINE_DOUBLE(ufc_shadow_fov_expand, 0.0, "UFC",
                      "Override 8-light shadow projection FOV expansion factor (0 = automatic for ultrawide)");

namespace {
void MarkGraphicsReady(std::string_view backend) {
  const auto path = REXCVAR_GET(ufc_graphics_ready_file);
  if (path.empty()) return;
  std::ofstream marker(std::filesystem::u8path(path), std::ios::binary);
  marker << backend << '\n';
  marker.close();
  if (!marker) REXLOG_WARN("[ufc-graphics] could not write launcher startup marker");
}
std::atomic<const ufc_native::Bridge*> g_bridge{nullptr};
std::atomic<rex::ui::Window*> g_window{nullptr};
std::atomic<bool> g_fill_screen{false};
std::atomic<float> g_aspect_override{0.0f};

std::string ReadProcessFlag(std::string_view prefix) {
  auto scan = [&](std::string_view token) -> std::string {
    if (token.size() >= prefix.size() && token.compare(0, prefix.size(), prefix) == 0) {
      std::string val(token.substr(prefix.size()));
      if (val.size() >= 2 && val.front() == '"' && val.back() == '"') val = val.substr(1, val.size() - 2);
      return val;
    }
    return {};
  };
#ifdef _WIN32
  const char* cmd = GetCommandLineA();
  if (!cmd) return {};
  std::string s(cmd);
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    if (i >= s.size()) break;
    std::string tok;
    bool in_q = false;
    while (i < s.size() && (in_q || (s[i] != ' ' && s[i] != '\t'))) {
      if (s[i] == '"') { in_q = !in_q; ++i; continue; }
      tok.push_back(s[i++]);
    }
    auto v = scan(tok);
    if (!v.empty()) return v;
  }
#else
  std::ifstream f("/proc/self/cmdline", std::ios::binary);
  std::string tok;
  while (std::getline(f, tok, '\0')) {
    auto v = scan(tok);
    if (!v.empty()) return v;
  }
#endif
  return {};
}

native_x_renderer::Profile MakeProfile() {
  native_x_renderer::Profile p;
  p.game = "UFC Undisputed 3";
  p.xdk_version = "2.0.20500";
  p.title_id = 0x5451087D;
  auto& d = p.device;
  d.vs_constants_dirty = 0;        // u64 dirty masks from +0 (SetVertexShaderConstantF ORs +0)
  d.ps_constants_dirty = 8;        // SetPixelShaderConstantF ORs +8
  d.fetch_constants_dirty = 24;    // SetStreamSource ORs +24
  d.fetch_dirty_slot0_bit = 63;    // flush sub_8237E808: register 0x4800 + 6 * clz(mask), so slot s is bit 63 - s
  d.command_buffer_write = 48;     // last dword written; limit at +56 (sub_82370460 opens a new segment)
  d.fetch_constants = 1152;        // register 0x4800 (flush sub_8237E808)
  d.vs_float_constants = 1920;     // register 0x4000
  d.ps_float_constants = 6016;     // register 0x4400
  d.vertex_buffers = 12708;        // one pointer per stream (SetStreamSource)
  d.index_buffer = 12684;          // read by the CAF diagnostics hook of DrawIndexedVertices
  // The layout matches Dante's Inferno TU2 (docs/xdk-d3d-reference.md) up to +10832; from about +12600 UFC 3 is 72
  // bytes further (index buffer 12612 -> 12684, vertex buffers 12636 -> 12708).
  d.bool_loop_constants = 10112;   // register 0x4900 (flush in the draws)
  d.register_groups = {{{10368, 0x2000, 16}, {10444, 0x2100, 21}, {10528, 0x2180, 5}, {10548, 0x2200, 12},
                        {10596, 0x2280, 21}, {10680, 0x2300, 38}, {10832, 0x2380, 8}}};
  d.render_targets = 12688;        // RT0-3 (SetRenderTarget candidates sub_82377CF0 / sub_82378418)
  d.depth_stencil = 12704;
  d.pixel_shader = 12940;          // SetPixelShader sub_82371798
  d.vertex_shader = 12944;         // SetVertexShader sub_823719A0
  d.predication_mask = 12956;      // sub_82380298
  d.tile_count = 12996;            // written by BeginTiling (sub_82380778); Dante +12924 + 72
  d.tile_rects = 13000;            // x1, y1, x2, y2 per tile; the targets saved by BeginTiling are at +12976..12992
  p.objects.surface_info = 24;     // RB_SURFACE_INFO (as POTCAWE)
  p.objects.surface_color_depth_info = 28;  // RB_COLOR_INFO / RB_DEPTH_INFO: SetRenderTarget/SetDepthStencilSurface read +28
  p.objects.texture_fetch = 28;    // texture header sub_8236DE90: fetch constant from +28 (dword 2, the size, at +36)
  p.objects.surface_size = 36;     // XGSetSurfaceHeader sub_8236E188 (+79/+15 tile math): (width-1) << 18 | (height-1) << 3
  p.objects.surface_width_minus_one = {18, 14};
  p.objects.surface_height_minus_one = {3, 15};
  p.objects.buffer_address = 24;   // SetStreamSource reads buffer+24 (address) and +28 (size)
  p.objects.buffer_size = 28;
  // The finished scene is copied to a texture, the surface cleared, then the post-processing and the HUD drawn over it.
  p.scene_resolve_caller = 0x82761590;  // the game's one copy function (both editions log the same address)
  p.scene_resolve_flags = 0x300;
  p.upscale_resolve_caller = p.scene_resolve_caller;  // FSR 3.1 at the same point
  return p;
}
}  // namespace

float UfcNativeShadowAspectFactor();

void UfcNativeOnPostSetup(rex::Runtime* runtime, rex::ui::Window* window, const std::filesystem::path& cache_root) {
  const std::string plugin = rex::cvar::GetFlagByName("gpu_plugin");
  REXLOG_INFO("[ufc-native] post_setup gpu_plugin={}", plugin);
  if (plugin != "native") {
    if (plugin == "xenos" && runtime->graphics_system()) MarkGraphicsReady("xenos");
    return;
  }
#ifdef _WIN32
  HMODULE module = GetModuleHandleW(L"rexgpu-native.dll");
  auto get = module ? reinterpret_cast<ufc_native::GetBridgeFn>(GetProcAddress(module, ufc_native::kGetBridgeSymbol)) : nullptr;
#else
  void* module = dlopen("librexgpu-native.so", RTLD_NOW | RTLD_NOLOAD);
  auto get = module ? reinterpret_cast<ufc_native::GetBridgeFn>(dlsym(module, ufc_native::kGetBridgeSymbol)) : nullptr;
#endif
  const ufc_native::Bridge* bridge = get ? get() : nullptr;
  if (!bridge || bridge->version != ufc_native::kBridgeVersion) {
    REXLOG_ERROR("[ufc-native] backend=native bridge=unavailable version={} (Legacy is not started in its place)",
                 bridge ? bridge->version : 0);
    if (REXCVAR_GET(ufc_native_strict)) std::exit(ufc::NativeInitializationFailed);
    return;
  }
  static const native_x_renderer::Profile profile = MakeProfile();
  // First run: start from the shaders and pipelines recorded by the bench, which the renderer compiles for this GPU.
  const auto stored = cache_root / "native_x_renderer" / "5451087D.pipelines";
  std::error_code error;
  if (!cache_root.empty() && !std::filesystem::exists(stored, error)) {
    const auto seed = rex::filesystem::GetExecutableFolder() / "shaders" / "native" / stored.filename();
    std::filesystem::create_directories(stored.parent_path(), error);
    const bool copied = std::filesystem::copy_file(seed, stored, error);
    REXLOG_INFO("[ufc-native] first run: pipeline seed {}", copied ? "copied" : "not found");
  }
  // The shaders compiled once, before the first game (launcher, --native_x_renderer_prepare_pipelines=<progress file>,
  // with --ufc_precompile_only: the window stays hidden): D129's preparation instead of the game, then the process ends.
  if (bridge->tool_mode_requested && bridge->tool_mode_requested()) {
    const std::filesystem::path game = rex::cvar::GetFlagByName("game_data_root");
    const int code = bridge->run_tool_mode(profile, game, cache_root);
    REXLOG_INFO("[ufc-native] shaders prepared before the first game: exit {}", code);
    rex::FlushLogging();
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), UINT(code));
#endif
    std::_Exit(code);
  }
  bridge->initialize(profile, runtime->graphics_system(), window, cache_root);
  if (REXCVAR_GET(ufc_native_strict) && (!bridge->hooks_active || !*bridge->hooks_active)) {
    REXLOG_ERROR("[ufc-native] Vulkan Native could not initialize. Update the graphics driver or use safe mode in the launcher.");
    std::exit(ufc::NativeInitializationFailed);
  }
  g_window.store(window, std::memory_order_release);
  std::string fill_str = rex::cvar::GetFlagByName("native_x_renderer_fill_screen");
  if (fill_str.empty()) fill_str = ReadProcessFlag("--native_x_renderer_fill_screen=");
  std::string aspect_str = rex::cvar::GetFlagByName("native_x_renderer_aspect");
  if (aspect_str.empty()) aspect_str = ReadProcessFlag("--native_x_renderer_aspect=");
  const bool fill_on = (fill_str == "true" || fill_str == "1");
  const float aspect_val = aspect_str.empty() ? 0.0f : static_cast<float>(std::atof(aspect_str.c_str()));
  g_fill_screen.store(fill_on, std::memory_order_release);
  g_aspect_override.store(aspect_val, std::memory_order_release);
  g_bridge.store(bridge, std::memory_order_release);
  REXLOG_INFO("[ufc-native] backend=native bridge=v{} {} fill={} aspect={:.4f} shadow_factor={:.3f}",
              bridge->version, bridge->describe(), fill_on, aspect_val, UfcNativeShadowAspectFactor());
  if (REXCVAR_GET(ufc_native_strict)) MarkGraphicsReady("native");
}

float UfcNativeShadowAspectFactor() {
  if (!g_bridge.load(std::memory_order_relaxed)) return 1.0f;
  if (!g_fill_screen.load(std::memory_order_relaxed)) return 1.0f;
  double aspect = g_aspect_override.load(std::memory_order_relaxed);
  if (aspect <= 0.1) {
    if (auto* w = g_window.load(std::memory_order_relaxed)) {
      const auto pw = w->GetActualPhysicalWidth();
      const auto ph = w->GetActualPhysicalHeight();
      if (pw > 0 && ph > 0) aspect = double(pw) / double(ph);
    }
  }
  if (aspect <= 0.1) return 1.0f;
  const double factor = aspect / (16.0 / 9.0);
  if (factor <= 1.01) return 1.0f;
  return static_cast<float>(factor > 2.5 ? 2.5 : factor);
}

// 1.15: Expand the 8-light arena shadow projection frustum (sub_8274CED8 -> D3DXMatrixPerspectiveFovLH sub_8238FBF8)
// in ultrawide (>16:9) so the referee and fighters keep complete floor shadows outside the original 16:9 center box.
// 16:9 and narrower aspects remain 100% untouched (factor == 1.0).
extern "C" void __imp__sub_8238FBF8(PPCContext& ctx, uint8_t* base);
REX_HOOK_RAW(sub_8238FBF8) {
  if (uint32_t(ctx.lr) == 0x8274CFFC) {
    const double override_expand = REXCVAR_GET(ufc_shadow_fov_expand);
    const double factor = override_expand > 0.01 ? override_expand : double(UfcNativeShadowAspectFactor());
    if (factor > 1.01) {
      const double orig_fov = ctx.f1.f64;
      const double new_fov = std::clamp(2.0 * std::atan(std::tan(orig_fov * 0.5) * factor), 0.1, 2.6);
      static std::atomic<bool> logged{false};
      if (!logged.exchange(true, std::memory_order_relaxed)) {
        REXLOG_INFO("[ufc-shadow-uw] 8-light shadow projection FOV expanded: orig={:.4f} new={:.4f} factor={:.3f} aspect={:.3f} zNear={:.2f} zFar={:.2f}",
                    orig_fov, new_fov, factor, ctx.f2.f64, ctx.f3.f64, ctx.f4.f64);
      }
      ctx.f1.f64 = double(float(new_fov));
    }
  }
  __imp__sub_8238FBF8(ctx, base);
}

// Called by the VdSwap wrapper (fps_overlay.cpp) after the swap is written into the ring buffer.
// QA bench: Native captures of the presented front buffer (the SDK presenter is detached under Native).
bool UfcNativeRequestCapture(const char* path, uint32_t count) {
  const auto* b = g_bridge.load(std::memory_order_acquire);
  return b && b->request_capture && b->request_capture(path, count);
}

void UfcNativeNoteSwapIssued() {
  if (const auto* b = g_bridge.load(std::memory_order_acquire)) b->note_swap_issued();
}

void UfcNativeCall(uint8_t call, void (*original)(PPCContext&, uint8_t*), PPCContext& ctx, uint8_t* base) {
  const ufc_native::Bridge* b = g_bridge.load(std::memory_order_relaxed);
  if (!b || !*b->hooks_active) [[likely]] {
    original(ctx, base);
    return;
  }
  b->enter(call, ctx, base);
  original(ctx, base);
  b->leave(call, ctx, base);
}
static_assert(uint8_t(native_x_renderer::Call::kDrawIndexedVertices) == 0, "ufc_caf_diagnostics.cpp passes 0");

#define UFC_NATIVE_HOOK(address, call)                                                                \
  extern "C" void __imp__sub_##address(PPCContext& ctx, uint8_t* base);                             \
  REX_HOOK_RAW(sub_##address) {                                                                     \
    const ufc_native::Bridge* b = g_bridge.load(std::memory_order_relaxed);                         \
    if (!b || !*b->hooks_active) [[likely]] {                                                       \
      __imp__sub_##address(ctx, base);                                                              \
      return;                                                                                       \
    }                                                                                               \
    b->enter(uint8_t(native_x_renderer::Call::k##call), ctx, base);                                \
    __imp__sub_##address(ctx, base);                                                                \
    b->leave(uint8_t(native_x_renderer::Call::k##call), ctx, base);                                \
  }

// Entry points identified with evidence (1.10-FASE1-MAPEAMENTO.md).
// DrawIndexedVertices (sub_82384100; DRAW_INDX of 4 dwords, index buffer at dev+12684) is already hooked by
// ufc_caf_diagnostics.cpp, which calls UfcNativeCall below.
UFC_NATIVE_HOOK(8238D4F0, Resolve)                  // RB_COPY_* + EVENT_WRITE via sub_8238C3A0
UFC_NATIVE_HOOK(8237BD60, Present)                  // calls the VdSwap import; ends the frame for NativeXRenderer
UFC_NATIVE_HOOK(82377758, SetStreamSource)          // stream, buffer, offset, stride
UFC_NATIVE_HOOK(82371440, SetVertexShaderConstantF) // dev + 1920, dirty +0
UFC_NATIVE_HOOK(82371518, SetPixelShaderConstantF)  // dev + 6016, dirty +8
UFC_NATIVE_HOOK(82371798, SetPixelShader)           // writes dev+12940
UFC_NATIVE_HOOK(823719A0, SetVertexShader)          // writes dev+12944
UFC_NATIVE_HOOK(82378088, SetRenderTarget)          // (index, surface): dev + 4 * (3172 + index) = RT0-3; surface+28 -> RB_COLOR_INFO
UFC_NATIVE_HOOK(82378418, SetDepthStencilSurface)   // dev+12704; surface+28 -> RB_DEPTH_INFO (10376)
UFC_NATIVE_HOOK(82377F58, SetViewport)              // D3DVIEWPORT (x, y, w, h, min z, max z); sub_82377FD8 is the float form
UFC_NATIVE_HOOK(82370460, NewSegment)               // command buffer past its limit (+56): new segment
// The segment allocator itself: sets the write pointer (+48), end (+52) and limit (+56), or the 4800-byte scratch
// buffer at dev+17008 (sub_8236EF98). sub_82370698 (Present, resolves, draws) calls NewSegment and then this again,
// outside NewSegment: unhooked, the tracker read from the old segment up to the new one (stale ring packets: old
// IM_LOAD_IMMEDIATE vertex shaders half overwritten by vertex data, garbage state) or lost the call's packets
// (draws kept the previous programs: stretched triangles).
UFC_NATIVE_HOOK(8236F6D0, KickSegment)
// Tentative labels, for the trace only (to be confirmed by their arguments and the observer before the renderer
// relies on them): the other DRAW_INDX writers.
UFC_NATIVE_HOOK(823837A8, BeginIndexedVertices)     // DRAW_INDX (4 dwords), engine callers sub_82785B58, sub_8278AB58
UFC_NATIVE_HOOK(823832E8, BeginVertices)            // args prim, vertex count, stride; returns the vertex data pointer
UFC_NATIVE_HOOK(823832D8, EndVertices)              // lwz 13716(dev) -> stw 48(dev): closes the inline draw
UFC_NATIVE_HOOK(82383CE8, DrawVertices)             // DRAW_INDX (2 dwords), engine caller sub_823D33C0
// Clear and tiling, confirmed by their code (1.10-FASE1-MAPEAMENTO.md). sub_82374F80 is CreateDevice (it allocates
// the 24448-byte device): labelling it Clear crashed NativeXRenderer, which reads Clear's arguments.
UFC_NATIVE_HOOK(8238E7B8, Clear)                    // (dev, count, rects, flags, D3DCOLOR, Z f1, stencil): ClearF per rect
UFC_NATIVE_HOOK(8238E680, ClearF)                   // (dev, flags, rect, float color*, Z f1, stencil) -> sub_8238E000
UFC_NATIVE_HOOK(82380408, BeginTiling)              // stores count +12996 and rects +13000; ClearF(63) inside
UFC_NATIVE_HOOK(82380A70, EndTiling)                // one Resolve per tile (SetPredication 3 << 2i); engine caller sub_827806C8
UFC_NATIVE_HOOK(82380298, SetPredication)           // writes the predication mask dev+12956
// sub_82380778 (one engine caller, sub_8273ACD8) clears under predication through ClearF: not a public entry point
// NativeXRenderer knows; its ClearF calls are captured.
// Candidates, to confirm with the trace before hooking: sub_823837A8 (second DRAW_INDX of 4 dwords),
// sub_823832E8 / sub_82383CE8 (DRAW_INDX of 2 dwords), sub_8237C3E8 / sub_8237D7D8 (callers of the swap),
// sub_8238E000 / sub_8238DA60 (tiling), sub_8237DDB0 (occlusion query), sub_8236B858 / sub_8236B700 /
// sub_823710E0 (clears), sub_82371D40 (GPR allocation).
