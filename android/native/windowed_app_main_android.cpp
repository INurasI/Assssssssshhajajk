/**
 * @file        android/native/windowed_app_main_android.cpp
 * @brief       Entry point for windowed applications on Android (NativeActivity)
 *
 * Adapted from rex/ui/windowed_app_main_switch.cpp of nx-mod/rexglue-sdk-nx
 * (BSD-3-Clause) and nxnative-android dm/android/front_android.c (MIT,
 * Copyright 2026 seedds), https://github.com/RogelioLB/nxnative-android @
 * d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * The APK's NativeActivity loads libminininjas.so (android.app.lib_name); the
 * android_native_app_glue spawns this thread and calls android_main. The
 * registered WindowedApp ("minininjas", see src/main.cpp) runs here.
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#include <rex/main_android.h>

#include <android/api-level.h>
#include <dlfcn.h>

namespace rex {
int GetAndroidApiLevel() {
  static const int level = android_get_device_api_level();
  return level;
}
}  // namespace rex

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <android_native_app_glue.h>
#include <android/native_activity.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/windowed_app.h>

#include "android_app_context.h"
#include "haptics_android.h"

void SetAndroidContentResolver(ANativeActivity* activity);

namespace {

void AndroidMain(android_app* app) {
  SetAndroidContentResolver(app->activity);
  // Minimal argument surface: cvars can be preset through the activity intent
  // extra "cvar" ("name=value name2=value2"), like nxnative's env.txt flow.
  int argc = 1;
  char arg0[] = "minininjas";
  char* argv[] = {arg0, nullptr};
  rex::cvar::Init(argc, argv);
  rex::cvar::ApplyEnvironment();
  rex::InitLoggingEarly();

  // Game data, saves and cache locations (consumed by
  // MiniNinjasApp::OnConfigurePaths in src/minininjas_app.h). Game files are
  // pushed to <externalDataPath>/game; saves stay in internal storage so an
  // app update keeps them (nxnative-android convention).
  if (app->activity) {
    const char* external = app->activity->externalDataPath;
    const char* internal = app->activity->internalDataPath;
    const char* data = external ? external : internal;
    if (data) {
      // The launcher (GameActivity) passes MINININJAS_GAME_ROOT via Os.setenv
      // before this process starts; only fall back to the app folder when the
      // game root has not been set (same contract as the donor launcher).
      static std::string game_root = std::string(data) + "/game";
      if (!std::getenv("MINININJAS_GAME_ROOT")) {
        setenv("MINININJAS_GAME_ROOT", game_root.c_str(), 1);
      }
      // First run: create the folder so the user can push game files without
      // guessing the scoped-storage path (see docs/ANDROID.md).
      std::error_code ec;
      std::filesystem::create_directories(game_root, ec);
      REXLOG_INFO("Android: game files dir {} (push default.xex + game data here)",
                  game_root);
    }
    if (internal) {
      static std::string save_root = std::string(internal) + "/saves";
      static std::string cache_root = std::string(internal) + "/cache";
      setenv("MINININJAS_SAVE_ROOT", save_root.c_str(), 1);
      setenv("MINININJAS_CACHE_ROOT", cache_root.c_str(), 1);
      std::error_code ec;
      std::filesystem::create_directories(save_root, ec);
      std::filesystem::create_directories(cache_root, ec);
    }
    // Adrenotools plumbing (android-0020): the hook .so files ship in the APK
    // and are extracted next to this library (extractNativeLibs=true), which
    // is the app's nativeLibraryDir. Resolve it from our own load path and
    // hand it to the cvars (consumed in MiniNinjasApp::OnPreSetup); adrenotools
    // also needs a writable tmp folder on Android 9 and older.
    {
      Dl_info info{};
      if (dladdr(reinterpret_cast<void*>(&rex::GetAndroidApiLevel), &info) && info.dli_fname) {
        static std::string native_lib_dir =
            std::filesystem::path(info.dli_fname).parent_path().string();
        setenv("MINININJAS_NATIVE_LIB_DIR", native_lib_dir.c_str(), 1);
        REXLOG_INFO("Android: native lib dir {} (adrenotools hooks)", native_lib_dir);
      }
      if (internal) {
        static std::string tmp_dir = std::string(internal) + "/tmp";
        setenv("MINININJAS_TMP_DIR", tmp_dir.c_str(), 1);
        std::error_code ec;
        std::filesystem::create_directories(tmp_dir, ec);
      }
    }
    rex::input::android::HapticsInit(app->activity);
  }

  int result = EXIT_FAILURE;
  {
    rex::ui::AndroidWindowedAppContext app_context(app);
    // The window arrives via APP_CMD_INIT_WINDOW before the app can draw.
    if (!app_context.WaitForNativeWindow()) {
      REXLOG_ERROR("Android: no native window; activity destroyed during startup");
      return;
    }

    rex::ui::WindowedApp::Creator creator = rex::ui::WindowedApp::GetCreator("minininjas");
    if (!creator) {
      REXLOG_ERROR("Android: app 'minininjas' is not registered in this library");
      return;
    }
    std::unique_ptr<rex::ui::WindowedApp> app_instance = creator(app_context);

    const bool initialized = app_instance->OnInitialize();
    if (!initialized) {
      REXLOG_ERROR("Android: app initialization failed");
    }
    result = initialized ? app_context.RunMainMessageLoop() : EXIT_FAILURE;

    app_instance->InvokeOnDestroy();
  }
  rex::FlushLogging();
  if (app->activity) {
    ANativeActivity_finish(app->activity);
  }
  std::exit(result);
}

}  // namespace

// android_native_app_glue entry: it spawns the thread that runs this.
void android_main(android_app* app) { AndroidMain(app); }
