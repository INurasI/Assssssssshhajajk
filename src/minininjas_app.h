#pragma once

#include <rex/filesystem.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/memory.h>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <stdexcept>

#include "minininjas_gpu.h"
#include "minininjas_full_frame.h"
#include "minininjas_native.h"
#if MINININJAS_PGO_RECORD
#include "minininjas_pgo.h"
#endif

REXCVAR_DECLARE(bool, input_service_shortcuts);
REXCVAR_DECLARE(bool, minininjas_native_ramp);
REXCVAR_DECLARE(bool, minininjas_worker_wait);
REXCVAR_DECLARE(bool, minininjas_local_regs);
REXCVAR_DECLARE(int32_t, nfsmw_io_resumen_s);
REXCVAR_DECLARE(int32_t, nfsmw_io_aviso_ms);

class MiniNinjasApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<MiniNinjasApp>(new MiniNinjasApp(ctx, "minininjas", PPCImageConfig));
  }

 protected:
  bool EnableBuiltinOverlays() const override { return false; }

#if MINININJAS_PGO_RECORD
  void OnWindowFocusChanged(bool focused) override {
    if (!focused) minininjas::pgo::Save();
  }
  bool OnWindowCloseRequested() override {
    minininjas::pgo::Save();
    return true;
  }
  void OnShutdown() override { minininjas::pgo::Save(); }
#endif

  void OnPostInitLogging() override { rex::SetAllLevels(spdlog::level::warn); }

  void OnPreSetup(rex::RuntimeConfig& config) override {
#if MINININJAS_ANDROID
    // Guest output quality (android-0021): FSR1 (EASU+RCAS) replaces the
    // bilinear stretch of the 360p-class guest image - the donor's headline
    // quality lever. Only when nothing else set it: the config toml and the
    // command line win. Switch back with present_effect = "bilinear"|"cas".
    if (rex::cvar::GetFlagSource("present_effect") == rex::cvar::Source::kDefault) {
      rex::cvar::SetFlagByName("present_effect", "fsr");
    }
    // Adrenotools plumbing (android-0020): the adrenotools cvars are kInitOnly
    // and live in the Vulkan instance TU, so they are set by name. Only fill
    // them when the config toml has not: the user's values win.
    if (rex::cvar::Query<std::string>("android_native_lib_dir").empty()) {
      if (const char* native_lib_dir = std::getenv("MINININJAS_NATIVE_LIB_DIR");
          native_lib_dir && *native_lib_dir) {
        rex::cvar::SetFlagByName("android_native_lib_dir", native_lib_dir);
      }
    }
    if (rex::cvar::Query<std::string>("android_tmp_dir").empty()) {
      if (const char* tmp_dir = std::getenv("MINININJAS_TMP_DIR"); tmp_dir && *tmp_dir) {
        rex::cvar::SetFlagByName("android_tmp_dir", tmp_dir);
      }
    }
#endif
    minininjas::cpu::EnableNativeRamp(REXCVAR_GET(minininjas_native_ramp));
    minininjas::cpu::EnableWorkerWait(REXCVAR_GET(minininjas_worker_wait));
#if MINININJAS_PGO_RECORD
    // GCC's recording map describes the original translation units.
    minininjas::cpu::local_registers_enabled = false;
#else
    minininjas::cpu::local_registers_enabled = REXCVAR_GET(minininjas_local_regs);
#endif
    REXCVAR_SET(input_service_shortcuts, false);
    REXCVAR_SET(nfsmw_io_resumen_s, 0);
    REXCVAR_SET(nfsmw_io_aviso_ms, 0);
    if (!config.graphics) config.graphics = minininjas::gpu::CreateGraphicsSystem();
  }

  void OnConfigurePaths(rex::PathConfig& paths) override {
    if (!paths.game_data_root.empty()) return;
#if MINININJAS_ANDROID
    // The NativeActivity glue exports these before the app starts
    // (android/native/windowed_app_main_android.cpp):
    //   MINININJAS_GAME_ROOT = <externalDataPath>/game   (scenes, movies, default.xex)
    //   MINININJAS_SAVE_ROOT = <internalDataPath>/saves
    //   MINININJAS_CACHE_ROOT = <internalDataPath>/cache
    if (const char* root = std::getenv("MINININJAS_GAME_ROOT"); root && *root) {
      paths.game_data_root = root;
    } else {
      paths.game_data_root = "/sdcard/Android/data/org.minininjas.android/files/game";
    }
    if (const char* saves = std::getenv("MINININJAS_SAVE_ROOT"); saves && *saves) {
      paths.user_data_root = saves;
    }
    if (const char* cache = std::getenv("MINININJAS_CACHE_ROOT"); cache && *cache) {
      paths.cache_root = cache;
    }
#else
    const auto folder = rex::filesystem::GetExecutableFolder();
    // Some standalone NRO loaders do not supply argv[0].
    paths.game_data_root = (folder.empty() ? std::filesystem::path("/switch/mini-ninjas") : folder) / "game";
#endif
  }

  void OnPostLoadXexImage() override {
    auto* mode = runtime()->memory()->TranslateVirtual<uint8_t*>(minininjas::full_frame::kModeAddress);
    const auto result = minininjas::full_frame::PatchMode({mode, minininjas::full_frame::kModeBytes});
    if (result == minininjas::full_frame::PatchResult::UnexpectedImage) {
      REXLOG_ERROR("[full-frame] Unsupported render-mode table at 826A3F60; no game data changed");
      throw std::runtime_error("Mini Ninjas full-frame mode signature mismatch");
    }
  }
};
