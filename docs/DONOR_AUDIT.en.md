# Donor audit — Mini Ninjas (Xbox 360) → Android (Vulkan)

> Russian version (primary): [DONOR_AUDIT.md](DONOR_AUDIT.md)

**Date:** 2026-12-06
**Scope:** Source, license, dependency and implementation-status audit of every donor
repository named in the project charter, plus the original game executable.
**Rule for this project:** no large implementation starts until this audit is complete
and the integration strategy below is agreed. Where a subsystem cannot be reused, the
technical reason is stated before any replacement is proposed.

All donors were cloned and inspected at the exact commits recorded below.

---

## 1. Donor inventory

| # | Donor | URL | Commit (audited) | License (top level) | Role in this project |
|---|-------|-----|------------------|---------------------|----------------------|
| 1 | Mini Ninjas NX | https://github.com/infriker/mini-ninjas-nx | `7c83f0017fd16d79a1ef347b2d08d9243f8bddc9` (2026-11-05, v1.0.8) | **GPL-3.0** (adaptation code) + `LICENSES/` for all third-party | Primary game recompilation: Mini Ninjas game logic, codegen manifest, shader library, CPU/GPU optimizations |
| 2 | nxnative-android | https://github.com/RogelioLB/nxnative-android | `d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d` (2026-10-29) | **MIT** (seedds 2026); built on d2r-mobile (MIT) and Ryujinx shader translator (MIT) | Android platform layer: lifecycle, input, audio, video, filesystem, threading, APK tooling |
| 3 | NativeXRenderer | https://github.com/ElGuslml/NativeXRenderer | `6af3de0779f7c033d62c7b50009d2f0d17c7b415` (2026-11-27, D188) | **MIT** (Gustavo Garcia 2026) + third-party notices | ReXGlue-compatible native Vulkan renderer architecture (D3D-hook level), Xenos state handling, GPU optimizations |
| 4 | NFSMW-NX | https://github.com/StevensND/nfsmw-nx | `900e8bdcb73467922da3cb66593d619640de115b` (2026-11-27) | **GPL-3.0** (app/docs), **BSD-3-Clause** (vendored `sdk/`), **MIT** (`shaders/XenosRecomp`, `mesa/`) | Xenos rendering and optimization references: Vulkan PM4 ring reader, render-target/texture/pipeline caches, shader translation |
| 5 | Original game executable | Google Drive `1tEBDxrMZL8MSgCSqCDxJOQsSCSvZAEfY` | `default.xex`, 7,712,768 bytes, MD5 `45b080cfa7d75e7febc51a604b3c898f` (Drive metadata, 2026-12-06) | **Proprietary** — IO Interactive / Square Enix; not redistributable | User-supplied input to static recompilation (Title ID 534307E4) |

The four repositories are independent projects with different host targets
(Switch, Android-Switch, PC, Switch). None of them is an Android port of
Mini Ninjas. The integration strategy in §7 is what combines them.

---

## 2. Mini Ninjas NX (primary game recompilation)

**Commit:** `7c83f0017fd16d79a1ef347b2d08d9243f8bddc9`
**License:** GPL-3.0 (`LICENSE`), third-party terms reproduced in `LICENSES/`
(ReXGlue SDK BSD-3-Clause, XenosRecomp MIT, dantes-inferno-nx lineage GPL-3.0,
FFmpeg/libmspack LGPL-2.1, MIT/BSD/BSL/Apache/zlib dependencies, devkitPro
libnx/deko3d/GCC runtime notices).

### What it is

A native Nintendo Switch port of the Xbox 360 version of Mini Ninjas. The
PowerPC game code is statically recompiled to AArch64 with ReXGlue; rendering
is a game-specific PM4 command reader over **deko3d** (Switch-only GPU API).
Status: **released v1.0.8**, near-stable 30 FPS on console; the most complete
and game-accurate donor. It is the only donor containing Mini Ninjas-specific
logic.

### Reusable files and components

