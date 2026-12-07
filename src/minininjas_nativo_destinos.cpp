// Mini Ninjas Vulkan backend of rex::x360::DestinosNativos (Phase 3).
//
// Provenance: new file (GPL-3.0-or-later) of the Mini Ninjas Android port.
// Register decode, the copy rectangle (Rectangulo), the tiled destination base
// (DesplazamientoMosaico2D), the resolve-swap lookup and the Swap fallback are
// ported from the BSD-3 deko3d backend of nx-mod/rexglue-sdk-nx
// (sdk/src/x360/deko/destinos.cpp: RenderDk::Copiar / Rectangulo / Presentar)
// onto rex::ui::vulkan, per StevensND/nfsmw-nx `nfsmw_nativo_*` architecture.
// Current GPU work: real images (VMA), clear-based resolves and the real
// presentation blit into the Vulkan presenter's guest output. The content
// resolve (source target -> resolved texture) and draw translation land with
// the render-target side (TODO(phase-3) below).

#include "minininjas_nativo_destinos.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <set>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/ui/presenter.h>
#include <rex/ui/vulkan/device.h>
#include <rex/ui/vulkan/mem_alloc.h>
#include <rex/ui/vulkan/presenter.h>
#include <rex/ui/vulkan/provider.h>
#include <rex/x360/decodificador.h>
#include <rex/x360/destinos.h>
#include <rex/x360/deko/minininjas_full_frame.h>
#include <rex/x360/peticion.h>
#include <rex/x360/xenos.h>

// Defined in src/minininjas_cvars.cpp (defaults ported from the BSD-3 deko
// backend); the ring reader's setup writes the values the game needs.
REXCVAR_DECLARE(bool, deko_minininjas_full_frame);
REXCVAR_DECLARE(bool, deko_edram_baldosas);
REXCVAR_DECLARE(int32_t, deko_minininjas_full_frame_depth_info);

namespace minininjas::gpu {
namespace {

namespace xenos = rex::graphics::xenos;
namespace vkui = rex::ui::vulkan;

using Funciones = vkui::VulkanDevice::Functions;

// Float to 16.8 fixed point and 15-bit sign extension, as the BSD-3 deko
// backend's copies do (sdk/src/x360/deko/destinos.cpp).
int32_t Fijo16p8(float valor) {
  if (!(std::abs(valor) >= 1.0f / 512.0f)) {
    return 0;
  }
  const double escalado = std::clamp(double(valor) * 256.0, -2147483392.0, 2147483392.0);
  return int32_t(std::lround(escalado));
}

int32_t ExtenderSigno15(uint32_t valor) { return int32_t(valor << 17) >> 17; }

// One resolved texture: the destination of a copy, found by the Swap through
// its physical base address (nfsmw_nativo resolve-swap design).
struct TexturaResuelta {
  rex::x360::RegistrosCopia registros;
  uint64_t version = 0;
  uint32_t base = 0;             // destination base with the tiled offset applied
  uint32_t ancho = 0, alto = 0;  // texture width (pitch heuristic) and height
  uint32_t dx = 0, dy = 0;       // offset of the copy rectangle inside the texture
  bool escrita = false;          // has content (a clear counts)
  bool full_frame = false;       // region expanded to the full frame
  uint32_t msaa = 0;             // 0 = 1x, 1 = 2x, 2 = 4x
  VkImage imagen = VK_NULL_HANDLE;
  VmaAllocation asignacion = VK_NULL_HANDLE;
  VkFormat formato = VK_FORMAT_R8G8B8A8_UNORM;
  VkImageLayout disposicion = VK_IMAGE_LAYOUT_UNDEFINED;
};

class DestinosVulkan final : public rex::x360::DestinosNativos {
 public:
  DestinosVulkan(rex::ui::GraphicsProvider* proveedor, rex::memory::Memory* memoria)
      : proveedor_(proveedor), memoria_(memoria) {
    resueltas_.reserve(64);
    oclusion_activa_.reserve(8);
  }

