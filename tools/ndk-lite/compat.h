/* Compatibility declarations missing from the vendored NDK headers
   (older bionic snapshot). The real bionic on API 28+ devices provides
   these symbols at runtime. */
#pragma once
/* libc++ __config_site substitutes (zig ships libc++ sources without the
   CMake-generated config site). */
#define _LIBCPP_HARDENING_MODE_DEFAULT _LIBCPP_HARDENING_MODE_NONE
#define _LIBCPP_ASSERTION_SEMANTIC_DEFAULT _LIBCPP_ASSERTION_SEMANTIC_IGNORE
#ifndef __GTHREADS__
#define __GTHREADS__ 1
#endif
#define _LIBCPP_HAS_THREADS 1
#define _LIBCPP_HAS_MONOTONIC_CLOCK 1
#define _LIBCPP_HAS_WIDE_CHARACTERS 1
#define _LIBCPP_HAS_UNICODE 1
#define _LIBCPP_HAS_TIME_ZONE_DATABASE 1
#define _LIBCPP_HAS_TERMINAL 1
#define _LIBCPP_HAS_RANDOM_DEVICE 1
#define _LIBCPP_HAS_NO_STD_MODULES
#define _LIBCPP_HAS_LOCALIZATION 1
#define _LIBCPP_HAS_LIBRARY_ALIGNED_ALLOCATION 0
#define _LIBCPP_HAS_FILESYSTEM 1
#define _LIBCPP_ABI_NAMESPACE __
#define _LIBCPP_PSTL_BACKEND_SERIAL
#if defined(__cplusplus)
extern "C" {
#endif
#include <stddef.h>
void* aligned_alloc(size_t __alignment, size_t __size);
/* bionic API 24+, missing from the vendored header snapshot. */
int android_get_device_api_level(void);
#if defined(__cplusplus)
}
#endif
