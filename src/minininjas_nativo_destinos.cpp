// Mini Ninjas Vulkan backend of rex::x360::DestinosNativos (Phase 3 core).
//
// Provenance: new file (GPL-3.0-or-later) of the Mini Ninjas Android port.
// Design per StevensND/nfsmw-nx `nfsmw_nativo_*` (3-slot frames, resolve-swap:
// a resolved texture is registered per destination address and the Swap finds
// the frontbuffer through fetch constant 0). Register decode reuses the BSD-3
// SDK helpers rex/x360/decodificador.h; region -> full-frame expansion and the
// 4x MSAA surface checks reuse rex/x360/deko/minininjas_full_frame.h (portable
// constexpr). The GPU submission seams (image creation, untiling, blits) are
// the next increment: they port from the BSD-3 deko backend
// (sdk/src/x360/deko/destinos.cpp, dibujos.cpp, texturas.cpp) onto
// rex::ui::vulkan + rex/graphics/vulkan, per docs/INTEGRATION.md Phase 3.

#include "minininjas_nativo_destinos.h"

#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/ui/presenter.h>
#include <rex/x360/destinos.h>
#include <rex/x360/deko/minininjas_full_frame.h>
#include <rex/x360/decodificador.h>
#include <rex/x360/peticion.h>

namespace minininjas::gpu {
namespace {

namespace g = rex::graphics;

// One resolved texture: the destination of a copy, found by the Swap through
// its physical base address. The raw registers are kept for the GPU seam.
struct TexturaResuelta {
  rex::x360::RegistrosCopia registros;
  uint64_t version = 0;       // bumped on every re-resolve of the same base
  uint32_t ancho = 0, alto = 0;  // logical extent of the resolved image
  bool full_frame = false;    // region expanded to the full frame (Mini Ninjas 4x tiles)
  uint32_t msaa = 0;          // 0 = 1x, 1 = 2x, 2 = 4x (RB_SURFACE_INFO >> 16) & 3
};

class DestinosVulkan final : public rex::x360::DestinosNativos {
 public:
  explicit DestinosVulkan(rex::ui::GraphicsProvider* proveedor, rex::memory::Memory* memoria)
      : proveedor_(proveedor), memoria_(memoria) {
    // Phase 4 (zero-alloc ring thread): reserve the stores once.
    resueltas_.reserve(64);
    oclusion_activa_.reserve(8);
  }
  ~DestinosVulkan() override = default;

  // --- C2: copies (resolve and/or clear) --------------------------------------

  bool Copiar(const rex::x360::RegistrosCopia& r) override {
    std::lock_guard<std::mutex> guard(mutex_);
    const uint32_t base = r.rb_copy_dest_base & 0x1FFFFFFFu;
    if (!base) {
      ++rechazos_;
      return false;
    }
    TexturaResuelta& t = resueltas_[base];
    t.version = ++version_;
    t.registros = r;
    // RB_SURFACE_INFO: pitch in the low bits; the 4x title-scene tiles can be
    // 720 guest pixels tall (1440 samples) - see the deko backend's setup.
    const uint32_t superficie = r.rb_surface_info;
    t.msaa = (superficie >> 16) & 0x3;
    const uint32_t por_x = 1u << t.msaa;
    t.ancho = ((superficie & 0x3FFFu)) * por_x;
    t.alto = ((superficie >> 26) ? (superficie >> 26) : 1u) * por_x;  // height/8 field, expanded below
    // Region -> full-frame: the Mini Ninjas 4x-tile scene resolves through
    // surface 0x14020500 with color 0; ported from mini-ninjas-nx's checks
    // (rex/x360/deko/minininjas_full_frame.h, portable constexpr).
    t.full_frame = rex::x360::minininjas_full_frame::Matches(
        true, false, superficie, r.rb_color_info[0], r.rb_depth_info) ||
                   rex::x360::minininjas_full_frame::IsFullWidth4x(superficie);
    const bool depth = (r.rb_copy_control & 0x3) == 0x2;  // kCopyControlDepth
    if (depth) {
      ++copias_profundidad_;
    }
    if (r.rb_copy_control & 0x1u) {  // copy engine engaged: a real copy
      ++copias_;
    } else {
      ++borrados_;  // clear only
    }
    // TODO(phase-3, GPU seam): create/resolve the Vulkan image per
    // (base, format, pitch) and copy the rectangle - port from the BSD-3 deko
    // backend's Copiar3D/texturas.cpp onto rex/graphics/vulkan texture_cache.
    return true;
  }

