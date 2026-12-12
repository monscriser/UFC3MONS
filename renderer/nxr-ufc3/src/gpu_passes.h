// NativeXRenderer - GPU time by kind of pass (a diagnostic, UFC3MONS).
//
// With native_x_renderer_gpu_passes on, one frame in 60 is timed pass by pass: a duration query from one change of
// render targets to the next. Every 600 frames the averages are logged, the longest first.

#pragma once

#include <cstdint>

#include "DeviceContext.h"
#include "RenderDevice.h"
#include "TextureView.h"

namespace native_x_renderer::gpu_passes {

// Duration queries the device needs for it (0 while the setting is off), read when the device is created.
uint32_t QueryCount();
// The frame that starts now.
void BeginFrame(Diligent::IRenderDevice* device, Diligent::IDeviceContext* context);
// Before the commands are submitted at Present.
void EndFrame(Diligent::IDeviceContext* context);
// The commands from here on write `target`; `kind` is a string literal.
void Pass(Diligent::IDeviceContext* context, const char* kind, Diligent::ITextureView* target);

}  // namespace native_x_renderer::gpu_passes
