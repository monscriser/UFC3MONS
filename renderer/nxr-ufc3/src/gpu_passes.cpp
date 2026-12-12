// NativeXRenderer - see gpu_passes.h.

#include "gpu_passes.h"

#include <rex/cvar.h>
#include <rex/logging.h>

#include <fmt/format.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "GraphicsAccessories.hpp"
#include "Query.h"
#include "RefCntAutoPtr.hpp"
#include "Texture.h"

REXCVAR_DEFINE_BOOL(native_x_renderer_gpu_passes, false, "NativeXRenderer",
                    "Diagnostic: the GPU time of each kind of pass is logged every 600 frames (read when the renderer "
                    "starts)");

namespace native_x_renderer::gpu_passes {

using namespace Diligent;

namespace {
constexpr uint32_t kMaxPasses = 480;
struct Pending {
  const char* kind;
  TextureDesc desc;
};
struct Total {
  double ms = 0.0;
  uint32_t passes = 0;
};
std::vector<RefCntAutoPtr<IQuery>> g_queries;
std::vector<Pending> g_passes;
std::map<std::string, Total> g_totals;
uint32_t g_frame = 0, g_sampled = 0, g_dropped = 0;
bool g_recording = false, g_waiting = false;
const char* g_kind = nullptr;
ITextureView* g_target = nullptr;

void Read() {
  for (size_t i = 0; i < g_passes.size(); ++i) {
    QueryDataDuration data;
    if (!g_queries[i]->GetData(&data, sizeof(data), true) || !data.Frequency) {
      g_queries[i]->Invalidate();
      ++g_dropped;
      continue;
    }
    const TextureDesc& d = g_passes[i].desc;
    Total& total = g_totals[fmt::format("{} {}x{} {} {}x", g_passes[i].kind, d.Width, d.Height,
                                        GetTextureFormatAttribs(d.Format).Name, d.SampleCount)];
    total.ms += double(data.Duration) * 1000.0 / double(data.Frequency);
    ++total.passes;
  }
  g_passes.clear();
  g_waiting = false;
  ++g_sampled;
}

void Log() {
  if (!g_sampled) return;
  std::vector<std::pair<std::string, Total>> sorted(g_totals.begin(), g_totals.end());
  std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second.ms > b.second.ms; });
  double sum = 0.0;
  for (const auto& [name, total] : sorted) sum += total.ms;
  REXLOG_INFO("[nxr-gpu-passes] frame {}: {:.3f} ms per frame over {} frames, {} passes unread", g_frame,
              sum / g_sampled, g_sampled, g_dropped);
  for (size_t i = 0; i < std::min<size_t>(sorted.size(), 24); ++i) {
    REXLOG_INFO("[nxr-gpu-passes]   {:.3f} ms in {:.1f} passes: {}", sorted[i].second.ms / g_sampled,
                double(sorted[i].second.passes) / g_sampled, sorted[i].first);
  }
  g_totals.clear();
  g_sampled = g_dropped = 0;
}
}  // namespace

uint32_t QueryCount() { return REXCVAR_GET(native_x_renderer_gpu_passes) ? kMaxPasses : 0; }

void BeginFrame(IRenderDevice* device, IDeviceContext* context) {
  static const bool enabled = QueryCount() != 0;
  if (!enabled) return;
  ++g_frame;
  if (g_waiting && g_frame % 60 == 30) Read();
  if (g_frame % 600 == 0) Log();
  if (g_frame % 60 || g_waiting) return;
  if (g_queries.empty()) {
    g_queries.resize(kMaxPasses);
    for (auto& query : g_queries) {
      QueryDesc desc;
      desc.Name = "NativeXRenderer pass time";
      desc.Type = QUERY_TYPE_DURATION;
      device->CreateQuery(desc, &query);
      if (!query) return;
    }
  }
  if (!g_queries.back()) return;
  g_recording = true;
  g_kind = nullptr;
  g_target = nullptr;
}

void EndFrame(IDeviceContext* context) {
  if (!g_recording) return;
  if (!g_passes.empty()) context->EndQuery(g_queries[g_passes.size() - 1]);
  g_recording = false;
  g_waiting = true;
}

void Pass(IDeviceContext* context, const char* kind, ITextureView* target) {
  if (!g_recording || !target || (kind == g_kind && target == g_target) || g_passes.size() >= kMaxPasses) return;
  if (!g_passes.empty()) context->EndQuery(g_queries[g_passes.size() - 1]);
  g_kind = kind;
  g_target = target;
  g_passes.push_back({kind, target->GetTexture()->GetDesc()});
  context->BeginQuery(g_queries[g_passes.size() - 1]);
}

}  // namespace native_x_renderer::gpu_passes
