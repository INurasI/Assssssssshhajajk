/**
 * @file        android/native/android_crash_file.cpp
 * @brief       Crash handler that writes crash.txt before dying.
 *
 * Installed from a constructor so it also catches failures in static
 * initialisers. Writes signal, fault address and a symbolised backtrace to
 * /sdcard/Android/data/org.minininjas.android/files/crash.txt and logcat, so
 * a device crash can be diagnosed without adb (just open the file manager).
 *
 * @license     GPL-3.0-or-later (combined work).
 */

#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <unwind.h>

namespace {

constexpr const char* kCrashPath = "/sdcard/Android/data/org.minininjas.android/files/crash.txt";
constexpr size_t kMaxFrames = 24;

struct BacktraceState {
  uintptr_t frames[kMaxFrames];
  size_t count = 0;
};

_Unwind_Reason_Code TraceFn(_Unwind_Context* ctx, void* arg) {
  auto* state = static_cast<BacktraceState*>(arg);
  if (state->count < kMaxFrames) {
    state->frames[state->count++] = _Unwind_GetIP(ctx);
  }
  return _URC_NO_REASON;
}

void WriteLine(int fd, const char* text) {
  if (fd >= 0) {
    (void)!write(fd, text, strlen(text));
  }
  __android_log_print(ANDROID_LOG_ERROR, "minininjas", "%s", text);
}

void CrashHandler(int sig, siginfo_t* info, void* /*ucontext*/) {
  char line[512];
  int fd = open(kCrashPath, O_WRONLY | O_CREAT | O_APPEND, 0666);

  snprintf(line, sizeof(line), "CRASH signal %d (code %d) fault address %p\n", sig,
           info ? info->si_code : 0, info ? info->si_addr : nullptr);
  WriteLine(fd, line);

  BacktraceState state;
  _Unwind_Backtrace(TraceFn, &state);
  for (size_t i = 0; i < state.count; ++i) {
    Dl_info dl{};
    if (dladdr(reinterpret_cast<void*>(state.frames[i]), &dl) && dl.dli_sname) {
      snprintf(line, sizeof(line), "  #%02zu %p %s + %zu\n", i, reinterpret_cast<void*>(state.frames[i]),
               dl.dli_sname,
               static_cast<size_t>(state.frames[i] - reinterpret_cast<uintptr_t>(dl.dli_saddr)));
    } else {
      snprintf(line, sizeof(line), "  #%02zu %p\n", i, reinterpret_cast<void*>(state.frames[i]));
    }
    WriteLine(fd, line);
  }
  if (fd >= 0) {
    close(fd);
  }
  _exit(128 + sig);
}

__attribute__((constructor)) void InstallCrashHandlers() {
  // Dedicated stack so the handler survives a corrupted thread stack.
  static char altstack[64 * 1024];
  stack_t ss{};
  ss.ss_sp = altstack;
  ss.ss_size = sizeof(altstack);
  sigaltstack(&ss, nullptr);

  struct sigaction sa {};
  sa.sa_sigaction = CrashHandler;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
  sigemptyset(&sa.sa_mask);
  const int signals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGSYS};
  for (int s : signals) {
    sigaction(s, &sa, nullptr);
  }
}

}  // namespace