| Component | Files | Notes |
|-----------|-------|-------|
| Codegen manifest (game-specific function tables) | `minininjas.toml` | ~80 declared function entry points/sizes for the supported XEX; input to `rexglue codegen` |
| Codegen pipeline | `scripts/generate.sh`, `scripts/prepare-sdk.sh`, `scripts/build-host.sh`, `scripts/build-switch.sh`, `scripts/assemble.sh` | SHA-256-verifies `default.xex`, generates translation, applies coroutine patch and the guarded helper/direct-call optimization pass |
| GPU command processor (game logic) | `src/minininjas_gpu.cpp` / `.h` (43 KB), `src/minininjas_gpu_hotpath.h` | Adapts dantes-inferno-nx's ring reader to Mini Ninjas' actual PM4 stream: waits the game's D3D blocks on, resolve placement, region/full-frame mode, MSAA extents, depth bias. Upper half (command decode, shader pairing) is portable; the deko3d backend half is not (see §6) |
| Shader library + identification | `src/minininjas_shaders.cpp` / `.h`, `shaders/ds_shader_library.cpp` / `.h`, `src/shader_microcode_match.h` | `.dslib` container reader; 3-step shader identification (creation-hook address → patched-microcode fingerprint → fetch-masked match) for XDK-patched vertex shaders — game knowledge that cannot be derived elsewhere |
| Hand-patched game shaders | `src/minininjas_foliage_spirv.h`, `src/minininjas_water_spirv.h`, `src/minininjas_spirv_input.h` | Grass transparency simplification and full-frame refraction fix as SPIR-V-level patches with tests (`tools/test_foliage_shader.*`) |
| CPU optimizations | `tools/perf/optimize_codegen.cjs`, `tools/perf/localize_regs.cjs`, `tools/perf/local_regs.json`, `tools/perf/verify_link.py`, `tools/perf/NOTICE` | Guarded helper/direct-call pass and register-localization hooks on generated code; arch-independent (works on any AArch64 target) |
| Coroutine bridge | `src/minininjas_coroutines.cpp` / `.h`, `tools/patch_coroutines.py` | Guest coroutine transitions bridged to the runtime; 6 checked patch sites in the generated translation |
| Runtime fixes & helpers | `src/minininjas_native.cpp` (XMA loop endpoints, audio client lifetime, buffer positions), `src/minininjas_worker_barrier.cpp`, `src/minininjas_frame_limiter.h`, `src/minininjas_full_frame.h`, `src/switch_heap.cpp` | Audio-client lifetime and XMA fixes are game-behavior fixes independent of the host OS; frame limiter hooks the Swap command |
| SDK patches | `patches/*.patch` (12, checksummed in `patches/SHA256SUMS`) | Patches against the pinned SDK (see below): audio lifetime/playback, depth bias, partial submit, target bandwidth, MSAA extents, stack sampler, logging, profiler removal |
| Build/test harness | `tools/Dockerfile`, `tools/switch-devkitA64.cmake`, `tools/test_gpu_*.py`, `tests` in `tools/perf/` | CPU-side tests for clear/snapshot control flow and shader guards; Docker pin for reproducible builds |
| Browser installer | `installer/` (GPL-3.0) | Local-in-browser ISO/XEX packaging lineage from nfsmw-nx-installer / F.E.A.R. NX / project8-sw |

**Pinned dependency:** `nx-mod/rexglue-sdk-nx` @ `678f3ff20ef4229b2653410da7e8328973b2f081`
(Switch fork of ReXGlue; BSD-3-Clause; includes Xenia-derived shader translator,
XenosRecomp-derived translation, deko3d renderer) with the 12 patches above.
Submodules: FFmpeg, libmspack, fmt, spdlog, SIMDe, ImGui, toml++, inja, o1heap,
aes_128, xxHash, CLI11, utfcpp, sdl3, Vulkan headers/VMA, SPIRV-Tools/Headers,
glslang (all pinned by the SDK).

### Compatibility problems

1. **deko3d renderer is Switch-only.** `minininjas_gpu.cpp`'s backend, and the
   whole `rexglue_switch_add_deko3d` path, cannot run on Android. The command
   decode and game-specific behavior stay; the backend must become Vulkan.
2. **The pinned SDK fork (`nx-mod/rexglue-sdk-nx`) targets Horizon OS** (libnx,
   NRO, applet services). Its platform layer must be replaced by an Android one;
   the Xbox 360 kernel/runtime, codegen, XMA audio and memory layers are
   portable C++ and carry over.
3. **Generated translation is not in the repo** and must be regenerated from the
   user's XEX (SHA-256 `2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6`,
   Title ID 534307E4 — the only supported revision). The release shader package
   `minininjas_shaders.dslib` (SHA-256 `9f9f3a51fce53fa3989099b1a3cb9cbdfc6141b80c215511979479a4fb5938cb`)
   is distributed separately and contains original game shader bytes — it must
   stay external, or be rebuilt from the user's game data.
4. Switch-specific system behavior (memory-mapping limits, thread priorities,
   applet memory) is already abstracted in the SDK; the Android platform layer
   must answer the same runtime contracts.

### License requirements

