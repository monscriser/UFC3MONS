#pragma once
// The drawer that shows the dialogs now: Vulkan Native puts its own in place of the SDK's, and each one only shows the
// textures it made. The SDK keeps it private, so it is reached the way explicit instantiation allows.
#include <rex/ui/imgui_drawer.h>

namespace ufc {
rex::ui::ImmediateDrawer* UiDrawer(rex::ui::ImGuiDrawer& drawer);
template <auto Member>
struct UiDrawerAccess {
  friend rex::ui::ImmediateDrawer* UiDrawer(rex::ui::ImGuiDrawer& drawer) { return drawer.*Member; }
};
template struct UiDrawerAccess<&rex::ui::ImGuiDrawer::immediate_drawer_>;
}  // namespace ufc
