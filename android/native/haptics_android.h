/**
 * @file        android/native/haptics_android.h
 * @brief       Rumble on the phone's vibrator (or the connected controller's)
 *
 * Adapted from nxnative-android dm/android/haptics_android.c (MIT,
 * Copyright 2026 seedds), https://github.com/RogelioLB/nxnative-android @
 * d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (MIT).
 */

#pragma once

#include <cstdint>

struct ANativeActivity;

namespace rex::input::android {

// Call once from the NativeActivity glue thread after startup.
void HapticsInit(ANativeActivity* activity);

// Motor speeds are XInput 0..65535 (left = low-frequency, right = high).
void HapticsSetRumble(uint16_t left, uint16_t right);

}  // namespace rex::input::android
