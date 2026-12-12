#pragma once
// 1.10 — bridge between the UFC3MONS executable and the Vulkan Native GPU plugin (rexgpu-native).
// The executable keeps the D3D hooks (ufc_native_hooks.cpp) and the game's Profile (addresses and device layout);
// NativeXRenderer, DiligentCore and the SDK interfaces it needs live only inside rexgpu-native. With the Legacy
// plugin (rexgpu-xenos) the bridge is never looked up, every hook costs one test of a null pointer, and no Native
// dependency is loaded. Both sides are built with the same llvm-mingw libc++ (shared), so C++ types may cross.
#include <cstdint>
#include <filesystem>

struct PPCContext;
namespace rex::system { class IGraphicsSystem; }
namespace rex::ui { class Window; }
namespace native_x_renderer { struct Profile; }

namespace ufc_native {
inline constexpr uint32_t kBridgeVersion = 4;  // 2: request_capture; 3: Profile::scene_resolve_flags; 4: run_tool_mode
inline constexpr const char* kGetBridgeSymbol = "ufc_native_bridge";

struct Bridge {
  uint32_t version = kBridgeVersion;
  const char* (*describe)() = nullptr;
  // native_x_renderer::Initialize: before the guest starts (OnPostSetup), on the UI thread.
  void (*initialize)(const native_x_renderer::Profile& profile, rex::system::IGraphicsSystem* graphics,
                     rex::ui::Window* window, const std::filesystem::path& cache_root) = nullptr;
  // native_x_renderer::detail: whether any consumer (trace, observer, renderer) wants the hooks, and the
  // calls around each hooked D3D function. `call` is a native_x_renderer::Call value.
  const bool* hooks_active = nullptr;
  void (*enter)(uint8_t call, PPCContext& ctx, uint8_t* base) = nullptr;
  void (*leave)(uint8_t call, PPCContext& ctx, uint8_t* base) = nullptr;
  // VdSwap wrote a swap into the ring buffer (recomp change 33; called from the executable's VdSwap wrapper,
  // since the UFC3MONS runtime does not call IGraphicsSystem::NoteSwapIssued).
  void (*note_swap_issued)() = nullptr;
  // QA bench: the guest front buffer of the next `count` presented frames as PPM (native_x_renderer::RequestCapture).
  bool (*request_capture)(const char* path, uint32_t count) = nullptr;
  // The shaders compiled once before the first game (D129's preparation, native_x_renderer::RunToolMode): the stored
  // pipelines made for this GPU and driver, the progress in --native_x_renderer_prepare_pipelines=<file>. Returns the
  // process exit code (0: done). Only when native_x_renderer::ToolModeRequested().
  bool (*tool_mode_requested)() = nullptr;
  int (*run_tool_mode)(const native_x_renderer::Profile& profile, const std::filesystem::path& game_data_root,
                       const std::filesystem::path& cache_root) = nullptr;
};
using GetBridgeFn = const Bridge* (*)();
}  // namespace ufc_native
