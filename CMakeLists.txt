# Mini Ninjas — Switch and Android builds.
#
# Adapted from mini-ninjas-nx CMakeLists.txt (GPL-3.0),
# https://github.com/infriker/mini-ninjas-nx @ 7c83f0017fd16d79a1ef347b2d08d9243f8bddc9
# The Switch path (MINININJAS_TARGET=switch) is the donor's build unchanged.
# The Android path (MINININJAS_TARGET=android) builds the same game layer and
# generated translation against the SDK's Vulkan Xenos backend plus the
# Android platform layer in android/native (see docs/INTEGRATION.md).
cmake_minimum_required(VERSION 3.25)
project(minininjas LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(MINININJAS_TARGET "android" CACHE STRING "Platform target: android or switch")
set_property(CACHE MINININJAS_TARGET PROPERTY STRINGS android switch)

if(MINININJAS_TARGET STREQUAL "switch")
  if(NOT REXGLUE_PLATFORM_SWITCH OR NOT REXGLUE_SWITCH_DEKO3D)
    message(FATAL_ERROR "Mini Ninjas Switch build requires the Switch toolchain and REXGLUE_SWITCH_DEKO3D=ON")
  endif()
elseif(MINININJAS_TARGET STREQUAL "android")
  if(NOT ANDROID)
    message(FATAL_ERROR "MINININJAS_TARGET=android requires the Android NDK toolchain file (see scripts/build-android.sh)")
  endif()
else()
  message(FATAL_ERROR "Unknown MINININJAS_TARGET: ${MINININJAS_TARGET}")
endif()

set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/sdk" CACHE PATH "ReXGlue SDK (pinned nx-mod/rexglue-sdk-nx)")
set(MINININJAS_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated-perf" CACHE PATH "Directory containing sources.cmake and minininjas_init.h")
if(NOT EXISTS "${MINININJAS_GENERATED_DIR}/sources.cmake")
  message(FATAL_ERROR "Generate the game first: ${MINININJAS_GENERATED_DIR}/sources.cmake is missing")
endif()
if(NOT EXISTS "${MINININJAS_GENERATED_DIR}/minininjas_init.h")
  message(FATAL_ERROR "Generated minininjas_init.h missing from ${MINININJAS_GENERATED_DIR}")
endif()
if(EXISTS "${MINININJAS_GENERATED_DIR}/minininjas_perf_helpers.h")
  set(manifest "${MINININJAS_GENERATED_DIR}/perf-manifest.json")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/perf/local_regs.json")
  file(READ "${manifest}" cpu_manifest)
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/tools/perf/local_regs.json" local_reg_targets)
  string(JSON last_target LENGTH "${local_reg_targets}")
  math(EXPR last_target "${last_target} - 1")
  set(required_hooks sub_82417FF0 sub_82501EF0 sub_824F9340)
  foreach(i RANGE 0 ${last_target})
    string(JSON hook MEMBER "${local_reg_targets}" ${i})
    list(APPEND required_hooks "${hook}")
  endforeach()
  foreach(hook IN LISTS required_hooks)
    string(JSON signature ERROR_VARIABLE missing GET "${cpu_manifest}" nativeOriginals "${hook}")
    if(missing)
      message(FATAL_ERROR "Regenerate the optimized sources for native hook ${hook}. See docs/building.md")
    endif()
  endforeach()
endif()

set(MINININJAS_PGO "off" CACHE STRING "Guest CPU profiling mode (off, generate, use)")
set_property(CACHE MINININJAS_PGO PROPERTY STRINGS off generate use)
if(NOT MINININJAS_PGO MATCHES "^(off|generate|use)$")
  message(FATAL_ERROR "Invalid MINININJAS_PGO: ${MINININJAS_PGO}")
endif()
set(REXGLUE_SWITCH_RUNTIME_PROFILING OFF)
if(MINININJAS_PGO STREQUAL "generate")
  set(REXGLUE_SWITCH_RUNTIME_PROFILING ON)
  # A recorder build must never replace the gameplay SDK's static libraries.
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib")
endif()
add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
include("${MINININJAS_GENERATED_DIR}/sources.cmake")
if(NOT GENERATED_SOURCES)
  message(FATAL_ERROR "Generated source list is empty")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MINININJAS_GENERATED_DIR}/sources.cmake")

# Keep the cold registration table and all weak hook references outside LTO.
set(guest_tables "${MINININJAS_GENERATED_DIR}/minininjas_init.cpp"
                "${MINININJAS_GENERATED_DIR}/minininjas_register.cpp")
list(REMOVE_ITEM GENERATED_SOURCES ${guest_tables})
find_program(MINININJAS_NODE NAMES node nodejs REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(local_reg_tools "${CMAKE_CURRENT_SOURCE_DIR}/tools/perf")
# CI link-smoke: stub generated code without the XEX gate; the localize tool
# pins real function bodies (sha256 in local_regs.json), so the smoke build
# links trivial stubs instead of running it.
option(MINININJAS_LINK_SMOKE "Link stub generated game code (CI link smoke, no game data)" OFF)
if(MINININJAS_LINK_SMOKE)
  set(local_reg_source "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/link_smoke/local_regs_stub.cpp")
  set(local_reg_dispatch "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/link_smoke/local_dispatch_stub.cpp")
else()
  set(local_reg_source "${CMAKE_CURRENT_BINARY_DIR}/minininjas_local_regs.cpp")
  set(local_reg_dispatch "${CMAKE_CURRENT_BINARY_DIR}/minininjas_local_dispatch.cpp")
  add_custom_command(OUTPUT "${local_reg_source}" "${local_reg_dispatch}"
    COMMAND "${MINININJAS_NODE}" "${local_reg_tools}/localize_regs.cjs" "${MINININJAS_GENERATED_DIR}"
      "${local_reg_source}" "${local_reg_dispatch}"
    DEPENDS "${local_reg_tools}/localize_regs.cjs" "${local_reg_tools}/local_regs.json" ${GENERATED_SOURCES}
    VERBATIM)
endif()
add_library(minininjas_recomp OBJECT ${GENERATED_SOURCES})
target_include_directories(minininjas_recomp PRIVATE "${MINININJAS_GENERATED_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(minininjas_recomp PRIVATE rex::runtime)
if(COMMAND rexglue_apply_target_settings)
  rexglue_apply_target_settings(minininjas_recomp)
endif()
target_precompile_headers(minininjas_recomp PRIVATE "${MINININJAS_GENERATED_DIR}/minininjas_pch.h")
if(NOT ANDROID)
  target_compile_options(minininjas_recomp PRIVATE -g0)
else()
  target_compile_options(minininjas_recomp PRIVATE -g0 -O2)
endif()
# The generated registration function has tens of thousands of calls and runs only once.
set_source_files_properties("${MINININJAS_GENERATED_DIR}/minininjas_register.cpp" PROPERTIES
  COMPILE_OPTIONS "-O1;-g0" SKIP_PRECOMPILE_HEADERS ON)

if(MINININJAS_TARGET STREQUAL "android")
  # --- Android: one shared library for NativeActivity -----------------------
  set(android_native_dir "${CMAKE_CURRENT_SOURCE_DIR}/android/native")
  add_library(minininjas SHARED
    ${guest_tables}
    src/main.cpp
    src/minininjas_coroutines.cpp
    src/minininjas_native.cpp
    src/minininjas_worker_barrier.cpp
    "${local_reg_source}"
    "${local_reg_dispatch}"
    src/minininjas_gpu_android.cpp
    src/minininjas_gpu.cpp
    src/minininjas_nativo_destinos.cpp
    src/minininjas_cvars.cpp
    src/minininjas_shaders.cpp
    src/minininjas_spv_audit.cpp
    shaders/ds_shader_library.cpp
    ${android_native_dir}/android_app_context.cpp
    ${android_native_dir}/android_surface.cpp
    ${android_native_dir}/android_window.cpp
    ${android_native_dir}/windowed_app_main_android.cpp
    ${android_native_dir}/android_audio_system.cpp
    ${android_native_dir}/android_input_driver.cpp
    ${android_native_dir}/android_content_file.cpp
    ${android_native_dir}/android_crash_file.cpp
    ${android_native_dir}/haptics_android.cpp)
  set_target_properties(minininjas PROPERTIES OUTPUT_NAME "minininjas")
  target_include_directories(minininjas PRIVATE
    "${MINININJAS_GENERATED_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    "${CMAKE_CURRENT_SOURCE_DIR}/android/native"
    "${REXSDK_DIR}/thirdparty/xxHash"
    "${REXSDK_DIR}/thirdparty/renderdoc"
    "${REXSDK_DIR}/thirdparty/glslang")
  target_compile_definitions(minininjas PRIVATE MINININJAS_DEKO3D=0 MINININJAS_ANDROID=1 MINININJAS_X360_VULKAN=1)
  # Phase-4: link-time optimization (NFS donor's GCC LTO analogue, NDK clang).
  option(MINININJAS_LTO "Build the game library with LTO (Phase-4 optimization)" OFF)
  if(MINININJAS_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT minininjas_ipo OUTPUT minininjas_ipo_error)
    if(minininjas_ipo)
      set_property(TARGET minininjas PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
      set_property(TARGET minininjas_recomp PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
      message(STATUS "MiniNinjas: LTO enabled")
    else()
      message(WARNING "MiniNinjas: LTO not supported: ${minininjas_ipo_error}")
    endif()
  endif()
  # rex::runtime alone has no graphics stack: the hybrid engine needs the SDK
  # Xenos/Vulkan targets (rexgpu-xenos) and the UI layer (provider/presenter).
  target_link_libraries(minininjas PRIVATE minininjas_recomp rex::runtime
    rex::core rex::filesystem rex::ui rex::input rex::audio rex::gpu-xenos)
  if(COMMAND rexglue_configure_target)
    rexglue_configure_target(minininjas)
  endif()
  # android_native_app_glue is an NDK static source library.
  add_library(native_app_glue STATIC
    "${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c")
  target_include_directories(native_app_glue PUBLIC
    "${ANDROID_NDK}/sources/android/native_app_glue")
  target_link_libraries(minininjas PRIVATE native_app_glue android log aaudio)
  # The glue needs ANativeActivity_onCreate exported from our library.
  set_target_properties(minininjas PROPERTIES LINK_FLAGS "-u ANativeActivity_onCreate")
else()
  # --- Switch: the donor's NRO build ---------------------------------------
  add_executable(mini-ninjas
    ${guest_tables}
    src/main.cpp
    src/minininjas_coroutines.cpp
    src/minininjas_native.cpp
    src/minininjas_worker_barrier.cpp
    "${local_reg_source}"
    "${local_reg_dispatch}"
    src/switch_heap.cpp
    src/minininjas_gpu.cpp
    src/minininjas_shaders.cpp
    src/minininjas_spv_audit.cpp
    shaders/ds_shader_library.cpp)
  set_source_files_properties(src/minininjas_native.cpp PROPERTIES
    COMPILE_OPTIONS "-fno-strict-aliasing;-ffp-contract=off")
  target_include_directories(mini-ninjas PRIVATE "${MINININJAS_GENERATED_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "${REXSDK_DIR}/thirdparty/xxHash")
  target_compile_definitions(mini-ninjas PRIVATE MINININJAS_DEKO3D=1 MINININJAS_NATIVE_MSAA=1 MINININJAS_FULL_FRAME=1)
  target_link_libraries(mini-ninjas PRIVATE minininjas_recomp rex::runtime
    rex::core rex::filesystem rex::ui rex::input rex::audio rex::gpu-xenos)
  if(COMMAND rexglue_configure_target)
    rexglue_configure_target(mini-ninjas)
  endif()
  rexglue_switch_add_deko3d(mini-ninjas)

  option(MINININJAS_LTO "Link-time optimization of translated game functions" ON)
  set(MINININJAS_LTO_JOBS 4 CACHE STRING "Parallel GCC LTO workers at the final link")
  set(MINININJAS_PROFILE_DIR "" CACHE PATH "Directory containing the recorded GCC .gcda files")
  set(nro_name "Mini Ninjas NX")
  if(MINININJAS_LTO OR NOT MINININJAS_PGO STREQUAL "off")
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      message(FATAL_ERROR "Mini Ninjas LTO and PGO require devkitA64 GCC")
    endif()
  endif()
  if(MINININJAS_LTO AND NOT MINININJAS_PGO STREQUAL "generate")
    if(NOT MINININJAS_LTO_JOBS MATCHES "^[1-9][0-9]*$")
      message(FATAL_ERROR "MINININJAS_LTO_JOBS must be a positive integer")
    endif()
    target_compile_options(minininjas_recomp PRIVATE -flto -fno-fat-lto-objects)
    set_property(SOURCE "${local_reg_source}" APPEND PROPERTY COMPILE_OPTIONS -flto -fno-fat-lto-objects)
    target_link_options(mini-ninjas PRIVATE "-flto=${MINININJAS_LTO_JOBS}" -flto-partition=balanced
      -fno-strict-aliasing -ffp-contract=off)
  endif()
  if(NOT MINININJAS_PGO STREQUAL "off")
    # Stable flat filenames in both build trees. Horizon uses libnx software TLS.
    set(profile_flags "-fprofile-prefix-path=${CMAKE_CURRENT_BINARY_DIR}" -fno-profile-values)
    if(MINININJAS_PGO STREQUAL "generate")
      target_compile_options(minininjas_recomp PRIVATE -fprofile-generate=. ${profile_flags}
        -fprofile-update=atomic -fprofile-info-section)
      target_compile_definitions(mini-ninjas PRIVATE MINININJAS_PGO_RECORD=1)
      target_sources(mini-ninjas PRIVATE src/minininjas_pgo.cpp)
      set(profile_script "${CMAKE_CURRENT_SOURCE_DIR}/tools/perf/gcov-info.ld")
      set_property(TARGET mini-ninjas APPEND PROPERTY LINK_DEPENDS "${profile_script}")
      target_link_libraries(mini-ninjas PRIVATE gcov)
      set(nro_name "Mini Ninjas NX (PGO recorder)")
    else()
      if(NOT IS_DIRECTORY "${MINININJAS_PROFILE_DIR}")
        message(FATAL_ERROR "MINININJAS_PROFILE_DIR must point to a recorded profile")
      endif()
      file(GLOB profile_files CONFIGURE_DEPENDS "${MINININJAS_PROFILE_DIR}/*.gcda")
      if(NOT profile_files)
        message(FATAL_ERROR "No .gcda files in ${MINININJAS_PROFILE_DIR}")
      endif()
      set_property(SOURCE ${GENERATED_SOURCES} APPEND PROPERTY OBJECT_DEPENDS "${profile_files}")
      set(use_flags "-fprofile-use=${MINININJAS_PROFILE_DIR}" ${profile_flags}
        -fprofile-correction -fprofile-partial-training -fprofile-reorder-functions)
      target_compile_options(minininjas_recomp PRIVATE ${use_flags}
        -Wsystem-headers -Werror=missing-profile -Werror=coverage-mismatch)
      target_link_options(mini-ninjas PRIVATE ${use_flags})
    endif()
  endif()
  rexglue_switch_add_nro(mini-ninjas NAME "${nro_name}" AUTHOR "infriker" VERSION "1.0.8"
    ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.jpg")
endif()