- Adapted/derived code from this repo is **GPL-3.0**: the combined Android port
  must be distributed under GPL-3.0-or-later with complete corresponding source.
- Keep `LICENSES/` texts and the `NOTICE` attribution chain (dantes-inferno-nx →
  ds2-nx → nfsmw-nx lineage; ReXGlue/Xenia; XenosRecomp; devkitPro).
- LGPL-2.1 (FFmpeg, libmspack): allow relinking/replacement; modified sources
  must be provided (see `docs/RELINKING.md`).
- Game code, executable and assets are **not** covered by any of these licenses
  and must never be committed or distributed.

---

## 3. nxnative-android (Android native platform)

**Commit:** `d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d`
**License:** MIT (Copyright 2026 seedds). Third-party keeps own licenses
(`dm/third_party/README.md`): Ryujinx shader translator (MIT), libvpx (BSD),
stb_vorbis (MIT), Vulkan-Headers (Apache-2.0/MIT), NVIDIA FLIP (BSD-3),
bcdec (MIT), d2r-mobile lineage (MIT), deko3d texture-layout algorithm (zlib).

### What it is

A fork of seedds/nxnative that runs **Nintendo Switch** games natively on
Android: the game's own AArch64 code is rewritten only where the host needs it
and the NVN GPU API is replayed on Vulkan. Status: **working and playable**
(SMB Wonder ~30 fps on Snapdragon 695; 4 titles run). Note the guest model:
Switch NSO/NVN — **not** Xbox 360. What transfers to us is the *host* side.

### Reusable files and components

| Component | Files | Notes |
|-----------|-------|-------|
| Android front end / lifecycle | `dm/android/front_android.c` (610 ln), `dm/android/loader.c`, `dm/android/apk/` (manifest, resources) | NativeActivity, Vulkan window, controller hot-plug, logcat + file logging, per-game paths, save backup layout, pipeline-cache persistence on pause |
| Java UI | `dm/android/java/org/nxnative/android/Launcher.java`, `Gamepad.java` | Launcher/settings screens, touch gamepad (2D/3D/Tap layouts), software keyboard, FPS counter; packaged in `classes.dex` |
| Platform services | `dm/android/plat_android.c` (412 ln), `dm/android/compat/` | Threading, thread slots via x18 + shadow call stack, Darwin-interface stand-ins; the threading/filesystem patterns adapt directly |
| Audio | `dm/android/coreaudio_aaudio.c` | AAudio output (99 ln); maps cleanly onto ReXGlue's audio sink (XMA decode stays in the SDK) |
| Video | `dm/android/media_android.c` (293 ln) | MediaCodec H.264 + AAC → AImageReader YUV/NV12/RGBA; reusable for Mini Ninjas' WMV/XMV cutscene path once decoded frames exist |
| Haptics | `dm/android/haptics_android.c` | Controller/phone vibration (USAGE_GAME), rumble gain env vars |
| APK build tooling | `dm/android/tools/build_apk.py`, `scripts/build_android_from_nsp.py` (structure), `scripts/nxnative_android.py` (desktop app pattern) | Debug keystore signing, multi-host packing, adb install flows; the packing pipeline adapts to "pack XEX + assets" instead of NSP |
| Android SPIR-V adjustments | `dm/android/tools/spv_android.py`, `spv_build.py` | Descriptor-set-per-stage rewrites, fragment-shader-interlock removal, `-1..1` depth variant (`.z.spv`), integer-input re-translation, vertex A+B merge — the same class of fixes Android drivers need for any translated shader |
| Vulkan operational patterns | `dm/android/gfx_vk.c`, `gfx_vk_draw.inc` (**reference only**, see below) | Chunked asynchronous submission (per-chunk staging/arena/descriptor pools, in-order completion thread writing back only GPU-changed bytes), pipeline caching to disk, BC texture decode fallback (`dm/third_party/bcdec`), transform-feedback emulation without `VK_EXT_transform_feedback`, Adreno format-quirk handling (`tests/t_vkfmt.c`) |
| Tests | `dm/android/tests/` (`t_vkfmt.c`, `t_audio.c`, `t_media.c`, `selftest_nso.py`-style harnesses) | Patterns for on-device validation |

### Compatibility problems

1. **Guest GPU API mismatch — `gfx_vk.c`/`gfx_vk_draw.inc` cannot draw for us.**
   They replay **NVN (Maxwell)** state; our game speaks **Xenos (R500-derived)**
   PM4. Shader ISAs differ (Maxwell vs Xenos microcode). Technical reason for
   non-reuse of the draw layer: entirely different command models, state
   registers, texture formats and shader translation input. We reuse its Vulkan
   *patterns* and its SPIR-V fixups, not its replay logic.
