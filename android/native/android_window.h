/**
 * @file        android/native/android_window.h
 * @brief       NativeActivity-backed window for the Android port
 *
 * Adapted from rex/ui/window_switch.h of nx-mod/rexglue-sdk-nx (BSD-3-Clause)
 * and nxnative-android dm/android/front_android.c (MIT, Copyright 2026 seedds).
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#pragma once

#include <rex/ui/window.h>

struct ANativeWindow;

namespace rex::ui {

class AndroidWindowedAppContext;

class WindowAndroid final : public Window {
 public:
  WindowAndroid(WindowedAppContext& app_context, std::string_view title,
                uint32_t desired_logical_width, uint32_t desired_logical_height);
  ~WindowAndroid() override;

  // ReXGlue asks for the platform window handle as a void*; on Android this is
  // the ANativeWindow* (the Vulkan presenter creates VK_KHR_android_surface).
  void* GetNativeWindowHandle() const override { return window_; }

  // UI thread. Called by AndroidWindowedAppContext on glue commands.
  void OnNativeWindowAvailable(ANativeWindow* window);
  void OnNativeWindowLost();
  void OnActivityFocusChange();

 protected:
  bool OpenImpl() override;
  void RequestCloseImpl() override;

  std::unique_ptr<Surface> CreateSurfaceImpl(Surface::TypeFlags allowed_types) override;

  void RequestPaintImpl() override;

 private:
  AndroidWindowedAppContext& android_app_context() const;

  ANativeWindow* window_ = nullptr;
};

}  // namespace rex::ui
