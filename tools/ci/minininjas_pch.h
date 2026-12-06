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
#define REX_RAW_ADDR(ea) (reinterpret_cast<void*>(static_cast<uintptr_t>(ea)))
#endif