2. **Guest kernel mismatch.** `dm/host/*` stands in for Horizon syscalls and
   services; our runtime contract is ReXGlue's Xbox 360 kernel (xboxkrnl/XAM).
   Only generic platform plumbing transfers.
3. **x18 thread-slot trick is Android-specific and reusable** (Linux arm64
   preserves x18), but the code generator that emits `mov xN, x18` targets NSO
   rewriting (`patch_nso.py`), not ReXGlue's PPC→C++ output. ReXGlue-generated
   code uses normal C++ threads, so we need only the platform threading layer.
4. Single-GPU validation (Adreno 619) — Mali/Adreno driver differences still
   need testing.

### License requirements

- MIT: keep the copyright notice and permission text in copies/substantial
  portions. Compatible with GPL-3.0 combination.
- Ryujinx translator (MIT) and other `dm/third_party` licenses must be
  reproduced if those components are taken.
- No game content ships in this repo; keep it that way.

---

## 4. NativeXRenderer (ReXGlue-compatible Vulkan renderer)

**Commit:** `6af3de0779f7c033d62c7b50009d2f0d17c7b415`
**License:** MIT (Copyright 2026 Gustavo Garcia). Third-party notices in
`THIRD_PARTY_NOTICES.md`: DiligentCore (Apache-2.0, git submodule + local
patches in `diligent_patches/`), SPIRV-Cross (Apache-2.0), volk (MIT),
NVIDIA NGX/DLSS (proprietary, optional), AMD FSR1/CAS + FidelityFX SDK (MIT),
NVIDIA NIS (MIT), XeGTAO (MIT), SMAA (MIT-style), King Kong Recompiled (MIT),
ReXGlue SDK `recomp` branch (BSD-3-Clause).

### What it is

A native renderer for ReXGlue-recompiled Xbox 360 games. Instead of replaying
PM4, it hooks the game's XDK Direct3D entry points (`REX_HOOK_RAW`), rebuilds
GPU state from the D3D device (register shadow, fetch constants, surfaces) and
records host draws on **DiligentCore/Vulkan**, keeping the SDK's command
processor in sync-only mode (fences, vblank, waits). Status: **production for
POTCAWE** (default renderer since 2026-10-15, 38–56 % GPU savings vs the Xenos
path, one-hour sessions); Phases 1–4 done, temporal techniques in progress.
Its `docs/xdk-d3d-reference.md` and `docs/architecture.md` are valuable Xenos
/XDK state documentation in their own right.

### Reusable files and components

| Component | Files | Notes |
|-----------|-------|-------|
| Xenos/XDK state tracking & draw recording | `src/state.cpp/.h`, `src/draw.cpp/.h`, `src/renderer.cpp` (~6.5K ln) | Register→pipeline derivation, constants/fetch handling; reference-grade model of XDK D3D device state |
| Render-target management | `src/targets.cpp/.h`, `src/blit.cpp` | Host-texture render targets instead of EDRAM, resolve elision, aliasing rules |
| Guest texture handling | `src/guest_textures.cpp`, `src/textures.cpp` | Guest-memory texture decode/upload (untiling, formats) |
| SPIR-V patching | `src/spirv_patch.cpp` (677 ln) | Post-translation SPIR-V fixes for driver quirks — complementary to nxnative-android's `spv_android.py` |
| Pipelines & caching | `src/pipelines.cpp/.h`, `src/pipeline_list.cpp` | Pipeline state derivation and persistent cache design |
| Bring-up tools | `src/trace.cpp`, `src/observer.cpp` | Trace/verify methodology: counts D3D calls, rebuilds state per draw and diffs it against the command processor — the safest way to validate a new game/backend |
| GPU techniques | `src/ao.cpp` (XeGTAO), `src/aa.cpp` (SMAA/FXAA/DLAA), `src/upscaler.cpp`, `src/fsr.cpp`, `src/scaling.cpp` (FSR1/NIS), `src/framegen.cpp` | Optional post-processing; FSR1/NIS/CAS/XeGTAO/SMAA are MIT and Android-friendly |
| Integration guide | `docs/integrating-a-game.md`, `docs/plan.md`, `docs/decisions.md` | How to profile a game: hook file + profile table; no game code in this repo |

### Compatibility problems

1. **Different interception level than our game code.** Mini Ninjas NX's
   preserved logic reads the **PM4 ring**; NativeXRenderer hooks **D3D entry
   points**. We must pick one architecture (see §7); mixing both double-counts
   state. Value here is mostly reference + portable state-tracking code.
