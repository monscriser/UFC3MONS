// NativeXRenderer - the renderer.
//
// With --native_x_renderer=true (read once, at startup), NativeXRenderer draws the game instead of the SDK's
// Xenos emulation:
//   - the SDK's command processor keeps executing the game's command buffer for synchronization only
//     (the SDK's recomp change 27: fences, interrupts, swaps, queries with fake sample counts), and
//     draws nothing on the host;
//   - the SDK's presenter is detached from the game's window, and NativeXRenderer presents there through
//     its own DiligentCore (Vulkan) swap chain. The SDK's ImGui overlays (its dialogs) are drawn over the frame
//     there (overlay.h, D75).
//
// Every D3D call is captured on the game's render thread, after the original ran, in the game's order, from
// the call's arguments and the state tracker (state.h), into a command (commands.h); the renderer's own thread
// runs the commands (D71): render targets, clears, resolves and presenting here, draws in draw.cpp. With
// native_x_renderer_thread off, each command runs right away on the game's thread.

#include "renderer.h"
#include "gpu_passes.h"

#include "aa.h"
#include "upscaler.h"
#include "framegen.h"
#include "overlay_motion.h"
#include "blit.h"
#include "commands.h"
#include "device.h"
#include "draw.h"
#include "hd_textures.h"
#include "gamma.h"
#include "overlay.h"
#include "queries.h"
#include "scaling.h"
#include "internal.h"
#include "state.h"
#include "targets.h"
#include "guest_memory.h"
#include "resolve_store.h"

#include <rex/cvar.h>
#include <unordered_map>
#include <rex/graphics/pipeline/texture/util.h>
#include <rex/graphics/flags.h>
#include <rex/graphics/register_file.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>
#include <rex/system/interfaces/graphics.h>
#include <rex/system/kernel_state.h>
#include <rex/ui/window.h>

#include "Query.h"
#include "RenderDeviceVk.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <fstream>
#include <mutex>
#include <span>

#include <xxhash.h>

#if defined(_M_X64) || defined(__x86_64__)
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <x86intrin.h>
#endif
#endif

REXCVAR_DEFINE_BOOL(native_x_renderer, false, "NativeXRenderer",
                    "Draw the game with NativeXRenderer instead of the SDK's Xenos emulation (read at startup). Off "
                    "in the library; a game that is ready turns it on in its own configuration (POTCAWE: D56). "
                    "If it cannot start, the Xenos path draws");
REXCVAR_DEFINE_STRING(native_x_renderer_antialiasing, "off", "NativeXRenderer",
                      "Antialiasing (read at startup): msaa2 or msaa4, the screen drawn with 2 or 4 samples per "
                      "pixel; smaa or fxaa on the finished scene, before the HUD (needs the "
                      "game's profile to name the scene's resolve); dlaa, NVIDIA DLSS at the render resolution before "
                      "the game's post-processing (needs the game's hooks to mark its views; SMAA where DLSS is not "
                      "available); or off. Experimental, not finished (D53): dlss_quality, dlss_balanced, "
                      "dlss_performance or dlss_ultra_performance, the 3D view drawn at a lower resolution and "
                      "upscaled by DLSS; fsr_native, AMD FSR 3.1 at the render resolution, and fsr_quality, "
                      "fsr_balanced, fsr_performance or fsr_ultra_performance, upscaled by FSR 3.1 (D116); the same five with "
                      "xess_, by Intel XeSS");
REXCVAR_DEFINE_BOOL(native_x_renderer_object_motion, true, "NativeXRenderer",
                    "DLSS (DLAA and the DLSS modes): motion vectors of their own for the objects that move on "
                    "their own, characters and animated props (read at startup); false: the camera's motion only");
REXCVAR_DEFINE_BOOL(native_x_renderer_camera_vote, false, "NativeXRenderer",
                    "DLSS and FSR 3.1: the camera's motion found by a vote of the main view's draws (their "
                    "world-view-projection this frame and the last, D118) instead of the matrix the game's view hook "
                    "gives (read at startup); the log compares the two where the game has the hook");
REXCVAR_DEFINE_STRING(native_x_renderer_views, "", "NativeXRenderer",
                      "DLSS and FSR 3.1: where the main 3D view starts and ends (read at startup): hooks (the game's "
                      "BeginView / EndViewGeometry, D47), auto (found from the draws, up to the profile's "
                      "upscale_resolve_caller, with the camera vote: D119), or empty for the profile's choice");
REXCVAR_DEFINE_STRING(native_x_renderer_frame_generation, "off", "NativeXRenderer",
                      "AMD FSR 3.1 frame generation (read at startup, D123): off; double, a frame between each two of the "
                      "game's, shown a refresh apart with V-Sync (needs a 120 Hz display for a game at 60); half, the "
                      "game runs at its full speed but every other frame's picture is generated instead of drawn");
REXCVAR_DEFINE_STRING(native_x_renderer_frame_generation_by, "fsr", "NativeXRenderer",
                      "Who generates the frames (read at startup): fsr, AMD's; dlss, NVIDIA's on a GeForce RTX 40 or newer "
                      "(AMD's where it cannot start)");
REXCVAR_DEFINE_BOOL(native_x_renderer_frame_generation_unsynced, false, "NativeXRenderer",
                    "Tests: \"double\" on any display, without V-Sync (the pictures tear, but are all made and shown)");
REXCVAR_DEFINE_STRING(native_x_renderer_dump_generated, "", "NativeXRenderer",
                      "Tests: a folder for the generated frame, the drawn one and its picture without the HUD, four in a row every 300");
REXCVAR_DEFINE_STRING(native_x_renderer_frame_rates, "", "NativeXRenderer",
                      "Written by the renderer with frame generation: frames drawn and generated in the last second");
REXCVAR_DEFINE_BOOL(native_x_renderer_paused, false, "NativeXRenderer",
                    "UFC3MONS: the game is stopped by its own menu: the last frame is shown again, with the dialogs over it");
REXCVAR_DEFINE_BOOL(native_x_renderer_pipeline_storage, true, "NativeXRenderer",
                    "Keep the shaders and pipelines used between runs, and prepare them at startup (read at startup)");
REXCVAR_DEFINE_BOOL(native_x_renderer_wait_offscreen_pipelines, true, "NativeXRenderer",
                    "A draw into a target not of the game's output size (post-processing, masks, shadows) waits for "
                    "its shaders and pipeline instead of being skipped (D101); false: skipped, as the scene's draws");
REXCVAR_DEFINE_BOOL(native_x_renderer_skip_steady_passes, true, "NativeXRenderer",
                    "A pass the game draws frame after frame does not wait for its pipelines as other offscreen draws "
                    "do: skipped until they are ready, it mends itself, and a slow pipeline does not stop the game "
                    "(D126); false: every offscreen draw waits");
REXCVAR_DEFINE_BOOL(native_x_renderer_fill_screen, true, "NativeXRenderer",
                    "Fill an output that is not 16:9, with a render scale per axis, when the game's hooks widen its "
                    "cameras (read at startup); false: the 16:9 image with bars");
REXCVAR_DEFINE_DOUBLE(native_x_renderer_aspect, 0.0, "NativeXRenderer",
                      "With native_x_renderer_fill_screen, the image's aspect ratio (read at startup, D104): 0 = the "
                      "output's, which it fills; another (2.3889 for 21:9, 3.5556 for 32:9) renders the game at that "
                      "ratio, with bars where the output is narrower or wider");
REXCVAR_DEFINE_BOOL(native_x_renderer_thread, true, "NativeXRenderer",
                    "Run the renderer on a thread of its own (read at startup, D71): the game's render thread only "
                    "captures what each D3D call needs, and the renderer's thread draws, through DiligentCore and the "
                    "driver. Off: all of it on the game's render thread, inside its D3D calls");
REXCVAR_DEFINE_BOOL(native_x_renderer_present_with_swaps, false, "NativeXRenderer",
                    "Show each frame when the command processor executes the game's swap for it, as the SDK's "
                    "presenters do, instead of when the game calls Present (read at startup, D86): the game's CPU "
                    "runs a frame ahead, and its delays (Kameo's Bink videos) then do not reach the screen. Needs "
                    "the renderer's own thread (native_x_renderer_thread)");
REXCVAR_DEFINE_STRING(native_x_renderer_scaling, "bilinear", "NativeXRenderer",
                      "How the image is scaled into the window when the internal resolution is lower (read at "
                      "startup, D115): bilinear; fsr, AMD FidelityFX Super Resolution 1; nis, NVIDIA Image Scaling");
REXCVAR_DEFINE_DOUBLE(native_x_renderer_sharpness, -1.0, "NativeXRenderer",
                      "Sharpening when presenting, 0 to 1 (read at startup, D115): with bilinear AMD CAS, with fsr "
                      "FSR 1's RCAS, with nis NIS's own; 0 none; negative, the filter's default (bilinear none, fsr "
                      "RCAS at 0.2 stops, nis 0.5)");
REXCVAR_DEFINE_DOUBLE(native_x_renderer_resolution_scale, 0.0, "NativeXRenderer",
                      "Render scale, host pixels per guest pixel (read at startup). 0: from the screen, the largest "
                      "at which the game's image fits the monitor or the window (at least 1); forced: 0.25 at least (D175) "
                      "(UFC3MONS: 0.75 = 540p, 1 = 720p, 1.25 = 900p, 1.5 = 1080p, 2 = 1440p, 3 = 2160p)");
REXCVAR_DEFINE_DOUBLE(native_x_renderer_shadow_scale, 0.0, "NativeXRenderer",
                      "The shadow maps' scale, host pixels per guest pixel on both axes (read at startup, D92): the "
                      "depth passes with no color target that are not of the game's output size are drawn at least "
                      "at this scale (2: twice the game's resolution, 4: four times). 0, or below the render scale: "
                      "the render scale, as everything else");
REXCVAR_DEFINE_BOOL(native_x_renderer_unscaled_screen_fractions, true, "NativeXRenderer",
                    "For a game whose profile asks for it (read at startup, D127): the reduced copies of the screen its "
                    "post-processing works on (the output size divided by a whole number, as 640x360 and 320x180) "
                    "are drawn at the game's resolution, as on the console, so that its bloom and blurs show no "
                    "lattice; false: at the render scale, as everything else");
REXCVAR_DEFINE_BOOL(native_x_renderer_float_7e3_full_alpha, true, "NativeXRenderer",
                    "For a game whose profile asks for it (read at startup, D137): a resolve of a 2_10_10_10_FLOAT "
                    "render target keeps its alpha at the host's precision, clamped to 0-1; false: rounded to the "
                    "format's 2 bits, as the console's EDRAM stores it");
REXCVAR_DEFINE_INT32(native_x_renderer_resolved_memory_mb, 384, "NativeXRenderer",
                     "Resolved textures unused for a minute that still hold the game's resolve are kept while all the "
                     "resolved textures take at most this many MB, as the console's memory keeps a resolve until "
                     "something writes there; above it the least recently used are freed (D96). 0: freed after a "
                     "minute unused, as before D96");
REXCVAR_DECLARE(bool, gpu_allow_invalid_fetch_constants);  // the SDK's (rex/graphics/flags.h)
extern "C" std::atomic<int> ufc_cp_log_lines;  // UFC3MONS: sdk-native command_processor.cpp
REXCVAR_DEFINE_BOOL(native_x_renderer_keep_host_rendering, false, "NativeXRenderer",
                    "UFC3MONS diagnostic: the SDK's Xenos path keeps drawing (and resolving into guest memory) under "
                    "the renderer, to tell whether the game reads GPU results back");
REXCVAR_DEFINE_BOOL(native_x_renderer_resolve_readback, false, "NativeXRenderer",
                    "UFC3MONS (off: about 24 ms per frame on the CPU, to be optimized): write each color resolve back into guest memory (the game's CPU reads resolve results; "
                    "1.9 runs the Xenos path with readback_resolve=full). Synchronous, before the command processor's "
                    "next signal (the gate waits for the command)");
REXCVAR_DEFINE_INT32(native_x_renderer_frame_log_at, 0, "NativeXRenderer",
                     "UFC3MONS diagnostic: log what the renderer does in the frame with this number (renderer frames, "
                     "0 = off): every draw with its outcome, targets and texture look-ups, clears, resolves, present");
REXCVAR_DEFINE_STRING(native_x_renderer_dump_resolves, "", "NativeXRenderer",
                      "UFC3MONS diagnostic: an existing folder; during native_x_renderer_frame_log_at, every resolve's "
                      "destination (slice and level written) is saved there as a PPM image");
REXCVAR_DEFINE_STRING(native_x_renderer_dump_upscale, "", "NativeXRenderer",
                      "UFC3MONS diagnostic: an existing folder; save scene color before and after upscaling "
                      "in the selected renderer frame");
REXCVAR_DEFINE_BOOL(native_x_renderer_frame_log_request, false, "NativeXRenderer",
                    "UFC3MONS diagnostic: set to true (QA bench command) to log the next frame as frame_log_at does");
REXCVAR_DEFINE_STRING(native_x_renderer_dump_crop, "", "NativeXRenderer",
                      "UFC3MONS diagnostic: x,y,w,h in host pixels; dump_after_ps with * saves every draw into the output-size "
                      "target at full size, this rectangle only");
REXCVAR_DEFINE_STRING(native_x_renderer_skip_ps, "", "NativeXRenderer",
                      "UFC3MONS diagnostic: pixel shader hashes (hex, commas) whose draws are skipped");
REXCVAR_DEFINE_STRING(native_x_renderer_dump_after_ps, "", "NativeXRenderer",
                      "UFC3MONS diagnostic: pixel shader hashes (hex, commas); during the frame log, the color target "
                      "is saved after each of their draws (into native_x_renderer_dump_resolves)");
REXCVAR_DEFINE_INT32(native_x_renderer_frame_log_frames, 1, "NativeXRenderer",
                     "UFC3MONS diagnostic: how many consecutive frames native_x_renderer_frame_log_at logs");
REXCVAR_DEFINE_INT32(native_x_renderer_upload_ahead, 256, "NativeXRenderer",
                     "Uploads ahead (D98): the vertex and index data of up to this many draws queued behind a draw are "
                     "uploaded with its own, up to the frame's end, so that their copies end the render pass once; 0: "
                     "each draw uploads its own");

namespace native_x_renderer {
void FlushDrawDigest(uint32_t frame);  // draw.cpp (UFC3MONS diagnostic)
}  // namespace native_x_renderer

namespace native_x_renderer::renderer {
namespace {

using namespace internal;
using namespace Diligent;

constexpr uint32_t kRbCopyDestInfo = 0x231B;
constexpr uint32_t kRbDepthClear = 0x231D;

const Profile* g_profile = nullptr;
std::unique_ptr<Device> g_device;
RenderTargets g_targets;
// The order of the writes to host targets: each draw or clear stamps the targets it writes (D95).
uint64_t g_target_writes = 0;

// D126: a target the game has drawn into on more than this many frames, each at most kSteadyPassGap frames after the
// one before, holds a pass that it draws frame after frame. Frames, not time: such passes follow the game's frames.
constexpr uint32_t kSteadyPassFrames = 16;
constexpr uint32_t kSteadyPassGap = 4;
ResolvedTextures g_resolved;
Blitter g_blit;
// The SDK's dialogs over the presented frame (D75). Never destroyed: the runtime's ImGuiDrawer keeps a pointer.
Overlay& g_overlay = *new Overlay;
rex::ui::Window* g_window = nullptr;
DisplayGamma g_gamma;  // the guest's display gamma ramp, applied when presenting (D36)
Scaling g_scaling;     // the image scaled into the window by FSR 1 or NIS, and sharpened (D115)
Antialiasing g_aa;     // on the finished scene (D41)
// D141: on the game's copy of the whole screen in a frame without the finished scene's copy (menus, the select
// screen): the chosen antialiasing, SMAA for MSAA and the temporal upscalers.
Antialiasing g_menu_aa;
bool g_scene_copied = false;  // this frame copied the finished scene (of the output size)
bool g_scene_antialiased = false;  // this frame's scene copy antialiased already (Profile::scene_resolve_once, D94)
Upscaler g_upscaler;   // NVIDIA DLSS (Phase 5, D46)
// Frame generation (D123): AMD's, and whether it is on; this frame's view inputs, taken at its end and prepared at
// Present, after the 2D layer's motion (D124) is drawn over them; whether the view ended this frame; the 2D layer's
// motion and its vertices' positions (a draw's).
FrameGeneration g_framegen;
bool g_frame_generation = false;
// "half": every other frame is not drawn. The last one drawn is held back and shown in its place, after the frame
// generated between it and the one before. The main view must have had a generated frame for a second first, so what a
// scene draws once at its start is always drawn.
bool g_half_rate = false;
bool g_skip_frame = false;     // this frame is not drawn
bool g_frame_skipped = false;  // the frame that just ended was not
uint32_t g_generated_in_a_row = 0;
constexpr uint32_t kSteadyGeneration = 60;
Upscaler::FrameInputs g_frame_inputs;
bool g_frame_inputs_valid = false;
bool g_view_ended = false;
OverlayMotion g_overlay_motion;
std::vector<float> g_overlay_positions;
OcclusionQueries g_queries;  // the guest's occlusion queries (D32)
bool g_queries_on = false;
RenderScale g_scale;  // host pixels per guest pixel (D37), per axis when filling the output (D43)
double g_aspect_factor = 1.0;  // g_scale.x / g_scale.y: how much wider the image is than the game's
bool g_aspect_box = false;     // the draws are a 2D layer kept at the game's aspect ratio (D43)
// DLSS or FSR 3.1 (D47, D49, D116): on when native_x_renderer_antialiasing is dlaa, a DLSS mode, fsr_native or an FSR
// mode, and the provider is available. Between BeginView with a matrix and EndViewGeometry the draws into targets of
// the game's output size are the main 3D view's: jittered, and their color and depth targets kept for the upscaler.
// With an upscaling mode those targets are the reduced ones (targets.h), at g_reduced_scale; EndViewGeometry brings
// them to the render scale.
bool g_temporal = false;
bool g_object_motion = false;  // D48, with DLSS or FSR 3.1
bool g_camera_vote = false;    // D118: the camera's reprojection from a vote of the main view's draws
// D119: the main 3D view found from the draws (no view hooks): from its first depth-writing draw of the output size
// with a perspective matrix to the profile's upscale_resolve_caller; then none again until the next Present.
bool g_auto_views = false;
bool g_auto_view_done = false;
// Whether the last frame's view reached the upscale point: only then is this frame's jittered (as King Kong's
// renderer does), so that a 3D scene that never gets there (GH Metallica's loading screen) is not shaken.
bool g_auto_upscaled_last_frame = false;
// The vote's results since the last stats line: applications with a vote, their offers and the top candidate's votes,
// and the difference from the view hook's reprojection where both were there (output pixels).
struct {
  uint32_t applications = 0, voted = 0, compared = 0;
  double offers = 0.0, votes = 0.0, difference = 0.0, max_difference = 0.0;
} g_vote_stats;
bool g_reduced = false;        // D49: the main 3D view at a lower scale
RenderScale g_reduced_scale;
// D121: with the views found from the draws, the view's first draw is known only once drawn, after its targets were
// chosen and cleared: the targets of the output size are the reduced ones from the frame's start when the last
// frame's view reached the upscale point (King Kong Recompiled's way), up to that point; a frame that does not reach
// it has them brought back at Present.
bool g_auto_reduced = false;
// D92: the shadow maps' scale, higher than the render scale when native_x_renderer_shadow_scale asks for it.
RenderScale g_shadow_scale;
bool g_shadow_scaled = false;
// D175 (upstream f7dc97d, ported): a render scale below 1 (native_x_renderer_resolution_scale): only the targets of the
// game's output size are drawn at it; every smaller one at least at the game's own size, the shadow maps at least at 1.
bool g_below_guest = false;
constexpr double kLowestScale = 0.25;
// D127: the profile's reduced copies of the screen at scale 1 (Profile::unscaled_screen_fractions), with a render
// scale above 1.
bool g_unscaled_fractions = false;
// D137: resolves of 2_10_10_10_FLOAT targets keep their alpha at the host's precision (Profile::float_7e3_full_alpha).
bool g_float_7e3_full_alpha = false;
bool g_scene_view = false;
std::array<float, 16> g_scene_view_projection{};
HostTarget* g_scene_color = nullptr;
HostTarget* g_scene_depth = nullptr;
GuestSurface g_scene_color_surface;
// The reduced targets drawn or cleared in this view (D49), with their surfaces.
std::vector<std::pair<GuestSurface, HostTarget*>> g_reduced_used;
std::filesystem::path g_cache_root;  // the runtime's cache directory (D42)
std::unique_ptr<DrawPath> g_draw;  // created on the first draw (it needs the tracker's register file)
bool g_draw_failed = false;
bool g_tiling = false;  // between BeginTiling and EndTiling
// The size of a tiled pass's image, from BeginTiling's tile rectangles: the GPU draws the pass once per tile
// into a surface of one tile's size, NativeXRenderer once into targets of every tile's (D60).
uint32_t g_tiled_width = 0, g_tiled_height = 0;
uint32_t g_frames_presented = 0;

// The renderer's thread (D71): the commands the game's thread captures, run in order.
CommandQueue g_queue;
// Presenting with the guest's swaps (D86): on; the swaps the command processor has executed (its observer, on
// its thread); the oldest swap a composed frame waits for (0: none); the last tag given at capture (the game's
// thread). The game's CPU runs a frame ahead of the command processor: a frame's swap executes after the next
// frame's Present has run, so up to two composed frames wait, each in an image of its own (three, one being
// composed), copied into the swap chain's back buffer when shown.
rex::system::IGraphicsSystem* g_graphics = nullptr;
bool g_present_with_swaps = false;
// Uploads ahead (D98): the draws to look ahead (native_x_renderer_upload_ahead, read once a frame), the registers
// the ranges come from as they will be at each queued command (the fetch constants and the index buffer's; the
// queued records applied to a copy, the rest of which is not read), the ranges gathered, and the command up to which
// the data has been requested.
int32_t g_upload_ahead = 0;
std::unique_ptr<rex::graphics::RegisterFile> g_ahead_registers;
std::vector<std::pair<uint32_t, uint32_t>> g_ahead_ranges;
uint64_t g_ahead_until = 0;
std::atomic<uint64_t> g_swaps_executed{0}, g_pending_swap{0};
uint64_t g_last_swap_tag = 0;
struct PendingFrame {
  uint64_t tag;
  uint32_t image;
  std::chrono::steady_clock::time_point since;
};
constexpr uint32_t kMaxPendingFrames = 2;
std::array<PendingFrame, kMaxPendingFrames> g_pending_frames{};
uint32_t g_pending_count = 0;
struct FrameImage {
  Diligent::RefCntAutoPtr<Diligent::ITexture> texture;
  Diligent::ITextureView *rtv = nullptr, *srv = nullptr;
};
std::array<FrameImage, kMaxPendingFrames + 1> g_frame_images;
uint32_t g_next_frame_image = 0;
// Frame generation (D123): the game's frame, composed; where the picture is in the window (PresentFrontBuffer's
// letterbox); the interval between the game's frames (for the log).
FrameImage g_frame_generation_image;
// The scene before the HUD (the profile's scene resolve, copied when it is resolved this frame) and its picture,
// composed as the frame is: FidelityFX takes the HUD from where the frame differs from it, and does not move it.
Diligent::RefCntAutoPtr<Diligent::ITexture> g_hudless_copy;
bool g_hudless_this_frame = false;
bool g_hudless_open = false;  // between the finished scene and the HUD
uint64_t g_post_shader = 0;   // the post-processing's vertex shader
FrameImage g_hudless_image;
int32_t g_present_area[4] = {};
double g_game_frame_ms = 16.7;
std::chrono::steady_clock::time_point g_last_game_frame{};
// A composed frame not shown within this long (the command processor stopped) is shown.
constexpr auto kSwapTimeout = std::chrono::milliseconds(100);
// The game's hooks' commands (BeginView, EndViewGeometry, SetGameAspectBox), which may run on another thread than
// the D3D calls': kept here until the next D3D call's command (D140).
struct HookCommand {
  Command::Type type = Command::Type::kNone;
  bool on = false, has_matrix = false;
  std::array<float, 16> matrix{};
};
std::mutex g_hook_commands_mutex;
std::vector<HookCommand> g_hook_commands, g_hook_commands_taken;
std::atomic<bool> g_hook_commands_pending{false};
// The renderer's copy of the GPU registers, on its thread: what the draw path reads. The tracker's records
// are applied to it (D73).
std::unique_ptr<rex::graphics::RegisterFile> g_registers;
uint32_t g_captured = 0;  // commands captured since the last frame end, on the game's thread

// The arguments of the outermost call in progress (the renderer acts when it returns).
struct Arguments {
  Call call{};
  std::array<uint32_t, 8> r{};  // r3..r10
  double f1 = 0;
  uint32_t lr = 0;  // the return address in the caller
  uint32_t outer_lr = 0;  // its caller's (D65), for a Resolve when the profile checks it
};
Arguments g_call;
uint32_t g_front_buffer = 0;  // the texture object Present was given this frame

// Per frame, for the log.
struct FrameStats {
  uint32_t clears = 0, resolves = 0, skipped_resolves = 0;
} g_stats;

// GPU time per frame: a duration query around each frame's commands (from one Present to the next), read
// when the query is reused, kQueries frames later. A query not finished by then is counted as late: the
// GPU is more than kQueries frames behind the CPU.
class FrameTimer {
 public:
  void Initialize(IRenderDevice* device) {
    if (device->GetDeviceInfo().Features.DurationQueries != DEVICE_FEATURE_STATE_ENABLED) return;
    for (auto& query : queries_) {
      QueryDesc desc;
      desc.Name = "NativeXRenderer frame time";
      desc.Type = QUERY_TYPE_DURATION;
      device->CreateQuery(desc, &query);
      if (!query) return;
    }
    enabled_ = true;
  }
  void Begin(IDeviceContext* context) {
    if (!enabled_) return;
    if (pending_[index_]) {
      QueryDataDuration data;
      if (queries_[index_]->GetData(&data, sizeof(data), true) && data.Frequency) {
        double ms = double(data.Duration) * 1000.0 / double(data.Frequency);
        total_ms_ += ms;
        max_ms_ = std::max(max_ms_, ms);
        ++frames_;
      } else {
        ++late_;
      }
      pending_[index_] = false;
    }
    context->BeginQuery(queries_[index_]);
    active_ = true;
  }
  void End(IDeviceContext* context) {
    if (!active_) return;
    context->EndQuery(queries_[index_]);
    pending_[index_] = true;
    index_ = (index_ + 1) % kQueries;
    active_ = false;
  }
  struct Result {
    double average_ms = 0, max_ms = 0;  // 0 if no frame was measured
    uint32_t frames = 0, late = 0;
  };
  // Since the last call.
  Result Take() {
    Result result{frames_ ? total_ms_ / frames_ : 0.0, max_ms_, frames_, late_};
    total_ms_ = max_ms_ = 0;
    frames_ = late_ = 0;
    return result;
  }