  // --- C2: presentation -------------------------------------------------------

  bool Presentar(rex::ui::Presenter* presentador, const rex::x360::TexturaSwap& swap,
                 uint32_t ancho, uint32_t alto) override {
    std::lock_guard<std::mutex> guard(mutex_);
    // VdSwap writes the frontbuffer descriptor into fetch constant 0; the
    // renderer reads the frontbuffer's physical address from swap.dword[1]
    // (rex/x360/destinos.h, LeerTexturaSwap).
    const uint32_t base = swap.dword[1] & 0x1FFFFFFFu;
    auto it = resueltas_.find(base);
    if (!base || it == resueltas_.end()) {
      ++rechazos_;  // that Swap has no resolved texture (black screen)
      return false;
    }
    ultima_presentada_ = it->second.version;
    ++presentados_;
    (void)presentador;
    (void)ancho;
    (void)alto;
    // TODO(phase-3, GPU seam): Presenter::RefreshGuestOutput(ancho, alto,
    // ancho, alto, refresher) and blit the resolved image into the
    // VulkanGuestOutputRefreshContext's VkImage, signalling its primitives
    // (rex/ui/vulkan/presenter.h). Until then the presenter paints nothing.
    return true;
  }

  void RampaGamma(const std::array<std::array<uint16_t, 3>, 256>& rampa) override {
    std::lock_guard<std::mutex> guard(mutex_);
    rampa_ = rampa;
    tiene_rampa_ = true;
  }

  // --- Occlusion queries (the game's ConsultaOclusion) ------------------------

  void EmpezarOclusion(uint32_t base) override {
    std::lock_guard<std::mutex> guard(mutex_);
    oclusion_activa_[base] = ++version_;
  }

  bool TerminarOclusion(uint32_t base, uint64_t& muestras) override {
    std::lock_guard<std::mutex> guard(mutex_);
    auto it = oclusion_activa_.find(base);
    if (it == oclusion_activa_.end()) {
      return false;
    }
    oclusion_activa_.erase(it);
    // The ring reader already answers EVENT_WRITE_ZPD with
    // kFakeSampleCount (1000); the query path reports the same constant so
    // the game cannot tell the two apart.
    muestras = 1000;
    ++oclusiones_publicadas_;
    oclusiones_muestras_ += muestras;
    return true;
  }

  void EstadisticasOclusion(uint64_t valores[5]) const override {
    std::lock_guard<std::mutex> guard(mutex_);
    valores[0] = oclusiones_muestras_;   // spans counted on the host
    valores[1] = 0;                      // spans without room
    valores[2] = oclusiones_publicadas_; // published queries
    valores[3] = oclusiones_muestras_;   // published samples
    valores[4] = 1000;                   // the maximum of a single query
  }

  // --- C3-C6: draws -----------------------------------------------------------

  bool Dibujar(const rex::x360::PeticionDibujo& peticion) override {
    if (!peticion.registros || !peticion.vs) {
      std::lock_guard<std::mutex> guard(mutex_);
      ++estadisticas_.rechazados;
      return false;
    }
    {
      std::lock_guard<std::mutex> guard(mutex_);
      ++estadisticas_.dibujados;
    }
    // TODO(phase-3, GPU seam): translate the register state + shaders into a
    // Vulkan draw - port from the BSD-3 deko backend's dibujos.cpp onto
    // rex/graphics/vulkan pipeline_cache/primitive_processor. Until then draws
    // are counted but produce no pixels.
    return true;
  }

  rex::x360::EstadisticasDibujos EstadisticasDeDibujos() const override {
    std::lock_guard<std::mutex> guard(mutex_);
    return estadisticas_;
  }

  void EsperarSubidas() override {
    // No deferred vertex uploads yet (the GPU seam queues none).
  }

  size_t CopiasPendientes() const override { return 0; }

  uint64_t CopiasProfundidad() const override {
    std::lock_guard<std::mutex> guard(mutex_);
    return copias_profundidad_;
  }

