/**
 * @file        android/native/android_surface.cpp
 * @brief       Presentation surface over an ANativeWindow
 *
 * Adapted from rex/ui/surface_switch.cpp of nx-mod/rexglue-sdk-nx (BSD-3-Clause).
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause).
 */

#include "android_surface.h"

#include <android/native_window.h>

#include <rex/ui/window.h>

namespace rex::ui {

bool AndroidNativeWindowSurface::GetSizeImpl(uint32_t& width_out, uint32_t& height_out) const {
  if (!window_) {
    return false;
  }
  // The Window tracks the size the game/graphics stack wants (OnActualSizeUpdate).
  // The ANativeWindow itself reports its buffer size; they agree after the
  // presenter recreates the swapchain on a resize.
  int32_t width = ANativeWindow_getWidth(window_);
  int32_t height = ANativeWindow_getHeight(window_);
  if (width <= 0 || height <= 0) {
    return false;
  }
  width_out = uint32_t(width);
  height_out = uint32_t(height);
  return true;
}

}  // namespace rex::ui