 private:
  static constexpr uint32_t kQueries = 32;
  std::array<RefCntAutoPtr<IQuery>, kQueries> queries_;
  std::array<bool, kQueries> pending_{};
  uint32_t index_ = 0;
  bool enabled_ = false, active_ = false;
  double total_ms_ = 0, max_ms_ = 0;
  uint32_t frames_ = 0, late_ = 0;
} g_timer;

// Frame pacing on the CPU side, for the log: time spent in the renderer (on the render thread, inside the
// game's D3D calls), time waiting for the GPU (Device::Present), interval between presents.
struct Pacing {
  using Clock = std::chrono::steady_clock;
  double renderer_ms = 0, wait_ms = 0, max_wait_ms = 0, interval_ms = 0, max_interval_ms = 0;
  uint64_t renderer_ticks = 0;  // RendererTime's, added to renderer_ms for the log (D139)
  uint32_t frames = 0;
  Clock::time_point last_present{};
  // With native_x_renderer_present_with_swaps (D86): frames shown at their swap; shown earlier because two
  // newer frames were waiting, or because the swap did not come in time; not shown (a newer one's swap had
  // executed too).
  uint32_t at_swap = 0, before_swap = 0, timed_out = 0, skipped = 0;

  static double Ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }
} g_pacing;

// Host objects created since the last log line: shader analyses and pipelines on the render thread,
// translations on worker threads (D34).
struct Creation {
  CreationTime analyses, translations, pipelines;
  uint64_t translating_draws = 0;  // skipped while a shader was translated (D34)
  uint64_t compiling_draws = 0;    // skipped while their pipeline compiled (D28)
  // Draws into offscreen targets that waited for their shaders and pipeline instead (D101), and how long.
  uint64_t waited_draws = 0;
  double waited_ms = 0.0, max_waited_ms = 0.0;
  uint32_t steady_skipped = 0;  // D126
} g_creation;

// Buffer copies (each ends the render pass) and guest memory uploads per frame, since the last log line.
struct Uploads {
  uint64_t frames = 0, copies = 0, max_copies = 0, uploaded_bytes = 0, unchanged_bytes = 0;
  uint64_t unwatched_hashed_bytes = 0, unwatched_pages = 0;  // D97
  uint64_t unwatched_copy_bytes = 0;                         // D110
  uint64_t ahead_batches = 0, ahead_draws = 0;               // D98
} g_uploads;

// Object motion (D48) since the last log line: main view draws matched with the last frame's, those that
// moved, and their motion draws.
struct MotionCounts {
  uint64_t matched = 0, moved = 0, drawn = 0, max_drawn = 0, camera = 0;
} g_motion;

// Issue #51: automatic low-VRAM mode (<= 2.5 GB dedicated VRAM) and OOM recovery cooldown.
bool g_low_vram_gpu = false;
uint64_t g_last_oom_recovery_frame = 0;

// The renderer's own time, read twice per command (D139): the processor's time stamp counter where there is one
// (invariant on the x86-64 processors Windows runs on), in place of the steady clock, whose two reads per draw were
// 2 % of the renderer thread. Converted to milliseconds with the rate the steady clock measures over the session.
uint64_t Ticks() {
#if defined(_M_X64) || defined(__x86_64__)
  return __rdtsc();
#else
  return uint64_t(Pacing::Clock::now().time_since_epoch().count());
#endif
}

const uint64_t g_start_ticks = Ticks();
const Pacing::Clock::time_point g_start_time = Pacing::Clock::now();

double MsPerTick() {
  uint64_t ticks = Ticks() - g_start_ticks;
  return ticks ? Pacing::Ms(Pacing::Clock::now() - g_start_time) / double(ticks) : 0.0;
}

class RendererTime {
 public:
  RendererTime() : start_(Ticks()) {}
  ~RendererTime() { g_pacing.renderer_ticks += Ticks() - start_; }