2. **SDK fork mismatch.** It requires ElGuslml/rexglue-sdk `recomp` branch
   (SDK changes 26–33) and its DiligentCore patches. Mini Ninjas NX pins
   `nx-mod/rexglue-sdk-nx`. These are divergent forks of ReXGlue; code taken
   from NativeXRenderer must be checked against the fork we standardize on.
3. **Desktop-first.** Windows/Linux assumptions (`.dll` runtime copy, DLSS
   download, HWND-era present). DiligentCore *can* target Android/Vulkan, but
   upstream has not validated it; DLSS/FSR3.1 framegen are not viable on mobile.
   Reusing DiligentCore on Android would add a large dependency vs. a lean
   Vulkan backend (nfsmw-nx style) — cost/benefit in §7.
4. `REX_HOOK_RAW` weak-hook mechanism must exist in whichever SDK fork we use.

### License requirements

- MIT for its own code — GPL-3.0-compatible.
- DiligentCore Apache-2.0: notice + state changes; its SPIRV-Cross (Apache-2.0)
  and volk (MIT) notices ride along.
- NVIDIA DLSS/NGX is proprietary and Windows-oriented — **exclude** from the
  Android build; keep MIT FSR1/NIS/CAS instead if upscaling is wanted.
- King Kong Recompiled-derived camera code (MIT) needs its notice if adapted.

---

## 5. NFSMW-NX (Xenos rendering & optimization references)

**Commit:** `900e8bdcb73467922da3cb66593d619640de115b`
**License:** mixed, and explicitly structured for reuse (`THIRD_PARTY_NOTICES.md`):
- `app/`, `docs/`, tools: **GPL-3.0** (derived from NFSMW-Recompiled, GPL-3.0)
- `sdk/` (ReXGlue SDK v0.10.0-derived, incl. Horizon layer and the Vulkan
  renderer): **BSD-3-Clause** — "so they can be reused by other ports"
- `shaders/XenosRecomp`: **MIT** (hedge-dev XenosRecomp); `mesa/`: **MIT**
- Libraries: LGPL FFmpeg (WMV3-only config) and libmspack with modified copies
  provided; glslang/SPIRV-Tools/Headers, VMA, fmt, spdlog, xxHash, SIMDe,
  toml++, ImGui, o1heap, utfcpp, CLI11, aes_128 (MIT/BSD/Apache); libnx (ISC).

### What it is

A native Switch port of Xbox 360 NFS Most Wanted (2005) — same ReXGlue static
recompilation architecture as Mini Ninjas NX. Its Xenos emulation was too slow
(2 FPS in races), so it ships a **native Vulkan renderer that reads the game's
PM4 ring directly** (Mesa NVK on Switch), 30 FPS at stock clocks. Status:
**shipped**, multi-edition, actively developed. Its `docs/` (especially
`native-renderer.md`, `porting-another-game.md`, `shaders.md`,
`performance-history.md`) is the best written guide to exactly which pieces of
this architecture transfer to another game — including ours.

### Reusable files and components

| Component | Files | Notes |
|-----------|-------|-------|
| Vulkan Xenos command processor | `sdk/src/graphics/vulkan/` (~21K ln) + `sdk/include/rex/graphics/vulkan/` | command_processor, render_target_cache (EDRAM-less, resolve-swap), texture_cache (untiling upload), pipeline_cache (precompile at startup), deferred_command_buffer, shared_memory, primitive_processor. **BSD-3-Clause** |
| SDK portable core | `sdk/src/codegen/` (incl. `share_registers` option), `sdk/src/audio/` (XMA decoder, `xma_context`, audio driver abstraction), `sdk/src/kernel/`, `sdk/src/filesystem/`, `sdk/src/memory/` | The ReXGlue v0.10.0 runtime as a clean vendored tree — a practical base to compile for Android; `share_registers` is a CPU win the docs recommend |
| Native ring-reader game layer | `app/src/nfsmw_nativo_*` (~26K ln: `destinos` = targets 6.2K, `dibujos` = draws 13K, `sistema` = system 4.9K, `ganchos` = hooks, `texturas_pool`, `vertices_dedupe`), `app/src/nfsmw_d3d_trace.cpp` (790 ln), `app/src/nfsmw_d3d_registros_nativo.cpp` | GPL-3.0. The pattern the donor docs say to reuse: ring reader + GPU-state tracking + per-draw recording + shader identification by hook+ring pairing + `WAIT_REG_MEM`/SCRATCH pacing. NFSMW-specific addresses/render passes must **not** be copied |
| Shader toolchain | `shaders/XenosRecomp/` (Xenos microcode→HLSL, MIT), `shaders/nfsmw_*` packer tools (GPL-3.0), `shaders/wasm/dxc_web.cpp` | XenosRecomp (MIT) + DXC → SPIR-V pipeline; container/fingerprint library format (`.nfsp`) parallels Mini Ninjas' `.dslib` |
| Gap-filling tools | `tools/huecos.py`, `app/huecos.toml` | Declare untranslated function chunks/split functions to the codegen — needed by any new XEX |
| Optimizations (documented with numbers) | `docs/performance-history.md`, `docs/toolchain.md`, `docs/measuring.md` | Direct calls + LTO + PGO + function ordering; busy-wait taming; zero-alloc ring thread; ZCULL/early-Z; skip EDRAM strip rendering; selective read-back (64×64 exposure only — 98 % cost cut); 3-slot frame pipelining with per-slot upload/read-back; resolve-without-copy image swap |
| Platform layer reference | `sdk/src/core/platform/`, `sdk/src/ui/vulkan/` (presenter, mem_alloc, submission_tracker) | Shows what a ReXGlue platform layer must provide: memory mirrors, crash handling, thread priorities, presentation (IMMEDIATE mode) |

