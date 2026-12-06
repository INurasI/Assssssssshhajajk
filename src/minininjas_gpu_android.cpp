// Mini Ninjas graphics system for the Android build.
//
// Counterpart of src/minininjas_gpu.cpp (the Switch deko3d ring reader). The
// game logic (recompiled PPC, coroutines, native helpers, audio fixes) is
// identical on both targets; only the IGraphicsSystem implementation changes.
//
// Phase 2 of docs/INTEGRATION.md: first frames through the SDK's generic
// Vulkan Xenos command processor (BSD-3, rex::graphics::vulkan, kept in
// sdk/src/graphics/vulkan). The game-specific PM4 optimizations of the deko3d
// RingGraphicsSystem (full-frame region, MSAA extents, grass shader patch,
// .dslib shader library) are ported in Phase 3 onto a native Vulkan ring
// reader; until then shaders are translated at runtime by the SDK translator.
//
// Provenance: new file (GPL-3.0-or-later) of the Mini Ninjas Android port.

#include "minininjas_gpu.h"

#include <rex/graphics/vulkan/graphics_system.h>
#include <rex/logging.h>

namespace minininjas::gpu {

std::unique_ptr<rex::system::IGraphicsSystem> CreateGraphicsSystem() {
  auto system = std::make_unique<rex::graphics::vulkan::VulkanGraphicsSystem>();
  REXLOG_INFO("[gpu] Android: Vulkan Xenos command processor (generic path)");
  return system;
}

}  // namespace minininjas::gpu