  ~DestinosVulkan() override {
    if (asignador_ && dispositivo_) {
      const Funciones& dfn = dispositivo_->functions();
      for (auto& [base, t] : resueltas_) {
        if (t.imagen) {
          vmaDestroyImage(asignador_, t.imagen, t.asignacion);
        }
      }
      if (valla_) dfn.vkDestroyFence(dispositivo_->device(), valla_, nullptr);
      if (pool_comandos_) dfn.vkDestroyCommandPool(dispositivo_->device(), pool_comandos_, nullptr);
      vmaDestroyAllocator(asignador_);
    }
  }

  // --- C2: copies (resolve and/or clear) ------------------------------------

  bool Copiar(const rex::x360::RegistrosCopia& reg) override {
    const uint32_t control = reg.rb_copy_control;
    const uint32_t origen = control & 0x7;
    const bool borrar_color = (control >> 8) & 0x1;
    const bool borrar_z = (control >> 9) & 0x1;
    const uint32_t comando = (control >> 20) & 0x3;
    const bool copiar = comando == uint32_t(xenos::CopyCommand::kRaw) ||
                        comando == uint32_t(xenos::CopyCommand::kConvert);
    const uint32_t pitch = reg.rb_surface_info & 0x3FFF;
    std::lock_guard<std::mutex> guard(mutex_);
    if (origen >= xenos::kMaxColorRenderTargets) {
      // From depth (a depth source clears no color).
      if (copiar) {
        ++copias_profundidad_;
        // TODO(phase-3): depth resolve into a resolved image (port
        // RenderDk::CopiarProfundidad). Counted for now.
      }
      if (borrar_z) {
        ++borrados_profundidad_;
      }
      return true;
    }
    const uint32_t info_color = reg.rb_color_info[origen];
    const uint32_t formato_color = (info_color >> 16) & 0xF;
    if (!rex::x360::DestinoComoRgba8(formato_color)) {
      return Rechazar(100 + formato_color, "render-target format not supported yet");
    }
    int32_t x0, y0, x1, y1;
    if (!Rectangulo(reg, pitch, x0, y0, x1, y1)) {
      return false;
    }
    // A 4x MSAA surface's pixels are 2x2 samples of the image at twice the
    // pitch: the rectangle is in pixels.
    const uint32_t muestras = ((reg.rb_surface_info >> 16) & 0x3) == 2 ? 2 : 1;
    if (!copiar) {
      // Clear only: counted (render-target images arrive with draws later).
      if (borrar_color) {
        ++borrados_;
      }
      return true;
    }
    const uint32_t info_destino = reg.rb_copy_dest_info;
    const uint32_t formato_destino = (info_destino >> 7) & 0x3F;
    if ((info_destino >> 3) & 0x1) {
      return Rechazar(3, "copy to a 3D or array texture: not yet");
    }
    if (!rex::x360::CopiaComoRgba8(formato_destino)) {
      return Rechazar(300 + formato_destino, "copy-destination format not supported yet");
    }
    const uint32_t pitch_destino = reg.rb_copy_dest_pitch & 0x3FFF;
    const uint32_t alto_destino = (reg.rb_copy_dest_pitch >> 16) & 0x3FFF;
    // 4 bytes per texel: the base in multiples of 32 texels.
    const uint32_t base_x = uint32_t(x0) & ~uint32_t(31);
    const uint32_t base_y = uint32_t(y0) & ~uint32_t(31);
    const uint32_t base = reg.rb_copy_dest_base +
                          uint32_t(rex::x360::DesplazamientoMosaico2D(int32_t(base_x), int32_t(base_y),
                                                                      pitch_destino, 2));
    const uint32_t dx = uint32_t(x0) - base_x;
    const uint32_t dy = uint32_t(y0) - base_y;
    const uint32_t base_resuelta = base & 0x1FFFFFFF;
    // A resolve from the left edge narrower than the pitch by less than 32
    // texels is the whole texture (the rest is padding): create at that width.
    const uint32_t ancho_resolve = uint32_t(x1 - x0);
    const uint32_t ancho_textura = x0 == 0 && ancho_resolve < pitch_destino &&
                                           ancho_resolve + 32 > pitch_destino
                                       ? ancho_resolve
                                       : pitch_destino;
    const uint32_t ancho = std::max(ancho_textura, ancho_resolve + dx);
    const uint32_t alto = std::max(alto_destino, uint32_t(y1 - y0) + dy);
    TexturaResuelta& t = resueltas_[base_resuelta];
    if (!t.imagen || t.ancho != ancho || t.alto != alto) {
      if (t.imagen) {
        vmaDestroyImage(asignador_, t.imagen, t.asignacion);
        t.imagen = VK_NULL_HANDLE;
        t.asignacion = VK_NULL_HANDLE;
        t.disposicion = VK_IMAGE_LAYOUT_UNDEFINED;
      }
      if (!CrearImagen(ancho, alto, t)) {
        return false;
      }
    }
    t.registros = reg;
    t.version = ++version_;
    t.base = base_resuelta;
    t.ancho = ancho;
    t.alto = alto;
    t.dx = dx;
    t.dy = dy;
    t.msaa = (reg.rb_surface_info >> 16) & 0x3;
    // Region -> full-frame: the Mini Ninjas 4x-tile scene (portable constexpr
    // of the SDK; enabled and parameterized as the ring reader's setup does).
    t.full_frame = rex::x360::minininjas_full_frame::Matches(
        REXCVAR_GET(deko_minininjas_full_frame), REXCVAR_GET(deko_edram_baldosas),
        reg.rb_surface_info, reg.rb_color_info[0], reg.rb_depth_info,
        uint32_t(REXCVAR_GET(deko_minininjas_full_frame_depth_info)));
    ++copias_;
    if (borrar_color) {
      // The clear happens before this copy reads the target, so a
      // copy-with-clear resolves to the clear value (the title screen and the
      // videos resolve two of those per frame).
      const uint64_t valor = uint64_t(reg.rb_color_clear) | (uint64_t(reg.rb_color_clear_lo) << 32);
      VkClearColorValue color{};
      for (uint32_t j = 0; j < 4; ++j) {
        color.float32[j] = float((valor >> (j * 8)) & 0xFF) * (1.0f / 255.0f);
      }
      if (!BorrarResuelta(t, color)) {
        return false;
      }
      t.escrita = true;
    }
    // TODO(phase-3, content resolve): copy the source render target
    // (rb_color_info[origen]) into the resolved image, MSAA-averaged
    // (muestras > 1), porting RenderDk::Copiar3D. Until draws produce
    // render-target images only the clear path writes content.
    return true;
  }

