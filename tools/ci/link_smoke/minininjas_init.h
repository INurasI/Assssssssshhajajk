#pragma once
// CI link-smoke stub for the generated minininjas_init.h (real one comes from
// scripts/generate.sh after the XEX gate). Declares the PPC image layout that
// MiniNinjasApp passes to ReXApp.
#include <rex/image_info.h>

inline const rex::PPCImageInfo PPCImageConfig{
    .code_base = 0x82000000u,
    .code_size = 0x1000u,
    .image_base = 0x82000000u,
    .image_size = 0x1000u,
    .func_mappings = nullptr,
    .rexcrt_heap = false,
    .register_modules = nullptr,
    .codegen_flags = {},
};