 private:
  uint64_t start_;
};

// A surface the device has bound (render targets 0-3, 4 the depth), as its object says: read on the game's
// thread when a call is captured.
GuestSurface ReadBoundSurface(const uint8_t* base, uint32_t device, uint32_t index) {
  const DeviceLayout& d = g_profile->device;
  const ObjectLayout& o = g_profile->objects;
  return index < 4 ? ReadSurface(base, Load32(base, device + d.render_targets + 4 * index), false, o)
                   : ReadSurface(base, Load32(base, device + d.depth_stencil), true, o);
}

// A bound surface as NativeXRenderer draws it: in a tiled pass, at the size of every tile (D60).
GuestSurface Tiled(GuestSurface s) {
  if (g_tiling && s) {
    s.width = std::max(s.width, g_tiled_width);
    s.height = std::max(s.height, g_tiled_height);
  }
  return s;
}

float GuestFloat(const uint8_t* base, uint32_t address) { return LoadFloat(base, address); }

// <cache root>/native_x_renderer/<title id>: the stored shaders and pipelines of this game (D42).
std::filesystem::path StoragePath(uint32_t title_id) {
  if (g_cache_root.empty() || !REXCVAR_GET(native_x_renderer_pipeline_storage)) return {};
  return g_cache_root / "native_x_renderer" / fmt::format("{:08X}", title_id);
}

// The host target a draw, a clear or a resolve uses for a guest surface: in the main 3D view, while DLSS
// draws it at a lower scale, the reduced one for the targets of the game's output size (D49); with a shadow scale,
// the shadow map's for a depth surface bound with no color surface (a draw's or a clear's binding) that is not of
// the game's output size, and from then on for that surface, except in a draw with a color surface, which gets the
// target at the render scale, of the same scale as the color's (D92). A clear of a shadow map gets its target
// whatever is bound: the XDK's ClearF clears depth through an aliased color surface (POTCAWE's). With the profile's
// unscaled_screen_fractions, a surface of the output size divided by a whole number is native, at scale 1 (D127).
enum class Binding { kUnknown, kDepthOnly, kWithColor };

// A reduced copy of the screen (D127): the game's output size divided by a whole number of 2 or more on both axes,
// within a pixel (1280x720: 640x360, 427x240 or 426x240, 320x180, 160x90...).
bool IsScreenFraction(const GuestSurface& surface) {
  uint32_t width = g_profile->output_width, height = g_profile->output_height;
  if (!surface || !surface.width || !surface.height || surface.width * 2 > width || surface.height * 2 > height) {
    return false;
  }
  uint32_t divisor = (height + surface.height / 2) / surface.height;
  if (divisor < 2) return false;
  auto within = [divisor](uint32_t size, uint32_t output) {
    int64_t difference = int64_t(size) * divisor - int64_t(output);
    return difference > -int64_t(divisor) && difference < int64_t(divisor);
  };
  return within(surface.width, width) && within(surface.height, height);
}

Binding BindingOf(const Command& c) {
  bool color = c.surfaces[0] || c.surfaces[1] || c.surfaces[2] || c.surfaces[3];
  return color ? Binding::kWithColor : Binding::kDepthOnly;
}

bool IsOutputSize(const GuestSurface& surface) {
  return surface && surface.width == g_profile->output_width && surface.height == g_profile->output_height;
}

// UFC3MONS: whether the command's color surface is of another size than the screen's. UFC 3 draws its shadow maps and
// other small images with the screen's depth surface bound as their depth: that depth is then at the render scale, as
// their color is, not the reduced scene's (the draws were dropped for their different scales: no crowd, no shadows).
bool SmallColor(const Command& c) {
  for (uint32_t i = 0; i < 4; ++i) {
    if (GuestSurface color = Tiled(c.surfaces[i])) return !color.depth && !IsOutputSize(color);
  }
  return false;
}

void ClearColorRect(HostTarget* target, Blitter::Rect r, const float color[4]);

// UFC3MONS (1.13): a new color target is filled before its first use. Vulkan leaves a new image's contents undefined;
// on the ROG Ally (RADV) they were pieces of other textures. UFC 3's blood maps read their own last resolve (feedback
// rule below), so garbage in the canvas's blood map stayed on the canvas as white and brown blotches for the whole
// fight. A feedback surface's new scale-1 target starts as a copy of its target at the render scale, where the game
// drew and cleared it until then; any other new color target starts at zero, as the drivers that zero new memory left
// it. Depth targets are left alone: the game clears them before it tests against them.
void InitializeFresh(const GuestSurface& surface, HostTarget* target) {
  target->fresh = false;
  if (target->depth) return;
  IDeviceContext* context = g_device->context();
  HostTarget* scaled = target->native ? g_targets.Find(surface, RenderTargets::Kind::kRender) : nullptr;
  if (scaled && scaled != target && scaled->samples == 1 && !scaled->fresh) {
    Blitter::Rect from{0, 0, scaled->width, scaled->height}, to{0, 0, target->width, target->height};
    g_blit.Copy(context, scaled->srv, Blitter::Source::kColorScaled, from, target->view, to);
    target->written = ++g_target_writes;
    if (g_draw) g_draw->TargetsChanged();
    REXLOG_INFO("[native_x_renderer] new scale-1 target of the {}x{} feedback surface at EDRAM base {}: started as a "
                "copy of its target at the render scale",
                surface.width, surface.height, surface.edram_base());
    return;
  }
  static const float kZero[4] = {0, 0, 0, 0};
  ClearColorRect(target, {0, 0, target->guest_width, target->guest_height}, kZero);
}

// D143: a view found from its draws (D119) starts at one of them: the game's clears before it went to the surface's
// target at the render scale. A reduced target first used in a view starts as a copy of that target when it was
// cleared after the reduced one's last write (color filtered, depth nearest). UFC 3's select screen clears, draws
// once, then draws its fighters into the reduced targets: on the depth of the frame before, they failed the test.
void CarryClearIntoReduced(const GuestSurface& surface, HostTarget* reduced) {
  HostTarget* full = g_targets.Find(surface, RenderTargets::Kind::kRender);
  if (!full || full == reduced || full->samples > 1 || reduced->samples > 1 || full->cleared <= reduced->written) {
    return;
  }
  Blitter::Rect from{0, 0, full->width, full->height}, to{0, 0, reduced->width, reduced->height};
  g_blit.Copy(g_device->context(), full->srv,
              reduced->depth ? Blitter::Source::kDepthToDepth : Blitter::Source::kColorScaled, from, reduced->view, to);
  reduced->written = ++g_target_writes;
  if (g_draw) g_draw->TargetsChanged();
}

HostTarget* TargetFor(const GuestSurface& surface, Binding binding = Binding::kUnknown, bool small_color = false) {
  bool output_size = IsOutputSize(surface);
  bool reduced = g_reduced && (g_scene_view || g_auto_reduced) && output_size && !(surface.depth && small_color);
  bool native = (g_unscaled_fractions && !output_size && IsScreenFraction(surface)) ||
                (surface && !surface.depth && (g_targets.IsFeedback(surface) || g_targets.IsTextureSpace(surface)));
  bool shadow = false;
  if (g_shadow_scaled && !native && surface && surface.depth && !output_size && binding != Binding::kWithColor) {
    shadow = g_targets.IsShadow(surface);
    if (!shadow && binding == Binding::kDepthOnly) {
      g_targets.MarkShadow(surface);
      shadow = true;
      REXLOG_INFO("[native_x_renderer] shadow map: the {}x{} depth surface at EDRAM base {} (pitch {}), drawn with no "
                  "color target, at the shadow scale {:.4f} (D92)",
                  surface.width, surface.height, surface.edram_base(), surface.pitch(), g_shadow_scale.x);
    }
  }
  // D175 (upstream f7dc97d, ported): below the game's resolution, every surface not of the output size at least at its
  // guest size (kNative, scale 1); the shadow maps at the shadow scale, at least 1.
  if (g_below_guest && surface && !output_size && !shadow) native = true;
  using Kind = RenderTargets::Kind;
  HostTarget* target = g_targets.Get(
      surface, reduced ? Kind::kReduced : native ? Kind::kNative : shadow ? Kind::kShadow : Kind::kRender);
  if (target && target->fresh) InitializeFresh(surface, target);
  auto same = [&](const auto& used) { return used.second == target; };
  if (reduced && target && std::none_of(g_reduced_used.begin(), g_reduced_used.end(), same)) {
    g_reduced_used.emplace_back(surface, target);
    CarryClearIntoReduced(surface, target);
  }
  return target;
}

// The reduced targets of the view that ended, at the render scale for what follows (D49): the color DLSS
// upscaled (`upscaled`) is there already; the others are scaled, color filtered and depth nearest.
void PromoteReduced(const HostTarget* upscaled) {
  if (g_reduced_used.empty()) return;
  IDeviceContext* context = g_device->context();
  for (const auto& [surface, reduced] : g_reduced_used) {
    if (reduced == upscaled) continue;
    HostTarget* full = g_targets.Get(surface);
    if (!full || reduced->samples > 1) continue;
    Blitter::Rect from{0, 0, reduced->width, reduced->height}, to{0, 0, full->width, full->height};
    g_blit.Copy(context, reduced->srv, reduced->depth ? Blitter::Source::kDepthToDepth : Blitter::Source::kColorScaled,
                from, full->view, to);
    full->written = ++g_target_writes;
  }
  g_reduced_used.clear();
  if (g_draw) g_draw->TargetsChanged();
}

// Called by a draw whose own requests copied, ending the render pass (D98): the draws queued behind it, up to the
// frame's end, have their vertex and index ranges requested now, at once, their copies recorded with the draw's. The
// game's thread has written their data before queueing them, and does not reuse it before the command processor's
// next signal, which waits for this thread; each draw still requests its own ranges when it runs, finding them
// uploaded. A resolve in between needs no stop: it writes the mirror on the GPU after these copies, and the pages a
// resolve made valid are not uploaded again. A draw that copies nothing costs nothing here: in games that upload
// little (GRAW, POTCAWE) a window at every draw, of the 2 or 3 draws queued behind it, cost more than it saved.
void UploadAhead() {
  if (g_upload_ahead <= 0 || !g_queue.threaded() || !g_draw) return;
  uint64_t index = g_queue.running_index();
  if (index + 1 < g_ahead_until) return;  // the next draws are in this window already
  const Command* next = g_queue.Peek(1);
  if (!next) return;
  if (!g_ahead_registers) g_ahead_registers = std::make_unique<rex::graphics::RegisterFile>();
  uint32_t* ahead_values = g_ahead_registers->values;
  const uint32_t* values = g_registers->values;
  constexpr uint32_t kFetch = rex::graphics::XE_GPU_REG_SHADER_CONSTANT_FETCH_00_0, kFetchCount = 32 * 6;
  std::memcpy(ahead_values + kFetch, values + kFetch, kFetchCount * sizeof(uint32_t));
  ahead_values[rex::graphics::XE_GPU_REG_VGT_DRAW_INITIATOR] = values[rex::graphics::XE_GPU_REG_VGT_DRAW_INITIATOR];
  ahead_values[rex::graphics::XE_GPU_REG_VGT_DMA_BASE] = values[rex::graphics::XE_GPU_REG_VGT_DMA_BASE];
  g_ahead_ranges.clear();
  uint32_t draws = 0, ahead = 1;
  for (; next && draws < uint32_t(g_upload_ahead); next = g_queue.Peek(++ahead)) {
    if (next->type == Command::Type::kPresent || next->type == Command::Type::kFrameEnd) break;
    ApplyRecord(next->registers.data(), next->registers.size(), ahead_values);
    if (next->type == Command::Type::kDraw && next->programs[0]) {
      g_draw->AddDrawRanges(*next->programs[0], *g_ahead_registers, g_ahead_ranges);
      ++draws;
    }
  }
  g_ahead_until = index + ahead;
  g_draw->UploadAhead(g_ahead_ranges, draws);
}

Blitter::Rect HostRect(const RenderScale& scale, const Blitter::Rect& r);

// D113: a draw into a k_8_8_8_8 color surface at a depth surface's EDRAM base wrote 32-bit words where the depth
// surface's are, which on the console it then holds as its depth: Guitar Hero 5 restores the last frame's depth so,
// its depth resolve read as k_8_8_8_8 (D64) and drawn into such a color surface, each pixel from the other half of
// its EDRAM tile (a depth surface's tiles have their 40-sample halves swapped). Before the depth target is drawn
// with or resolved, the depth of a color target drawn there since its last write is copied into it: when that
// draw read a depth resolve's words, the resolve's own depth, pixel for pixel (the game's offset of 40 pixels is
// a fraction of a host pixel at most scales, and taking the words back would shift half the columns by a pixel);
// else the words, with the halves of each tile swapped back.
void CarryColorIntoDepth(const GuestSurface& surface, HostTarget* depth) {
  using Kind = RenderTargets::Kind;
  Kind kind = depth->reduced  ? Kind::kReduced
              : depth->shadow ? Kind::kShadow
              : depth->native ? Kind::kNative
                              : Kind::kRender;
  HostTarget* color = g_targets.FindColorOverDepth(surface, kind, depth->written);
  if (!color || color->samples > 1) return;
  Blitter::Rect r{0, 0, std::min(color->guest_width, depth->guest_width),
                  std::min(color->guest_height, depth->guest_height)};
  ResolvedTexture* words = color->words_from ? g_resolved.FindNewest(color->words_from) : nullptr;
  bool resolved = words && words->last_resolve == color->words_from_resolve && words->srv && !words->shadow;
  if (resolved) {
    r.width = std::min(r.width, words->guest_width);
    r.height = std::min(r.height, words->guest_height);
    g_blit.Copy(g_device->context(), words->srv, Blitter::Source::kDepthToDepth, HostRect(words->scale, r),
                depth->view, HostRect(depth->scale, r));
  } else {
    Blitter::Options options;
    options.depth_float24 = depth->depth_float24;
    options.tile_scale_x = color->scale.x;
    g_blit.Copy(g_device->context(), color->srv, Blitter::Source::kPackedToDepth, HostRect(color->scale, r),
                depth->view, HostRect(depth->scale, r), options);
  }
  depth->written = ++g_target_writes;
  if (g_draw) g_draw->TargetsChanged();
  static bool logged[2] = {};
  if (!logged[resolved]) {
    logged[resolved] = true;
    REXLOG_INFO("[native_x_renderer] the {}x{} depth at EDRAM base {} takes the words a {}x{} k_8_8_8_8 color target "
                "drawn at the same base wrote: {} (D113)",
                depth->guest_width, depth->guest_height, surface.edram_base(), color->guest_width,
                color->guest_height,
                resolved ? "the depth of the resolve those words were read from"
                         : "the words' depth, tile halves swapped");
  }
}

// UFC3MONS: a surface and the host target it maps to, for the frame log.
std::string FrameLogSurface(const GuestSurface& s, const HostTarget* t) {
  if (!s) return "-";
  return fmt::format("{:#x} {}x{} base{} pitch{} f{} msaa{}{}{}", s.object, s.width, s.height, s.edram_base(),
                     s.pitch(), s.format(), s.msaa(), s.depth ? " depth" : "",
                     t ? fmt::format(" host{}x{}{}{}{}", t->width, t->height, t->reduced ? " reduced" : "",
                                     t->shadow ? " shadow" : "", t->native ? " native" : "")
                       : " NO-TARGET");
}

bool DumpTexture(ITexture* texture, uint32_t slice, uint32_t level, const std::string& path, bool swap_red_blue);
uint32_t g_dump_step = 1;  // UFC3MONS: DumpTexture keeps every g_dump_step-th pixel
uint32_t g_dump_crop[4] = {};  // UFC3MONS: x, y, w, h (host pixels); w = 0: the whole level

// Frame generation: the picture before the HUD. The game draws its post-processing over the finished scene with one
// vertex shader; the first draw on the screen with another one starts the HUD.
void KeepHudless(const Command& c, HostTarget* target) {
  if (!g_hudless_open || !target || !c.programs[0] || !IsOutputSize(Tiled(c.surfaces[0]))) return;
  if (!g_post_shader) g_post_shader = c.programs[0]->hash;
  if (c.programs[0]->hash == g_post_shader) return;
  g_hudless_open = false;
  const TextureDesc& desc = target->texture->GetDesc();
  if (!target->srv) return;
  if (!g_hudless_copy || g_hudless_copy->GetDesc().Width != desc.Width ||
      g_hudless_copy->GetDesc().Height != desc.Height || g_hudless_copy->GetDesc().Format != desc.Format) {
    g_hudless_copy.Release();
    TextureDesc copy;
    copy.Name = "NativeXRenderer HUD-less scene";
    copy.Type = RESOURCE_DIM_TEX_2D;
    copy.Width = desc.Width;
    copy.Height = desc.Height;
    copy.Format = desc.Format;
    copy.BindFlags = BIND_SHADER_RESOURCE | BIND_RENDER_TARGET;
    g_device->device()->CreateTexture(copy, nullptr, &g_hudless_copy);
  }
  if (!g_hudless_copy) return;
  Blitter::Rect all{0, 0, desc.Width, desc.Height};
  Blitter::Options options;
  options.swap_red_blue = true;  // as the resolve to the front buffer
  options.samples = desc.SampleCount;
  g_blit.Copy(g_device->context(), target->srv,
              desc.SampleCount > 1 ? Blitter::Source::kColorMsaa : Blitter::Source::kColor, all,
              g_hudless_copy->GetDefaultView(TEXTURE_VIEW_RENDER_TARGET), all, options);
  g_draw->TargetsChanged();
  g_hudless_this_frame = true;
}

// Frame generation's "half": what a frame that is not drawn leaves out, the work on targets of the screen's size. Shadow
// maps and other images are drawn, and what an occlusion query counts.
bool SkipCommand(const Command& c) {
  if (!g_skip_frame || (g_queries_on && g_queries.open())) return false;
  for (uint32_t i = 0; i < 4; ++i) {
    if (GuestSurface color = Tiled(c.surfaces[i])) return IsOutputSize(color);
  }
  return IsOutputSize(Tiled(c.surfaces[4]));
}

void ClearDepthStencilRect(HostTarget* target, Blitter::Rect r, bool depth, float z, bool stencil, uint8_t s);

// UFC3MONS (D149): with the player's MSAA only the surfaces of the screen's size have several samples, and UFC 3
// draws images of other sizes with the screen's depth bound (SmallColor): the created fighter's skin, painted in its
// texture space (512x512), and smaller ones. Color and depth of different sample counts cannot be drawn together, so
// those draws were dropped (ROG Ally, MSAA 2x: the skin's layers missing on the presentation, the fighters wrong after
// the result). They take a single-sampled twin of the depth instead, which the game's clears of the depth clear too
// (MirrorDepthClear); new, it starts cleared to the far plane.
// D150: kind kNative, the twin at scale 1 for the texture-space images.
HostTarget* SingleDepthFor(const GuestSurface& surface, const std::array<HostTarget*, 5>& targets,
                           RenderTargets::Kind kind) {
  bool single_color = false;
  for (uint32_t i = 0; i < 4; ++i) single_color |= targets[i] && targets[i]->samples == 1;
  if (!single_color) return targets[4];
  HostTarget* single = g_targets.Get(surface, kind);
  if (!single) return targets[4];
  if (single->fresh) {
    single->fresh = false;
    ClearDepthStencilRect(single, {0, 0, single->guest_width, single->guest_height}, true, 1.0f, true, 0);
    REXLOG_INFO("[native_x_renderer] the {}x{} depth surface at EDRAM base {}: a single-sampled twin{} for the draws "
                "into {} (D149/D150)",
                surface.width, surface.height, surface.edram_base(),
                kind == RenderTargets::Kind::kNative ? " at scale 1" : "",
                kind == RenderTargets::Kind::kNative ? "texture-space images" : "single-sampled color targets");
  }
  return single;
}

// D149: a clear of a depth surface clears its single-sampled twin as well, when it has one.
void MirrorDepthClear(const GuestSurface& surface, Blitter::Rect r, bool depth, float z, bool stencil, uint8_t s) {
  if (!surface || !surface.depth) return;
  for (RenderTargets::Kind kind : {RenderTargets::Kind::kSingle, RenderTargets::Kind::kNative}) {
    if (HostTarget* twin = g_targets.Find(surface, kind)) ClearDepthStencilRect(twin, r, depth, z, stencil, s);
  }
}

void ExecuteDraw(const Command& c) {
  RendererTime time;
  if (SkipCommand(c)) return;
  if (!g_draw) {
    if (g_draw_failed) return;
    auto* kernel = rex::system::kernel_state();
    auto draw = std::make_unique<DrawPath>();
    if (!kernel || !kernel->memory() ||
        !draw->Initialize(*g_device, *g_registers, *kernel->memory(), g_resolved, g_scale,
                          StoragePath(kernel->title_id()))) {
      REXLOG_ERROR("[native_x_renderer] could not set up the draw path; draws are skipped");
      g_draw_failed = true;
      return;
    }
    g_draw = std::move(draw);
    g_draw->SetUploadAhead(UploadAhead);
    g_draw->SetTextureSizeConstants(g_profile->texture_size_constants, g_profile->texture_size_constant_count);
  }
  // UFC3MONS (D150): the created fighter's textures are composed in texture space with the screen's depth bound, then
  // compressed by a GPU pass that reads 4x4 blocks of guest texels from the composition's resolve. At a render scale
  // above 1 those reads fell between the scaled texels: the skin's muscles, the shorts and the logos came out in
  // blocks that do not meet (ROG Ally at 1.5). Such images are drawn at scale 1 from their first draw, with a twin of
  // the depth at scale 1 (SingleDepthFor), so their resolves and the compressor see the console's texels.
  bool texture_space = false;
  if ((g_scale.x > 1.0f || g_scale.y > 1.0f) && IsOutputSize(Tiled(c.surfaces[4]))) {
    for (uint32_t i = 0; i < 4; ++i) {
      GuestSurface color = Tiled(c.surfaces[i]);
      if (!color || color.depth || IsOutputSize(color) || IsScreenFraction(color) || g_targets.IsFeedback(color)) continue;
      texture_space = true;
      if (g_targets.MarkTextureSpace(color)) {
        REXLOG_INFO("[native_x_renderer] texture-space surface: the {}x{} color surface at EDRAM base {} (pitch {}, format "
                    "{}) drawn with the screen's depth: kept at scale 1 (D150)",
                    color.width, color.height, color.edram_base(), color.pitch(), color.format());
      }
    }
  }
  std::array<HostTarget*, 5> targets;
  HostTarget* first_target = nullptr;
  for (uint32_t i = 0; i < 5; ++i) targets[i] = TargetFor(Tiled(c.surfaces[i]), BindingOf(c), SmallColor(c));
  // UFC3MONS: a feedback color target at scale 1 (below) drawn with a depth surface at the render scale: the depth is
  // left out when the draw neither tests nor writes depth or stencil (UFC 3's blood maps bind the scene's depth with
  // both off); otherwise the color goes back to the render scale for this draw.
  if (targets[4] && !targets[4]->native) {
    bool feedback = false;
    for (uint32_t i = 0; i < 4; ++i) feedback |= targets[i] && targets[i]->native && g_targets.IsFeedback(Tiled(c.surfaces[i]));
    if (feedback) {
      const uint32_t depth_control = g_registers->values[rex::graphics::XE_GPU_REG_RB_DEPTHCONTROL];
      if (!(depth_control & 0x7)) {
        targets[4] = nullptr;
      } else {
        for (uint32_t i = 0; i < 4; ++i) {
          if (targets[i] && targets[i]->native && g_targets.IsFeedback(Tiled(c.surfaces[i]))) {
            targets[i] = g_targets.Get(Tiled(c.surfaces[i]), RenderTargets::Kind::kRender);
          }
        }
      }
    }
  }
  if (targets[4]) CarryColorIntoDepth(Tiled(c.surfaces[4]), targets[4]);
  if (texture_space && targets[4] && !targets[4]->native) {
    targets[4] = SingleDepthFor(Tiled(c.surfaces[4]), targets, RenderTargets::Kind::kNative);
  } else if (targets[4] && targets[4]->samples > 1) {
    targets[4] = SingleDepthFor(Tiled(c.surfaces[4]), targets, RenderTargets::Kind::kSingle);
  }
  for (uint32_t i = 0; i < 5; ++i) {
    if (targets[i]) targets[i]->written = ++g_target_writes;
    if (targets[i] && !first_target) first_target = targets[i];
  }
  // D101: a draw into a target of another size than the game's output (the first color target, else depth) waits for
  // its pipeline. Such passes may be drawn once and resolved: GH Metallica's post-processing mask, drawn at the
  // career's first song load, showed garbage for the session when its draw was skipped on a first run.
  // D126: a pass drawn frame after frame does not: skipped, it mends itself as soon as the pipeline is ready, and a
  // pipeline can take the driver most of a second, which stopped the whole game.
  const bool offscreen = first_target && (first_target->guest_width != g_profile->output_width ||
                                          first_target->guest_height != g_profile->output_height);
  bool steady = false;
  if (offscreen) {
    if (first_target->drawn_frame != g_frames_presented) {
      const bool follows = g_frames_presented - first_target->drawn_frame <= kSteadyPassGap;
      first_target->drawn_frames = follows ? first_target->drawn_frames + 1 : 1;
      first_target->drawn_frame = g_frames_presented;
    }
    steady = first_target->drawn_frames > kSteadyPassFrames && REXCVAR_GET(native_x_renderer_skip_steady_passes);
  }
  g_draw->SetWaitForPipelines(REXCVAR_GET(native_x_renderer_wait_offscreen_pipelines) && offscreen && !steady, steady);
  g_draw->SetAspectBox(g_aspect_box);
  // The main view's draws: their targets kept for the upscaler, and jittered (a view found from the draws only after a
  // frame whose view reached the upscale point, D119).
  bool scene = g_scene_view && g_temporal;
  bool jitter = scene && (!g_auto_views || g_auto_upscaled_last_frame);
  g_draw->SetJitter(jitter, g_upscaler.jitter_x(), g_upscaler.jitter_y(), g_profile->output_width,
                    g_profile->output_height);
  g_draw->SetSceneStart(g_auto_views && !g_skip_frame && !g_scene_view && !g_auto_view_done, g_auto_upscaled_last_frame);
  g_draw->SetObjectMotion(g_object_motion);
  g_draw->SetCameraVote(g_camera_vote);
  std::array<DrawPath::Copy, 2> copies;
  for (uint32_t i = 0; i < c.copy_count; ++i) {
    copies[i] = {c.copies[i].address, c.data.data() + c.copies[i].offset, c.copies[i].size};
  }
  if (g_frame_generation) KeepHudless(c, targets[0]);
  g_draw->TakePackedRead();
  if (g_frame_log) {
    g_frame_log_targets.clear();
    for (uint32_t i = 0; i < 5; ++i) {
      if (!c.surfaces[i]) continue;
      g_frame_log_targets += fmt::format("{}{}={}", g_frame_log_targets.empty() ? "" : "; ",
                                         i < 4 ? fmt::format("rt{}", i) : std::string("ds"),
                                         FrameLogSurface(Tiled(c.surfaces[i]), targets[i]));
    }
    if (steady) g_frame_log_targets += " steady";
    // UFC3MONS diagnostic: the draw's inline vertices (big-endian floats), logged before its draw line.
    if (c.copy_count == 1) {
      uint32_t count = g_registers->values[rex::graphics::XE_GPU_REG_VGT_DRAW_INITIATOR] >> 16;
      const Command::Copy& copy = c.copies[0];
      uint32_t stride = count ? copy.size / count : 0;
      if (count && count <= 8 && stride >= 8 && stride <= 64) {
        std::string text;
        const uint8_t* data = c.data.data() + copy.offset;
        for (uint32_t v = 0; v < count; ++v) {
          text += v ? " |" : "";
          for (uint32_t w = 0; w < stride / 4; ++w) {
            uint32_t word;
            std::memcpy(&word, data + size_t(v) * stride + w * 4, 4);
            word = rex::byte_swap(word);
            float f;
            std::memcpy(&f, &word, 4);
            text += fmt::format(" {:g}", f);
          }
        }
        REXLOG_INFO("[nxr-frame] vertices stride {}:{}", stride, text);
      }
    }
  }
  if (c.programs[1] && !REXCVAR_GET(native_x_renderer_skip_ps).empty() &&
      REXCVAR_GET(native_x_renderer_skip_ps).find(fmt::format("{:016x}", c.programs[1]->hash)) != std::string::npos) {
    return;
  }
  g_draw->Draw(c.programs[0] ? *c.programs[0] : StateTracker::kNoProgram,
               c.programs[1] ? *c.programs[1] : StateTracker::kNoProgram, std::span(copies.data(), c.copy_count),
               targets, g_tiling);
  // UFC3MONS feedback rule: a draw whose pixel shader point-samples the newest resolve of its own color surface runs a
  // simulation on a grid of guest texels (UFC 3's blood on the floor and on the fighters: the previous map read with
  // point filtering, moved by a flow texture). Point filtering snaps the moves below half a texel at the console's
  // size; at a higher render scale they become real moves and the blood slides away. Such a surface is kept at scale 1
  // from the next draw on (its resolves too), whatever its size (no 320-pixel threshold, unlike the 1.9 workaround U4).
  if (g_scale.x > 1.0f || g_scale.y > 1.0f) {
    for (uint32_t i = 0; i < 4; ++i) {
      GuestSurface surface = Tiled(c.surfaces[i]);
      if (!surface || surface.depth || !targets[i] || targets[i]->native) continue;
      // Screen-space passes (the output size or a whole fraction of it) read copies of the scene, often point-sampled:
      // they follow the render scale.
      if ((surface.width == g_profile->output_width && surface.height == g_profile->output_height) ||
          IsScreenFraction(surface)) {
        continue;
      }
      for (uint32_t address : g_draw->point_sampled()) {
        const ResolvedTexture* resolved = g_resolved.FindNewest(address);
        if (resolved && resolved->source_format == surface.format() + 1 && resolved->source_edram == surface.edram_base() &&
            resolved->source_pitch == surface.pitch() && g_targets.MarkFeedback(surface)) {
          REXLOG_INFO("[native_x_renderer] feedback surface: the {}x{} color surface at EDRAM base {} (pitch {}, format {}) "
                      "point-samples its own resolve {:#x}: kept at scale 1 from now on",
                      surface.width, surface.height, surface.edram_base(), surface.pitch(), surface.format(), address);
        }
      }
    }
  }
  if (g_frame_log && targets[0] && !REXCVAR_GET(native_x_renderer_dump_after_ps).empty() && c.programs[1]) {
    // UFC3MONS diagnostic: the color target right after draws of the listed pixel shaders (hex hashes, commas).
    const std::string& list = REXCVAR_GET(native_x_renderer_dump_after_ps);
    const bool all = list == "*";  // every draw into the game's output-size target, saved at a quarter size
    if ((all ? targets[0]->guest_width == g_profile->output_width && targets[0]->guest_height == g_profile->output_height
             : list.find(fmt::format("{:016x}", c.programs[1]->hash)) != std::string::npos) &&
        !REXCVAR_GET(native_x_renderer_dump_resolves).empty()) {
      static uint32_t index = 0;
      std::string path = fmt::format("{}/after-f{:06d}-{:04d}-ps{:016x}.ppm",
                                     REXCVAR_GET(native_x_renderer_dump_resolves), g_frames_presented, index++,
                                     c.programs[1]->hash);
      g_dump_step = all ? 4 : 1;
      if (all && !REXCVAR_GET(native_x_renderer_dump_crop).empty()) {
        g_dump_step = 1;
        std::sscanf(REXCVAR_GET(native_x_renderer_dump_crop).c_str(), "%u,%u,%u,%u", &g_dump_crop[0], &g_dump_crop[1],
                    &g_dump_crop[2], &g_dump_crop[3]);
      }
      DumpTexture(targets[0]->texture, 0, 0, path, false);
      g_draw->TargetsChanged();  // the copy unbound the depth: the next draws drew over nearer ones
      g_dump_step = 1;
      g_dump_crop[2] = g_dump_crop[3] = 0;
    }
  }
  // D113: which depth resolve's words the draw read, for a depth target at a color target's EDRAM.
  uint32_t packed = g_draw->TakePackedRead();
  const ResolvedTexture* words = packed ? g_resolved.FindNewest(packed) : nullptr;
  for (uint32_t i = 0; i < 4; ++i) {
    if (!targets[i]) continue;
    targets[i]->words_from = words ? packed : 0;
    targets[i]->words_from_resolve = words ? words->last_resolve : 0;
  }
  // D124: a draw of the 2D layer after the view, its inline vertices' positions (big-endian floats, x and y first) for
  // frame generation's motion; its kind: its shaders, vertex count, stride and primitive type.
  if (g_frame_generation && !g_present_with_swaps && g_profile->overlay_motion && g_view_ended && c.copy_count == 1 &&
      c.programs[0]) {
    uint32_t initiator = g_registers->values[rex::graphics::XE_GPU_REG_VGT_DRAW_INITIATOR];
    uint32_t primitive = initiator & 0x3F, count = initiator >> 16;
    const Command::Copy& copy = c.copies[0];
    uint32_t stride = count ? copy.size / count : 0;
    if (stride >= 8) {
      g_overlay_positions.resize(size_t(count) * 2);
      const uint8_t* data = c.data.data() + copy.offset;
      for (uint32_t i = 0; i < count * 2; ++i) {
        uint32_t word;
        std::memcpy(&word, data + size_t(i / 2) * stride + (i & 1) * 4, 4);
        word = rex::byte_swap(word);
        std::memcpy(&g_overlay_positions[i], &word, 4);
      }
      struct {
        uint64_t vertex_shader, pixel_shader;
        uint32_t count, stride, primitive, unused;
      } kind{c.programs[0]->hash, c.programs[1] ? c.programs[1]->hash : 0, count, stride, primitive, 0};
      g_overlay_motion.Add(XXH3_64bits(&kind, sizeof(kind)), c.programs[0]->hash, primitive, g_overlay_positions.data(),
                           count);
    }
  }
  if (g_auto_views && g_draw->TakeSceneStarted()) {  // D119: this draw started the main 3D view
    g_scene_view = scene = true;
    g_scene_color = g_scene_depth = nullptr;
  }
  if (scene && targets[0] && targets[0]->guest_width == g_profile->output_width &&
      targets[0]->guest_height == g_profile->output_height) {
    g_scene_color = targets[0];
    g_scene_color_surface = Tiled(c.surfaces[0]);
    if (targets[4]) g_scene_depth = targets[4];
  }
}

// ClearF(dev, flags, rect, color*, Z (f1), stencil): bits 0-3 clear RT0-3, 0x10 depth, 0x20 stencil. The
// targets are the ones bound when ClearF ran, and the color what it pointed to then.
// A rectangle of guest pixels on a host target at its scale (the render scale, D37; the reduced one in an upscaled
// view, D49).
Blitter::Rect HostRect(const RenderScale& scale, const Blitter::Rect& r) {
  int32_t x0 = scale.HostX(r.x), y0 = scale.HostY(r.y);
  return Blitter::Rect{x0, y0, uint32_t(scale.HostX(int64_t(r.x) + r.width) - x0),
                       uint32_t(scale.HostY(int64_t(r.y) + r.height) - y0)};
}

// `r` (guest pixels) within the target, and whether it covers it whole.
bool ClipToTarget(const HostTarget& target, Blitter::Rect& r) {
  int32_t x1 = std::clamp(r.x, 0, int32_t(target.guest_width));
  int32_t y1 = std::clamp(r.y, 0, int32_t(target.guest_height));
  int32_t x2 = std::clamp(int32_t(int64_t(r.x) + r.width), x1, int32_t(target.guest_width));
  int32_t y2 = std::clamp(int32_t(int64_t(r.y) + r.height), y1, int32_t(target.guest_height));
  r = {x1, y1, uint32_t(x2 - x1), uint32_t(y2 - y1)};
  return x1 == 0 && y1 == 0 && r.width == target.guest_width && r.height == target.guest_height;
}

// Clears a color target's rectangle (guest pixels, within it): the whole target through DiligentCore, a part of it
// filled by the blitter (D80).
void ClearColorRect(HostTarget* target, Blitter::Rect r, const float color[4]) {
  auto* context = g_device->context();
  if (ClipToTarget(*target, r)) {
    context->SetRenderTargets(1, &target->view, nullptr, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    gpu_passes::Pass(context, "clear", target->view);
    context->ClearRenderTarget(target->view, color, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  } else if (r.width && r.height) {
    g_blit.FillColor(context, target->view, HostRect(target->scale, r), color);
  }
  target->written = target->cleared = ++g_target_writes;
  if (g_draw) g_draw->TargetsChanged();
}

// The same for a depth-stencil target's depth and/or stencil.
void ClearDepthStencilRect(HostTarget* target, Blitter::Rect r, bool depth, float z, bool stencil, uint8_t s) {
  auto* context = g_device->context();
  if (ClipToTarget(*target, r)) {
    CLEAR_DEPTH_STENCIL_FLAGS clear_flags = CLEAR_DEPTH_FLAG_NONE;
    if (depth) clear_flags |= CLEAR_DEPTH_FLAG;
    if (stencil) clear_flags |= CLEAR_STENCIL_FLAG;
    context->SetRenderTargets(0, nullptr, target->view, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    gpu_passes::Pass(context, "clear", target->view);
    context->ClearDepthStencil(target->view, clear_flags, z, s, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  } else if (r.width && r.height) {
    g_blit.FillDepthStencil(context, target->view, HostRect(target->scale, r), depth, z, stencil, s);
  }
  target->written = target->cleared = ++g_target_writes;
  if (g_draw) g_draw->TargetsChanged();
}

void ExecuteClear(const Command& c) {
  RendererTime time;
  if (SkipCommand(c)) return;
  uint32_t flags = c.r[1], stencil = c.r[5];
  if (g_frame_log) {
    REXLOG_INFO("[nxr-frame] clear flags {:#x} rect {} color {} {} {} {} | rt0={} ds={}", flags,
                c.has_rect ? fmt::format("{} {} {} {}", c.rect[0], c.rect[1], c.rect[2], c.rect[3]) : "-",
                c.color[0], c.color[1], c.color[2], c.color[3], FrameLogSurface(Tiled(c.surfaces[0]), nullptr),
                FrameLogSurface(Tiled(c.surfaces[4]), nullptr));
  }
  // A rectangle (x1, y1, x2, y2): a target it covers is cleared whole (D78; Kameo clears its scene with the
  // target's own rectangle), a part of one is filled (D80).
  auto rect = [&](const HostTarget* target) {
    if (!c.has_rect) return Blitter::Rect{0, 0, target->guest_width, target->guest_height};
    return Blitter::Rect{c.rect[0], c.rect[1], uint32_t(std::max(0, c.rect[2] - c.rect[0])),
                         uint32_t(std::max(0, c.rect[3] - c.rect[1]))};
  };
  for (uint32_t i = 0; i < 4; ++i) {
    if (!(flags & (1u << i))) continue;
    HostTarget* target = TargetFor(Tiled(c.surfaces[i]));
    if (!target || !c.has_color) continue;
    ClearColorRect(target, rect(target), c.color.data());
  }
  if (flags & 0x30) {
    Binding binding = BindingOf(c) == Binding::kDepthOnly ? Binding::kDepthOnly : Binding::kUnknown;
    HostTarget* target = TargetFor(Tiled(c.surfaces[4]), binding, SmallColor(c));
    if (target) {
      ClearDepthStencilRect(target, rect(target), (flags & 0x10) != 0, float(c.f1), (flags & 0x20) != 0,
                            uint8_t(stencil));
      {  // D149/D150: its twins
        MirrorDepthClear(Tiled(c.surfaces[4]), rect(target), (flags & 0x10) != 0, float(c.f1), (flags & 0x20) != 0,
                         uint8_t(stencil));
      }
    }
  }
  ++g_stats.clears;
}

// The bytes a resolve destination covers in guest memory from its address: the base level, every slice or face,
// laid out as its fetch constant says (dword 0 the pitch and tiling, dword 5 the packed mips). Resolves write
// level 0 only (below).
uint32_t ResolveGuestBytes(uint32_t fetch0, uint32_t fetch5, uint32_t format, uint32_t width, uint32_t height,
                           uint32_t slices, bool cube) {
  namespace rg = rex::graphics;
  rg::texture_util::TextureGuestLayout layout = rg::texture_util::GetGuestTextureLayout(
      cube ? rg::xenos::DataDimension::kCube : rg::xenos::DataDimension::k2DOrStacked, (fetch0 >> 22) & 0x1FF, width,
      height, cube ? 6 : slices, (fetch0 >> 31) != 0, rg::xenos::TextureFormat(format), ((fetch5 >> 11) & 1) != 0,
      true, 0);
  return layout.base.level_data_extent_bytes;
}

// The clears a resolve does after its copy (D80), over the rectangle it copied (guest pixels of the source):
// 0x100 its color source with the call's color, 0x200 the depth-stencil surface with Z (f1) and RB_DEPTH_CLEAR's
// stencil, as the EDRAM copy does them (the SDK's resolve: the color one only when the source is a color target).
void ResolveClears(const Command& c, HostTarget* source, const Blitter::Rect& copied) {
  uint32_t flags = c.r[1];
  if ((flags & 0x100) && c.has_color && source && !source->depth && (flags & 7) < 4) {
    ClearColorRect(source, copied, c.color.data());
    // UFC3MONS: the same EDRAM through surfaces of other formats is cleared too, as on the console (UFC 3's fighter
    // select clears a 512x512 k_8_8_8_8 target this way and draws the fighter into a 2_10_10_10 one at the same base).
    g_targets.ForEachColorAlias(c.surfaces[0], source, [&](HostTarget* alias) {  // the resolve keeps its source in surfaces[0]
      ClearColorRect(alias, copied, c.color.data());
    });
  }
  if (flags & 0x200) {
    HostTarget* depth = (flags & 7) == 4 ? source : TargetFor(Tiled(c.surfaces[4]), Binding::kUnknown, SmallColor(c));
    if (depth && depth->depth) {
      ClearDepthStencilRect(depth, copied, true, float(c.f1), true, uint8_t(c.clear_stencil));
      {  // D149/D150: its twins
        MirrorDepthClear(Tiled((flags & 7) == 4 ? c.surfaces[0] : c.surfaces[4]), copied, true, float(c.f1), true,
                         uint8_t(c.clear_stencil));
      }
    }
  }
}

// Resolve(dev, flags, srcRect*, destTexture, destPoint*, level, slice, clearColor*, Z (f1), stencil, ...).
// flags: 0-3 = RT0-3, 4 = depth; 0x10-0x80 = one sample (fragment 0-3) instead of the average; 0x100, 0x200:
// clear the color, the depth and stencil afterwards (ResolveClears).
void UpscaleScene();
bool DumpTexture(ITexture* texture, uint32_t slice, uint32_t level, const std::string& path, bool swap_red_blue);

// UFC3MONS: why a resolve was skipped, logged the first times per reason (with the surface and destination).
void LogSkippedResolve(const char* reason, const Command& c, const GuestSurface& surface) {
  static std::unordered_map<std::string, uint32_t> counts;
  uint32_t& n = counts[std::string(reason) + std::to_string(c.caller)];
  if (n++ >= 2) return;
  REXLOG_WARN("[native_x_renderer] resolve skipped ({}): flags {:#x} caller {:#x} surface {}x{} format {} depth {} "
              "samples {} base {}; destination fetch {:08x} {:08x} {:08x}, level {}, source rect {}", reason, c.r[1],
              c.caller, surface.width, surface.height, surface.format(), surface.depth, surface.samples(),
              surface.edram_base(), c.fetch[0], c.fetch[1], c.fetch[2], c.r[5], c.has_source_rect);
}

// UFC3MONS: the resolve write-back. The rectangle `guest` (guest pixels of the destination, level 0, slice 0) of
// `target`, as the copy left it on the host, read back and stored into guest memory as the EDRAM copy writes it:
// the destination's format and endianness from RB_COPY_DEST_INFO, tiled or linear as the fetch constant says. Through
// the physical view, which the page watches do not protect. Synchronous: the command processor's signal gate waits
// for this command, so the game sees the data no later than the fence after the resolve, as with
// readback_resolve=full on the Xenos path.
struct ReadbackStats {
  uint64_t resolves = 0, bytes = 0, skipped = 0;
  double ms = 0, wait_ms = 0;
} g_readback;

uint16_t PackRgba8To16(const uint8_t* t, uint32_t format) {
  namespace xenos = rex::graphics::xenos;
  switch (xenos::TextureFormat(format)) {
    case xenos::TextureFormat::k_4_4_4_4:
      return uint16_t((t[0] >> 4) | ((t[1] >> 4) << 4) | ((t[2] >> 4) << 8) | ((t[3] >> 4) << 12));
    case xenos::TextureFormat::k_5_6_5:
      return uint16_t((t[0] >> 3) | ((t[1] >> 2) << 5) | ((t[2] >> 3) << 11));
    default:  // k_1_5_5_5
      return uint16_t((t[0] >> 3) | ((t[1] >> 3) << 5) | ((t[2] >> 3) << 10) | ((t[3] >> 7) << 15));
  }
}

void WriteBackResolve(const Command& c, ResolvedTexture* target, uint32_t slice, Blitter::Rect guest) {
  namespace xenos = rex::graphics::xenos;
  GuestMemory* memory = g_resolved.memory();
  if (!memory || !target->texture || target->cube || slice || !guest.width || !guest.height) {
    ++g_readback.skipped;
    return;
  }
  uint32_t format = target->guest_format;
  uint32_t texel_bytes = 0;  // guest bytes per texel
  bool pack16 = false;
  switch (xenos::TextureFormat(format)) {
    case xenos::TextureFormat::k_8:
      texel_bytes = 1;
      break;
    case xenos::TextureFormat::k_8_8:
    case xenos::TextureFormat::k_16:
    case xenos::TextureFormat::k_16_FLOAT:
      texel_bytes = 2;
      break;
    case xenos::TextureFormat::k_4_4_4_4:
    case xenos::TextureFormat::k_5_6_5:
    case xenos::TextureFormat::k_1_5_5_5:
      texel_bytes = 2;
      pack16 = true;
      break;
    case xenos::TextureFormat::k_8_8_8_8:
    case xenos::TextureFormat::k_2_10_10_10:
    case xenos::TextureFormat::k_16_16:
    case xenos::TextureFormat::k_16_16_FLOAT:
    case xenos::TextureFormat::k_32_FLOAT:
      texel_bytes = 4;
      break;
    case xenos::TextureFormat::k_16_16_16_16:
    case xenos::TextureFormat::k_16_16_16_16_FLOAT:
    case xenos::TextureFormat::k_32_32_FLOAT:
      texel_bytes = 8;
      break;
    case xenos::TextureFormat::k_32_32_32_32_FLOAT:
      texel_bytes = 16;
      break;
    default:
      break;
  }
  const TEXTURE_FORMAT host_format = target->format;
  const uint32_t host_bytes = pack16 ? 4 : texel_bytes;
  if (!texel_bytes || (pack16 && host_format != TEX_FORMAT_RGBA8_UNORM)) {
    static std::unordered_map<uint32_t, bool> logged;
    if (!logged[format]) {
      logged[format] = true;
      REXLOG_WARN("[native_x_renderer] resolve write-back: texture format {} not supported", format);
    }
    ++g_readback.skipped;
    return;
  }
  auto start = std::chrono::steady_clock::now();
  IRenderDevice* device = g_device->device();
  IDeviceContext* context = g_device->context();
  // The host texels of the rectangle at scale 1: copied directly, or through a box-filtered draw first.
  static RefCntAutoPtr<ITexture> staging, scratch;
  auto fit = [&](RefCntAutoPtr<ITexture>& t, USAGE usage, Diligent::BIND_FLAGS bind, CPU_ACCESS_FLAGS cpu, const char* name) {
    if (t && t->GetDesc().Width >= guest.width && t->GetDesc().Height >= guest.height &&
        t->GetDesc().Format == host_format) {
      return;
    }
    uint32_t width = std::max<uint32_t>(guest.width, t ? t->GetDesc().Width : 64);
    uint32_t height = std::max<uint32_t>(guest.height, t ? t->GetDesc().Height : 64);
    t.Release();
    TextureDesc d;
    d.Name = name;
    d.Type = RESOURCE_DIM_TEX_2D;
    d.Width = width;
    d.Height = height;
    d.Format = host_format;
    d.Usage = usage;
    d.BindFlags = bind;
    d.CPUAccessFlags = cpu;
    device->CreateTexture(d, nullptr, &t);
  };
  fit(staging, USAGE_STAGING, BIND_NONE, CPU_ACCESS_READ, "NativeXRenderer resolve write-back");
  if (!staging) {
    ++g_readback.skipped;
    return;
  }
  CopyTextureAttribs copy;
  Box box;
  bool unscaled = target->width == target->guest_width && target->height == target->guest_height;
  if (unscaled) {
    copy.pSrcTexture = target->texture;
    copy.SrcSlice = slice;
    box = Box{uint32_t(guest.x), uint32_t(guest.x) + guest.width, uint32_t(guest.y), uint32_t(guest.y) + guest.height};
  } else {
    fit(scratch, USAGE_DEFAULT, BIND_RENDER_TARGET | BIND_SHADER_RESOURCE, CPU_ACCESS_NONE,
        "NativeXRenderer resolve write-back scratch");
    if (!scratch || !target->srv) {
      ++g_readback.skipped;
      return;
    }
    Blitter::Rect to{0, 0, guest.width, guest.height};
    g_blit.Copy(context, target->srv, Blitter::Source::kColorBox, HostRect(target->scale, guest),
                scratch->GetDefaultView(TEXTURE_VIEW_RENDER_TARGET), to);
    copy.pSrcTexture = scratch;
    box = Box{0, guest.width, 0, guest.height};
  }
  copy.pSrcBox = &box;
  copy.SrcTextureTransitionMode = RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
  copy.pDstTexture = staging;
  copy.DstTextureTransitionMode = RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
  context->CopyTexture(copy);
  context->WaitForIdle();
  const auto waited = std::chrono::steady_clock::now();
  g_readback.wait_ms += std::chrono::duration<double, std::milli>(waited - start).count();
  MappedTextureSubresource mapped;
  context->MapTextureSubresource(staging, 0, 0, MAP_READ, MAP_FLAG_DO_NOT_WAIT, nullptr, mapped);
  if (!mapped.pData) {
    ++g_readback.skipped;
    return;
  }
  // The destination, from its fetch constant: dword 0 the pitch (32-texel units) and tiling, dword 1 the base.
  uint32_t fetch0 = c.fetch[0];
  bool tiled = (fetch0 >> 31) != 0;
  uint32_t pitch = ((fetch0 >> 22) & 0x1FF) * 32;
  if (!pitch) pitch = (target->guest_width + 31) & ~31u;
  uint32_t base = GpuAddress(c.fetch[1] & 0xFFFFF000u);
  uint32_t endian = c.dest_info & 7;
  // D144: row by row, in 16-byte runs, split across threads (was texel by texel: about 7 ms per 1280x720 resolve).
  nxr_resolve_store::Layout layout;
  layout.guest = memory->memory().TranslatePhysical<uint8_t*>(0);
  layout.base = base;
  layout.pitch = pitch;
  layout.tiled = tiled;
  layout.texel_bytes = texel_bytes;
  layout.endian = endian;
  layout.pack16 = pack16 ? PackRgba8To16 : nullptr;
  layout.format = format;
  nxr_resolve_store::Store(layout, guest.x, guest.y, guest.width, guest.height,
                           static_cast<const uint8_t*>(mapped.pData), size_t(mapped.Stride), host_bytes);
  context->UnmapTextureSubresource(staging, 0, 0);
  ++g_readback.resolves;
  g_readback.bytes += uint64_t(guest.width) * guest.height * texel_bytes;
  g_readback.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

// UFC3MONS: the half-pixel offset's gap at a render scale above 1, as the SDK's resolves fill it
// (resolve_resolution_scale_fill_half_pixel_offset, on by default; the Legacy renderer has it). With Direct3D 9's
// pixel centers the game's full-surface quads start half a guest pixel in: at scale 1 the first pixel's center is
// covered, but at a higher scale the host pixels whose centers lie in that first half pixel are not drawn, and keep
// what the target held (black: UFC 3's per-frame lighting cube 0x12FC6000 had its first row of every face, and
// its first column, black at 2x, and the skin's diffuse light, linearly filtered near those face edges, came out
// dark: red dots and lines of 1 px over the skin's triangle edges, 2x only). As there, the left columns and top rows
// of the copied rectangle take the first surely covered host pixel's column / row.
void FillHalfPixelOffsetGap(HostTarget* source, Blitter::Source kind, const Blitter::Rect& from,
                            Diligent::ITextureView* target_view, const Blitter::Rect& to,
                            const Blitter::Options& options, bool scaled) {
  if (scaled || !REXCVAR_GET(half_pixel_offset) || !REXCVAR_GET(resolve_resolution_scale_fill_half_pixel_offset)) {
    return;
  }
  if (kind != Blitter::Source::kColor && kind != Blitter::Source::kDepth) return;
  // PA_SU_VTX_CNTL bit 0: pix_center, 0 = Direct3D 9's (kD3DZero).
  if (g_registers->values[rex::graphics::XE_GPU_REG_PA_SU_VTX_CNTL] & 1) return;
  // Host pixels k with centers (k + 0.5) / scale before the first guest pixel's center 0.5: k < (scale - 1) / 2.
  auto gap = [](float scale) { return scale > 1.0f ? uint32_t(std::ceil((double(scale) - 1.0) * 0.5)) : 0u; };
  uint32_t gx = std::min(gap(source->scale.x), from.width > 1 ? from.width - 1 : 0u);
  uint32_t gy = std::min(gap(source->scale.y), from.height > 1 ? from.height - 1 : 0u);
  if (!gx && !gy) return;
  auto copy = [&](int32_t sx, int32_t sy, uint32_t w, uint32_t h, int32_t dx, int32_t dy) {
    if (!w || !h) return;
    Blitter::Rect s{sx, sy, w, h}, d{dx, dy, w, h};
    g_blit.Copy(g_device->context(), source->srv, kind, s, target_view, d, options);
  };
  for (uint32_t i = 0; i < gx; ++i) {  // left columns, below the top gap
    copy(from.x + int32_t(gx), from.y + int32_t(gy), 1, from.height - gy, to.x + int32_t(i), to.y + int32_t(gy));
  }
  for (uint32_t j = 0; j < gy; ++j) {  // top rows, right of the left gap
    copy(from.x + int32_t(gx), from.y + int32_t(gy), from.width - gx, 1, to.x + int32_t(gx), to.y + int32_t(j));
  }
  for (uint32_t j = 0; j < gy; ++j) {  // the corner
    for (uint32_t i = 0; i < gx; ++i) {
      copy(from.x + int32_t(gx), from.y + int32_t(gy), 1, 1, to.x + int32_t(i), to.y + int32_t(j));
    }
  }
}

void ExecuteResolve(const Command& c) {
  RendererTime time;
  if (SkipCommand(c)) return;
  uint32_t flags = c.r[1], level = c.r[5], slice = c.r[6];
  GuestSurface surface = Tiled(c.surfaces[0]);
  // D119: the profile's upscale point, the copy of the finished 3D scene of the output size: DLSS or FSR 3.1 on the
  // view first, so that the copy takes their image. No view again until the next Present. Before the copy's source is
  // chosen: with reduced targets (D121) it is then the upscaled image's, at the render scale.
  if (g_auto_views && g_scene_view && c.caller == g_profile->upscale_resolve_caller &&
      (!g_profile->scene_resolve_flags || flags == g_profile->scene_resolve_flags) && surface && !surface.depth &&
      surface.width == g_profile->output_width && surface.height == g_profile->output_height) {
    UpscaleScene();
    g_hudless_open = g_frame_generation;
    g_auto_view_done = true;
    g_auto_reduced = false;
  }
  HostTarget* source = TargetFor(surface);
  if (g_frame_log) {
    REXLOG_INFO("[nxr-frame] resolve flags {:#x} caller {:#x} from {} rect {} -> fetch {:08x} {:08x} {:08x} {:08x} "
                "{:08x} {:08x} level {} slice {} point {} dest_info {:#x}",
                flags, c.caller, FrameLogSurface(surface, source),
                c.has_source_rect ? fmt::format("{} {} {} {}", c.source_rect[0], c.source_rect[1], c.source_rect[2],
                                                c.source_rect[3])
                                  : "-",
                c.fetch[0], c.fetch[1], c.fetch[2], c.fetch[3], c.fetch[4], c.fetch[5], level, slice,
                c.has_dest_point ? fmt::format("{} {}", c.dest_point[0], c.dest_point[1]) : "-", c.dest_info);
  }
  // The rectangle the copy reads, then narrowed to what it copied: the clears' rectangle, which they get however
  // the copy goes.
  Blitter::Rect copied{0, 0, surface.width, surface.height};
  if (c.has_source_rect) {
    copied = {c.source_rect[0], c.source_rect[1], uint32_t(std::max(0, c.source_rect[2] - c.source_rect[0])),
              uint32_t(std::max(0, c.source_rect[3] - c.source_rect[1]))};
  }
  struct Clears {
    const Command& c;
    HostTarget*& source;  // the target read, which a multisampled surface's alias can replace (D95)
    const Blitter::Rect& copied;
    ~Clears() {
      if (c.r[1] & 0x300) ResolveClears(c, source, copied);
    }
  } clears{c, source, copied};
  if (!source || !c.has_texture || level > 15) {
    LogSkippedResolve(!source ? "no source target" : !c.has_texture ? "no destination texture" : "mip level", c,
                      surface);
    ++g_stats.skipped_resolves;
    return;
  }
  if (surface.depth) CarryColorIntoDepth(surface, source);
  // The destination texture's fetch constant: dword 1 base and format, dword 2 size, dword 5 the dimension. The
  // header holds the CPU address; draws sample the GPU address the device puts in the fetch constant.
  uint32_t fetch1 = c.fetch[1], fetch2 = c.fetch[2];
  uint32_t dimension = (c.fetch[5] >> 9) & 3;
  // A cube's faces are the slices of a host cube texture, `slice` the face (D51); its size is encoded as a
  // 2D texture's, with a stack depth of 6.
  bool cube = dimension == uint32_t(rex::graphics::xenos::DataDimension::kCube);
  if (dimension != uint32_t(rex::graphics::xenos::DataDimension::k2DOrStacked) && !cube) {
    // 1D and 3D destinations: not yet (a 3D texture's size is encoded differently, and it would need a host
    // texture of its dimension).
    static bool logged = false;
    if (!logged) {
      logged = true;
      REXLOG_WARN("[native_x_renderer] resolve to a texture of dimension {}: not supported yet", dimension);
    }
    LogSkippedResolve("1D or 3D destination", c, surface);
    ++g_stats.skipped_resolves;
    return;
  }
  uint32_t address = GpuAddress(fetch1 & 0xFFFFF000u), format = fetch1 & 0x3F;
  uint32_t width = (fetch2 & 0x1FFF) + 1, height = ((fetch2 >> 13) & 0x1FFF) + 1, slices = (fetch2 >> 26) + 1;
  // From a shadow map, into a texture at its scale (D92); through a native reduced copy of the screen, into one at
  // scale 1 (D127), whatever target the copy then reads (a larger one, through an aliased MSAA surface: D95).
  ResolvedTexture* target =
      g_resolved.GetOrCreate(address, format, width, height, slices, cube, source->shadow, source->native,
                             std::max(level, (c.fetch[4] >> 6) & 0xF) + 1);
  ITextureView* target_view = target ? target->SliceView(slice, level) : nullptr;
  if (target && !surface.depth) {  // UFC3MONS: the feedback rule's record of the resolve's source surface
    target->source_edram = surface.edram_base();
    target->source_pitch = surface.pitch();
    target->source_format = surface.format() + 1;
  }
  // UFC3MONS: where a level above 0 lies in guest memory (the mip address plus the level's offset), for fetches of
  // that level as a texture of its own (UFC 3's created-fighter compressor). Levels in the packed mip tail: not.
  if (target_view && level > 0 && !cube) {
    const uint32_t mip_page = c.fetch[5] >> 12, max_level = (c.fetch[4] >> 6) & 0xF;
    const bool packed = (c.fetch[5] >> 11) & 1, tiled = (c.fetch[0] >> 31) & 1;
    if (mip_page && level <= max_level) {
      rex::graphics::texture_util::TextureGuestLayout layout = rex::graphics::texture_util::GetGuestTextureLayout(
          rex::graphics::xenos::DataDimension::k2DOrStacked, (c.fetch[0] >> 22) & 0x1FF, width, height, slices, tiled,
          rex::graphics::xenos::TextureFormat(format), packed, true, max_level);
      if (level < layout.packed_level) {
        g_resolved.NoteLevel(target, level, GpuAddress(mip_page << 12) + layout.mip_offsets_bytes[level]);
      }
    }
  }
  // UFC3MONS: the level's size, in guest and host pixels.
  const uint32_t level_guest_width = target ? std::max(1u, target->guest_width >> level) : 0;
  const uint32_t level_guest_height = target ? std::max(1u, target->guest_height >> level) : 0;
  const uint32_t level_width = target ? std::max(1u, target->width >> level) : 0;
  const uint32_t level_height = target ? std::max(1u, target->height >> level) : 0;
  if (!target_view) {
    LogSkippedResolve("no destination view", c, surface);
    ++g_stats.skipped_resolves;
    return;
  }

  Blitter::Rect from{0, 0, surface.width, surface.height};
  if (c.has_source_rect) {
    int32_t x1 = c.source_rect[0], y1 = c.source_rect[1], x2 = c.source_rect[2], y2 = c.source_rect[3];
    from = {x1, y1, uint32_t(std::max(0, x2 - x1)), uint32_t(std::max(0, y2 - y1))};
  }
  Blitter::Rect to{0, 0, from.width, from.height};
  if (c.has_dest_point) {
    to.x = c.dest_point[0];
    to.y = c.dest_point[1];
  }
  // Clip both textures in guest pixels without changing the source-to-destination offset.
  // The CAF atlas resolves overlap two bands: the second pass starts above its source surface.
  auto clip_axis = [](int32_t& source_origin, int32_t& dest_origin, uint32_t length,
                      uint32_t source_size, uint32_t dest_size) -> uint32_t {
    const int64_t skip = std::max({int64_t{0}, -int64_t(source_origin), -int64_t(dest_origin)});
    const int64_t start = source_origin + skip;
    const int64_t dest_start = dest_origin + skip;
    if (skip >= length || start >= source_size || dest_start >= dest_size) return 0;
    source_origin = int32_t(start);
    dest_origin = int32_t(dest_start);
    return uint32_t(std::min({int64_t(length) - skip, source_size - start, dest_size - dest_start}));
  };
  from.width = clip_axis(from.x, to.x, from.width, source->guest_width, level_guest_width);
  from.height = clip_axis(from.y, to.y, from.height, source->guest_height, level_guest_height);
  to.width = from.width;
  to.height = from.height;
  copied = from;
  const Blitter::Rect guest_to = to;  // UFC3MONS: the write-back's rectangle, in guest pixels
  // A multisampled color surface whose EDRAM was last written through a single-sampled one (D95): the copy reads
  // that target, its pixels averaged by the filtered copy at half the size (2x2 for 4x MSAA, 1x2 for 2x) as the
  // resolve averages the samples, and the resolve's clears go there too. A depth surface likewise (D112), with one
  // pixel of each block taken (the nearest copy), not the average, whichever sample the resolve asked for.
  uint32_t samples_x = 1, samples_y = 1;
  HostTarget* alias = g_targets.FindMsaaAlias(surface, samples_x, samples_y);
  bool aliased = alias && alias != source && alias->written > source->written;
  if (aliased) {
    Blitter::Rect a{from.x * int32_t(samples_x), from.y * int32_t(samples_y), from.width * samples_x,
                    from.height * samples_y};
    ClipToTarget(*alias, a);
    static bool logged[2] = {};
    if (!logged[surface.depth]) {
      logged[surface.depth] = true;
      REXLOG_INFO("[native_x_renderer] a {} resolve through a {}x{} surface with {}x MSAA reads the {}x{} target "
                  "drawn at the same EDRAM (base {}): {} ({})",
                  surface.depth ? "depth" : "color", surface.width, surface.height, surface.samples(),
                  alias->guest_width, alias->guest_height, surface.edram_base(),
                  surface.depth ? "one sample of each pixel" : "its samples averaged", surface.depth ? "D112" : "D95");
    }
    if (!surface.depth && ((flags >> 4) & 0xF) != 0) {
      static bool logged_fragment = false;
      if (!logged_fragment) {
        logged_fragment = true;
        REXLOG_WARN("[native_x_renderer] a resolve of one sample through an aliased MSAA surface: averaged instead");
      }
    }
    source = alias;
    copied = from = a;
  }
  // Then on the host: the source at its scale (the render scale, D37; the reduced one in an upscaled view,
  // D49; a shadow map's, D92; 1 for a native one, D127), the destination at its own (the render scale, the shadow
  // maps', or 1). At one scale, with a fractional scale the two rectangles' rounded sizes can differ by a pixel: the
  // copy takes the smaller. From a reduced target, an aliased one, or into a texture at another scale, the copy
  // scales: color filtered, each destination texel the average of the source texels it covers (D127: from the render
  // scale into a native texture through an aliased surface, 2 x the render scale across), depth nearest.
  // D158: resolving a sub-width uniform portrait target (e.g. UFC 3's 480x720 select-screen fighter) from a
  // wide/tall non-uniform 16:9 render target copies 1:1 from the centered 16:9 box so fighters keep exact proportions.
  const bool box_resolve = source->scale.x != source->scale.y && target->scale.x == target->scale.y &&
                           !source->depth && target->guest_height == g_profile->output_height &&
                           target->guest_width < g_profile->output_width;
  if (box_resolve) {
    if (g_draw) g_draw->PortraitResolved();
    const float u = std::min(source->scale.x, source->scale.y);
    const int32_t ox = int32_t(std::floor(double(source->guest_width) * (source->scale.x - u) * 0.5 + 0.5));
    const int32_t oy = int32_t(std::floor(double(source->guest_height) * (source->scale.y - u) * 0.5 + 0.5));
    RenderScale uniform_scale{u, u};
    from = HostRect(uniform_scale, from);
    from.x += ox;
    from.y += oy;
  } else {
    from = HostRect(source->scale, from);
  }
  to = HostRect(target->scale, to);
  bool scaled = !box_resolve && (source->reduced || aliased || source->scale.x != target->scale.x || source->scale.y != target->scale.y);
  if (scaled && source->samples > 1) {
    LogSkippedResolve("scaled copy from an MSAA target", c, surface);
    ++g_stats.skipped_resolves;  // reduced targets have no MSAA (NativeXRenderer draws without it)
    return;
  }
  from.width = std::min(from.width, source->width - std::min(source->width, uint32_t(from.x)));
  from.height = std::min(from.height, source->height - std::min(source->height, uint32_t(from.y)));
  to.width = std::min(to.width, level_width - std::min(level_width, uint32_t(to.x)));
  to.height = std::min(to.height, level_height - std::min(level_height, uint32_t(to.y)));
  if (!scaled) {
    from.width = to.width = std::min(from.width, to.width);
    from.height = to.height = std::min(from.height, to.height);
  }

  // What the copy itself does, from the RB_COPY_DEST_INFO the call wrote.
  uint32_t dest_info = c.dest_info;
  Blitter::Options options;
  options.samples = source->samples;
  if (uint32_t fragments = (flags >> 4) & 0xF) {
    options.sample = int32_t(std::countr_zero(fragments));
  }
  options.swap_red_blue = (dest_info >> 24) & 1;
  // A 2_10_10_10_FLOAT target is RGBA16F on the host, which keeps what its format would not: an alpha above
  // 1 that a draw wrote, for one (POTCAWE's journal, D50). The copy takes the guest's range, as the EDRAM's
  // packing does on the Xenos path.
  namespace xenos = rex::graphics::xenos;
  options.float_7e3 =
      !source->depth && xenos::GetStorageColorFormat(xenos::ColorRenderTargetFormat(surface.format())) ==
                            xenos::ColorRenderTargetFormat::k_2_10_10_10_FLOAT;
  // Its alpha at the host's precision instead of the format's 2 bits, for a profile that asks for it (D137).
  options.float_7e3_alpha_bits = !g_float_7e3_full_alpha;
  int32_t exp_bias = int32_t(dest_info << 10) >> 26;  // bits 16-21, signed
  options.scale = std::ldexp(1.0f, exp_bias);

  Blitter::Source kind = source->depth ? (source->samples > 1 ? Blitter::Source::kDepthMsaa : Blitter::Source::kDepth)
                                       : (source->samples > 1 ? Blitter::Source::kColorMsaa : Blitter::Source::kColor);
  if (scaled) kind = source->depth ? Blitter::Source::kDepthScaled : Blitter::Source::kColorBox;
  g_blit.Copy(g_device->context(), source->srv, kind, from, target_view, to, options);
  FillHalfPixelOffsetGap(source, kind, from, target_view, to, options, scaled);
  if (g_frame_log && !REXCVAR_GET(native_x_renderer_dump_resolves).empty()) {
    static uint32_t dump_index = 0;
    std::string path = fmt::format("{}/resolve-{:04d}-{:08x}-{}x{}-f{}-l{}-s{}.ppm",
                                   REXCVAR_GET(native_x_renderer_dump_resolves), dump_index++, address, width, height,
                                   format, level, slice);
    if (DumpTexture(target->texture, slice, level, path, ((dest_info >> 24) & 1) != 0)) {
      REXLOG_INFO("[nxr-frame] dumped {}", path);
    }
    // The guest memory of the destination too (tiled as the GPU writes it): with native_x_renderer_keep_host_rendering
    // and readback_resolve=full, what the SDK's Xenos path (the Legacy renderer's code) resolved there, a frame
    // behind at most: the same scene through both renderers, for comparison (bancada/nativo/untile.py).
    if (REXCVAR_GET(native_x_renderer_keep_host_rendering) && !level && !slice) {
      uint32_t bpp = (format == 2) ? 1 : (format == 32 || format == 25 || format == 26) ? 8 : 4;
      uint32_t bytes = ((width + 31) & ~31u) * ((height + 31) & ~31u) * bpp;
      if (auto* kernel = rex::system::kernel_state(); kernel && kernel->memory()) {
        const uint8_t* guest = kernel->memory()->TranslatePhysical<const uint8_t*>(address);
        std::ofstream bin(path.substr(0, path.size() - 4) + "-guest.bin", std::ios::binary);
        bin.write(reinterpret_cast<const char*>(guest), std::streamsize(bytes));
      }
    }
  }
  if (REXCVAR_GET(native_x_renderer_resolve_readback) && !source->depth && !level) {
    WriteBackResolve(c, target, slice, guest_to);
  }
  // A depth resolve that a fetch reads as k_8_8_8_8 (for the stencil): the words too (D64).
  if (source->depth && target->read_packed && !scaled && !cube && source->stencil_srv) {
    if (ITextureView* packed = target->PackedSliceView(g_device->device(), slice)) {
      Blitter::Options packed_options;
      packed_options.stencil = source->stencil_srv;
      packed_options.depth_float24 = source->depth_float24;
      g_blit.Copy(g_device->context(), source->srv, Blitter::Source::kDepthStencilPacked, from, packed, to,
                  packed_options);
      target->packed_written = true;
    }
  }
  target->menu_picture = false;
  // The copy of the finished scene (the profile's scene_resolve_caller): antialiased in place (D41).
  // It is of the game's output size (D65).
  if (g_aa.mode() != Antialiasing::Mode::kOff && c.scene_caller && slice == 0 &&
      target->guest_width == g_profile->output_width &&
      target->guest_height == g_profile->output_height &&
      !(g_profile->scene_resolve_once && g_scene_antialiased)) {
    g_aa.Apply(g_device->context(), target->texture, target_view);
    g_scene_antialiased = true;
  } else if (g_menu_aa.mode() != Antialiasing::Mode::kOff && !c.scene_caller && !g_scene_copied && slice == 0 &&
             c.caller == g_profile->scene_resolve_caller && c.r[1] == 0 && !source->depth && !cube &&
             target->guest_height == g_profile->output_height &&
             target->guest_width * 4 >= g_profile->output_width && target->guest_width <= g_profile->output_width) {
    // D141: in a frame without the finished 3D scene's copy, the game's copies of the screen's full height with no
    // flags: UFC 3's select screen copies each fighter, drawn in 3D, to a 480x720 picture it then shows. Antialiased
    // in place whenever any antialiasing is chosen: SMAA ULTRA, with edges in the alpha too (the game blends the
    // pictures by it; the skin against their gray background is barely an edge in luma).
    g_menu_aa.Apply(g_device->context(), target->texture, target_view);
    target->menu_picture = true;
  }
  if (c.scene_caller && target->guest_width == g_profile->output_width &&
      target->guest_height == g_profile->output_height) {
    g_scene_copied = true;
  }
  if (g_draw) g_draw->TargetsChanged();
  g_resolved.Touch(target, ResolveGuestBytes(c.fetch[0], c.fetch[5], format, width, height, slices, cube));
  ++g_stats.resolves;
}

// BeginTiling(dev, flags, count, tileRects*, clearColor*, Z (f1), stencil). The tile rectangles are
// D3DRECTs (x1, y1, x2, y2) in the coordinates of the whole image. The GPU replays the pass once per tile
// into surfaces of one tile's size, and the game resolves each tile's rectangle (POTCAWE, GRAW). NativeXRenderer
// draws the pass once: the surfaces bound in it get host targets of the size the tiles cover together, and
// each tile's resolve copies its own rectangle from there (D60).
void ExecuteBeginTiling(const Command& c) {
  RendererTime time;
  g_tiling = true;
  g_tiled_width = c.width;
  g_tiled_height = c.height;
  static uint32_t logged_width = 0, logged_height = 0;
  if (g_tiled_width != logged_width || g_tiled_height != logged_height) {
    logged_width = g_tiled_width;
    logged_height = g_tiled_height;
    REXLOG_INFO("[native_x_renderer] a tiled pass of {} tiles: drawn once, into targets of {}x{}", c.count,
                g_tiled_width, g_tiled_height);
  }
}

// EndTiling(dev, resolveFlags, resolveRects*, destTexture, clearColor*, Z (f1), stencil, params): a game can
// let it resolve the tiles. POTCAWE and GRAW resolve each tile themselves and pass no destination.
void ExecuteEndTiling(const Command& c) {
  RendererTime time;
  g_tiling = false;
  static bool logged = false;
  if (c.on && !logged) {
    logged = true;
    REXLOG_WARN("[native_x_renderer] EndTiling with a resolve destination: not supported yet");
  }
}

// Query Issue(query, flags): D3DISSUE_BEGIN (2) or D3DISSUE_END (1). An occlusion query's Issue points an
// EVENT_WRITE_ZPD at its sample counts (RB_SAMPLE_COUNT_ADDR: a normal packet with one tile, one
// bin-predicated packet per tile with several; the last is the last tile's block, which the end marker
// is in); other query types write none.
void ExecuteQuery(const Command& c) {
  RendererTime time;
  uint32_t flags = c.r[1];
  if (flags & 2) {
    // Samples are reported at the game's scale: from the scale of the targets the query's draws go to, the
    // reduced one in an upscaled view (D49).
    const RenderScale& scale = g_reduced && (g_scene_view || g_auto_reduced) ? g_reduced_scale : g_scale;
    g_queries.SetSampleScale(double(scale.x) * double(scale.y) * g_targets.samples());
    g_queries.Begin(g_device->context());
  } else if (flags & 1) {
    g_queries.End(g_device->context(), c.address);
  }
}

// The game's aspect box (D43) and its views (D47), in the order of its draws.
void ExecuteAspectBox(const Command& c) { g_aspect_box = c.on && g_aspect_factor != 1.0; }

// With the views found from the draws (D119) the hooks' are not followed; the matrix is kept for the log's comparison
// with the camera vote (D118).
void ExecuteBeginView(const Command& c) {
  if (g_auto_views) {
    if (c.has_matrix) g_scene_view_projection = c.matrix;
    return;
  }
  g_scene_view = c.has_matrix;
  if (g_scene_view) g_scene_view_projection = c.matrix;
  g_scene_color = g_scene_depth = nullptr;
}

// The main 3D view's end: DLSS or FSR 3.1 on its color and depth, before the game's post-processing reads them.
void UpscaleScene() {
  if (!g_scene_view) return;
  g_scene_view = false;
  g_view_ended = true;
  RendererTime time;
  // DLSS submits the command buffer (upscaler.cpp), which an open occlusion query forbids.
  bool upscaled = false;
  // With an upscaling mode, a view drawn at the render scale (the first after a frame without one, D121) is left as
  // drawn: the upscaler takes the reduced size.
  bool sized = !g_reduced || (g_scene_color && g_scene_color->reduced);
  if (!sized && g_camera_vote && g_draw) {
    Mat4d unused;
    uint32_t votes = 0, offers = 0;
    g_draw->TakeCameraVote(unused, votes, offers);  // its offers are not the next view's
  }
  if (g_temporal && sized && g_scene_color && g_scene_depth && g_scene_depth->srv &&
      !(g_queries_on && g_queries.open())) {
    // DLSS's result goes to the scene color at the render scale: the target itself, or for a reduced one the
    // surface's target at the render scale (D49).
    HostTarget* output = g_scene_color->reduced ? g_targets.Get(g_scene_color_surface) : g_scene_color;
    // The camera vote of this view's draws (D118).
    Mat4d vote;
    bool voted = false;
    if (g_camera_vote && g_draw) {
      uint32_t votes = 0, offers = 0;
      voted = g_draw->TakeCameraVote(vote, votes, offers);
      ++g_vote_stats.applications;
      if (voted) {
        ++g_vote_stats.voted;
        g_vote_stats.offers += offers;
        g_vote_stats.votes += votes;
      }
    }
    upscaled = output && g_upscaler.Apply(g_device->context(), g_scene_color->texture, g_scene_depth->texture,
                                          g_scene_depth->srv, output->texture, g_scene_view_projection,
                                          g_draw ? g_draw->jittered_z_min() : 0.0f,
                                          g_draw ? g_draw->jittered_z_max() : 1.0f, [](ITextureView* motion) {
                                            if (g_draw) g_draw->DrawObjectMotion(motion, g_scene_depth->view);
                                          }, voted ? &vote : nullptr);
    if (upscaled && g_frame_log && !REXCVAR_GET(native_x_renderer_dump_upscale).empty()) {
      static uint32_t frame = 0, view = 0;
      if (frame != g_frames_presented) {
        frame = g_frames_presented;
        view = 0;
      }
      const std::string path = fmt::format("{}/upscale-{}-{}", REXCVAR_GET(native_x_renderer_dump_upscale),
                                           frame, ++view);
      // Run both readbacks after recording the upscale, so the input dump cannot synchronize it.
      const bool separate_input = g_scene_color->texture.RawPtr() != output->texture.RawPtr();
      if (separate_input) DumpTexture(g_scene_color->texture, 0, 0, path + "-input.ppm", false);
      DumpTexture(output->texture, 0, 0, path + "-output.ppm", false);
    }
    // Frame generation's inputs (D123), prepared at Present.
    if (upscaled && g_frame_generation && g_upscaler.frame_inputs().depth) {
      g_frame_inputs = g_upscaler.frame_inputs();
      g_frame_inputs_valid = true;
      // A view found from the draws has no view matrix: the camera from its first draw's (D124).
      if (g_auto_views && g_draw) {
        const Mat4d& m = g_draw->scene_start_matrix();
        std::array<float, 16> rows;
        for (int r = 0; r < 4; ++r) {
          for (int c = 0; c < 4; ++c) rows[r * 4 + c] = float(m[c * 4 + r]);
        }
        CameraFromViewProjection(rows, g_frame_inputs.camera_near, g_frame_inputs.camera_far, g_frame_inputs.fov_y);
        static bool logged = false;
        if (!logged) {
          logged = true;
          REXLOG_INFO("[native_x_renderer] frame generation: the camera from the view's first draw: near {:.3f}, far "
                      "{:.1f}, vertical field of view {:.1f} degrees (D124)",
                      g_frame_inputs.camera_near, g_frame_inputs.camera_far, g_frame_inputs.fov_y * 57.29578f);
        }
      }
    }
    if (upscaled && g_upscaler.last_vote_difference_px() >= 0.0) {
      ++g_vote_stats.compared;
      g_vote_stats.difference += g_upscaler.last_vote_difference_px();
      g_vote_stats.max_difference = std::max(g_vote_stats.max_difference, g_upscaler.last_vote_difference_px());
    }
    if (g_draw) g_draw->TargetsChanged();
  }
  PromoteReduced(upscaled ? g_scene_color : nullptr);
  g_scene_color = g_scene_depth = nullptr;
}

void ExecuteEndViewGeometry() {
  if (!g_auto_views) UpscaleScene();
}

// Composes the frame into `back_buffer` (the swap chain's, or a frame image of its size, D86).
bool EnsureFrameImage(FrameImage& image);

// The guest's picture `srv` (`width` x `height`, of guest texture format `format`, read with `swizzle`) into `target`
// (the window's size): through the guest's gamma ramp at the picture's size (D36), then scaled into the window,
// letterboxed to its aspect ratio; the area it covers into g_present_area. Black alone without a picture.
void ComposePicture(ITextureView* srv, uint32_t width, uint32_t height, uint32_t format, uint32_t swizzle,
                    ITextureView* target) {
  auto* context = g_device->context();
  Blitter::Options options;
  ITextureView* source = nullptr;
  bool gamma_applied = false;
  if (srv) {
    options.swizzle = swizzle;
    source = srv;
    if (ITextureView* gamma = g_gamma.Apply(context, g_blit, srv, width, height, format, options.swizzle)) {
      source = gamma;
      options.swizzle = Blitter::Options{}.swizzle;
      gamma_applied = true;
    }
  }
  const float black[4] = {0, 0, 0, 1};
  context->SetRenderTargets(1, &target, nullptr, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  context->ClearRenderTarget(target, black, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  if (!srv) return;
  // Letterbox: keep the picture's aspect ratio in the window.
  const auto& desc = g_device->swap_chain()->GetDesc();
  float scale = std::min(float(desc.Width) / float(width), float(desc.Height) / float(height));
  uint32_t scaled_width = uint32_t(float(width) * scale), scaled_height = uint32_t(float(height) * scale);
  Blitter::Rect from{0, 0, width, height};
  Blitter::Rect to{int32_t((desc.Width - scaled_width) / 2), int32_t((desc.Height - scaled_height) / 2), scaled_width,
                   scaled_height};
  g_present_area[0] = to.x;
  g_present_area[1] = to.y;
  g_present_area[2] = int32_t(to.width);
  g_present_area[3] = int32_t(to.height);
  // FSR 1, NIS or CAS (D115) take the image after the gamma ramp, its swizzle applied; the stretch otherwise.
  if (gamma_applied && g_scaling.Apply(context, g_blit, source, width, height, target, to)) return;
  g_blit.Copy(context, source, Blitter::Source::kColorScaled, from, target, to, options);
}

// UFC3MONS diagnostic (native_x_renderer_dump_resolves): one slice and level of a host texture written as a PPM
// image (8-bit RGB; float formats clamped to [0, 1], one-component formats as gray). Synchronous readback.
float HalfToFloat(uint16_t h) {
  uint32_t sign = uint32_t(h >> 15) << 31, exponent = (h >> 10) & 0x1F, mantissa = h & 0x3FF, bits;
  if (!exponent) {
    if (!mantissa) {
      bits = sign;
    } else {
      exponent = 127 - 15 + 1;
      while (!(mantissa & 0x400)) {
        mantissa <<= 1;
        --exponent;
      }
      bits = sign | (exponent << 23) | ((mantissa & 0x3FF) << 13);
    }
  } else if (exponent == 31) {
    bits = sign | 0x7F800000u | (mantissa << 13);
  } else {
    bits = sign | ((exponent + 127 - 15) << 23) | (mantissa << 13);
  }
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}

bool DumpTexture(ITexture* texture, uint32_t slice, uint32_t level, const std::string& path, bool swap_red_blue) {
  if (!texture) return false;
  const TextureDesc& src = texture->GetDesc();
  uint32_t width = std::max(1u, src.Width >> level), height = std::max(1u, src.Height >> level);
  uint32_t components = 0, bytes = 0;
  bool half = false, single = false, unorm8 = false;
  switch (src.Format) {
    case TEX_FORMAT_RGBA8_UNORM: case TEX_FORMAT_RGBA8_UNORM_SRGB: case TEX_FORMAT_BGRA8_UNORM:
    case TEX_FORMAT_BGRA8_UNORM_SRGB: components = 4; bytes = 4; unorm8 = true; break;
    case TEX_FORMAT_RG8_UNORM: components = 2; bytes = 2; unorm8 = true; break;
    case TEX_FORMAT_R8_UNORM: components = 1; bytes = 1; unorm8 = true; break;
    case TEX_FORMAT_RGBA16_FLOAT: components = 4; bytes = 8; half = true; break;
    case TEX_FORMAT_RG16_FLOAT: components = 2; bytes = 4; half = true; break;
    case TEX_FORMAT_R16_FLOAT: components = 1; bytes = 2; half = true; break;
    case TEX_FORMAT_R32_FLOAT: components = 1; bytes = 4; single = true; break;
    case TEX_FORMAT_RG32_FLOAT: components = 2; bytes = 8; single = true; break;
    case TEX_FORMAT_RGBA32_FLOAT: components = 4; bytes = 16; single = true; break;
    default:
      REXLOG_INFO("[nxr-frame] dump {}: host format {} not dumped", path, int(src.Format));
      return false;
  }
  static RefCntAutoPtr<ITexture> staging;
  if (!staging || staging->GetDesc().Width < width || staging->GetDesc().Height < height ||
      staging->GetDesc().Format != src.Format) {
    staging.Release();
    TextureDesc d;
    d.Name = "NativeXRenderer dump";
    d.Type = RESOURCE_DIM_TEX_2D;
    d.Width = std::max(width, 64u);
    d.Height = std::max(height, 64u);
    d.Format = src.Format;
    d.Usage = USAGE_STAGING;
    d.BindFlags = BIND_NONE;
    d.CPUAccessFlags = CPU_ACCESS_READ;
    g_device->device()->CreateTexture(d, nullptr, &staging);
    if (!staging) return false;
  }
  auto* context = g_device->context();
  CopyTextureAttribs copy;
  copy.pSrcTexture = texture;
  copy.SrcSlice = slice;
  copy.SrcMipLevel = level;
  copy.SrcTextureTransitionMode = RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
  copy.pDstTexture = staging;
  copy.DstTextureTransitionMode = RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
  context->CopyTexture(copy);
  context->WaitForIdle();
  MappedTextureSubresource mapped;
  context->MapTextureSubresource(staging, 0, 0, MAP_READ, MAP_FLAG_DO_NOT_WAIT, nullptr, mapped);
  if (!mapped.pData) return false;
  bool bgra = src.Format == TEX_FORMAT_BGRA8_UNORM || src.Format == TEX_FORMAT_BGRA8_UNORM_SRGB;
  bool swap = swap_red_blue != bgra;
  const uint32_t step = std::max(1u, g_dump_step);
  const uint32_t full_width = width;
  uint32_t crop_x = 0, crop_y = 0;
  if (g_dump_crop[2] && g_dump_crop[3] && g_dump_crop[0] < width && g_dump_crop[1] < height) {
    crop_x = g_dump_crop[0];
    crop_y = g_dump_crop[1];
    width = std::min(g_dump_crop[2], width - crop_x);
    height = std::min(g_dump_crop[3], height - crop_y);
  }
  width = (width + step - 1) / step;
  height = (height + step - 1) / step;
  std::vector<uint8_t> rgb(size_t(width) * height * 3);
  std::vector<float> raw;  // float formats: every component, unclamped, also saved as <path>.f32
  for (uint32_t y = 0; y < height; ++y) {
    const uint8_t* row = static_cast<const uint8_t*>(mapped.pData) + size_t(crop_y + y * step) * mapped.Stride +
                         size_t(crop_x) * bytes;
    (void)full_width;
    for (uint32_t x = 0; x < width; ++x) {
      float v[4] = {0, 0, 0, 1};
      const uint8_t* t = row + size_t(x * step) * bytes;
      for (uint32_t i = 0; i < components; ++i) {
        if (unorm8) {
          v[i] = t[i] / 255.0f;
        } else if (half) {
          uint16_t h;
          std::memcpy(&h, t + 2 * i, 2);
          v[i] = HalfToFloat(h);
        } else if (single) {
          std::memcpy(&v[i], t + 4 * i, 4);
        }
      }
      if (half || single) raw.insert(raw.end(), v, v + components);
      if (components == 1) v[1] = v[2] = v[0];
      if (swap) std::swap(v[0], v[2]);
      uint8_t* out = rgb.data() + (size_t(y) * width + x) * 3;
      for (uint32_t i = 0; i < 3; ++i) out[i] = uint8_t(std::clamp(v[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    }
  }
  context->UnmapTextureSubresource(staging, 0, 0);
  std::ofstream file(path, std::ios::binary);
  file << "P6\n" << width << ' ' << height << "\n255\n";
  file.write(reinterpret_cast<const char*>(rgb.data()), std::streamsize(rgb.size()));
  if (!raw.empty()) {
    std::ofstream f32(path + ".f32", std::ios::binary);
    f32.write(reinterpret_cast<const char*>(raw.data()), std::streamsize(raw.size() * sizeof(float)));
  }
  return true;
}

// UFC3MONS: captures of the guest's front buffer for the QA bench (RequestCapture): `count` consecutive presented
// frames as PPM files, whatever covers the window. One frame: exactly `path`; more: <path without .ppm>-NNN.ppm.
std::mutex g_capture_mutex;
std::string g_capture_path;
uint32_t g_capture_count = 0, g_capture_index = 0;
std::atomic<bool> g_capture_pending{false};

void CaptureFrontBuffer(const Command& c, ResolvedTexture* front) {
  std::string path;
  {
    std::lock_guard lock(g_capture_mutex);
    if (!g_capture_count) return;
    path = g_capture_path;
    if (g_capture_count > 1) {
      std::string stem = path.size() > 4 && path.ends_with(".ppm") ? path.substr(0, path.size() - 4) : path;
      path = fmt::format("{}-{:03d}.ppm", stem, g_capture_index);
    }
    if (++g_capture_index >= g_capture_count) {
      g_capture_count = 0;
      g_capture_pending.store(false);
    }
  }
  if (!front || !front->texture) {
    REXLOG_WARN("[native_x_renderer] capture {}: no front buffer this frame", path);
    return;
  }
  auto* context = g_device->context();
  const TextureDesc& src = front->texture->GetDesc();
  static RefCntAutoPtr<ITexture> staging;
  if (!staging || staging->GetDesc().Width != src.Width || staging->GetDesc().Height != src.Height ||
      staging->GetDesc().Format != src.Format) {
    staging.Release();
    TextureDesc d;
    d.Name = "NativeXRenderer capture";
    d.Type = RESOURCE_DIM_TEX_2D;
    d.Width = src.Width;
    d.Height = src.Height;
    d.Format = src.Format;
    d.Usage = USAGE_STAGING;
    d.BindFlags = BIND_NONE;
    d.CPUAccessFlags = CPU_ACCESS_READ;
    g_device->device()->CreateTexture(d, nullptr, &staging);
    if (!staging) return;
  }
  CopyTextureAttribs copy;
  copy.pSrcTexture = front->texture;
  copy.SrcSlice = 0;
  copy.SrcTextureTransitionMode = RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
  copy.pDstTexture = staging;
  copy.DstTextureTransitionMode = RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
  context->CopyTexture(copy);
  context->WaitForIdle();
  MappedTextureSubresource mapped;
  context->MapTextureSubresource(staging, 0, 0, MAP_READ, MAP_FLAG_DO_NOT_WAIT, nullptr, mapped);
  if (!mapped.pData) return;
  // A resolve with the red/blue swap (RB_COPY_DEST_INFO) stored BGRA; the front buffer's swizzle swaps it back
  // when presenting (fetch dword 3, X from Z and Z from X).
  uint32_t swizzle = (c.fetch[3] >> 1) & 0xFFF;
  bool bgra = (swizzle & 7) == 2 && ((swizzle >> 6) & 7) == 0;
  bool rgba8 = src.Format == TEX_FORMAT_RGBA8_UNORM || src.Format == TEX_FORMAT_RGBA8_UNORM_SRGB;
  bool bgra8 = src.Format == TEX_FORMAT_BGRA8_UNORM || src.Format == TEX_FORMAT_BGRA8_UNORM_SRGB;
  if (!rgba8 && !bgra8) {
    context->UnmapTextureSubresource(staging, 0, 0);
    REXLOG_WARN("[native_x_renderer] capture {}: front buffer format {} not supported", path, int(src.Format));
    return;
  }
  bool swap = bgra != bgra8;
  std::vector<uint8_t> rgb(size_t(src.Width) * src.Height * 3);
  for (uint32_t y = 0; y < src.Height; ++y) {
    const uint8_t* row = static_cast<const uint8_t*>(mapped.pData) + size_t(y) * mapped.Stride;
    uint8_t* out = rgb.data() + size_t(y) * src.Width * 3;
    for (uint32_t x = 0; x < src.Width; ++x) {
      out[3 * x + 0] = row[4 * x + (swap ? 2 : 0)];
      out[3 * x + 1] = row[4 * x + 1];
      out[3 * x + 2] = row[4 * x + (swap ? 0 : 2)];
    }
  }
  context->UnmapTextureSubresource(staging, 0, 0);
  std::ofstream file(path, std::ios::binary);
  file << "P6\n" << src.Width << ' ' << src.Height << "\n255\n";
  file.write(reinterpret_cast<const char*>(rgb.data()), std::streamsize(rgb.size()));
  REXLOG_INFO("[native_x_renderer] captured {} {}x{} (renderer frame {})", path, src.Width, src.Height,
              g_frames_presented);
}

void PresentFrontBuffer(const Command& c, ITextureView* back_buffer) {
  if (g_draw) g_draw->TargetsChanged();
  ResolvedTexture* front = nullptr;
  uint32_t fetch1 = 0;
  if (c.has_texture) {
    fetch1 = c.fetch[1];
    front = g_resolved.FindNewest(GpuAddress(fetch1 & 0xFFFFF000u));
    if (front) g_resolved.MarkUsed(front);
  }
  if (g_frame_log) {
    REXLOG_INFO("[nxr-frame] present fetch1 {:08x} -> {}", fetch1,
                front ? fmt::format("{:#x} {}x{} f{} resolved@frame{}", front->address, front->guest_width,
                                    front->guest_height, front->guest_format, front->last_resolve_frame)
                      : std::string("NO FRONT BUFFER"));
  }
  if (g_capture_pending.load(std::memory_order_relaxed)) CaptureFrontBuffer(c, front);
  const auto& desc = g_device->swap_chain()->GetDesc();
  g_present_area[0] = g_present_area[1] = 0;
  g_present_area[2] = int32_t(desc.Width);
  g_present_area[3] = int32_t(desc.Height);
  // The front buffer is read through its fetch constant, swizzle included: a resolve with the red/blue swap
  // (RB_COPY_DEST_INFO) writes BGRA, and the front buffer's swizzle swaps it back.
  ComposePicture(front ? front->srv : nullptr, front ? front->width : 0, front ? front->height : 0, fetch1 & 0x3F,
                 (c.fetch[3] >> 1) & 0xFFF, back_buffer);
  // Frame generation (D123): the scene before the HUD, composed the same way.
  if (g_frame_generation && g_hudless_this_frame && front && g_hudless_copy && EnsureFrameImage(g_hudless_image)) {
    const TextureDesc& hudless = g_hudless_copy->GetDesc();
    ComposePicture(g_hudless_copy->GetDefaultView(TEXTURE_VIEW_SHADER_RESOURCE), hudless.Width, hudless.Height,
                   fetch1 & 0x3F, (c.fetch[3] >> 1) & 0xFFF, g_hudless_image.rtv);
  } else {
    g_hudless_this_frame = false;
  }
}

// Shows the composed frame: the swap chain's Present, the frame fence, the pacing. Present ends DiligentCore's
// command buffer: the draw path binds its state again (D86: this may come between the next frame's draws).
void FinishPresent() {
  gpu_passes::EndFrame(g_device->context());
  g_timer.End(g_device->context());
  double wait_ms = g_device->Present();
  g_timer.Begin(g_device->context());
  gpu_passes::BeginFrame(g_device->device(), g_device->context());
  if (g_draw) g_draw->TargetsChanged();
  g_pacing.wait_ms += wait_ms;
  g_pacing.renderer_ms -= wait_ms;
  g_pacing.max_wait_ms = std::max(g_pacing.max_wait_ms, wait_ms);
  auto now = Pacing::Clock::now();
  if (g_pacing.last_present != Pacing::Clock::time_point{}) {
    double interval = Pacing::Ms(now - g_pacing.last_present);
    g_pacing.interval_ms += interval;
    g_pacing.max_interval_ms = std::max(g_pacing.max_interval_ms, interval);
    ++g_pacing.frames;
  }
  g_pacing.last_present = now;
}

// A frame image at the swap chain's size and format (created again when it changes).
bool EnsureFrameImage(FrameImage& image) {
  const auto& desc = g_device->swap_chain()->GetDesc();
  if (!image.texture || image.texture->GetDesc().Width != desc.Width ||
      image.texture->GetDesc().Height != desc.Height) {
    TextureDesc texture;
    texture.Name = "NativeXRenderer frame image";
    texture.Type = RESOURCE_DIM_TEX_2D;
    texture.Width = desc.Width;
    texture.Height = desc.Height;
    texture.Format = desc.ColorBufferFormat;
    texture.BindFlags = BIND_RENDER_TARGET | BIND_SHADER_RESOURCE;
    image = {};
    g_device->device()->CreateTexture(texture, nullptr, &image.texture);
    if (!image.texture) return false;
    image.rtv = image.texture->GetDefaultView(TEXTURE_VIEW_RENDER_TARGET);
    image.srv = image.texture->GetDefaultView(TEXTURE_VIEW_SHADER_RESOURCE);
  }
  return true;
}

// The frame image to compose into (D86).
FrameImage* NextFrameImage() {
  FrameImage& image = g_frame_images[g_next_frame_image];
  g_next_frame_image = (g_next_frame_image + 1) % g_frame_images.size();
  return EnsureFrameImage(image) ? &image : nullptr;
}

void ShowHeldFrame();

// A composed picture, copied into the swap chain's back buffer and presented.
std::chrono::steady_clock::time_point g_last_shown;
void ShowFrame(ITextureView* srv) {
  auto* context = g_device->context();
  const auto& desc = g_device->swap_chain()->GetDesc();
  const auto& from_desc = srv->GetTexture()->GetDesc();
  ITextureView* back_buffer = g_device->swap_chain()->GetCurrentBackBufferRTV();
  Blitter::Rect from{0, 0, from_desc.Width, from_desc.Height}, to{0, 0, desc.Width, desc.Height};
  g_blit.Copy(context, srv,
              from.width == to.width && from.height == to.height ? Blitter::Source::kColor
                                                                 : Blitter::Source::kColorScaled,
              from, back_buffer, to);
  g_overlay.Present(context, back_buffer, desc.Width, desc.Height, g_window);
  FinishPresent();
  g_last_shown = std::chrono::steady_clock::now();
}

// Frame generation (D123): the frame composed into g_frame_generation_image, a frame generated between the last
// one and it, both copied into the swap chain's back buffer and presented, the generated one first: with V-Sync,
// which frame generation turns on, the swap chain shows them a refresh apart. False when there is no image to
// compose into.
bool PresentWithGeneratedFrame(const Command& c) {
  if (!EnsureFrameImage(g_frame_generation_image)) return false;
  auto* context = g_device->context();
  const auto& swap_desc = g_device->swap_chain()->GetDesc();
  if (g_frame_inputs_valid) {
    // The 2D layer's motion over the view's (D124), then FidelityFX's prepare pass on them.
    if (g_profile->overlay_motion) {
      g_overlay_motion.Draw(g_device->device(), context, g_frame_inputs.motion, g_frame_inputs.depth,
                            g_profile->output_width, g_profile->output_height, g_profile->overlay_motion_adjust);
    }
    FrameGeneration::View view;
    view.depth = g_frame_inputs.depth;
    view.motion = g_frame_inputs.motion;
    view.jitter_x = g_frame_inputs.jitter_x;
    view.jitter_y = g_frame_inputs.jitter_y;
    view.camera_near = g_frame_inputs.camera_near;
    view.camera_far = g_frame_inputs.camera_far;
    view.fov_y = g_frame_inputs.fov_y;
    view.reprojection = g_frame_inputs.reprojection;
    view.reset = g_frame_inputs.reset;
    g_framegen.Prepare(context, view, swap_desc.Width, swap_desc.Height);
  } else {
    g_overlay_motion.Clear();
  }
  g_frame_inputs_valid = false;
  PresentFrontBuffer(c, g_frame_generation_image.rtv);
  auto now = std::chrono::steady_clock::now();
  if (g_last_game_frame != std::chrono::steady_clock::time_point{}) {
    double ms = std::chrono::duration<double, std::milli>(now - g_last_game_frame).count();
    if (ms < 100.0) g_game_frame_ms += (ms - g_game_frame_ms) * 0.1;
  }
  g_last_game_frame = now;
  const bool hudless = g_hudless_this_frame;
  bool generated = g_framegen.Generate(context, g_frame_generation_image.texture,
                                       g_hudless_this_frame ? g_hudless_image.texture.RawPtr() : nullptr,
                                       g_present_area);
  g_hudless_this_frame = false;
  if (generated && !REXCVAR_GET(native_x_renderer_dump_generated).empty() && g_generated_in_a_row % 300 >= 296) {
    const std::string path = REXCVAR_GET(native_x_renderer_dump_generated) + "/" + std::to_string(g_frames_presented);
    DumpTexture(g_framegen.output_srv()->GetTexture(), 0, 0, path + "-generated.ppm", false);
    DumpTexture(g_frame_generation_image.texture, 0, 0, path + "-drawn.ppm", false);
    if (hudless) DumpTexture(g_hudless_image.texture, 0, 0, path + "-hudless.ppm", false);
    DumpTexture(g_frame_inputs.motion, 0, 0, path + "-motion.ppm", false);
  }
  g_generated_in_a_row = generated ? g_generated_in_a_row + 1 : 0;
  g_skip_frame = g_half_rate && g_generated_in_a_row >= kSteadyGeneration;
  const bool show_generated = generated && (!g_half_rate || g_skip_frame);
  if (show_generated) ShowFrame(g_framegen.output_srv());
  if (!g_skip_frame) {
    if (show_generated && REXCVAR_GET(native_x_renderer_frame_generation_unsynced)) {
      ShowHeldFrame();
    } else {
      ShowFrame(g_frame_generation_image.srv);
    }
  }
  g_framegen.EndFrame();
  // The rates, for the game's frame counter.
  static uint32_t drawn = 0, made = 0;
  static auto since = now;
  ++drawn;
  made += show_generated;
  const double seconds = std::chrono::duration<double>(now - since).count();
  if (seconds >= 1.0) {
    rex::cvar::SetFlagByName("native_x_renderer_frame_rates",
                             made ? fmt::format("{:.0f} + {:.0f}", drawn / seconds, made / seconds) : std::string());
    drawn = made = 0;
    since = now;
  }
  return true;
}

// "half": the frame held back, half of the time between two drawn frames after the generated one.
void ShowHeldFrame() {
  const auto due = g_last_shown + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                      std::chrono::duration<double, std::milli>(std::min(g_game_frame_ms * 0.5, 17.0)));
  std::this_thread::sleep_until(std::min(due, std::chrono::steady_clock::now() + std::chrono::milliseconds(8)));
  ShowFrame(g_frame_generation_image.srv);
}

// Shows the waiting frame `index` (D86): its image copied into the back buffer, then FinishPresent. The frames
// before it are dropped.
void ShowPendingFrame(uint32_t index) {
  RendererTime time;
  FrameImage& image = g_frame_images[g_pending_frames[index].image];
  if (image.srv) {
    auto* context = g_device->context();
    auto* back_buffer = g_device->swap_chain()->GetCurrentBackBufferRTV();
    const auto& desc = g_device->swap_chain()->GetDesc();
    const auto& from_desc = image.texture->GetDesc();
    Blitter::Rect from{0, 0, from_desc.Width, from_desc.Height}, to{0, 0, desc.Width, desc.Height};
    g_blit.Copy(context, image.srv,
                from_desc.Width == desc.Width && from_desc.Height == desc.Height ? Blitter::Source::kColor
                                                                                 : Blitter::Source::kColorScaled,
                from, back_buffer, to);
  }
  FinishPresent();
  for (uint32_t i = index + 1; i < g_pending_count; ++i) g_pending_frames[i - index - 1] = g_pending_frames[i];
  g_pending_count -= index + 1;
  g_pending_swap.store(g_pending_count ? g_pending_frames[0].tag : 0, std::memory_order_relaxed);
}

// The waiting frames (D86): the newest whose swap has executed is shown (older ones are skipped); with `room`,
// the oldest is shown anyway if the queue is full; one that waited kSwapTimeout is shown. On the renderer's
// thread: before every command, at Present, and when the queue wakes it (the swap observer, or every few
// milliseconds while it waits).
// `check_time`: whether the oldest frame's wait is checked against kSwapTimeout (a clock read).
void PresentPending(bool room = false, bool check_time = true) {
  if (!g_pending_count) return;
  uint64_t executed = g_swaps_executed.load(std::memory_order_acquire);
  int ready = -1;
  for (uint32_t i = 0; i < g_pending_count; ++i) {
    if (executed >= g_pending_frames[i].tag) ready = int(i);
  }
  if (ready >= 0) {
    ++g_pacing.at_swap;
    g_pacing.skipped += uint32_t(ready);
    ShowPendingFrame(uint32_t(ready));
  } else if (room && g_pending_count == kMaxPendingFrames) {
    ++g_pacing.before_swap;
    ShowPendingFrame(0);
  } else if (check_time && std::chrono::steady_clock::now() - g_pending_frames[0].since > kSwapTimeout) {
    ++g_pacing.timed_out;
    ShowPendingFrame(0);
  }
}

// UFC3MONS: the game stopped at its swap with a menu open (native_x_renderer_paused): its last picture is shown again,
// so that the menu drawn over it stays alive. From the poller, on the renderer's thread.
Command g_last_present;
void PresentWhilePaused() {
  if (!REXCVAR_GET(native_x_renderer_paused) || !g_last_present.has_texture) return;
  const auto now = std::chrono::steady_clock::now();
  static std::chrono::steady_clock::time_point last;
  if (now - last < std::chrono::milliseconds(15)) return;
  last = now;
  if (!g_device->UpdateSize()) return;
  const auto& desc = g_device->swap_chain()->GetDesc();
  ITextureView* target = g_device->swap_chain()->GetCurrentBackBufferRTV();
  PresentFrontBuffer(g_last_present, target);
  g_overlay.Present(g_device->context(), target, desc.Width, desc.Height, g_window);
  FinishPresent();
}

void ExecutePresent(const Command& c) {
  g_last_present.has_texture = c.has_texture;
  std::copy(std::begin(c.fetch), std::end(c.fetch), std::begin(g_last_present.fetch));
  bool with_swap = g_present_with_swaps && c.swap_tag;
  if (with_swap) PresentPending(true);  // room for this frame
  RendererTime time;
  g_aspect_box = false;
  g_frame_skipped = std::exchange(g_skip_frame, false);
  if (g_frame_skipped) {
    g_scene_view = false;  // the view's state stays the last drawn frame's
  } else {
    PromoteReduced(nullptr);  // a view without EndViewGeometry (D49)
    g_scene_view = false;
    g_auto_upscaled_last_frame = g_auto_view_done;
    g_auto_reduced = g_reduced && g_auto_view_done;
    g_view_ended = false;
    g_auto_view_done = false;
    g_scene_antialiased = false;
    g_scene_copied = false;
    if (g_draw) g_draw->ResetWideScene();
    if (g_temporal) g_upscaler.NextFrame();
    g_post_shader = 0;
    g_hudless_open = false;
  }
  if (!g_device->UpdateSize()) {
    // UFC3MONS: the QA bench's captures go on while the window is minimized (the front buffer is the guest's).
    if (g_capture_pending.load(std::memory_order_relaxed) && c.has_texture) {
      ResolvedTexture* front = g_resolved.FindNewest(GpuAddress(c.fetch[1] & 0xFFFFF000u));
      CaptureFrontBuffer(c, front);
    }
    // Minimized: the frame drawn but not shown is still ended (D125). Returning without it left every frame's work
    // unsubmitted and its uploads held, and after Alt+Tab from exclusive fullscreen DiligentCore's dynamic heap ran
    // out within seconds in a song (16 MB host-visible pages created every 30-80 ms, ~1 GB; then a crash in memcpy).
    gpu_passes::EndFrame(g_device->context());
  g_timer.End(g_device->context());
    g_device->FinishHiddenFrame();
    g_timer.Begin(g_device->context());
  gpu_passes::BeginFrame(g_device->device(), g_device->context());
    if (g_draw) g_draw->TargetsChanged();
    return;
  }
  const auto& desc = g_device->swap_chain()->GetDesc();
  // With the guest's swaps (D86): composed into a frame image now, shown when the command processor executes the
  // frame's swap, which comes after this command has run (the swap passes the signal gate).
  // Frame generation (D123); not with the guest's swaps (D86) for now.
  if (g_frame_skipped) {
    ShowHeldFrame();
    return;
  }
  if (g_frame_generation && !with_swap && PresentWithGeneratedFrame(c)) return;
  FrameImage* image = with_swap ? NextFrameImage() : nullptr;
  ITextureView* target = image ? image->rtv : g_device->swap_chain()->GetCurrentBackBufferRTV();
  PresentFrontBuffer(c, target);
  g_overlay.Present(g_device->context(), target, desc.Width, desc.Height, g_window);
  if (!image) {
    FinishPresent();
    return;
  }
  g_pending_frames[g_pending_count++] = {c.swap_tag, uint32_t(image - g_frame_images.data()),
                                         std::chrono::steady_clock::now()};
  g_pending_swap.store(g_pending_frames[0].tag, std::memory_order_relaxed);
  PresentPending();
}

// Runs a command on the renderer's thread (or right away without it).
void Execute(Command& c);

// ---------------------------------------------------------------------------------------------------
// Capturing, on the game's render thread (D71): what each call needs from guest memory and the tracker, read
// before the call returns to the game.

void PublishHookCommands();

// One command of the game's D3D calls: filled, then published when it goes out of scope. Without a lock: the D3D
// device is used by one thread at a time, and the game's hooks' commands wait in g_hook_commands (D140). A draw
// publishes without a fence (`urgent` false, CommandQueue::Publish).
class Capture {
 public:
  explicit Capture(Command::Type type, bool urgent = true) : command(Start(type)), urgent_(urgent) {}
  ~Capture() { g_queue.Publish(urgent_); }
  Capture(const Capture&) = delete;
  Capture& operator=(const Capture&) = delete;

  Command& command;

 private:
  static Command& Start(Command::Type type) {
    if (g_hook_commands_pending.load(std::memory_order_acquire)) PublishHookCommands();
    Command& c = g_queue.Next();
    c.type = type;
    ++g_captured;
    return c;
  }
  bool urgent_;
};

// The game's hooks' commands, in the order they came, before the D3D call's command that follows them: on the same
// thread, the order they had among the game's calls.
void PublishHookCommands() {
  {
    std::lock_guard lock(g_hook_commands_mutex);
    std::swap(g_hook_commands, g_hook_commands_taken);
    g_hook_commands_pending.store(false, std::memory_order_relaxed);
  }
  for (const HookCommand& h : g_hook_commands_taken) {
    Command& c = g_queue.Next();
    c.type = h.type;
    c.on = h.on;
    c.has_matrix = h.has_matrix;
    if (h.has_matrix) c.matrix = h.matrix;
    ++g_captured;
    g_queue.Publish();
  }
  g_hook_commands_taken.clear();
}

void AddHookCommand(const HookCommand& h) {
  std::lock_guard lock(g_hook_commands_mutex);
  g_hook_commands.push_back(h);
  g_hook_commands_pending.store(true, std::memory_order_release);
}

void CaptureClear(PPCContext& ctx, const uint8_t* base) {
  uint32_t device = ctx.r3.u32, flags = ctx.r4.u32, rect = ctx.r5.u32, color = ctx.r6.u32;
  Capture capture(Command::Type::kClear);
  Command& c = capture.command;
  c.r = {ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, ctx.r8.u32, ctx.r9.u32, ctx.r10.u32};
  c.f1 = ctx.f1.f64;
  c.has_rect = rect != 0;
  if (c.has_rect) {
    for (uint32_t i = 0; i < 4; ++i) c.rect[i] = int32_t(Load32(base, rect + 4 * i));
  }
  for (uint32_t i = 0; i < 4; ++i) {
    if (flags & (1u << i)) c.surfaces[i] = ReadBoundSurface(base, device, i);
  }
  if (flags & 0x30) c.surfaces[4] = ReadBoundSurface(base, device, 4);
  if (color) {
    c.has_color = true;
    for (uint32_t i = 0; i < 4; ++i) c.color[i] = GuestFloat(base, color + 4 * i);
  }
}

// An inline draw's vertices and indices are in the command buffer, which the library reuses on its own
// schedule: they are copied into the command. Its stream is vertex fetch constant 95 (fetch slot 31, rule 3 of
// xdk-d3d-reference.md); DMA indices are at VGT_DMA_BASE. The draw's own packets write both, and the draw
// initiator (rule 11): they are read from its scan, the register file being on the renderer's thread (D73).
void CaptureInlineData(const StateTracker& tracker, const uint8_t* base, Command& c) {
  namespace rg = rex::graphics;
  auto copy = [&](uint32_t address, uint32_t size) {
    constexpr uint32_t kMaxSize = 1u << 20;
    if (!size || size > kMaxSize || c.copy_count >= c.copies.size()) return;
    const uint8_t* source = base + (0xA0000000u | (address & 0x1FFFFFFFu));
    c.copies[c.copy_count++] = {address, uint32_t(c.data.size()), size};
    c.data.insert(c.data.end(), source, source + size);
  };
  uint32_t fetch0, fetch1;
  if (tracker.LastWrite(rg::XE_GPU_REG_SHADER_CONSTANT_FETCH_00_0 + 31 * 6 + 4, fetch0) &&
      tracker.LastWrite(rg::XE_GPU_REG_SHADER_CONSTANT_FETCH_00_0 + 31 * 6 + 5, fetch1) &&
      ((fetch0 & 3) == uint32_t(rg::xenos::FetchConstantType::kVertex) ||
       ((fetch0 & 3) == uint32_t(rg::xenos::FetchConstantType::kInvalidVertex) &&
        REXCVAR_GET(gpu_allow_invalid_fetch_constants)))) {  // UFC3MONS: as the SDK with the cvar (draw.cpp)
    copy(fetch0 & ~3u, ((fetch1 >> 2) & 0xFFFFFF) * 4);
  }
  uint32_t initiator, dma_base;
  if (tracker.LastWrite(rg::XE_GPU_REG_VGT_DRAW_INITIATOR, initiator) && ((initiator >> 6) & 3) == 0 &&
      tracker.LastWrite(rg::XE_GPU_REG_VGT_DMA_BASE, dma_base)) {  // DMA indices: 16 or 32 bits each
    copy(dma_base, (initiator >> 16) * ((initiator >> 11) & 1 ? 4 : 2));
  }
}

void CaptureDraw(const TrackedCall& tracked, StateTracker& tracker, const uint8_t* base) {
  Capture capture(Command::Type::kDraw, false);
  Command& c = capture.command;
  c.call = tracked.call;
  tracker.TakeRecord(c.registers);
  for (uint32_t i = 0; i < 5; ++i) c.surfaces[i] = ReadBoundSurface(base, tracked.device, i);
  c.programs[0] = tracker.vertex_program_ptr();
  c.programs[1] = tracker.pixel_program_ptr();
  if ((Info(tracked.call).flags & kInlineEnd) || tracked.call == Call::kDrawVerticesUP) {
    CaptureInlineData(tracker, base, c);
  }
}

void CaptureResolve(const uint8_t* base, const Arguments& a, const PacketScan& scan) {
  uint32_t device = a.r[0], flags = a.r[1], source_rect = a.r[2], texture = a.r[3], dest_point = a.r[4];
  Capture capture(Command::Type::kResolve);
  Command& c = capture.command;
  c.r = a.r;
  c.f1 = a.f1;
  c.surfaces[0] = ReadBoundSurface(base, device, std::min(flags & 7u, 4u));
  if (texture) {
    // The destination texture's fetch constant (ObjectLayout::texture_fetch).
    c.has_texture = true;
    uint32_t fetch = texture + g_profile->objects.texture_fetch;
    for (uint32_t i = 0; i < 6; ++i) c.fetch[i] = Load32(base, fetch + 4 * i);
  }
  if (source_rect) {
    c.has_source_rect = true;
    for (uint32_t i = 0; i < 4; ++i) c.source_rect[i] = int32_t(Load32(base, source_rect + 4 * i));
  }
  if (dest_point) {
    c.has_dest_point = true;
    c.dest_point = {int32_t(Load32(base, dest_point)), int32_t(Load32(base, dest_point + 4))};
  }
  // The RB_COPY_DEST_INFO the call wrote: its last non-zero value (the library resets the copy registers
  // afterwards); the stencil a depth clear writes, from RB_DEPTH_CLEAR (D80).
  // UFC3MONS: also the bin-predicated writes (EndTiling's resolves run under SetPredication, one per tile).
  for (const auto* writes : {&scan.predicated_writes, &scan.writes}) {
    for (const auto& [reg, value] : *writes) {
      if (reg == kRbCopyDestInfo && value) c.dest_info = value;
      if (reg == kRbDepthClear) c.clear_stencil = value & 0xFF;
    }
  }
  // The clears after the copy (D80): the color (a D3DVECTOR4 at r10) and the depth surface.
  if ((flags & 0x100) && a.r[7]) {
    c.has_color = true;
    for (uint32_t i = 0; i < 4; ++i) c.color[i] = GuestFloat(base, a.r[7] + 4 * i);
  }
  if (flags & 0x200) c.surfaces[4] = ReadBoundSurface(base, device, 4);
  c.scene_caller = a.lr == g_profile->scene_resolve_caller &&
                   (!g_profile->scene_resolve_flags || flags == g_profile->scene_resolve_flags) &&
                   (!g_profile->scene_resolve_outer_caller || a.outer_lr == g_profile->scene_resolve_outer_caller);
  c.caller = a.lr;
}

// BeginTiling(dev, flags, count, tileRects*, clearColor*, Z (f1), stencil): the size of the image the tiles
// cover together.
void CaptureBeginTiling(const uint8_t* base, const Arguments& a) {
  constexpr uint32_t kMaxTiles = 32;  // EDRAM holds 2048 of its own tiles; games use two or three
  constexpr int32_t kMaxSize = 8192;  // the largest guest surface
  uint32_t count = a.r[2], rects = a.r[3];
  Capture capture(Command::Type::kBeginTiling);
  Command& c = capture.command;
  c.count = count;
  for (uint32_t i = 0; rects && i < std::min(count, kMaxTiles); ++i) {
    int32_t x2 = int32_t(Load32(base, rects + 16 * i + 8)), y2 = int32_t(Load32(base, rects + 16 * i + 12));
    c.width = std::max(c.width, uint32_t(std::clamp(x2, 0, kMaxSize)));
    c.height = std::max(c.height, uint32_t(std::clamp(y2, 0, kMaxSize)));
  }
}

// Query Issue(query, flags): the address its EVENT_WRITE_ZPD points at (see ExecuteQuery).
void CaptureQuery(const Arguments& a, const PacketScan& scan) {
  constexpr uint32_t kRbSampleCountAddr = 0x2325;
  uint32_t address = 0;
  for (const auto* writes : {&scan.writes, &scan.predicated_writes}) {
    for (const auto& [reg, value] : *writes) {
      if (reg == kRbSampleCountAddr) address = value;
    }
  }
  if (!address) return;
  Capture capture(Command::Type::kQuery);
  capture.command.r = a.r;
  capture.command.address = address;
}

// Present: the front buffer's fetch constant. The tracker's record goes too, so that it stays short in
// frames without draws.
void CapturePresent(StateTracker& tracker, const uint8_t* base) {
  Capture capture(Command::Type::kPresent);
  Command& c = capture.command;
  // The swap that shows this frame (D86): the game's Present has called VdSwap by now; one that calls it later
  // gets the next number all the same.
  if (g_present_with_swaps) {
    uint64_t issued = 0, executed = 0;
    g_graphics->GetSwapCounts(issued, executed);
    c.swap_tag = std::max(issued, g_last_swap_tag + 1);
    g_last_swap_tag = c.swap_tag;
  }
  tracker.TakeRecord(c.registers);
  if (g_front_buffer) {
    c.has_texture = true;
    uint32_t fetch = g_front_buffer + g_profile->objects.texture_fetch;
    for (uint32_t i = 0; i < 6; ++i) c.fetch[i] = Load32(base, fetch + 4 * i);
  }
}

}  // namespace

bool Initialize(const Profile& profile, rex::system::IGraphicsSystem* graphics, rex::ui::Window* window,
                const std::filesystem::path& cache_root) {
  g_profile = &profile;
  g_cache_root = cache_root;
  if (!REXCVAR_GET(native_x_renderer)) {
    return false;
  }
  // Before taking the window's swap chain: if the profile is incomplete, the Xenos path draws.
  if (!DeviceLayoutComplete(profile.device, "renderer")) {
    return false;
  }
  const ObjectLayout& o = profile.objects;
  if (o.texture_fetch == kUnknown || o.surface_info == kUnknown || o.surface_color_depth_info == kUnknown ||
      o.surface_size == kUnknown || !o.surface_width_minus_one.bits || !o.surface_height_minus_one.bits) {
    REXLOG_WARN("[native_x_renderer] renderer: the profile's object layout lacks the texture or surface fields; off");
    return false;
  }
  if (!graphics || !window) {
    REXLOG_ERROR("[native_x_renderer] renderer: needs the graphics system and the game's window; off");
    return false;
  }

  // The window can hold one swap chain: take it from the SDK's presenter. If NativeXRenderer cannot start, the
  // presenter gets it back and the Xenos path draws (D56: NativeXRenderer can be a game's default).
  window->SetPresenter(nullptr);
  auto device = std::make_unique<Device>();
  auto fall_back = [&](const char* reason) {
    g_blit = Blitter();
    device.reset();
    window->SetPresenter(graphics->presenter());
    REXLOG_ERROR("[native_x_renderer] renderer: {}; the Xenos path draws", reason);
    return false;
  };
  if (!device->Create(window)) {
    return fall_back("no Vulkan device or swap chain");
  }
  if (!g_blit.Initialize(device->device())) {
    return fall_back("could not initialize the Vulkan blit shaders");
  }
  if (rex::cvar::GetFlagByName("ufc_native_strict") == "true") {
    const double scale = REXCVAR_GET(native_x_renderer_resolution_scale);
    const auto max_texture = device->device()->GetAdapterInfo().Texture.MaxTexture2DDimension;
    const auto max_width = std::min(max_texture, device->max_viewport_width());
    const auto max_height = std::min(max_texture, device->max_viewport_height());
    const double width = profile.output_width * scale;
    const double height = profile.output_height * scale;
    if (scale > 0.0 && (scale < kLowestScale || width > max_width || height > max_height)) {
      REXLOG_ERROR("[native_x_renderer] requested internal resolution {:.0f}x{:.0f} exceeds supported limits {}x{}",
                   width, height, max_width, max_height);
      return fall_back("the selected internal resolution is unavailable on this Vulkan device");
    }
  }
  if (!REXCVAR_GET(native_x_renderer_keep_host_rendering) && !graphics->SetHostRendering(false)) {
    return fall_back("the graphics system cannot turn host rendering off (SDK patch missing?)");
  }
  // The SDK's backend draws nothing now. Its shader storage holds the Xenos path's pipelines, which the
  // runtime creates before the game starts: GRAW waited more than 14 s for 400 of them (D60).
  if (rex::cvar::Query<bool>("store_shaders") && rex::cvar::SetFlagByName("store_shaders", "false")) {
    REXLOG_INFO("[native_x_renderer] store_shaders set to false: the SDK's shader storage is for the Xenos path");
  }
  // The render scale (D37): the largest at which the game's image fits the output, which is the swap chain
  // (the monitor in fullscreen, the window's client area otherwise), at least 1, at most what the largest
  // texture allows; or the native_x_renderer_resolution_scale override.
  // Filling the output (D43): when the game widens its cameras, the scale is per axis, so that the image
  // has the output's aspect ratio; the vertical scale is the one computed or forced, and the horizontal one
  // follows from the output's aspect ratio. native_x_renderer_aspect (D104) asks for another ratio than the
  // output's: the image has that one, as large as fits the output, and the presentation centers it with bars.
  {
    const auto& output = device->swap_chain()->GetDesc();
    uint32_t guest_width = std::max(profile.output_width, 1u), guest_height = std::max(profile.output_height, 1u);
    double guest_aspect = double(guest_width) / guest_height;
    double output_aspect = (output.Width >= 16 && output.Height >= 16) ? double(output.Width) / output.Height : guest_aspect;
    double asked_aspect = REXCVAR_GET(native_x_renderer_aspect);
    double image_aspect = asked_aspect > 0.0 ? asked_aspect : output_aspect;
    // D158: allow dynamic aspect ratio (Hor+ / Vert+ + 16:9 centered 2D HUD in DrawPath) whenever fill_screen is on.
    bool fill = REXCVAR_GET(native_x_renderer_fill_screen) &&
                std::abs(image_aspect / guest_aspect - 1.0) > 0.01;
    double fit = fill ? std::min(double(output.Height) / guest_height,
                                 double(output.Width) / (guest_width * image_aspect / guest_aspect))
                      : std::min(double(output.Width) / guest_width, double(output.Height) / guest_height);
    double forced = REXCVAR_GET(native_x_renderer_resolution_scale);
    uint32_t max_dimension = device->device()->GetAdapterInfo().Texture.MaxTexture2DDimension;
    double factor = fill ? image_aspect / guest_aspect : 1.0;
    double max_scale =
        max_dimension ? double(max_dimension) / std::max(guest_width * std::max(factor, 1.0), double(guest_height))
                      : 1.0;
    double highest = std::max(max_scale, 1.0);
    // D175: a forced scale may go below 1 (the whole image below the game's resolution), down to kLowestScale; the one
    // from the output stays at least 1. UFC3MONS: 0.75 is the 540p internal resolution of the game's 720 lines.
    double lowest = forced > 0.0 ? std::min(kLowestScale / std::min(factor, 1.0), highest)
                                 : std::min(1.0 / std::min(factor, 1.0), highest);
    double scale = std::clamp(forced > 0.0 ? forced : fit, lowest, highest);
    // A taller output keeps the horizontal scale at least 1 (the vertical one grows instead).
    g_scale.y = float(scale);
    g_scale.x = float(scale * factor);
    g_aspect_factor = double(g_scale.x) / double(g_scale.y);
    SetAspectTextureProfile(g_aspect_factor >= 1.65 ? "32x9" : g_aspect_factor >= 1.18 ? "21x9" : "");
    REXLOG_INFO("[native_x_renderer] render scale {:.4f} x {:.4f} ({}{}): the game's {}x{} rendered at {}x{}, for a {}x{} "
                "output",
                g_scale.x, g_scale.y, forced > 0.0 ? "native_x_renderer_resolution_scale" : "from the output",
                fill ? fmt::format(", filling it: the game's cameras widened by {:.4f}", g_aspect_factor) : "",
                guest_width, guest_height, g_scale.HostWidth(guest_width), g_scale.HostHeight(guest_height),
                output.Width, output.Height);
  }
  g_below_guest = g_scale.x < 1.0f || g_scale.y < 1.0f;
  if (g_below_guest) {
    REXLOG_INFO("[native_x_renderer] the render scale is below 1 (D175): the targets of the game's {}x{} output at "
                "{}x{}, every smaller one at least at its own size (scale 1), the shadow maps at least at scale 1",
                profile.output_width, profile.output_height, g_scale.HostWidth(profile.output_width),
                g_scale.HostHeight(profile.output_height));
  }
  g_targets.Initialize(device->device(), g_scale);
  g_resolved.Initialize(device->device(), g_scale);
  // The shadow maps' scale (D92): at least native_x_renderer_shadow_scale on both axes, when that is above the render
  // scale; at most what the largest texture allows for a 2048x2048 map.
  {
    double asked = REXCVAR_GET(native_x_renderer_shadow_scale);
    if (g_below_guest) asked = std::max(asked, 1.0);  // D175
    uint32_t max_dimension = device->device()->GetAdapterInfo().Texture.MaxTexture2DDimension;
    double highest = max_dimension ? double(max_dimension) / 2048.0 : 1.0;
    double shadow = std::min(asked, highest);
    g_shadow_scaled = shadow > double(std::max(g_scale.x, g_scale.y));
    if (g_shadow_scaled) {
      g_shadow_scale.x = g_shadow_scale.y = float(shadow);
      g_targets.SetShadowScale(g_shadow_scale);
      g_resolved.SetShadowScale(g_shadow_scale);
      REXLOG_INFO("[native_x_renderer] shadow maps at scale {:.4f} (native_x_renderer_shadow_scale; the render scale is "
                  "{:.4f} x {:.4f}): a 1024x1024 map is {}x{} on the host",
                  shadow, g_scale.x, g_scale.y, g_shadow_scale.HostWidth(1024), g_shadow_scale.HostHeight(1024));
    }
  }
  // The alpha of 2_10_10_10_FLOAT resolves at the host's precision (D137), when the profile asks for it.
  g_float_7e3_full_alpha = profile.float_7e3_full_alpha && REXCVAR_GET(native_x_renderer_float_7e3_full_alpha);
  if (g_float_7e3_full_alpha) {
    REXLOG_INFO("[native_x_renderer] resolves of 2_10_10_10_FLOAT targets keep their alpha at the host's precision "
                "(D137)");
  }
  // The reduced copies of the screen at scale 1 (D127), when the profile asks for it and the render scale is above 1.
  g_unscaled_fractions = profile.unscaled_screen_fractions &&
                         REXCVAR_GET(native_x_renderer_unscaled_screen_fractions) && g_scale.scaled();
  if (g_unscaled_fractions) {
    REXLOG_INFO("[native_x_renderer] reduced copies of the screen at the game's resolution (D127): the surfaces of the "
                "{}x{} output divided by a whole number ({}x{}, {}x{}...) and the textures resolved through them at "
                "scale 1",
                profile.output_width, profile.output_height, profile.output_width / 2, profile.output_height / 2,
                profile.output_width / 4, profile.output_height / 4);
  }
  // Occlusion queries measured here and answered to the command processor (D32); without them it
  // reports its fake sample count. The SDK's occlusion_query_enable (on by default) decides, as on the Xenos
  // path: a game that turns it off keeps the fake count (D67). Unregistered (no GPU plugin): on.
  bool measure_queries = rex::cvar::GetFlagByName("occlusion_query_enable").empty() ||
                         rex::cvar::Query<bool>("occlusion_query_enable");
  g_queries_on = measure_queries && g_queries.Initialize(device->device()) &&
                 graphics->SetOcclusionQueryResolver(&OcclusionQueries::Resolve, &g_queries);
  // Samples are counted at the render scale and reported at the game's (D32, D37).
  g_queries.SetSampleScale(double(g_scale.x) * double(g_scale.y));
  if (!measure_queries) {
    REXLOG_INFO("[native_x_renderer] occlusion queries not measured (occlusion_query_enable = false): the command "
                "processor's fake sample count, as on the Xenos path");
  } else if (!g_queries_on) {
    REXLOG_WARN("[native_x_renderer] occlusion queries not measured (SDK patch 0003 missing, or no device support)");
  }
  // The guest's display gamma ramp (D36); without it the front buffer is presented as it is.
  g_gamma.Initialize(device->device(), graphics);
  // The filter that scales the image into the window, and sharpens it (D115).
  g_scaling.Initialize(device->device(), Scaling::ParseFilter(REXCVAR_GET(native_x_renderer_scaling)),
                       float(REXCVAR_GET(native_x_renderer_sharpness)));
  // The SDK's dialogs (D75): without them a game that asks for text (GRAW's new game) waits on a black screen.
  g_window = window;
  if (!g_overlay.Initialize(device->device(), device->swap_chain()->GetDesc().ColorBufferFormat)) {
    REXLOG_WARN("[native_x_renderer] the SDK's dialogs cannot be drawn (no overlay pipeline)");
  }
  // Antialiasing (D41), where the profile names the finished scene's resolve.
  {
    const std::string generation = REXCVAR_GET(native_x_renderer_frame_generation);
    bool nvidia_generation = false;
    if (generation == "double" || generation == "half") {
      g_half_rate = generation == "half";
      const uint32_t refresh = device->RefreshRate();
      if (!g_half_rate && refresh < 118 && !REXCVAR_GET(native_x_renderer_frame_generation_unsynced)) {
        // Two refreshes a frame on a slower display would slow the game itself down.
        REXLOG_WARN("[native_x_renderer] frame generation: off, \"double\" needs a display of 120 Hz or more (this one: "
                    "{} Hz)", refresh);
      } else {
        nvidia_generation = REXCVAR_GET(native_x_renderer_frame_generation_by) == "dlss" &&
                            g_framegen.Load(device->device(), true);
        g_frame_generation = nvidia_generation || g_framegen.Load(device->device());
      }
    }
    std::string name = REXCVAR_GET(native_x_renderer_antialiasing);
    const bool antialiasing_chosen = !name.empty() && name != "off";
    // UFC3MONS: host MSAA. Frame generation reads the screen's depth, which then has one sample.
    if (name == "msaa2" || name == "msaa4") {
      const uint32_t wanted = name == "msaa2" ? 2 : 4;
      const auto supported = [&](TEXTURE_FORMAT format) {
        return (device->device()->GetTextureFormatInfoExt(format).SampleCounts & SAMPLE_COUNT(wanted)) != 0;
      };
      const bool on = !g_frame_generation && supported(TEX_FORMAT_RGBA8_UNORM) &&
                      supported(TEX_FORMAT_D32_FLOAT_S8X24_UINT);
      name = on ? "off" : "smaa";
      if (on) {
        g_targets.SetSamples(wanted, profile.output_width, profile.output_height);
      }
      REXLOG_INFO("[native_x_renderer] antialiasing: {}",
                  on ? fmt::format("MSAA, {} samples per pixel of the screen", wanted)
                     : fmt::format("MSAA {}x not possible here ({}): SMAA", wanted,
                                   g_frame_generation ? "frame generation is on" : "the GPU lacks it"));
    }
    // DLSS or FSR 3.1 on the main 3D view, before the game's post-processing, in place of the antialiasing of the
    // finished scene: DLAA or FSR's native AA at the render resolution (D47, D116), or an upscaling mode from a lower
    // one (D49). SMAA where the provider is not available.
    using Provider = Upscaler::Provider;
    static constexpr struct {
      const char* name;
      Upscaler::Mode mode;
      Provider provider;
    } kTemporalModes[] = {{"dlaa", Upscaler::Mode::kDlaa, Provider::kDlss},
                          {"dlss_quality", Upscaler::Mode::kQuality, Provider::kDlss},
                          {"dlss_balanced", Upscaler::Mode::kBalanced, Provider::kDlss},
                          {"dlss_performance", Upscaler::Mode::kPerformance, Provider::kDlss},
                          {"dlss_ultra_performance", Upscaler::Mode::kUltraPerformance, Provider::kDlss},
                          {"fsr_native", Upscaler::Mode::kDlaa, Provider::kFsr},
                          {"fsr_quality", Upscaler::Mode::kQuality, Provider::kFsr},
                          {"fsr_balanced", Upscaler::Mode::kBalanced, Provider::kFsr},
                          {"fsr_performance", Upscaler::Mode::kPerformance, Provider::kFsr},
                          {"fsr_ultra_performance", Upscaler::Mode::kUltraPerformance, Provider::kFsr},
                          {"xess_native", Upscaler::Mode::kDlaa, Provider::kXess},
                          {"xess_quality", Upscaler::Mode::kQuality, Provider::kXess},
                          {"xess_balanced", Upscaler::Mode::kBalanced, Provider::kXess},
                          {"xess_performance", Upscaler::Mode::kPerformance, Provider::kXess},
                          {"xess_ultra_performance", Upscaler::Mode::kUltraPerformance, Provider::kXess}};
    for (const auto& entry : kTemporalModes) {
      if (name != entry.name) continue;
      uint32_t guest_width = std::max(profile.output_width, 1u), guest_height = std::max(profile.output_height, 1u);
      uint32_t width = g_scale.HostWidth(guest_width), height = g_scale.HostHeight(guest_height);
      g_upscaler.SetFrameGenerationInputs(g_frame_generation);
      g_temporal = g_upscaler.Initialize(device->device(), width, height, entry.mode, entry.provider);
      const char* provider = Upscaler::ProviderName(entry.provider);
      name = g_temporal ? "off" : "smaa";
      g_object_motion = g_temporal && REXCVAR_GET(native_x_renderer_object_motion);
      g_camera_vote = g_temporal && REXCVAR_GET(native_x_renderer_camera_vote);
      // D119: the main 3D view from the game's hooks, or found from the draws up to the profile's upscale point (with
      // the camera vote; an upscaling mode's reduced targets from the frame's start, D121). Neither: SMAA, as DLSS
      // would never run.
      std::string views = REXCVAR_GET(native_x_renderer_views);
      bool hooks = views == "hooks" || (views != "auto" && profile.view_hooks);
      g_auto_views = g_temporal && !hooks && profile.upscale_resolve_caller;
      if (g_auto_views) {
        g_camera_vote = true;
      } else if (g_temporal && !hooks) {
        REXLOG_WARN("[native_x_renderer] {}: the game marks no views and its profile names no upscale point (D119): "
                    "SMAA instead", g_upscaler.Name());
        g_temporal = false;
      }
      g_object_motion = g_object_motion && g_temporal;
      g_camera_vote = g_camera_vote && g_temporal;
      name = g_temporal ? "off" : "smaa";
      if (g_temporal && g_upscaler.upscales()) {
        g_reduced = true;
        g_reduced_scale.x = float(g_upscaler.input_width()) / float(guest_width);
        g_reduced_scale.y = float(g_upscaler.input_height()) / float(guest_height);
        g_targets.SetReducedScale(g_reduced_scale);
      }
      std::string what = !g_temporal ? fmt::format("{} not available, SMAA instead", provider)
                         : g_reduced ? fmt::format("{} (experimental, D53): the 3D view drawn at {}x{} (scale "
                                                   "{:.3f}x{:.3f}), upscaled to {}x{} by {}",
                                                   g_upscaler.Name(), g_upscaler.input_width(),
                                                   g_upscaler.input_height(), g_reduced_scale.x, g_reduced_scale.y,
                                                   width, height, provider)
                                     : fmt::format("{} (at the render resolution)", g_upscaler.Name());
      REXLOG_INFO("[native_x_renderer] antialiasing: {}{}{}", what,
                  g_temporal ? (g_object_motion ? ", with the motion of objects that move on their own"
                                            : ", with the camera's motion only")
                         : "",
                  g_auto_views    ? "; the main 3D view and the camera's motion found from the draws (D118, D119)"
                  : g_camera_vote ? "; the camera's motion from a vote of the main view's draws (D118)"
                                  : "");
    }
    // Frame generation without a temporal upscaler: its motion vectors and depth only.
    if (g_frame_generation && !g_temporal) {
      g_temporal = profile.upscale_resolve_caller &&
                   g_upscaler.Initialize(device->device(), g_scale.HostWidth(std::max(profile.output_width, 1u)),
                                         g_scale.HostHeight(std::max(profile.output_height, 1u)), Upscaler::Mode::kDlaa,
                                         Upscaler::Provider::kNone);
      g_auto_views = g_camera_vote = g_frame_generation = g_temporal;
      g_object_motion = g_temporal && REXCVAR_GET(native_x_renderer_object_motion);
    }
    if (g_frame_generation) {
      if (!g_half_rate && !REXCVAR_GET(native_x_renderer_frame_generation_unsynced)) device->ForceVsync(true);
      REXLOG_INFO("[native_x_renderer] frame generation: {}, {} (D123)", nvidia_generation ? "NVIDIA DLSS" : "AMD FSR 3.1",
                  g_half_rate ? "in place of every other frame of the game's" : "a frame between each two of the game's");
    }
    Antialiasing::Mode mode = Antialiasing::ParseMode(name);
    if (mode != Antialiasing::Mode::kOff && !profile.scene_resolve_caller) {
      REXLOG_INFO("[native_x_renderer] antialiasing: off, the game's profile names no scene resolve");
      mode = Antialiasing::Mode::kOff;
    }
    g_aa.Initialize(device->device(), mode);
    // D141: SMAA with edges in the alpha too, for any choice of antialiasing (FXAA keeps the alpha as it is).
    g_menu_aa.Initialize(device->device(),
                         antialiasing_chosen && profile.scene_resolve_caller ? Antialiasing::Mode::kSmaa
                                                                             : Antialiasing::Mode::kOff,
                         "antialiasing of pictures in frames without the 3D scene's copy (D141)", true);
  }
  g_timer.Initialize(device->device());
  g_timer.Begin(device->context());
  g_device = std::move(device);
  // Issue #51: proactively tighten texture/resolve budgets on 2 GB class GPUs (e.g. GT 930M, MX130)
  // so Vulkan does not exhaust device-local memory and fall back to black placeholder textures.
  g_low_vram_gpu = false;
  g_last_oom_recovery_frame = 0;
  if (g_device && g_device->device()) {
    const uint64_t local_vram = g_device->device()->GetAdapterInfo().Memory.LocalMemory;
    if (local_vram > 0 && local_vram <= (UINT64_C(2560) << 20)) {
      g_low_vram_gpu = true;
      // Issue #59: keep enough headroom on 2 GB GPUs (GT 930M, ~759 MB used vs 853 MB OOM ceiling)
      // so active crowd, referee, cameramen, blood decals, and CAF skin resolves are not prematurely
      // evicted while still staying safely below Vulkan device-local OOM.
      if (rex::cvar::Query<int32_t>("texture_cache_memory_limit_soft") > 192)
        rex::cvar::SetFlagByName("texture_cache_memory_limit_soft", "192");
      if (rex::cvar::Query<int32_t>("texture_cache_memory_limit_hard") > 224)
        rex::cvar::SetFlagByName("texture_cache_memory_limit_hard", "224");
      if (rex::cvar::Query<int32_t>("texture_cache_memory_limit_soft_lifetime") > 20)
        rex::cvar::SetFlagByName("texture_cache_memory_limit_soft_lifetime", "20");
      if (REXCVAR_GET(native_x_renderer_resolved_memory_mb) > 48)
        rex::cvar::SetFlagByName("native_x_renderer_resolved_memory_mb", "48");
      sdk::NextFrame();
      REXLOG_INFO("[native_x_renderer] low-VRAM GPU detected ({} MB dedicated): tightening texture/resolve caches "
                  "(soft=192 MB, hard=224 MB, lifetime=20s, resolved=48 MB)",
                  local_vram >> 20);
    }
  }
  g_registers = std::make_unique<rex::graphics::RegisterFile>();
  // The renderer's thread (D71), only where the command processor can wait for it before it signals the game
  // (SetSignalGate(nullptr) answers whether it can, and sets nothing).
  bool threaded = REXCVAR_GET(native_x_renderer_thread);
  if (threaded && !graphics->SetSignalGate(nullptr, nullptr)) {
    REXLOG_WARN("[native_x_renderer] the command processor has no signal gate (SDK patch 0006 missing): the renderer "
                "runs on the game's render thread");
    threaded = false;
  }
  // Presenting with the guest's swaps (D86): the renderer's thread, and the command processor's swap counts
  // (SDK patch 0008).
  g_graphics = graphics;
  if (REXCVAR_GET(native_x_renderer_present_with_swaps) && !g_frame_generation) {
    uint64_t issued = 0, executed = 0;
    if (!threaded) {
      REXLOG_WARN("[native_x_renderer] native_x_renderer_present_with_swaps needs the renderer's own thread: frames "
                  "are shown when the game calls Present");
    } else if (!graphics->GetSwapCounts(issued, executed)) {
      REXLOG_WARN("[native_x_renderer] the command processor does not count the guest's swaps (SDK patch 0008 "
                  "missing): frames are shown when the game calls Present");
    } else {
      g_present_with_swaps = true;
      g_last_swap_tag = issued;
      g_swaps_executed.store(executed, std::memory_order_relaxed);
    }
  }
  CommandQueue::Poller poller = nullptr;
  if (g_present_with_swaps) poller = [] { PresentPending(); };
  else poller = [] { PresentWhilePaused(); };
  g_queue.Start(threaded, &Execute, poller);
  if (threaded) {
    graphics->SetSignalGate([](void*) { g_queue.WaitIdle(); }, nullptr);
    std::atexit([] { g_queue.Stop(); });
  }
  if (g_present_with_swaps) {
    graphics->SetSwapObserver(
        [](void*, uint64_t executed) {
          g_swaps_executed.store(executed, std::memory_order_release);
          uint64_t pending = g_pending_swap.load(std::memory_order_relaxed);
          if (pending && executed >= pending) g_queue.Wake();
        },
        nullptr);
  }
  REXLOG_INFO("[native_x_renderer] renderer on: the SDK runs the command buffer for synchronization only; the "
              "renderer runs {}; frames are shown {}",
              threaded ? "on a thread of its own (D71)" : "on the game's render thread",
              g_present_with_swaps ? "when the command processor executes their swaps (D86)"
                                   : "when the game calls Present");
  return true;
}

void OnEnter(Call call, PPCContext& ctx, uint8_t* base, bool nested) {
  if (call == Call::kClearF) {
    // Captured right away (ClearF is also called from inside Clear): the bound targets are the ones to clear.
    CaptureClear(ctx, base);
    return;
  }
  if (nested) return;
  // The arguments of the calls the renderer acts on; the setters' are not needed (D72).
  switch (call) {
    case Call::kResolve:
    case Call::kPresent:
    case Call::kBeginTiling:
    case Call::kEndTiling:
    case Call::kQueryIssue:
      break;
    default:
      if (!(Info(call).flags & kDraw)) return;
      break;
  }
  g_call.call = call;
  g_call.r = {ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, ctx.r8.u32, ctx.r9.u32, ctx.r10.u32};
  g_call.f1 = ctx.f1.f64;
  g_call.lr = uint32_t(ctx.lr);
  g_call.outer_lr = call == Call::kResolve && g_profile->scene_resolve_outer_caller
                        ? OuterReturnAddress(base, ctx.r1.u32)
                        : 0;
  if (call == Call::kPresent) g_front_buffer = ctx.r4.u32;
}

void OnLeave(const TrackedCall& tracked, StateTracker& tracker, PPCContext& ctx, uint8_t* base) {
  (void)ctx;
  if (tracked.call != g_call.call) return;
  if (tracked.draw) {
    CaptureDraw(tracked, tracker, base);
    return;
  }
  switch (tracked.call) {
    case Call::kBeginTiling:
      CaptureBeginTiling(base, g_call);
      break;
    case Call::kEndTiling: {
      // UFC3MONS: EndTiling(dev, resolveFlags, resolveRects, destTexture, clearColor, Z, stencil, params) with a
      // destination resolves each tile's rectangle to the same place in it (UFC 3, XDK 20500: one Resolve per tile
      // inside, whose clears on all but the last tile only prepare the EDRAM for the next tile). The pass was drawn
      // once into targets of the whole size: one resolve of the whole image, with EndTiling's flags and clears, while
      // the tiled size still applies (before the EndTiling command).
      if (g_call.r[3]) {
        Arguments resolve = g_call;
        resolve.r = {g_call.r[0], g_call.r[1], 0, g_call.r[3], 0, 0, 0, g_call.r[4]};
        CaptureResolve(base, resolve, *tracked.scan);
      }
      Capture capture(Command::Type::kEndTiling);
      capture.command.on = false;  // its resolve is the one above
      break;
    }
    case Call::kResolve:
      CaptureResolve(base, g_call, *tracked.scan);
      break;
    case Call::kQueryIssue:
      if (g_queries_on) CaptureQuery(g_call, *tracked.scan);
      break;
    case Call::kPresent:
      CapturePresent(tracker, base);
      break;
    default:
      break;  // the call's state is in the tracker; nothing to do here
  }
}

void OnGapDraw(const TrackedCall& tracked, StateTracker& tracker, const uint8_t* base) {
  CaptureDraw(tracked, tracker, base);
}

void OnFrameEnd(uint32_t frame) {
  if (!g_device) return;
  Capture capture(Command::Type::kFrameEnd);
  capture.command.frame = frame;
  capture.command.captured = g_captured;
  g_captured = 0;
}

double AspectFactor() { return g_aspect_factor; }

bool RequestCapture(const std::string& path, uint32_t count) {
  if (!g_device || !count) return false;
  std::lock_guard lock(g_capture_mutex);
  g_capture_path = path;
  g_capture_count = count;
  g_capture_index = 0;
  g_capture_pending.store(true);
  return true;
}

void SetGameAspectBox(bool on) {
  HookCommand h;
  h.type = Command::Type::kAspectBox;
  h.on = on;
  AddHookCommand(h);
}

void BeginView(const float* scene_view_projection) {
  HookCommand h;
  h.type = Command::Type::kBeginView;
  h.has_matrix = scene_view_projection != nullptr;
  if (scene_view_projection) std::memcpy(h.matrix.data(), scene_view_projection, 16 * sizeof(float));
  AddHookCommand(h);
}

void EndViewGeometry() {
  HookCommand h;
  h.type = Command::Type::kEndViewGeometry;
  AddHookCommand(h);
}

namespace {

void ExecuteFrameEnd(const Command& c) {
  uint32_t frame = c.frame;
  FlushDrawDigest(g_frames_presented);  // UFC3MONS diagnostic: the frame that ends now
  ++g_frames_presented;
  {
    // UFC3MONS: the frame log's window, for the frame that starts now.
    const int32_t at = REXCVAR_GET(native_x_renderer_frame_log_at);
    const int32_t frames = std::max(1, REXCVAR_GET(native_x_renderer_frame_log_frames));
    const bool was = g_frame_log;
    g_frame_log = at > 0 && g_frames_presented >= uint32_t(at) && g_frames_presented < uint32_t(at + frames);
    if (REXCVAR_GET(native_x_renderer_frame_log_request)) {
      g_frame_log = true;
      rex::cvar::SetFlagByName("native_x_renderer_frame_log_request", "false");
    }
    if (g_frame_log) REXLOG_INFO("[nxr-frame] begin renderer frame {} (guest frame {})", g_frames_presented, frame);
    if (g_frame_log && !was) ufc_cp_log_lines.store(4000);  // the SDK's command processor logs its draws too ([sdk-cp])
    if (was && !g_frame_log) REXLOG_INFO("[nxr-frame] end of the frame log");
  }
  g_upload_ahead = REXCVAR_GET(native_x_renderer_upload_ahead);
  sdk::NextFrame();
  // Render targets and resolved textures unused for a minute are freed (D52): 3600 frames at 60 FPS, and as many
  // more as the frame rate since the last log is above that (D74; at 120 FPS 3600 frames were half a minute). The
  // resolved textures that still hold their resolve, only above native_x_renderer_resolved_memory_mb (D96).
  // Issue #51: on <= 2.5 GB VRAM GPUs use a 10s window (600 frames); if CreateTexture failed (OOM), immediately
  // reclaim unused targets/resolves/binding sets and tighten the SDK TextureCache LRU limits.
  {
    uint64_t unused_frames = g_low_vram_gpu ? 1800 : 3600;
    if (!g_low_vram_gpu && g_pacing.frames && g_pacing.interval_ms > 0) {
      unused_frames = std::max<uint64_t>(unused_frames, uint64_t(60000.0 * g_pacing.frames / g_pacing.interval_ms));
    }
    uint64_t keep_bytes = uint64_t(std::max(0, REXCVAR_GET(native_x_renderer_resolved_memory_mb))) << 20;
    Freed targets = g_targets.EndFrame(unused_frames), resolved = g_resolved.EndFrame(unused_frames, keep_bytes);
    if (targets.count || resolved.count) {
      if (g_draw) g_draw->TargetsChanged();
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: freed after a minute unused: {} render targets ({} MB), {} "
                  "resolved textures ({} MB); {} and {} left",
                  frame, targets.count, targets.bytes >> 20, resolved.count, resolved.bytes >> 20, g_targets.count(),
                  g_resolved.count());
    }
    if (g_draw && g_draw->TakeTextureOomFlag() &&
        (g_last_oom_recovery_frame == 0 || g_frames_presented >= g_last_oom_recovery_frame + 60)) {
      g_last_oom_recovery_frame = g_frames_presented;
      g_low_vram_gpu = true;
      if (rex::cvar::Query<int32_t>("texture_cache_memory_limit_soft") > 128)
        rex::cvar::SetFlagByName("texture_cache_memory_limit_soft", "128");
      if (rex::cvar::Query<int32_t>("texture_cache_memory_limit_hard") > 160)
        rex::cvar::SetFlagByName("texture_cache_memory_limit_hard", "160");
      if (rex::cvar::Query<int32_t>("texture_cache_memory_limit_soft_lifetime") > 10)
        rex::cvar::SetFlagByName("texture_cache_memory_limit_soft_lifetime", "10");
      if (REXCVAR_GET(native_x_renderer_resolved_memory_mb) > 24)
        rex::cvar::SetFlagByName("native_x_renderer_resolved_memory_mb", "24");
      sdk::NextFrame();
      uint32_t dropped = g_draw->ReclaimUnusedBindings(g_frames_presented, 8);
      Freed oom_t = g_targets.EndFrame(8, true), oom_r = g_resolved.EndFrame(8, 0, true);
      if (oom_t.count || oom_r.count) g_draw->TargetsChanged();
      if (g_device && g_device->context()) g_device->context()->Flush();
      if (g_device && g_device->device()) g_device->device()->ReleaseStaleResources();
      REXLOG_WARN("[native_x_renderer] frame {}: low-VRAM OOM recovery reclaimed {} targets ({} MB), {} resolved "
                  "({} MB), {} binding sets; tightened texture cache to 128/160 MB",
                  frame, oom_t.count, oom_t.bytes >> 20, oom_r.count, oom_r.bytes >> 20, dropped);
    }
  }
  // The frame was submitted at Present: collect the occlusion query results that arrived.
  if (g_queries_on) g_queries.Poll();
  DrawPath::Stats draws = g_draw ? g_draw->TakeStats() : DrawPath::Stats{};
  g_creation.analyses.Merge(draws.analyses);
  g_creation.translations.Merge(draws.translations);
  g_creation.pipelines.Merge(draws.pipelines);
  g_creation.translating_draws += draws.translating;
  g_creation.compiling_draws += draws.compiling;
  g_creation.waited_draws += draws.waited;
  g_creation.steady_skipped += draws.steady_skipped;
  g_creation.waited_ms += draws.waited_ms;
  g_creation.max_waited_ms = std::max(g_creation.max_waited_ms, draws.max_waited_ms);
  ++g_uploads.frames;
  g_uploads.copies += draws.copies;
  g_uploads.max_copies = std::max<uint64_t>(g_uploads.max_copies, draws.copies);
  g_uploads.uploaded_bytes += draws.uploaded_bytes;
  g_uploads.unchanged_bytes += draws.unchanged_bytes;
  g_uploads.unwatched_hashed_bytes += draws.unwatched_hashed_bytes;
  g_uploads.unwatched_pages = draws.unwatched_pages;
  g_uploads.unwatched_copy_bytes = draws.unwatched_copy_bytes;
  g_uploads.ahead_batches += draws.ahead_batches;
  g_uploads.ahead_draws += draws.ahead_draws;
  g_motion.matched += draws.motion_matched;
  g_motion.moved += draws.motion_moved;
  g_motion.drawn += draws.motion_drawn;
  g_motion.camera += draws.motion_camera;
  g_motion.max_drawn = std::max<uint64_t>(g_motion.max_drawn, draws.motion_drawn);
  if (g_frames_presented == 1 || g_frames_presented % 600 == 0) {
    REXLOG_INFO("[native_x_renderer] renderer: frame {}: {} clears, {} resolves ({} skipped); {} render targets, {} "
                "resolve targets ({} invalidated by guest memory changes, {} kept with their memory unchanged, {} written while being kept; {} fetches in "
                "600 frames read guest memory a resolve had written)",
                frame, g_stats.clears, g_stats.resolves, g_stats.skipped_resolves, g_targets.count(),
                g_resolved.count(), g_resolved.TakeInvalidated(), g_resolved.TakeKept(), g_resolved.TakeKeptRaced(), g_resolved.TakeGoneReads());
    REXLOG_INFO("[native_x_renderer] renderer: frame {}: resolve write-back since the last report: {} resolves, {} KB, "
                "{} skipped, {:.2f} ms ({:.2f} ms copying and waiting)", frame, g_readback.resolves, g_readback.bytes / 1024, g_readback.skipped,
                g_readback.ms, g_readback.wait_ms);
    g_readback = {};
    FrameTimer::Result gpu = g_timer.Take();
    REXLOG_INFO("[native_x_renderer] renderer: frame {}: {} draw calls, {} drawn, {} without targets, {} failed, {} waiting for "
                "their pipeline; "
                "{} KB uploaded in {} copies; textures: {} resolved, {} guest, {} placeholders (and {} for the "
                "other dimension); {} texture and sampler bindings set, shader resources committed in {} draws "
                "(binding sets: {} created, {} kept, D111); {} "
                "shaders, {} pipelines; GPU {:.2f} ms average, {:.2f} ms max over {} frames ({} more than 32 frames "
                "late)",
                frame, draws.draws, draws.drawn, draws.no_targets, draws.failed, draws.compiling,
                draws.uploaded_bytes >> 10,
                draws.copies, draws.textures_resolved, draws.textures_guest, draws.textures_placeholder,
                draws.textures_other_dimension, draws.bindings_set, draws.committed, draws.binding_sets_created,
                draws.binding_sets_kept,
                g_draw ? g_draw->shader_count() : 0, g_draw ? g_draw->pipeline_count() : 0, gpu.average_ms,
                gpu.max_ms, gpu.frames, gpu.late);
    if (g_aa.mode() != Antialiasing::Mode::kOff) {
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: antialiasing ({}) applied {} times in {} frames", frame,
                  Antialiasing::ModeName(g_aa.mode()), g_aa.TakeApplied(), g_uploads.frames);
    }
    if (g_scaling.active()) {
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: scaling into the window applied {} times in {} frames",
                  frame, g_scaling.TakeApplied(), g_uploads.frames);
    }
    if (g_temporal) {
      uint32_t applied = g_upscaler.TakeApplied();
      double n = std::max(double(applied), 1.0);
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: {} applied {} times in {} frames; object motion (D48), "
                  "per application: {:.0f} draws matched with the last frame's, {:.0f} moved, {:.0f} motion draws "
                  "({} max), {:.0f} with the camera's motion (D120)",
                  frame, g_upscaler.Name(), applied, g_uploads.frames, g_motion.matched / n,
                  g_motion.moved / n, g_motion.drawn / n, g_motion.max_drawn, g_motion.camera / n);
      g_motion = {};
      if (g_frame_generation) {
        FrameGeneration::Stats generation = g_framegen.TakeStats();
        OverlayMotion::Stats overlay = g_overlay_motion.TakeStats();
        REXLOG_INFO("[native_x_renderer] renderer: frame {}: frame generation (D123): {} frames generated, {} game "
                    "frames without one; the game's frames {:.2f} ms apart; the 2D layer's motion (D124): {} draws, "
                    "{} matched with the last frame's",
                    frame, generation.generated, generation.skipped, g_game_frame_ms, overlay.draws, overlay.matched);
      }
      if (g_camera_vote) {
        double voted = std::max(double(g_vote_stats.voted), 1.0);
        REXLOG_INFO("[native_x_renderer] renderer: frame {}: camera vote (D118): {} of {} views voted, {:.0f} offers "
                    "and {:.0f} votes for the winner per view; its difference from the view hook's: {:.3f} px average, "
                    "{:.3f} px max ({} views compared)",
                    frame, g_vote_stats.voted, g_vote_stats.applications, g_vote_stats.offers / voted,
                    g_vote_stats.votes / voted,
                    g_vote_stats.compared ? g_vote_stats.difference / g_vote_stats.compared : 0.0,
                    g_vote_stats.max_difference, g_vote_stats.compared);
        g_vote_stats = {};
      }
    }
    if (g_uploads.frames) {
      double n = double(g_uploads.frames);
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: per frame, {:.1f} buffer copies average, {} max; guest memory "
                  "{:.0f} KB copied, {:.0f} KB requested again but unchanged (not copied); {} pages rewritten every "
                  "frame left unwatched (D97), {:.0f} KB of them compared per frame (their copy on the CPU {} MB, "
                  "D110); uploads ahead (D98): {:.1f} batches per frame, {:.1f} draws each",
                  frame, g_uploads.copies / n, g_uploads.max_copies, g_uploads.uploaded_bytes / n / 1024,
                  g_uploads.unchanged_bytes / n / 1024, g_uploads.unwatched_pages,
                  g_uploads.unwatched_hashed_bytes / n / 1024, g_uploads.unwatched_copy_bytes >> 20,
                  g_uploads.ahead_batches / n,
                  g_uploads.ahead_batches ? double(g_uploads.ahead_draws) / g_uploads.ahead_batches : 0.0);
      g_uploads = {};
    }
    if (g_draw) {
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: since the start, {} guest texture loads ({} MB), {} skipped "
                  "(data unchanged), {} written while loaded (loaded again), {} textures not created (unsupported "
                  "format); {} guest textures on the host ({} MB)",
                  frame, g_draw->texture_loads(), g_draw->texture_loaded_bytes() >> 20, g_draw->texture_loads_unchanged(),
                  g_draw->texture_loads_written(), g_draw->textures_unsupported(), g_draw->texture_count(), g_draw->texture_host_bytes() >> 20);
    }
    // Device memory (D55): what DiligentCore's memory manager has in use and in its pages, next to what
    // NativeXRenderer knows it holds. Used below allocated is memory kept in partly empty pages; used above
    // the parts is memory held by something else (released resources still referenced, among others).
    if (RefCntAutoPtr<IRenderDeviceVk> vulkan{g_device->device(), IID_RenderDeviceVk}) {
      Uint64 used = 0, allocated = 0, host_used = 0, host_allocated = 0;
      Uint32 pages = 0;
      vulkan->GetMemoryUsage(&used, &allocated, &host_used, &host_allocated, &pages);
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: device memory {} MB used in {} MB of pages ({} pages), "
                  "host-visible {} MB in {} MB; of it: guest textures {} MB, render targets {} MB ({}), resolved "
                  "textures {} MB ({})",
                  frame, used >> 20, allocated >> 20, pages, host_used >> 20, host_allocated >> 20,
                  g_draw ? g_draw->texture_host_bytes() >> 20 : 0, g_targets.bytes() >> 20, g_targets.count(),
                  g_resolved.bytes() >> 20, g_resolved.count());
    }
    if (g_pacing.frames) {
      double n = g_pacing.frames;
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: frame interval {:.2f} ms average, {:.2f} ms max; renderer "
                  "CPU {:.2f} ms per frame; waiting for the GPU {:.2f} ms per frame, {:.2f} ms max",
                  frame, g_pacing.interval_ms / n, g_pacing.max_interval_ms,
                  (g_pacing.renderer_ms + double(g_pacing.renderer_ticks) * MsPerTick()) / n,
                  g_pacing.wait_ms / n, g_pacing.max_wait_ms);
      if (g_present_with_swaps) {
        REXLOG_INFO("[native_x_renderer] renderer: frame {}: shown with the guest's swaps (D86): {} at their swap, {} "
                    "before it (two newer frames waiting), {} after waiting {} ms for it; {} skipped (a newer one's "
                    "swap had executed too)",
                    frame, g_pacing.at_swap, g_pacing.before_swap, g_pacing.timed_out, kSwapTimeout.count(),
                    g_pacing.skipped);
      }
      if (g_queue.threaded()) {
        CommandQueue::Waits producer = g_queue.TakeProducerWaits(), gate = g_queue.TakeGateWaits();
        REXLOG_INFO("[native_x_renderer] renderer: frame {}: on its own thread (D71): {} commands in the last frame; "
                    "per frame, the game's thread waited {:.2f} ms for room in the queue ({:.1f} times), the command "
                    "processor {:.2f} ms at its signals ({:.1f} times); {} inline draws' data restored",
                    frame, c.captured, producer.ms / n, producer.count / n, gate.ms / n, gate.count / n,
                    draws.inline_restored);
      }
    }
    REXLOG_INFO("[native_x_renderer] renderer: frame {}: created on the render thread: {} shader analyses ({:.1f} ms, "
                "max {:.1f}), {} pipelines ({:.1f} ms, max {:.1f}); on worker threads: {} translations ({:.1f} ms, "
                "max {:.1f}); draws skipped: {} while a shader was translated, {} while their pipeline compiled; "
                "offscreen draws that waited for theirs (D101): {} ({:.1f} ms, max {:.1f}), of steady passes that "
                "did not (D126): {}",
                frame, g_creation.analyses.count, g_creation.analyses.ms, g_creation.analyses.max_ms,
                g_creation.pipelines.count, g_creation.pipelines.ms, g_creation.pipelines.max_ms,
                g_creation.translations.count, g_creation.translations.ms, g_creation.translations.max_ms,
                g_creation.translating_draws, g_creation.compiling_draws, g_creation.waited_draws,
                g_creation.waited_ms, g_creation.max_waited_ms, g_creation.steady_skipped);
    g_creation = {};
    if (g_device->pipeline_library()) {
      const std::array<uint32_t, 5> library = g_device->PipelineLibraryStats();
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: pipelines linked from parts (D132), since the start: {} parts "
                  "made, {} reused, {} pipelines linked, {} replaced by their whole pipeline, {} made whole for want "
                  "of parts",
                  frame, library[0], library[1], library[2], library[3], library[4]);
    }
    if (g_queries_on) {
      OcclusionQueries::Stats q = g_queries.TakeStats();
      // The first few addresses (GRAW has hundreds).
      std::string max;
      size_t listed = 0;
      for (const auto& [address, samples] : q.max_samples) {
        if (listed++ == 8) break;
        max += fmt::format(" {:#x}: {}", address, samples);
      }
      REXLOG_INFO("[native_x_renderer] renderer: frame {}: occlusion queries: {} begun ({} most in a frame, {} over the "
                  "frame's budget), {} ended, {} results arrived for {} addresses (most samples per query:{}{}); {} "
                  "answered to the command processor, {} before any result",
                  frame, q.begun, q.most_in_a_frame, q.over_budget, q.ended, q.arrived, q.max_samples.size(),
                  max.empty() ? " none" : max, q.max_samples.size() > 8 ? " ..." : "", q.answered, q.unanswered);
    }
    Device::FenceState fences = g_device->GetFenceState();
    REXLOG_INFO("[native_x_renderer] renderer: frame {}: frames presented {}, completed {}; DiligentCore queue fence "
                "next {}, completed {}",
                frame, fences.frames_presented, fences.frames_completed, fences.queue_next, fences.queue_completed);
    // DiligentCore ignores Vulkan errors in release builds: after VK_ERROR_DEVICE_LOST, waits return at once
    // (frames look complete) while the queue fence stops advancing (it only reads fence status).
    static bool reported_loss = false;
    if (!reported_loss && fences.queue_next - fences.queue_completed > 64) {
      reported_loss = true;
      REXLOG_ERROR("[native_x_renderer] DiligentCore's command queue is {} submissions behind while frames complete: "
                   "the Vulkan device is probably lost (DiligentCore does not report it in release builds)",
                   fences.queue_next - fences.queue_completed);
    }
    auto last_present = g_pacing.last_present;
    g_pacing = {};
    g_pacing.last_present = last_present;
  }
  if (g_draw) g_draw->EndFrame(!g_frame_skipped);
  g_stats = {};
}

void Execute(Command& c) {
  // Before every command; the timeout is checked one command in 16, a few microseconds apart (D139: a clock read per
  // command was 0.4 % of the renderer thread).
  static uint32_t pending_polls = 0;
  if (g_pending_count) PresentPending(false, (++pending_polls & 15) == 0);
  // A command past the last uploads-ahead window (D98): its data is no longer known to be as the window found it.
  if (g_draw && g_queue.running_index() >= g_ahead_until) g_draw->EndAheadWindow();
  ApplyRecord(c.registers.data(), c.registers.size(), g_registers->values);
  switch (c.type) {
    case Command::Type::kDraw:
      ExecuteDraw(c);
      break;
    case Command::Type::kClear:
      ExecuteClear(c);
      break;
    case Command::Type::kResolve:
      ExecuteResolve(c);
      break;
    case Command::Type::kBeginTiling:
      ExecuteBeginTiling(c);
      break;
    case Command::Type::kEndTiling:
      ExecuteEndTiling(c);
      break;
    case Command::Type::kQuery:
      ExecuteQuery(c);
      break;
    case Command::Type::kPresent:
      ExecutePresent(c);
      break;
    case Command::Type::kFrameEnd:
      ExecuteFrameEnd(c);
      break;
    case Command::Type::kBeginView:
      ExecuteBeginView(c);
      break;
    case Command::Type::kEndViewGeometry:
      ExecuteEndViewGeometry();
      break;
    case Command::Type::kAspectBox:
      ExecuteAspectBox(c);
      break;
    case Command::Type::kNone:
      break;
  }
}

}  // namespace

}  // namespace native_x_renderer::renderer