  // --- C2: presentation ------------------------------------------------------

  bool Presentar(rex::ui::Presenter* presentador, const rex::x360::TexturaSwap& swap,
                 uint32_t ancho, uint32_t alto) override {
    uint64_t ahora_ns = 0;
    {
      std::lock_guard<std::mutex> guard(mutex_);
      const uint64_t ahora =
          uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                       .count());
      if (ultimo_swap_ns_) {
        const double ms = double(ahora - ultimo_swap_ns_) / 1e6;
        const uint32_t cubeta = ms < 15.0    ? 0
                                : ms < 18.0  ? 1
                                : ms < 25.0  ? 2
                                : ms < 30.0  ? 3
                                : ms < 36.0  ? 4
                                : ms < 50.0  ? 5
                                : ms < 60.0  ? 6
                                : ms < 75.0  ? 7
                                : ms < 100.0 ? 8
                                : ms < 150.0 ? 9
                                             : 10;
        ++cubetas_swap_[cubeta];
        peor_swap_ms_ = std::max(peor_swap_ms_, ms);
      }
      ultimo_swap_ns_ = ahora;
      ahora_ns = ahora;
    }
    (void)ahora_ns;
    // VdSwap writes the frontbuffer descriptor into fetch constant 0; the
    // renderer reads the frontbuffer's physical address from swap.dword[1].
    const uint32_t base = (swap.dword[1] & 0xFFFFF000) & 0x1FFFFFFF;
    std::lock_guard<std::mutex> guard(mutex_);
    ultimo_frontal_ = base;
    const TexturaResuelta* origen = TexturaResueltaDe(base);
    if (!origen) {
      // Fallback: some titles present from an address the Swap's fetch
      // constant does not point at; show the most-recently written resolve.
      uint64_t mejor = 0;
      for (auto& [b, t] : resueltas_) {
        if (t.escrita && t.version >= mejor) {
          mejor = t.version;
          origen = &t;
        }
      }
    }
    if (!origen || !presentador) {
      ++rechazos_;  // that Swap has no resolved texture (black screen)
      return false;
    }
    const uint32_t w = std::min(ancho ? ancho : origen->ancho, origen->ancho);
    const uint32_t h = std::min(alto ? alto : origen->alto, origen->alto);
    bool pintado = false;
    bool llamada = false;
    // Contract (rex/ui/vulkan/presenter.h): the refresher submits all updating
    // work on graphics+compute queue 0 before returning and leaves the image
    // in kGuestOutputInternalLayout for kGuestOutputInternalStageMask/Access.
    presentador->RefreshGuestOutput(
        w, h, 1280, 720, [&](rex::ui::Presenter::GuestOutputRefreshContext& c) {
          llamada = true;
          auto& contexto = static_cast<vkui::VulkanPresenter::VulkanGuestOutputRefreshContext&>(c);
          contexto.SetIs8bpc(true);
          pintado = PintarSalida(contexto, *origen, w, h);
          return pintado;
        });
    if (!llamada) {
      return false;
    }
    if (pintado) {
      ++presentados_;
      ultima_presentada_ = origen->version;
    }
    return pintado;
  }

