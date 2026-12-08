/**
 * @file        android/native/android_app_context.h
 * @brief       UI loop for Android on top of NativeActivity (android_native_app_glue)
 *
 * Adapted from the Switch counterpart rex/ui/windowed_app_context_switch.h of
 * nx-mod/rexglue-sdk-nx (BSD-3-Clause) and from nxnative-android
 * dm/android/front_android.c (MIT, Copyright 2026 seedds),
 * https://github.com/RogelioLB/nxnative-android @ d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#pragma once

#include <memory>
#include <vector>

#include <rex/ui/windowed_app_context.h>

struct android_app;
struct ANativeWindow;

namespace rex::ui {

class WindowAndroid;

// The UI thread is the thread that runs RunMainMessageLoop (the
// android_native_app_glue thread). It sleeps until there is work: functions
// posted from other threads, a glue command (focus, window, exit request) or
// an input event.
class AndroidWindowedAppContext final : public WindowedAppContext {
 public:
  // Does not take ownership; the glue owns the android_app for the whole
  // activity lifetime.
  explicit AndroidWindowedAppContext(android_app* app);
  ~AndroidWindowedAppContext() override;

  void NotifyUILoopOfPendingFunctions() override;
  void PlatformQuitFromUIThread() override;

  // Pumps glue commands until the native window exists (APP_CMD_INIT_WINDOW)
  // or the activity is destroyed. Call before creating the app's Window.
  bool WaitForNativeWindow();

  int RunMainMessageLoop();

  // Any thread.
  void WakeUILoop() { NotifyUILoopOfPendingFunctions(); }

  // UI thread only.
  void RegisterWindow(WindowAndroid* window);
  void UnregisterWindow(WindowAndroid* window);

  ANativeWindow* native_window() const { return native_window_; }

  // Called from the glue command handler, UI thread.
  void OnNativeWindowCreated(ANativeWindow* window);
  void OnNativeWindowDestroyed();
  void OnActivityPause();
  void OnActivityResume();
  void OnActivityDestroy();

 private:
  bool IsRegistered(const WindowAndroid* window) const;
  void ProcessQuitRequest();

  android_app* app_;
  ANativeWindow* native_window_ = nullptr;
  int wake_pipe_[2] = {-1, -1};
  std::vector<WindowAndroid*> windows_;
  bool focus_changed_ = false;
  bool quit_requested_ = false;
};

}  // namespace rex::ui
