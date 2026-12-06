/**
 * @file        android/native/android_app_context.cpp
 * @brief       UI loop for Android on top of NativeActivity
 *
 * Adapted from rex/ui/windowed_app_context_switch.cpp (BSD-3-Clause) and
 * nxnative-android dm/android/front_android.c (MIT).
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#include "android_app_context.h"

#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>

#include <android/looper.h>
#include <android_native_app_glue.h>

#include <rex/logging.h>

#include "android_window.h"

namespace rex::ui {

namespace {

void HandleAppCmd(android_app* app, int32_t cmd) {
  auto* self = static_cast<AndroidWindowedAppContext*>(app->userData);
  if (!self) {
    return;
  }
  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      self->OnNativeWindowCreated(app->window);
      break;
    case APP_CMD_TERM_WINDOW:
      self->OnNativeWindowDestroyed();
      break;
    case APP_CMD_PAUSE:
      self->OnActivityPause();
      break;
    case APP_CMD_RESUME:
      self->OnActivityResume();
      break;
    case APP_CMD_DESTROY:
      self->OnActivityDestroy();
      break;
    default:
      break;
  }
}

}  // namespace

AndroidWindowedAppContext::AndroidWindowedAppContext(android_app* app) : app_(app) {
  app_->userData = this;
  app_->onAppCmd = HandleAppCmd;
  // A self-pipe wakes the looper when another thread posts pending functions.
  if (pipe(wake_pipe_) != 0) {
    REXLOG_ERROR("AndroidWindowedAppContext: wake pipe failed ({})", errno);
    wake_pipe_[0] = wake_pipe_[1] = -1;
  } else {
    ALooper* looper = ALooper_forThread();
    if (looper) {
      ALooper_addFd(looper, wake_pipe_[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT,
                    [](int, int, void* data) -> int {
                      char buf[16];
                      auto* self = static_cast<AndroidWindowedAppContext*>(data);
                      while (read(self->wake_pipe_[0], buf, sizeof(buf)) > 0) {
                      }
                      return 1;  // keep the callback registered
                    },
                    this);
    }
  }
}

AndroidWindowedAppContext::~AndroidWindowedAppContext() {
  // Execute leftover pending functions before the loop machinery goes away,
  // mirroring the shutdown contract documented in WindowedAppContext.
  ExecutePendingFunctionsFromUIThread();
  if (wake_pipe_[0] >= 0) {
    ALooper* looper = ALooper_forThread();
    if (looper) {
      ALooper_removeFd(looper, wake_pipe_[0]);
    }
    close(wake_pipe_[0]);
    close(wake_pipe_[1]);
    wake_pipe_[0] = wake_pipe_[1] = -1;
  }
  if (app_) {
    app_->userData = nullptr;
  }
}

void AndroidWindowedAppContext::NotifyUILoopOfPendingFunctions() {
  if (wake_pipe_[1] >= 0) {
    const char wake = 1;
    [[maybe_unused]] const ssize_t written = write(wake_pipe_[1], &wake, 1);
  }
}

void AndroidWindowedAppContext::PlatformQuitFromUIThread() {
  quit_requested_ = true;
  NotifyUILoopOfPendingFunctions();
}

bool AndroidWindowedAppContext::WaitForNativeWindow() {
  while (!native_window_ && app_ && !app_->destroyRequested) {
    int events = 0;
    android_poll_source* source = nullptr;
    // 100 ms cap so a posted function cannot starve while we wait.
    ALooper_pollAll(100, nullptr, &events, reinterpret_cast<void**>(&source));
    if (source) {
      source->process(app_, source);
    }
    ExecutePendingFunctionsFromUIThread(false);
  }
  return native_window_ != nullptr;
}

int AndroidWindowedAppContext::RunMainMessageLoop() {
  while (!quit_requested_ && !(app_ && app_->destroyRequested)) {
    int events = 0;
    android_poll_source* source = nullptr;
    ALooper_pollAll(-1, nullptr, &events, reinterpret_cast<void**>(&source));
    if (source) {
      source->process(app_, source);
    }
    ExecutePendingFunctionsFromUIThread(false);
    if (focus_changed_) {
      focus_changed_ = false;
      for (WindowAndroid* window : windows_) {
        window->OnActivityFocusChange();
      }
    }
    if (HasQuitFromUIThread()) {
      break;
    }
  }
  ProcessQuitRequest();
  return EXIT_SUCCESS;
}

void AndroidWindowedAppContext::RegisterWindow(WindowAndroid* window) {
  if (!IsRegistered(window)) {
    windows_.push_back(window);
  }
}

void AndroidWindowedAppContext::UnregisterWindow(WindowAndroid* window) {
  windows_.erase(std::remove(windows_.begin(), windows_.end(), window), windows_.end());
}

bool AndroidWindowedAppContext::IsRegistered(const WindowAndroid* window) const {
  return std::find(windows_.begin(), windows_.end(), window) != windows_.end();
}

void AndroidWindowedAppContext::OnNativeWindowCreated(ANativeWindow* window) {
  native_window_ = window;
  if (window) {
    for (WindowAndroid* w : windows_) {
      w->OnNativeWindowAvailable(window);
    }
  }
  NotifyUILoopOfPendingFunctions();
}

void AndroidWindowedAppContext::OnNativeWindowDestroyed() {
  for (WindowAndroid* w : windows_) {
    w->OnNativeWindowLost();
  }
  native_window_ = nullptr;
}

void AndroidWindowedAppContext::OnActivityPause() { focus_changed_ = true; }

void AndroidWindowedAppContext::OnActivityResume() { focus_changed_ = true; }

void AndroidWindowedAppContext::OnActivityDestroy() {
  quit_requested_ = true;
  NotifyUILoopOfPendingFunctions();
}

void AndroidWindowedAppContext::ProcessQuitRequest() {
  if (app_ && !app_->destroyRequested) {
    ANativeActivity_finish(app_->activity);
  }
}

}  // namespace rex::ui
