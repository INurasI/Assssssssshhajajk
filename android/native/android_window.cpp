/**
 * @file        android/native/android_window.cpp
 * @brief       NativeActivity-backed window for the Android port
 *
 * Adapted from rex/ui/window_switch.cpp of nx-mod/rexglue-sdk-nx (BSD-3-Clause)
 * and nxnative-android dm/android/front_android.c (MIT, Copyright 2026 seedds).
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#include "android_window.h"

#include <android/native_window.h>

#include <rex/logging.h>

#include "android_app_context.h"
#include "android_surface.h"

namespace rex::ui {

// Provided per platform by the UI library; the Android build links this file
// instead of window_switch.cpp / window_sdl.cpp.
std::unique_ptr<Window> Window::Create(WindowedAppContext& app_context,
                                       const std::string_view title, uint32_t desired_logical_width,
                                       uint32_t desired_logical_height) {
  return std::make_unique<WindowAndroid>(app_context, title, desired_logical_width,
                                         desired_logical_height);
}

WindowAndroid::WindowAndroid(WindowedAppContext& app_context, const std::string_view title,
                             uint32_t desired_logical_width, uint32_t desired_logical_height)
    : Window(app_context, title, desired_logical_width, desired_logical_height) {}

WindowAndroid::~WindowAndroid() {
  EnterDestructor();
  if (window_) {
    android_app_context().UnregisterWindow(this);
    window_ = nullptr;
  }
}

AndroidWindowedAppContext& WindowAndroid::android_app_context() const {
  return static_cast<AndroidWindowedAppContext&>(app_context());
}

bool WindowAndroid::OpenImpl() {
  // One display and the application owns all of it: the desired size passed to
  // Window::Create is ignored, as on Switch.
  ANativeWindow* window = android_app_context().native_window();
  if (!window) {
    REXLOG_ERROR("WindowAndroid: no ANativeWindow yet");
    return false;
  }
  window_ = window;
  android_app_context().RegisterWindow(this);

  const int32_t width = ANativeWindow_getWidth(window_);
  const int32_t height = ANativeWindow_getHeight(window_);
  REXLOG_INFO("WindowAndroid: surface {}x{}", width, height);

  // Actualize state for the common Window code. Listener dispatch is handled
  // by Window::Open after OpenImpl returns; this only records initial state.
  WindowDestructionReceiver destruction_receiver(this);
  OnActualSizeUpdate(uint32_t(width), uint32_t(height), destruction_receiver);
  return true;
}

void WindowAndroid::RequestCloseImpl() {
  // The activity lifecycle owns the window; ask the activity to finish.
  android_app_context().QuitFromUIThread();
}

std::unique_ptr<Surface> WindowAndroid::CreateSurfaceImpl(Surface::TypeFlags allowed_types) {
  if (!window_ || !(allowed_types & Surface::kTypeFlag_AndroidNativeWindow)) {
    return nullptr;
  }
  return std::make_unique<AndroidNativeWindowSurface>(window_, *this);
}

void WindowAndroid::RequestPaintImpl() {
  // Presentation is driven by the Vulkan presenter's vsync worker; the glue
  // loop has nothing to invalidate.
}

void WindowAndroid::OnNativeWindowAvailable(ANativeWindow* window) {
  if (!window_ && window) {
    // OpenImpl has not run yet: OpenImpl will pick the window up from the
    // context. Nothing else to do.
    return;
  }
  if (window_ != window) {
    // Recreated after TERM_WINDOW (rotation, resume): the presenter must
    // rebuild its swapchain through the usual surface requery.
    window_ = window;
    WindowDestructionReceiver destruction_receiver(this);
    OnActualSizeUpdate(uint32_t(ANativeWindow_getWidth(window_)),
                       uint32_t(ANativeWindow_getHeight(window_)), destruction_receiver);
  }
}

void WindowAndroid::OnNativeWindowLost() { window_ = nullptr; }

void WindowAndroid::OnActivityFocusChange() {
  // Menu shortcuts and input focus follow the activity focus; the input
  // driver reads the activity state directly.
}

}  // namespace rex::ui
