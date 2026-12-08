/**
 * @file        android/native/android_input_driver.cpp
 * @brief       Gamepad input driver for Android (NDK input events)
 *
 * Structure adapted from rex/input/switch/switch_input_driver.cpp of
 * nx-mod/rexglue-sdk-nx (BSD-3-Clause); event mapping follows nxnative-android
 * dm/android/front_android.c (MIT, Copyright 2026 seedds).
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#include "android_input_driver.h"

#include <android/input.h>
#include <android/keycodes.h>

#include <algorithm>
#include <cmath>

#include <rex/logging.h>

#include "haptics_android.h"

namespace rex::input::android {

namespace {

// XInput button masks (Xbox 360 controller bit layout).
constexpr uint16_t kButtonDpadUp = 0x0001;
constexpr uint16_t kButtonDpadDown = 0x0002;
constexpr uint16_t kButtonDpadLeft = 0x0004;
constexpr uint16_t kButtonDpadRight = 0x0008;
constexpr uint16_t kButtonStart = 0x0010;
constexpr uint16_t kButtonBack = 0x0020;
constexpr uint16_t kButtonLs = 0x0040;
constexpr uint16_t kButtonRs = 0x0080;
constexpr uint16_t kButtonLb = 0x0100;
constexpr uint16_t kButtonRb = 0x0200;
constexpr uint16_t kButtonA = 0x1000;
constexpr uint16_t kButtonB = 0x2000;
constexpr uint16_t kButtonX = 0x4000;
constexpr uint16_t kButtonY = 0x8000;

SharedPadState g_state;

int16_t FloatToStick(float v) {
  const float clamped = std::max(-1.0f, std::min(1.0f, v));
  return int16_t(std::lround(clamped * 32767.0f));
}

}  // namespace

SharedPadState* GetSharedPadState() { return &g_state; }

bool FeedKeyEvent(int32_t key_code, int32_t action) {
  const bool down = action == AKEY_EVENT_ACTION_DOWN;
  uint16_t bit = 0;
  switch (key_code) {
    case AKEYCODE_BUTTON_A:
      bit = kButtonA;
      break;
    case AKEYCODE_BUTTON_B:
      bit = kButtonB;
      break;
    case AKEYCODE_BUTTON_X:
      bit = kButtonX;
      break;
    case AKEYCODE_BUTTON_Y:
      bit = kButtonY;
      break;
    case AKEYCODE_BUTTON_L1:
      bit = kButtonLb;
      break;
    case AKEYCODE_BUTTON_R1:
      bit = kButtonRb;
      break;
    case AKEYCODE_BUTTON_START:
    case AKEYCODE_BUTTON_MODE:
      bit = kButtonStart;
      break;
    case AKEYCODE_BUTTON_SELECT:
      bit = kButtonBack;
      break;
    case AKEYCODE_BUTTON_THUMBL:
      bit = kButtonLs;
      break;
    case AKEYCODE_BUTTON_THUMBR:
      bit = kButtonRs;
      break;
    case AKEYCODE_DPAD_UP:
      bit = kButtonDpadUp;
      break;
    case AKEYCODE_DPAD_DOWN:
      bit = kButtonDpadDown;
      break;
    case AKEYCODE_DPAD_LEFT:
      bit = kButtonDpadLeft;
      break;
    case AKEYCODE_DPAD_RIGHT:
      bit = kButtonDpadRight;
      break;
    default:
      return false;
  }
  std::lock_guard<std::mutex> guard(g_state.mutex);
  auto& slot = g_state.slots[0];
  if (down) {
    slot.buttons |= bit;
  } else {
    slot.buttons &= ~bit;
  }
  slot.connected = true;
  slot.packet_number++;
  return true;
}

bool FeedMotionEvent(float lx, float ly, float rx, float ry, float lt, float rt,
                     float hat_x, float hat_y) {
  std::lock_guard<std::mutex> guard(g_state.mutex);
  auto& slot = g_state.slots[0];
  slot.thumb_lx = lx;
  slot.thumb_ly = ly;  // NDK Y is up-positive; XInput is up-positive too.
  slot.thumb_rx = rx;
  slot.thumb_ry = ry;
  slot.left_trigger = uint8_t(std::lround(std::max(0.0f, std::min(1.0f, lt)) * 255.0f));
  slot.right_trigger = uint8_t(std::lround(std::max(0.0f, std::min(1.0f, rt)) * 255.0f));
  // HAT overrides the dpad bits; a stick can also map to dpad in the glue.
  slot.buttons &= ~(kButtonDpadUp | kButtonDpadDown | kButtonDpadLeft | kButtonDpadRight);
  if (hat_y < -0.5f) slot.buttons |= kButtonDpadUp;
  if (hat_y > 0.5f) slot.buttons |= kButtonDpadDown;
  if (hat_x < -0.5f) slot.buttons |= kButtonDpadLeft;
  if (hat_x > 0.5f) slot.buttons |= kButtonDpadRight;
  slot.connected = true;
  slot.packet_number++;
  return true;
}

void FeedControllerConnected(bool connected) {
  std::lock_guard<std::mutex> guard(g_state.mutex);
  g_state.slots[0].connected = connected;
}

/* --- driver ------------------------------------------------------------------ */