### Compatibility problems

1. **Target GPU/driver mismatch.** Its Vulkan path is tuned for Mesa NVK on
   Horizon (e.g. NVK timing scale 1.627). Android uses vendor drivers
   (Adreno/Mali) with different quirks — nxnative-android's `spv_android.py`
   and `t_vkfmt.c` experience applies; expect per-driver fixes.
2. **`sdk/` Horizon layer is Switch-only** (libnx). We take the BSD-3 vulkan/
   codegen/audio/kernel core and replace `platform/` + `ui/` with Android.
3. **`app/src/*` is GPL-3.0 and NFSMW-flavored.** Reuse the architecture and
   generic algorithms under GPL; do not copy game addresses, render-pass
   knowledge, or Spanish-named game glue verbatim into non-GPL code.
4. FFmpeg WMV3 config is Switch/AArch64-Horizon-specific (`config_switch_aarch64.h`);
   Mini Ninjas cutscenes need a re-configuration for Android (LGPL obligations
   unchanged).
5. Built against ReXGlue **v0.10.0** vanilla lineage; Mini Ninjas NX pins the
   nx-mod fork at a later point with 12 patches. Reconcile before mixing.

### License requirements

- GPL-3.0 for anything derived from `app/`, docs-in-code, or tools → our
  combined work is GPL-3.0 anyway (Mini Ninjas NX), so this is compatible.
- BSD-3-Clause notices for `sdk/` (ReXGlue + Xenia attribution).
- MIT notice for XenosRecomp-derived shader translation.
- Mesa notices if `mesa/`-derived code were used (not planned on Android —
  the phone has its own Vulkan driver).

---

## 6. Original game executable (Google Drive)

- **File:** `default.xex`, ID `1tEBDxrMZL8MSgCSqCDxJOQsSCSvZAEfY`
- **Metadata:** 7,712,768 bytes; MD5 `45b080cfa7d75e7febc51a604b3c898f`;
  created 2026-12-05, modified 2026-12-06.
- **Role:** the input to static recompilation. Mini Ninjas NX supports exactly
  one revision: SHA-256 `2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6`,
  Title ID **534307E4**. `scripts/generate.sh` hard-verifies this hash before
  codegen. The file must be checked against it at build time (SHA-256 not yet
  verified here; the build pipeline performs this check as its first step).
- **Legal:** proprietary game code (IO Interactive / Square Enix). Never commit
  it, never redistribute it, never distribute generated code, game assets or
  the release shader package. Treat as a local, user-supplied build input
  (`assets/game/default.xex` in the Mini Ninjas NX build layout).

---

## 7. Cross-cutting compatibility summary

