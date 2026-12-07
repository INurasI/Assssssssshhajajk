// Mini Ninjas Vulkan backend of the universal x360 renderer interface (Phase 3).
//
// Provenance: new file (GPL-3.0-or-later) of the Mini Ninjas Android port.
// Architecture per StevensND/nfsmw-nx `nfsmw_nativo_*` (BSD-3 patterns of the
// rexglue SDK `rex/x360` headers: a render target is one image per
// (base, format, pitch), a resolved texture is one image per destination
// address, and the Swap looks the frontbuffer up through its fetch constant).
// Implements rex::x360::DestinosNativos (BSD-3, nx-mod/rexglue-sdk-nx) on top
// of rex::ui::vulkan; the game logic (region -> full-frame expansion, MSAA
// extents, resolve-swap) is ported from the deko3d backend's documented
// behaviour and mini-ninjas-nx's minininjas_full_frame.h checks.

#pragma once

#include <memory>

namespace rex::memory {
class Memory;
}
namespace rex::ui {
class GraphicsProvider;
}
namespace rex::x360 {
class DestinosNativos;
}

namespace minininjas::gpu {

// Creates the Vulkan DestinosNativos backend (the Android counterpart of
// rex::x360::CrearDestinosDeko3d). Returns null on failure (logged).
std::unique_ptr<rex::x360::DestinosNativos> CrearDestinosVulkan(
    rex::ui::GraphicsProvider* proveedor, rex::memory::Memory* memoria);

}  // namespace minininjas::gpu
