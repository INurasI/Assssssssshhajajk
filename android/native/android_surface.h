/**
 * @file        android/native/android_surface.h
 * @brief       Presentation surface over an ANativeWindow
 *
 * Adapted from rex/ui/surface_switch.h of nx-mod/rexglue-sdk-nx (BSD-3-Clause).
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause).
 */

#pragma once

#include <rex/ui/surface.h>

struct ANativeWindow;

namespace rex::ui {

class Window;

class AndroidNativeWindowSurface final : public Surface {
 public:
  AndroidNativeWindowSurface(ANativeWindow* window, const Window& owner)
      : window_(window), owner_(owner) {}

  TypeIndex GetType() const override { return kTypeIndex_AndroidNativeWindow; }
  ANativeWindow* window() const { return window_; }

 protected:
  // The size the display wants, as tracked by the owning window. It can differ
  // from the ANativeWindow's current dimensions until the presenter recreates
  // the swapchain.
  bool GetSizeImpl(uint32_t& width_out, uint32_t& height_out) const override;

 private:
  ANativeWindow* window_;
  const Window& owner_;
};

}  // namespace rex::ui