AndroidInputDriver::AndroidInputDriver(rex::ui::Window* window, size_t window_z_order)
    : InputDriver(window, window_z_order) {}

AndroidInputDriver::~AndroidInputDriver() = default;

X_STATUS AndroidInputDriver::Setup() {
  REXLOG_INFO("AndroidInputDriver: gamepad slots ready");
  return X_STATUS_SUCCESS;
}

void AndroidInputDriver::EnumerateDevices(std::vector<DeviceInfo>& out) {
  std::lock_guard<std::mutex> guard(g_state.mutex);
  for (size_t i = 0; i < kSlotCount; ++i) {
    if (g_state.slots[i].connected) {
      DeviceInfo info{};
      info.id = DeviceId(uint64_t(i) + 1);
      info.name = i == 0 ? "Android gamepad (player 1)" : "Android gamepad";
      // info.ordinal is assigned by the InputSystem.
      out.push_back(info);
    }
  }
}

X_RESULT AndroidInputDriver::GetDeviceState(DeviceId id, X_INPUT_STATE* out_state) {
  const uint64_t raw = uint64_t(id);
  const size_t slot_index = (raw >= 1 && raw <= kSlotCount) ? size_t(raw - 1) : 0;
  std::lock_guard<std::mutex> guard(g_state.mutex);
  const auto& slot = g_state.slots[slot_index];
  if (!slot.connected) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  out_state->packet_number = slot.packet_number;
  out_state->gamepad.buttons = slot.buttons;
  out_state->gamepad.left_trigger = slot.left_trigger;
  out_state->gamepad.right_trigger = slot.right_trigger;
  out_state->gamepad.thumb_lx = FloatToStick(slot.thumb_lx);
  out_state->gamepad.thumb_ly = FloatToStick(slot.thumb_ly);
  out_state->gamepad.thumb_rx = FloatToStick(slot.thumb_rx);
  out_state->gamepad.thumb_ry = FloatToStick(slot.thumb_ry);
  return X_ERROR_SUCCESS;
}

X_RESULT AndroidInputDriver::GetDeviceCapabilities(DeviceId /*id*/, uint32_t /*flags*/,
                                                   X_INPUT_CAPABILITIES* out_caps) {
  out_caps->type = 0;       // XINPUT_DEVTYPE_GAMEPAD
  out_caps->sub_type = 1;   // XINPUT_DEVSUBTYPE_GAMEPAD
  out_caps->flags = 0;
  out_caps->gamepad = {};
  out_caps->vibration.left_motor_speed = 0;
  out_caps->vibration.right_motor_speed = 0;
  return X_ERROR_SUCCESS;
}

X_RESULT AndroidInputDriver::SetDeviceVibration(DeviceId /*id*/, X_INPUT_VIBRATION* vibration) {
  std::lock_guard<std::mutex> guard(g_state.mutex);
  g_state.rumble_left = vibration->left_motor_speed;
  g_state.rumble_right = vibration->right_motor_speed;
  g_state.rumble_packet++;
  HapticsSetRumble(g_state.rumble_left, g_state.rumble_right);
  return X_ERROR_SUCCESS;
}

X_RESULT AndroidInputDriver::GetDeviceKeystroke(DeviceId /*id*/, uint32_t /*flags*/,
                                                X_INPUT_KEYSTROKE* out_keystroke) {
  // Keystrokes are for chat pads; the Android pad has none.
  return X_ERROR_EMPTY;
}

/* --- factory (referenced by the pinned SDK's input_system.cpp) ----------------- */

std::unique_ptr<InputDriver> CreateAndroidInputDriver(rex::ui::Window* window,
                                                      size_t window_z_order) {
  return std::make_unique<AndroidInputDriver>(window, window_z_order);
}

}  // namespace rex::input::android
