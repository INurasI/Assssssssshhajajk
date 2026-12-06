/**
 * @file        android/native/haptics_android.cpp
 * @brief       Rumble on the phone's vibrator through JNI
 *
 * Adapted from nxnative-android dm/android/haptics_android.c (MIT,
 * Copyright 2026 seedds), https://github.com/RogelioLB/nxnative-android @
 * d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (MIT).
 */

#include "haptics_android.h"

#include <jni.h>

#include <android/native_activity.h>

#include <rex/logging.h>

namespace rex::input::android {

namespace {

JavaVM* g_vm = nullptr;
jobject g_activity = nullptr;  // global ref
jclass g_vibrator_class = nullptr;
jobject g_vibrator = nullptr;
jmethodID g_vibrate_ms = nullptr;   // vibrate(long)
jmethodID g_vibrate_wave = nullptr; // vibrate(VibrationEffect) (API 26+)
jmethodID g_cancel = nullptr;
uint16_t g_last_left = 0;
uint16_t g_last_right = 0;

JNIEnv* Env() {
  if (!g_vm) {
    return nullptr;
  }
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
    return nullptr;
  }
  return env;
}

}  // namespace

void HapticsInit(ANativeActivity* activity) {
  if (!activity) {
    return;
  }
  g_vm = activity->vm;
  JNIEnv* env = Env();
  if (!env) {
    REXLOG_ERROR("HapticsInit: no JNI env");
    return;
  }
  g_activity = env->NewGlobalRef(activity->clazz);

  jclass context_class = env->FindClass("android/content/Context");
  jfieldID vibrator_service =
      env->GetStaticFieldID(context_class, "VIBRATOR_SERVICE", "Ljava/lang/String;");
  jobject service_name = env->GetStaticObjectField(context_class, vibrator_service);
  jclass activity_class = env->GetObjectClass(activity->clazz);
  jmethodID get_system_service = env->GetMethodID(activity_class, "getSystemService",
                                                  "(Ljava/lang/String;)Ljava/lang/Object;");
  jobject vibrator = env->CallObjectMethod(activity->clazz, get_system_service, service_name);
  if (!vibrator) {
    REXLOG_ERROR("HapticsInit: no vibrator service");
    return;
  }
  g_vibrator = env->NewGlobalRef(vibrator);
  g_vibrator_class = static_cast<jclass>(env->NewGlobalRef(env->GetObjectClass(vibrator)));
  // vibrate(long) exists on every API level we target.
  g_vibrate_ms = env->GetMethodID(g_vibrator_class, "vibrate", "(J)V");
  g_cancel = env->GetMethodID(g_vibrator_class, "cancel", "()V");
  REXLOG_INFO("HapticsInit: vibrator ready");
}

void HapticsSetRumble(uint16_t left, uint16_t right) {
  if (left == g_last_left && right == g_last_right) {
    return;
  }
  g_last_left = left;
  g_last_right = right;
  JNIEnv* env = Env();
  if (!env || !g_vibrator) {
    return;
  }
  const uint32_t strength = left > right ? left : right;
  if (strength == 0) {
    if (g_cancel) {
      env->CallVoidMethod(g_vibrator, g_cancel);
    }
    return;
  }
  // Coarse mapping: strength to a short pulse length; continuous rumble on a
  // phone vibrator is a repeated pulse. Games get "game vibration" through the
  // NDK haptics engine on newer devices later (see android/README.md).
  const jlong ms = 20 + jlong(strength) * 130 / 65535;
  if (g_vibrate_ms) {
    env->CallVoidMethod(g_vibrator, g_vibrate_ms, ms);
  }
}

}  // namespace rex::input::android