  void RampaGamma(const std::array<std::array<uint16_t, 3>, 256>& rampa) override {
    std::lock_guard<std::mutex> guard(mutex_);
    rampa_ = rampa;
    tiene_rampa_ = true;
  }

  // --- Occlusion queries (the game's ConsultaOclusion) -----------------------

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
    // The ring reader answers EVENT_WRITE_ZPD with kFakeSampleCount (1000);
    // the query path reports the same constant.
    muestras = 1000;
    ++oclusiones_publicadas_;
    oclusiones_muestras_ += muestras;
    return true;
  }

  void EstadisticasOclusion(uint64_t valores[5]) const override {
    std::lock_guard<std::mutex> guard(mutex_);
    valores[0] = oclusiones_muestras_;
    valores[1] = 0;
    valores[2] = oclusiones_publicadas_;
    valores[3] = oclusiones_muestras_;
    valores[4] = 1000;
  }

  // --- C3-C6: draws ----------------------------------------------------------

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
    // TODO(phase-3, draws): translate the register state + shaders into a
    // Vulkan draw (port the BSD-3 deko backend's dibujos.cpp onto
    // rex/graphics/vulkan pipeline_cache/primitive_processor). Until then
    // draws are counted but produce no pixels.
    return true;
  }

  rex::x360::EstadisticasDibujos EstadisticasDeDibujos() const override {
    std::lock_guard<std::mutex> guard(mutex_);
    return estadisticas_;
  }

  void EsperarSubidas() override {}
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

  // GPU timing arrives with the submission seam's timestamps.
  void TiempoGpu(uint64_t& nanosegundos, uint64_t& trabajos) const override {
    nanosegundos = 0;
    trabajos = 0;
  }
  uint64_t MarcaGpuFinalNs() const override { return 0; }
  uint64_t TrabajosMarcasPrecisas() const override { return 0; }
  void EsperasGpu(uint64_t& veces, uint64_t& nanosegundos) const override {
    veces = esperas_gpu_;
    nanosegundos = esperas_gpu_ns_;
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
    std::lock_guard<std::mutex> guard(mutex_);
    cubetas = cubetas_swap_;
    solapes = 0;
    peor_ms = peor_swap_ms_;
  }
  void CostePresentar(uint64_t coste[12]) const override {
    std::memset(coste, 0, 12 * sizeof(uint64_t));
  }

 private:
  bool Rechazar(uint32_t causa, const char* texto) {
    ++rechazos_;
    if (causas_registradas_.insert(causa).second) {
      REXLOG_WARN("[gpu] {} (causa {})", texto, causa);
    }
    return false;
  }

  // The copy rectangle from fetch constant 0 (three vertices), window offset
  // and scissor — ported from RenderDk::Rectangulo (BSD-3 deko backend).
  bool Rectangulo(const rex::x360::RegistrosCopia& reg, uint32_t pitch, int32_t& x0, int32_t& y0,
                  int32_t& x1, int32_t& y1) {
    const uint32_t tipo = reg.fetch_vertices[0] & 0x3;
    const uint32_t direccion = reg.fetch_vertices[0] >> 2;
    const auto orden = static_cast<xenos::Endian>(reg.fetch_vertices[1] & 0x3);
    const uint32_t tamano = (reg.fetch_vertices[1] >> 2) & 0xFFFFFF;
    if (tipo != uint32_t(xenos::FetchConstantType::kVertex) || tamano != 3 * 2) {
      return Rechazar(5, "copy vertices in an unsupported format");
    }
    const uint8_t* vertices = memoria_->TranslatePhysical(direccion * 4);
    const float medio_pixel =
        (reg.pa_su_vtx_cntl & 0x1) == uint32_t(xenos::PixelCenter::kD3DZero) ? 0.5f : 0.0f;
    int32_t fijo[6];
    for (int i = 0; i < 6; ++i) {
      float valor;
      std::memcpy(&valor, vertices + i * 4, sizeof(valor));
      fijo[i] = Fijo16p8(xenos::GpuSwap(valor, orden) + medio_pixel);
    }
    x0 = (std::min({fijo[0], fijo[2], fijo[4]}) + 127) >> 8;
    y0 = (std::min({fijo[1], fijo[3], fijo[5]}) + 127) >> 8;
    x1 = (std::max({fijo[0], fijo[2], fijo[4]}) + 127) >> 8;
    y1 = (std::max({fijo[1], fijo[3], fijo[5]}) + 127) >> 8;
    const int32_t desplazamiento_x = ExtenderSigno15(reg.pa_sc_window_offset & 0x7FFF);
    const int32_t desplazamiento_y = ExtenderSigno15((reg.pa_sc_window_offset >> 16) & 0x7FFF);
    if ((reg.pa_su_sc_mode_cntl >> 16) & 0x1) {  // vtx_window_offset_enable
      x0 += desplazamiento_x;
      y0 += desplazamiento_y;
      x1 += desplazamiento_x;
      y1 += desplazamiento_y;
    }
    int32_t izquierda = int32_t(reg.pa_sc_window_scissor_tl & 0x3FFF);
    int32_t arriba = int32_t((reg.pa_sc_window_scissor_tl >> 16) & 0x3FFF);
    int32_t derecha = int32_t(reg.pa_sc_window_scissor_br & 0x3FFF);
    int32_t abajo = int32_t((reg.pa_sc_window_scissor_br >> 16) & 0x3FFF);
    if (!((reg.pa_sc_window_scissor_tl >> 31) & 0x1)) {  // window_offset_disable
      izquierda += desplazamiento_x;
      arriba += desplazamiento_y;
      derecha += desplazamiento_x;
      abajo += desplazamiento_y;
    }
    izquierda = std::max(izquierda, 0);
    arriba = std::max(arriba, 0);
    derecha = std::max(derecha, izquierda);
    abajo = std::max(abajo, arriba);
    x0 = std::clamp(x0, izquierda, derecha);
    y0 = std::clamp(y0, arriba, abajo);
    x1 = std::clamp(x1, izquierda, derecha);
    y1 = std::clamp(y1, arriba, abajo);
    x0 &= ~int32_t(7);  // D3D9 aligns to 8 (kResolveAlignmentPixels)
    y0 &= ~int32_t(7);
    x1 = (x1 + 7) & ~int32_t(7);
    y1 = (y1 + 7) & ~int32_t(7);
    const int32_t pitch_alineado = int32_t(pitch & ~uint32_t(7));
    x0 = std::min(x0, pitch_alineado);
    x1 = std::min(x1, pitch_alineado);
    if (x0 >= x1 || y0 >= y1) {
      return Rechazar(6, "empty copy rectangle");
    }
    return true;
  }

  const TexturaResuelta* TexturaResueltaDe(uint32_t base) const {
    auto it = resueltas_.find(base);
    return it != resueltas_.end() && it->second.escrita ? &it->second : nullptr;
  }

  // Lazy GPU setup: VMA, a command pool and one reusable fence.
  bool AsegurarGpu() {
    if (asignador_) {
      return true;
    }
    auto* proveedor_vk = static_cast<vkui::VulkanProvider*>(proveedor_);
    dispositivo_ = proveedor_vk->vulkan_device();
    if (!dispositivo_) {
      return false;
    }
    dfn_ = &dispositivo_->functions();
    asignador_ = vkui::CreateVmaAllocator(dispositivo_, false);
    if (!asignador_) {
      REXLOG_ERROR("[gpu] DestinosVulkan: VMA allocator creation failed");
      return false;
    }
    VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    pci.queueFamilyIndex = dispositivo_->queue_family_graphics_compute();
    if (dfn_->vkCreateCommandPool(dispositivo_->device(), &pci, nullptr, &pool_comandos_) != VK_SUCCESS) {
      REXLOG_ERROR("[gpu] DestinosVulkan: command pool creation failed");
      return false;
    }
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool_comandos_;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    if (dfn_->vkAllocateCommandBuffers(dispositivo_->device(), &cai, &comando_) != VK_SUCCESS) {
      return false;
    }
    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    if (dfn_->vkCreateFence(dispositivo_->device(), &fci, nullptr, &valla_) != VK_SUCCESS) {
      return false;
    }
    // vkCmdBlitImage is core 1.0, but the UI stack's curated function table
    // does not include it: fetch it through vkGetDeviceProcAddr.
    blitar_ = reinterpret_cast<PFN_vkCmdBlitImage>(
        dispositivo_->vulkan_instance()->functions().vkGetDeviceProcAddr(
            dispositivo_->device(), "vkCmdBlitImage"));
    if (!blitar_) {
      REXLOG_ERROR("[gpu] DestinosVulkan: vkCmdBlitImage unavailable");
      return false;
    }
    return true;
  }

  bool CrearImagen(uint32_t ancho, uint32_t alto, TexturaResuelta& t) {
    if (!AsegurarGpu()) {
      return false;
    }
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = t.formato;
    ici.extent = {ancho, alto, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo aci{};
    aci.usage = VMA_MEMORY_USAGE_AUTO;
    if (vmaCreateImage(asignador_, &ici, &aci, &t.imagen, &t.asignacion, nullptr) != VK_SUCCESS) {
      REXLOG_ERROR("[gpu] DestinosVulkan: image creation failed ({}x{})", ancho, alto);
      t.imagen = VK_NULL_HANDLE;
      t.asignacion = VK_NULL_HANDLE;
      return false;
    }
    t.disposicion = VK_IMAGE_LAYOUT_UNDEFINED;
    ++estadisticas_.texturas;
    return true;
  }

  static void Barrera(const Funciones& dfn, VkCommandBuffer cmd, VkImage imagen,
                      VkImageLayout antes, VkImageLayout despues,
                      VkPipelineStageFlags etapa_antes, VkAccessFlags acceso_antes,
                      VkPipelineStageFlags etapa_despues, VkAccessFlags acceso_despues) {
    VkImageMemoryBarrier imb{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    imb.srcAccessMask = acceso_antes;
    imb.dstAccessMask = acceso_despues;
    imb.oldLayout = antes;
    imb.newLayout = despues;
    imb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    imb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    imb.image = imagen;
    imb.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    imb.subresourceRange.levelCount = 1;
    imb.subresourceRange.layerCount = 1;
    dfn.vkCmdPipelineBarrier(cmd, etapa_antes, etapa_despues, 0, 0, nullptr, 0, nullptr, 1, &imb);
  }

  // Records commands and submits them on graphics+compute queue 0, waiting for
  // completion before returning (the refresher contract requires submission
  // before returning; the wait keeps it simple and correct).
  bool GrabarYEnviar(const std::function<void(VkCommandBuffer, const Funciones&)>& grabar) {
    if (!AsegurarGpu()) {
      return false;
    }
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (dfn_->vkResetCommandPool(dispositivo_->device(), pool_comandos_, 0) != VK_SUCCESS ||
        dfn_->vkBeginCommandBuffer(comando_, &cbi) != VK_SUCCESS) {
      return false;
    }
    grabar(comando_, *dfn_);
    if (dfn_->vkEndCommandBuffer(comando_) != VK_SUCCESS) {
      return false;
    }
    auto cola = dispositivo_->AcquireQueue(dispositivo_->queue_family_graphics_compute(), 0);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &comando_;
    const auto t0 = std::chrono::steady_clock::now();
    if (dfn_->vkQueueSubmit(cola.queue(), 1, &si, valla_) != VK_SUCCESS) {
      return false;
    }
    dfn_->vkWaitForFences(dispositivo_->device(), 1, &valla_, VK_TRUE, UINT64_MAX);
    const auto t1 = std::chrono::steady_clock::now();
    esperas_gpu_ += 1;
    esperas_gpu_ns_ += uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    dfn_->vkResetFences(dispositivo_->device(), 1, &valla_);
    return true;
  }

  bool BorrarResuelta(TexturaResuelta& t, const VkClearColorValue& color) {
    return GrabarYEnviar([&](VkCommandBuffer cmd, const Funciones& dfn) {
      Barrera(dfn, cmd, t.imagen, t.disposicion, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
              VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_WRITE_BIT,
              VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
      VkImageSubresourceRange rango{};
      rango.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
      rango.levelCount = 1;
      rango.layerCount = 1;
      dfn.vkCmdClearColorImage(cmd, t.imagen, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &rango);
      t.disposicion = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    });
  }

  // Presents the resolved image through the Vulkan presenter's guest output
  // (port of RenderDk::Presentar's RefreshGuestOutput pattern, BSD-3).
  bool PintarSalida(vkui::VulkanPresenter::VulkanGuestOutputRefreshContext& contexto,
                    const TexturaResuelta& origen, uint32_t w, uint32_t h) {
    if (!AsegurarGpu()) {
      return false;
    }
    return GrabarYEnviar([&](VkCommandBuffer cmd, const Funciones& dfn) {
      const VkImage salida = contexto.image();
      const bool escrita_antes = contexto.image_ever_written_previously();
      Barrera(dfn, cmd, salida,
              escrita_antes ? vkui::VulkanPresenter::kGuestOutputInternalLayout
                            : VK_IMAGE_LAYOUT_UNDEFINED,
              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
              escrita_antes ? vkui::VulkanPresenter::kGuestOutputInternalStageMask
                            : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
              escrita_antes ? vkui::VulkanPresenter::kGuestOutputInternalAccessMask : 0,
              VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
      if (origen.imagen && origen.escrita) {
        Barrera(dfn, cmd, origen.imagen, origen.disposicion, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_WRITE_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        VkImageBlit region{};
        region.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.srcSubresource.layerCount = 1;
        region.srcOffsets[1] = {int32_t(origen.ancho), int32_t(origen.alto), 1};
        region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.dstSubresource.layerCount = 1;
        region.dstOffsets[1] = {int32_t(w), int32_t(h), 1};
        blitar_(cmd, origen.imagen, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, salida,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_LINEAR);
        // The resolved image stays a transfer source for later presents.
        const_cast<TexturaResuelta&>(origen).disposicion = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      } else {
        VkClearColorValue negro{};
        negro.float32[3] = 1.0f;
        VkImageSubresourceRange rango{};
        rango.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        rango.levelCount = 1;
        rango.layerCount = 1;
        dfn.vkCmdClearColorImage(cmd, salida, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &negro, 1, &rango);
      }
      // Contract: leave the output in kGuestOutputInternalLayout, visible to
      // fragment-shader sampling.
      Barrera(dfn, cmd, salida, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
              vkui::VulkanPresenter::kGuestOutputInternalLayout,
              VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
              vkui::VulkanPresenter::kGuestOutputInternalStageMask,
              vkui::VulkanPresenter::kGuestOutputInternalAccessMask);
    });
  }

  rex::ui::GraphicsProvider* proveedor_;
  rex::memory::Memory* memoria_;

  vkui::VulkanDevice* dispositivo_ = nullptr;
  const Funciones* dfn_ = nullptr;
  VmaAllocator asignador_ = nullptr;
  VkCommandPool pool_comandos_ = VK_NULL_HANDLE;
  VkCommandBuffer comando_ = VK_NULL_HANDLE;
  VkFence valla_ = VK_NULL_HANDLE;
  PFN_vkCmdBlitImage blitar_ = nullptr;
  uint64_t esperas_gpu_ = 0, esperas_gpu_ns_ = 0;

  mutable std::mutex mutex_;
  std::unordered_map<uint32_t, TexturaResuelta> resueltas_;
  uint64_t version_ = 0;
  uint64_t ultima_presentada_ = 0;
  uint32_t ultimo_frontal_ = 0;

  uint64_t copias_ = 0, borrados_ = 0, presentados_ = 0, rechazos_ = 0;
  uint64_t copias_profundidad_ = 0, borrados_profundidad_ = 0;
  std::set<uint32_t> causas_registradas_;  // rejection causes, logged once each

  std::unordered_map<uint32_t, uint64_t> oclusion_activa_;
  uint64_t oclusiones_publicadas_ = 0, oclusiones_muestras_ = 0;

  rex::x360::EstadisticasDibujos estadisticas_;
  std::array<std::array<uint16_t, 3>, 256> rampa_{};
  bool tiene_rampa_ = false;

  uint64_t ultimo_swap_ns_ = 0;
  std::array<uint64_t, rex::x360::kCubetasSwap> cubetas_swap_{};
  double peor_swap_ms_ = 0.0;
};

}  // namespace

std::unique_ptr<rex::x360::DestinosNativos> CrearDestinosVulkan(
    rex::ui::GraphicsProvider* proveedor, rex::memory::Memory* memoria) {
  if (!proveedor || !memoria) {
    REXLOG_ERROR("[gpu] CrearDestinosVulkan: missing provider or memory");
    return nullptr;
  }
  REXLOG_INFO("[gpu] Vulkan x360 backend (resolve-swap + presentation blit)");
  return std::make_unique<DestinosVulkan>(proveedor, memoria);
}

}  // namespace minininjas::gpu