| Subsystem | Cannot reuse as-is | Technical reason | Replacement source |
|-----------|-------------------|------------------|--------------------|
| deko3d renderer (mini-ninjas-nx, nx-mod SDK) | yes | deko3d is Nintendo's Switch-only GPU API; no Android implementation exists | Vulkan backend modeled on nfsmw-nx `sdk/src/graphics/vulkan` + `app/src/nfsmw_nativo_*` patterns |
| NVN replay (`nxnative-android/gfx_vk*`) | yes | NVN (Maxwell) command/state/shader model ≠ Xenos PM4/Xenos microcode | Not needed: our drawing comes from the Xenos side |
| Horizon platform layer (nx-mod SDK, nfsmw-nx `sdk` platform) | yes | libnx/Horizon syscalls (memory-map limits, applet, NRO) | nxnative-android `plat_android.c` / `front_android.c` / AAudio / MediaCodec / haptics, adapted to ReXGlue platform contracts |
| Switch thread scheduler assumptions | mostly | Horizon priority model ≠ Linux/Android CFS; x18 trick not needed for ReXGlue C++ output | Standard pthreads; keep busy-wait taming from nfsmw-nx docs |
| DLSS / FSR3.1 framegen (NativeXRenderer) | yes | Windows DLLs, NVIDIA RTX-only, no mobile path | Optional MIT FSR1/NIS/CAS only |
| Mesa NVK tuning (nfsmw-nx) | partially | vendor Android drivers differ in formats/descriptor limits/timing | Apply nxnative-android Adreno findings; keep driver-agnostic paths |
| ReXGlue SDK forks (nx-mod vs ElGuslml `recomp` vs vanilla v0.10.0) | must reconcile | divergent forks; Mini Ninjas patches pin nx-mod @ `678f3ff2` | Standardize on nx-mod + mini-ninjas patches; port NativeXRenderer ideas, not its SDK dependency |
| Game logic, codegen manifest, shader ID, coroutines, audio fixes (mini-ninjas-nx) | **reuse** | — | — |
| XenosRecomp shader translation (MIT) | **reuse** | — | via nfsmw-nx `shaders/XenosRecomp` or mini-ninjas-nx release pipeline |
| Android platform & packaging (nxnative-android) | **reuse** | — | — |
| Xenos state-tracking/render-target/cache design (NativeXRenderer, nfsmw-nx) | **reuse (adapted)** | — | — |

## 8. License requirements (consolidated)

1. **The combined port is GPL-3.0** (Mini Ninjas NX and NFSMW-NX app-layer
   derivations). Distribute complete corresponding source; keep GPL notices.
2. **BSD-3-Clause** (ReXGlue SDK/Xenia, nfsmw-nx `sdk/`): reproduce copyright,
   conditions and disclaimer in source and binary distributions.
3. **MIT / BSL / ISC / zlib** (nxnative-android, NativeXRenderer, XenosRecomp,
   fmt, spdlog, SIMDe, ImGui, toml++, inja, o1heap, aes_128, utfcpp, libnx…):
   keep notice texts; easiest via a consolidated `LICENSES/` folder modeled on
   mini-ninjas-nx's.
4. **LGPL-2.1** (FFmpeg, libmspack): permit user replacement/relinking of these
   libraries; provide modified sources (mini-ninjas-nx `docs/RELINKING.md` is
   the template).
5. **Apache-2.0** (SPIRV-Tools, SPIRV-Cross if taken, DiligentCore if taken):
   NOTICE + change statements.
6. **Exclude proprietary/Windows-only components** from the Android build:
   NVIDIA DLSS/NGX, DLSS runtime binaries.
7. **Game content** (`default.xex`, `scenes/`, `movies/`, shader program bytes,
   `.dslib` release package): never redistributed; user-supplied; generated
   code is a private build artifact.
8. Trademark disclaimers (Mini Ninjas, Xbox, Nintendo, Android/Google) as the
   donors carry.

## 9. Provenance record (running)

Convention: every file adapted from a donor carries a header naming the donor,
its commit and its license; this table is the subsystem-level summary and will
be extended as files land.

