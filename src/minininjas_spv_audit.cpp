// SPIR-V Android-driver quirk audit. See minininjas_spv_audit.h.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "minininjas_spv_audit.h"

#include <cstring>
#include <unordered_map>
#include <vector>

namespace minininjas::shaders {
namespace {

constexpr uint32_t kMagiaSpirv = 0x07230203u;

constexpr uint16_t kOpExtension = 10;
constexpr uint16_t kOpCapability = 17;
constexpr uint16_t kOpTypeInt = 21;
constexpr uint16_t kOpTypePointer = 32;
constexpr uint16_t kOpVariable = 59;
constexpr uint16_t kOpStore = 62;
constexpr uint16_t kOpDecorate = 71;
constexpr uint16_t kOpBeginInterlock = 5364;
constexpr uint16_t kOpEndInterlock = 5365;

constexpr uint32_t kCapacidadInterlock = 5383;  // FragmentShaderInterlockEXT
constexpr uint32_t kDecorBuiltIn = 7;
constexpr uint32_t kDecorLocation = 30;
constexpr uint32_t kDecorDescriptorSet = 34;
constexpr uint32_t kBuiltFragDepth = 9;
constexpr uint32_t kClaseInput = 1;

constexpr char kExtensionInterlock[] = "SPV_EXT_fragment_shader_interlock";

}  // namespace

void AuditoriaSpirv::Combinar(const AuditoriaSpirv& otro) {
  shaders_interlock += otro.shaders_interlock;
  ops_interlock += otro.ops_interlock;
  shaders_fragdepth += otro.shaders_fragdepth;
  stores_fragdepth += otro.stores_fragdepth;
  inputs_enteros += otro.inputs_enteros;
  mascara_sets |= otro.mascara_sets;
}

bool AuditoriaSpirv::Vacio() const {
  return shaders_interlock == 0 && ops_interlock == 0 && shaders_fragdepth == 0 &&
         stores_fragdepth == 0 && inputs_enteros == 0 && mascara_sets == 0;
}

AuditoriaSpirv AuditarSpirvAndroid(std::span<const uint32_t> s) {
  AuditoriaSpirv a;
  if (s.size() < 5 || s[0] != kMagiaSpirv) {
    return a;
  }
  std::unordered_map<uint32_t, uint32_t> es_fragdepth;   // id -> 1 si BuiltIn FragDepth
  std::unordered_map<uint32_t, uint32_t> clase_variable; // id -> storage class
  std::unordered_map<uint32_t, uint32_t> tipo_variable;  // id -> result type (pointer)
  std::unordered_map<uint32_t, uint32_t> puntero_a;      // OpTypePointer id -> pointee id
  std::unordered_map<uint32_t, uint32_t> es_entero;      // OpTypeInt id -> 1
  std::vector<uint32_t> objetivos_store;

  bool hay_extension_interlock = false;
  uint32_t ops_interlock = 0;

  for (size_t i = 5; i < s.size();) {
    const uint32_t palabras = s[i] >> 16, codigo = s[i] & 0xFFFF;
    if (palabras == 0 || i + palabras > s.size()) {
      return {};  // malformed: do not guess
    }
    const uint32_t* op = &s[i];
    switch (codigo) {
      case kOpExtension: {
        // Literal string packed little-endian into the operand words.
        char texto[64] = {};
        const size_t n = (palabras - 1) * 4;
        std::memcpy(texto, op + 1, n < sizeof(texto) - 1 ? n : sizeof(texto) - 1);
        if (std::strstr(texto, kExtensionInterlock)) {
          hay_extension_interlock = true;
        }
      } break;
      case kOpCapability:
        if (palabras >= 2 && op[1] == kCapacidadInterlock) {
          hay_extension_interlock = true;
        }
        break;
      case kOpBeginInterlock:
      case kOpEndInterlock:
        ++ops_interlock;
        break;
      case kOpDecorate:
        if (palabras >= 3 && op[2] == kDecorBuiltIn && palabras >= 4 && op[3] == kBuiltFragDepth) {
          es_fragdepth[op[1]] = 1;
        }
        if (palabras >= 4 && op[2] == kDecorDescriptorSet) {
          const uint32_t conjunto = op[3];
          if (conjunto < 32) {
            a.mascara_sets |= 1u << conjunto;
          }
        }
        break;
      case kOpVariable:
        if (palabras >= 4) {
          clase_variable[op[2]] = op[3];
          tipo_variable[op[2]] = op[1];
        }
        break;
      case kOpTypePointer:
        if (palabras >= 4) {
          puntero_a[op[1]] = op[3];
        }
        break;
      case kOpTypeInt:
        if (palabras >= 2) {
          es_entero[op[1]] = 1;
        }
        break;
      case kOpStore:
        if (palabras >= 2) {
          objetivos_store.push_back(op[1]);
        }
        break;
      default:
        break;
    }
    i += palabras;
  }

  uint32_t stores_fragdepth = 0;
  for (uint32_t destino : objetivos_store) {
    if (es_fragdepth.count(destino)) {
      ++stores_fragdepth;
    }
  }
  uint32_t inputs_enteros = 0;
  for (const auto& [id, clase] : clase_variable) {
    if (clase != kClaseInput) {
      continue;
    }
    const auto it_p = tipo_variable.find(id);
    if (it_p == tipo_variable.end()) {
      continue;
    }
    const auto it_punto = puntero_a.find(it_p->second);
    if (it_punto != puntero_a.end() && es_entero.count(it_punto->second)) {
      ++inputs_enteros;
    }
  }

  a.shaders_interlock = (hay_extension_interlock || ops_interlock != 0) ? 1 : 0;
  a.ops_interlock = ops_interlock;
  a.shaders_fragdepth = stores_fragdepth != 0 ? 1 : 0;
  a.stores_fragdepth = stores_fragdepth;
  a.inputs_enteros = inputs_enteros;
  return a;
}

}  // namespace minininjas::shaders
