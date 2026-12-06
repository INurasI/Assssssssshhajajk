/**
 * @file        android/native/android_input_driver.h
 * @brief       Gamepad input driver for Android (NDK input events)
 *
 * Structure adapted from rex/input/switch/switch_input_driver.h of
 * nx-mod/rexglue-sdk-nx (BSD-3-Clause); event mapping follows nxnative-android
 * dm/android/front_android.c and java/org/nxnative/android/Gamepad.java (MIT,
 * Copyright 2026 seedds), https://github.com/RogelioLB/nxnative-android @
 * d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include <rex/input/input_driver.h>

namespace rex::input::android {

// Pad state shared between the NativeActivity glue (UI thread, writer) and
// GetDeviceState (guest threads, readers). Slot 0 merges every physical pad
// into player 1, like the Switch driver merges handheld controllers.
struct SharedPadState {
  struct Slot {
    uint16_t buttons = 0;
    uint8_t left_trigger = 0;
    uint8_t right_trigger = 0;
    float thumb_lx = 0.0f;  // -1..1
    float thumb_ly = 0.0f;
    float thumb_rx = 0.0f;
    float thumb_ry = 0.0f;
    uint32_t packet_number = 0;
    bool connected = false;
  };
  std::mutex mutex;
  std::array<Slot, 4> slots{};
  // Last vibration request (player 1), consumed by the haptics bridge.
  uint16_t rumble_left = 0;
  uint16_t rumble_right = 0;
  uint32_t rumble_packet = 0;
};

// Global state bridging glue events to the driver. Written from the UI thread.
SharedPadState* GetSharedPadState();

// Feed functions for the NativeActivity glue (android_native_app_glue
// onInputEvent). Return true when the event was consumed as game input.
bool FeedKeyEvent(int32_t key_code, int32_t action);
bool FeedMotionEvent(float lx, float ly, float rx, float ry, float lt, float rt,
                     float hat_x, float hat_y);
void FeedControllerConnected(bool connected);

class AndroidInputDriver final : public InputDriver {
 public:
  static constexpr size_t kSlotCount = 4;

  explicit AndroidInputDriver(rex::ui::Window* window, size_t window_z_order);
  ~AndroidInputDriver() override;

  X_STATUS Setup() override;

  void EnumerateDevices(std::vector<DeviceInfo>& out) override;
  X_RESULT GetDeviceState(DeviceId id, X_INPUT_STATE* out_state) override;
  X_RESULT GetDeviceCapabilities(DeviceId id, uint32_t flags,
                                 X_INPUT_CAPABILITIES* out_caps) override;
  X_RESULT SetDeviceVibration(DeviceId id, X_INPUT_VIBRATION* vibration) override;
  X_RESULT GetDeviceKeystroke(DeviceId id, uint32_t flags,
                              X_INPUT_KEYSTROKE* out_keystroke) override;

  void OnWindowAvailable(rex::ui::Window* window) override {
    ventana_ui_.store(window, std::memory_order_release);
  }

 private:
  std::atomic<rex::ui::Window*> ventana_ui_{nullptr};
};

// Factory hook referenced by the pinned SDK (patches/android-0001).
std::unique_ptr<InputDriver> CreateAndroidInputDriver(rex::ui::Window* window,
                                                      size_t window_z_order);

}  // namespace rex::input::android
