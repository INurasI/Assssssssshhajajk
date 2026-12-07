// tools/ci/minininjas_pch.h — CI-only стаб генерируемого minininjas_pch.h.
//
// Настоящий minininjas_pch.h создаёт codegen (scripts/generate.sh,
// sdk/out/linux-amd64/rexglue codegen minininjas.toml) и содержит макросы
// гостевой памяти (REX_RAW_ADDR и пр.). Этот стаб существует ТОЛЬКО для
// compile-check игровых TU в GitHub Actions без игровых данных; в APK и в
// релизные сборки он не попадает (см. docs/DONOR_AUDIT.md §7).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/func.h>

#include <simde/x86/sse2.h>
#include <simde/x86/sse4.1.h>
#include <simde/x86/ssse3.h>

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

// Гостевой EA -> хост-указатель. В реальном pch это указатель на гостевую
// RAM (гейм-память); для синтаксической проверки достаточно приведения.
#ifndef REX_RAW_ADDR
#define REX_RAW_ADDR(ea) (reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ea)))
#endif

// Гостевые load/store. В реальном pch — доступ к гостевой памяти; для
// compile-check достаточно волатильного обращения.
#ifndef REX_LOAD_U8
#define REX_LOAD_U8(ea) (*reinterpret_cast<volatile uint8_t*>(REX_RAW_ADDR(ea)))
#define REX_LOAD_U16(ea) (*reinterpret_cast<volatile uint16_t*>(REX_RAW_ADDR(ea)))
#define REX_LOAD_U32(ea) (*reinterpret_cast<volatile uint32_t*>(REX_RAW_ADDR(ea)))
#define REX_LOAD_U64(ea) (*reinterpret_cast<volatile uint64_t*>(REX_RAW_ADDR(ea)))
#define REX_STORE_U8(ea, v) \
  (*reinterpret_cast<volatile uint8_t*>(REX_RAW_ADDR(ea)) = (v))
#define REX_STORE_U16(ea, v) \
  (*reinterpret_cast<volatile uint16_t*>(REX_RAW_ADDR(ea)) = (v))
#define REX_STORE_U32(ea, v) \
  (*reinterpret_cast<volatile uint32_t*>(REX_RAW_ADDR(ea)) = (v))
#define REX_STORE_U64(ea, v) \
  (*reinterpret_cast<volatile uint64_t*>(REX_RAW_ADDR(ea)) = (v))
#endif
