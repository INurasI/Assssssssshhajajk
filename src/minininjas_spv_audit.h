// SPIR-V Android-driver quirk audit (modeled on nxnative-android's
// dm/android/tools/spv_android.py, MIT, Copyright 2026 seedds).
//
// Read-only analysis of translated SPIR-V at shader-library load time: it
// reports the classes of fixes that Android vendor drivers have needed for
// translated shaders (fragment-shader interlock, -1..1 depth variant,
// integer vertex inputs, descriptor-set layout). No rewriting here — the
// device bring-up decides which fixes are needed (docs/INTEGRATION.md).
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>
#include <span>

namespace minininjas::shaders {

struct AuditoriaSpirv {
  // Shaders carrying SPV_EXT_fragment_shader_interlock (some Android drivers
  // lack it; spv_android.py removes the interlock as a fallback).
  uint32_t shaders_interlock = 0;
  uint32_t ops_interlock = 0;      // OpBegin/EndInvocationInterlockEXT
  // Shaders storing to FragDepth (candidates for the -1..1 depth variant,
  // spv_android.py's ".z.spv" pass).
  uint32_t shaders_fragdepth = 0;
  uint32_t stores_fragdepth = 0;
  // Integer-typed vertex input variables (candidates for the integer-input
  // re-translation pass).
  uint32_t inputs_enteros = 0;
  // Bit N set = descriptor set N observed in decorations (non-zero sets are
  // the trigger for the descriptor-set-per-stage rewrite).
  uint32_t mascara_sets = 0;

  void Combinar(const AuditoriaSpirv& otro);
  bool Vacio() const;
};

// Walks one SPIR-V module (magic 0x07230203) and collects the counts above.
// Invalid modules return an empty audit.
AuditoriaSpirv AuditarSpirvAndroid(std::span<const uint32_t> spirv);

}  // namespace minininjas::shaders