| Subsystem (planned) | Source project | Commit | License |
|---------------------|----------------|--------|---------|
| Game logic, `minininjas.toml` manifest, coroutine patch, native helpers, shader ID | mini-ninjas-nx | `7c83f001` | GPL-3.0 |
| Codegen pipeline (`generate.sh`, perf passes) | mini-ninjas-nx (tools derived from dantes-inferno-nx lineage) | `7c83f001` | GPL-3.0 |
| SDK patches (audio, depth bias, MSAA, submit) | mini-ninjas-nx → nx-mod/rexglue-sdk-nx `678f3ff2` | `7c83f001` | GPL-3.0 patches / BSD-3 SDK |
| Guest runtime (kernel/XAM/XMA/memory/codegen) | ReXGlue SDK via nfsmw-nx `sdk/` & nx-mod fork | `900e8bd` / `678f3ff2` | BSD-3-Clause |
| Android lifecycle/front end, Java launcher & gamepad | nxnative-android | `d23d7a3` | MIT |
| Android threading, filesystem glue, compat headers | nxnative-android | `d23d7a3` | MIT |
| Audio output (AAudio), video decode (MediaCodec), haptics | nxnative-android | `d23d7a3` | MIT |
| APK packaging & install tooling | nxnative-android | `d23d7a3` | MIT |
| Android SPIR-V fixups | nxnative-android (`spv_android.py`) | `d23d7a3` | MIT |
| Vulkan Xenos command processor, render-target/texture/pipeline caches | nfsmw-nx `sdk/src/graphics/vulkan` (adapted) | `900e8bd` | BSD-3-Clause |
| Ring-reader draw recording architecture | nfsmw-nx `app/src/nfsmw_nativo_*` (pattern) + mini-ninjas-nx `minininjas_gpu.cpp` (game decode) | `900e8bd` / `7c83f001` | GPL-3.0 |
| Shader translation (Xenos microcode → HLSL → SPIR-V) | XenosRecomp via nfsmw-nx `shaders/XenosRecomp` | `900e8bd` | MIT |
| Shader library format & fingerprints (`.dslib`) | mini-ninjas-nx `shaders/ds_shader_library.*` | `7c83f001` | GPL-3.0 |
| State-tracking / observer / trace methodology | NativeXRenderer (`state`, `observer`, `trace`, docs) | `6af3de0` | MIT |
| SPIR-V post-patching reference | NativeXRenderer `spirv_patch.cpp` | `6af3de0` | MIT |
| Upscaling (optional) | FSR1/NIS/CAS (NativeXRenderer third-party, MIT) | `6af3de0` | MIT |

## 10. Recommended integration strategy

**Phase 0 — Audit (this document).** Done when reviewed.

**Phase 1 — Android host skeleton (no game yet).**
Compile the ReXGlue portable core (prefer the BSD-3 `sdk/` tree shape from
nfsmw-nx v0.10.0, reconciled with the nx-mod fork + mini-ninjas patches) for
Android arm64. Implement the ReXGlue platform layer using nxnative-android
pieces: `front_android.c`-style NativeActivity + Vulkan surface lifecycle,
`plat_android.c` threading, AAudio sink behind the SDK's audio driver
interface, MediaCodec for movie frames, haptics, `build_apk.py` packaging.
Exit criterion: SDK host tests + a native-activity demo pass on device.

**Phase 2 — Recompiled game boots (Xenos emulation bring-up).**
Regenerate the Mini Ninjas translation from the user's verified `default.xex`
(`minininjas.toml` + `generate.sh` + coroutine patch + perf passes unchanged).
Wire the preserved game layer (`minininjas_app.h`, coroutines, native helpers,
shader library) to the Android host. First frames through the *simplest*
correct Vulkan path — either ReXGlue's own Xenos command processor (BSD-3,
from `sdk/src/graphics/vulkan`) or a null/passthrough GPU for CPU validation.
Follow nfsmw-nx `porting-another-game.md` order: logic first, renderer speed
second. Exit criterion: menus/levels run with correct game behavior (the
mini-ninjas audio/loop/coroutine fixes are regression-tested here).

**Phase 3 — Native Vulkan renderer with preserved game decode.**
Keep mini-ninjas-nx's PM4 reader and shader identification (its game-specific
decode), replace the deko3d backend with a Vulkan recorder structured like
nfsmw-nx `nfsmw_nativo_*` (3-slot frames, resolve-swap, texture cache with
untiling, pipeline cache). Use NativeXRenderer's observer/trace methodology to
verify state reconstruction, and `spv_android.py` fixes for Android drivers.
Translate shaders offline (XenosRecomp pipeline) into the `.dslib`-style
library built locally from the user's game data.

**Phase 4 — Optimizations, measured per nfsmw-nx `measuring.md`.**
Apply, in the order donors found profitable: build-level (LTO/PGO/direct
calls — mini-ninjas `optimize_codegen`/`local_regs` and nfsmw `share_registers`),
busy-wait taming, ring-thread allocation removal, selective read-back,
mini-ninjas v1.0.6–1.0.8 GPU guards (clears, MSAA extents, grass patch) ported
from deko3d semantics to Vulkan.

**Guardrails.**
- No game data, XEX, generated code, or shader bytes in Git; the audit hash
  (`2747afb1…`) gates codegen.
- Per-file provenance headers + §9 table updates for every imported file.
- GPL-3.0 for the combined work; `LICENSES/` folder mirroring mini-ninjas-nx's
  practice; LGPL relinking documented.
- Switch-only code (deko3d, Horizon, NVN replay, Mesa NVK patches) is never
  copied blindly; each exclusion is recorded in §7.

---

*Audit performed against live clones on 2026-12-06. Commit hashes above are the
authoritative record of what was inspected; re-audit if a donor moves before
its code is imported.*
