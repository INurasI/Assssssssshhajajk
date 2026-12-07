/**
 * @file        android/native/android_content_file.cpp
 * @brief       Open content:// URIs as file descriptors (Storage Access Framework).
 *
 * Implements rex::filesystem::OpenAndroidContentFileDescriptor, declared by
 * the SDK in rex/filesystem.h and used by MappedMemory::OpenForAndroidContentUri.
 * The SDK core calls this from any thread; JavaVM attaches threads on demand.
 *
 * @license     GPL-3.0-or-later (combined work).
 */

#include <rex/filesystem.h>

#include <jni.h>

#include <android/native_activity.h>

#include <string>

namespace {

ANativeActivity* g_activity = nullptr;

JavaVM* GetVm() { return g_activity ? g_activity->vm : nullptr; }

}  // namespace

// Called from the app entry point (windowed_app_main_android.cpp) with the
// NativeActivity that owns the content resolver.
void SetAndroidContentResolver(ANativeActivity* activity) { g_activity = activity; }

namespace rex::filesystem {

int OpenAndroidContentFileDescriptor(const std::string_view uri, const char* mode) {
  JavaVM* vm = GetVm();
  if (!vm || !mode) {
    return -1;
  }
  JNIEnv* env = nullptr;
  if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) {
    return -1;
  }
  int result = -1;
  do {
    jclass activity_class = env->GetObjectClass(g_activity->clazz);
    if (!activity_class) {
      break;
    }
    jmethodID get_resolver =
        env->GetMethodID(activity_class, "getContentResolver", "()Landroid/content/ContentResolver;");
    if (!get_resolver) {
      break;
    }
    jobject resolver = env->CallObjectMethod(g_activity->clazz, get_resolver);
    if (!resolver) {
      break;
    }
    jclass uri_class = env->FindClass("android/net/Uri");
    jmethodID uri_parse =
        uri_class ? env->GetStaticMethodID(uri_class, "parse", "(Ljava/lang/String;)Landroid/net/Uri;") : nullptr;
    if (!uri_parse) {
      break;
    }
    std::string uri_string(uri);
    jstring j_uri = env->NewStringUTF(uri_string.c_str());
    jobject j_uri_object = env->CallStaticObjectMethod(uri_class, uri_parse, j_uri);
    if (!j_uri_object) {
      break;
    }
    jclass resolver_class = env->GetObjectClass(resolver);
    jmethodID open_fd =
        resolver_class ? env->GetMethodID(resolver_class, "openFileDescriptor",
                                          "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;")
                       : nullptr;
    if (!open_fd) {
      break;
    }
    jstring j_mode = env->NewStringUTF(mode);
    jobject descriptor = env->CallObjectMethod(resolver, open_fd, j_uri_object, j_mode);
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      break;
    }
    if (!descriptor) {
      break;
    }
    jclass descriptor_class = env->GetObjectClass(descriptor);
    // detachFd() transfers the descriptor's ownership to the caller.
    jmethodID detach_fd = descriptor_class ? env->GetMethodID(descriptor_class, "detachFd", "()I") : nullptr;
    if (!detach_fd) {
      break;
    }
    result = env->CallIntMethod(descriptor, detach_fd);
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      result = -1;
    }
  } while (false);
  return result;
}

}  // namespace rex::filesystem