  uint64_t BorradosProfundidad() const override {
    std::lock_guard<std::mutex> guard(mutex_);
    return borrados_profundidad_;
  }

  void Estadisticas(uint64_t& copias, uint64_t& borrados, uint64_t& presentados,
                    uint64_t& rechazos) const override {
    std::lock_guard<std::mutex> guard(mutex_);
    copias = copias_;
    borrados = borrados_;
    presentados = presentados_;
    rechazos = rechazos_;
  }

  // GPU timing: not measured until the submission seam records timestamps.
  void TiempoGpu(uint64_t& nanosegundos, uint64_t& trabajos) const override {
    nanosegundos = 0;
    trabajos = 0;
  }
  uint64_t MarcaGpuFinalNs() const override { return 0; }
  uint64_t TrabajosMarcasPrecisas() const override { return 0; }
  void EsperasGpu(uint64_t& veces, uint64_t& nanosegundos) const override {
    veces = 0;
    nanosegundos = 0;
  }
  void DuracionTrabajosGpu(uint64_t& veces, uint64_t& nanosegundos) const override {
    veces = 0;
    nanosegundos = 0;
  }
  void CosteGrabar(uint64_t coste[6]) const override { std::memset(coste, 0, 6 * sizeof(uint64_t)); }
  void TiempoGpuPorCategoria(
      std::array<uint64_t, rex::x360::kGpuCategorias>& nanosegundos) const override {
    nanosegundos.fill(0);
  }
  void EstadisticasPipeline(std::array<uint64_t, rex::x360::kGpuCategorias>& fragmentos,
                            std::array<uint64_t, rex::x360::kGpuCategorias>& vertices,
                            std::array<uint64_t, rex::x360::kGpuCategorias>& primitivas) const override {
    fragmentos.fill(0);
    vertices.fill(0);
    primitivas.fill(0);
  }
  void CopiasPorTamano(std::array<uint64_t, 4>& copias,
                       std::array<uint64_t, 4>& pixeles) const override {
    copias.fill(0);
    pixeles.fill(0);
  }
  void EstadisticasPorShader(std::vector<uint64_t>& fragmentos, std::vector<uint64_t>& dibujos,
                             uint64_t& fotogramas) const override {
    std::lock_guard<std::mutex> guard(mutex_);
    fragmentos.clear();
    dibujos.clear();
    fotogramas = presentados_;
  }
  void IntervalosEntreSwaps(std::array<uint64_t, rex::x360::kCubetasSwap>& cubetas,
                            uint64_t& solapes, double& peor_ms) const override {
    cubetas.fill(0);
    solapes = 0;
    peor_ms = 0.0;
  }
  void CostePresentar(uint64_t coste[12]) const override {
    std::memset(coste, 0, 12 * sizeof(uint64_t));
  }

 private:
  rex::ui::GraphicsProvider* proveedor_;
  rex::memory::Memory* memoria_;

  mutable std::mutex mutex_;
  std::unordered_map<uint32_t, TexturaResuelta> resueltas_;  // by destination base
  uint64_t version_ = 0;
  uint64_t ultima_presentada_ = 0;

  uint64_t copias_ = 0, borrados_ = 0, presentados_ = 0, rechazos_ = 0;
  uint64_t copias_profundidad_ = 0, borrados_profundidad_ = 0;

  std::unordered_map<uint32_t, uint64_t> oclusion_activa_;
  uint64_t oclusiones_publicadas_ = 0, oclusiones_muestras_ = 0;

  rex::x360::EstadisticasDibujos estadisticas_;
  std::array<std::array<uint16_t, 3>, 256> rampa_{};
  bool tiene_rampa_ = false;
};

}  // namespace

std::unique_ptr<rex::x360::DestinosNativos> CrearDestinosVulkan(
    rex::ui::GraphicsProvider* proveedor, rex::memory::Memory* memoria) {
  if (!proveedor || !memoria) {
    REXLOG_ERROR("[gpu] CrearDestinosVulkan: missing provider or memory");
    return nullptr;
  }
  REXLOG_INFO("[gpu] Vulkan x360 backend (Phase 3: resolve-swap bookkeeping; GPU seams pending)");
  return std::make_unique<DestinosVulkan>(proveedor, memoria);
}

}  // namespace minininjas::gpu
