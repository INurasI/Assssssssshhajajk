/**
 * @file        android/native/android_audio_system.cpp
 * @brief       Audio output for Android through AAudio
 *
 * Adapted from rex/audio/switch/switch_audio_system.cpp of
 * nx-mod/rexglue-sdk-nx (BSD-3-Clause); the AAudio output follows
 * nxnative-android dm/android/coreaudio_aaudio.c (MIT, Copyright 2026 seedds),
 * https://github.com/RogelioLB/nxnative-android @ d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#include "android_audio_system.h"

#include <aaudio/AAudio.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>

#include <rex/assert.h>
#include <rex/audio/conversion.h>
#include <rex/audio/downmix.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>

// Shim declared by the pinned SDK (patches/android-0001): lets rex_app.cpp
// select this backend without the SDK depending on the title tree.
#include <rex/audio/android/android_audio_system.h>

REXCVAR_DEFINE_BOOL(audio_mute, false, "Audio", "Mute audio output");
REXCVAR_DEFINE_BOOL(audio_android_pump, true, "Audio",
                    "Request one guest frame per consumed frame (187.5 Hz pump) instead of "
                    "draining several at once; keeps the game's audio server thread fed");

namespace rex::audio::android {

namespace {

constexpr int32_t kSampleRate = 48000;
// One guest frame is kChannelSamples (256) sample frames: 5.333 ms at 48 kHz.
constexpr uint32_t kChunkFrames = AndroidAudioDriver::kChannelSamples;
// Bounded so the thread notices shutdown even if the device stops consuming.
constexpr int64_t kWaitTimeoutNs = 100'000'000;

}  // namespace

/* --- driver ------------------------------------------------------------------ */

AndroidAudioDriver::AndroidAudioDriver(memory::Memory* memory, rex::thread::Semaphore* semaphore)
    : AudioDriver(memory), semaphore_(semaphore) {}

AndroidAudioDriver::~AndroidAudioDriver() {
  std::lock_guard<std::mutex> guard(frames_mutex_);
  while (!frames_unused_.empty()) {
    delete[] frames_unused_.top();
    frames_unused_.pop();
  }
  while (!frames_queued_.empty()) {
    delete[] frames_queued_.front();
    frames_queued_.pop();
  }
}

void AndroidAudioDriver::SubmitFrame(uint32_t frame_ptr) {
  // Runs inside the guest callback while it holds the global critical region:
  // copy and return, never block on the device.
  const auto input_frame = memory_->TranslateVirtual<float*>(frame_ptr);
  float* output_frame;
  {
    std::lock_guard<std::mutex> guard(frames_mutex_);
    if (frames_unused_.empty()) {
      output_frame = new float[kFrameSamples];
    } else {
      output_frame = frames_unused_.top();
      frames_unused_.pop();
    }
  }
  std::memcpy(output_frame, input_frame, kFrameSamples * sizeof(float));
  std::lock_guard<std::mutex> guard(frames_mutex_);
  frames_queued_.push(output_frame);
}

bool AndroidAudioDriver::MixFrameInto(float* stereo_out, const StereoFold& fold, float gain,
                                      bool release) {
  float* frame;
  {
    std::lock_guard<std::mutex> guard(frames_mutex_);
    if (frames_queued_.empty()) {
      return false;
    }
    frame = frames_queued_.front();
    frames_queued_.pop();
  }
  sequential_6_BE_to_interleaved_2_LE(stereo_out, frame, kChannelSamples, fold, gain);
  {
    std::lock_guard<std::mutex> guard(frames_mutex_);
    frames_unused_.push(frame);
  }
  if (release && semaphore_) {
    semaphore_->Release(1);
  }
  return true;
}

size_t AndroidAudioDriver::QueuedFrames() {
  std::lock_guard<std::mutex> guard(frames_mutex_);
  return frames_queued_.size();
}

void AndroidAudioDriver::RequestFrame() {
  if (semaphore_) {
    semaphore_->Release(1);
  }
}

/* --- system ------------------------------------------------------------------ */

struct AndroidAudioSystem::Output {
  AAudioStream* stream = nullptr;
  std::thread thread;
  std::atomic<bool> stop{false};
};

AndroidAudioSystem::AndroidAudioSystem(runtime::FunctionDispatcher* function_dispatcher)
    : AudioSystem(function_dispatcher) {}

AndroidAudioSystem::~AndroidAudioSystem() { Shutdown(); }

std::unique_ptr<AudioSystem> AndroidAudioSystem::Create(
    runtime::FunctionDispatcher* function_dispatcher) {
  return std::make_unique<AndroidAudioSystem>(function_dispatcher);
}

X_STATUS AndroidAudioSystem::CreateDriver(size_t /*index*/, rex::thread::Semaphore* semaphore,
                                          AudioDriver** out_driver) {
  auto* driver = new AndroidAudioDriver(memory(), semaphore);
  {
    std::lock_guard<std::mutex> guard(drivers_mutex_);
    drivers_.push_back(driver);
  }
  *out_driver = driver;
  return X_STATUS_SUCCESS;
}

void AndroidAudioSystem::DestroyDriver(AudioDriver* driver) {
  {
    std::lock_guard<std::mutex> guard(drivers_mutex_);
    drivers_.erase(std::remove(drivers_.begin(), drivers_.end(), driver), drivers_.end());
  }
  delete driver;
}

bool AndroidAudioSystem::StartOutput() {
  output_ = std::make_unique<Output>();

  AAudioStreamBuilder* builder = nullptr;
  if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
    REXLOG_ERROR("AndroidAudioSystem: AAudio_createStreamBuilder failed");
    output_.reset();
    return false;
  }
  AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
  AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_EXCLUSIVE);
  AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
  AAudioStreamBuilder_setChannelCount(builder, 2);
  AAudioStreamBuilder_setSampleRate(builder, kSampleRate);
  AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);

  if (AAudioStreamBuilder_openStream(builder, &output_->stream) != AAUDIO_OK ||
      !output_->stream) {
    REXLOG_ERROR("AndroidAudioSystem: AAudioStreamBuilder_openStream failed");
    AAudioStreamBuilder_delete(builder);
    output_.reset();
    return false;
  }
  AAudioStreamBuilder_delete(builder);

  output_->stop.store(false);
  output_->thread = std::thread([this] { OutputThreadMain(); });
  if (AAudioStream_requestStart(output_->stream) != AAUDIO_OK) {
    REXLOG_ERROR("AndroidAudioSystem: AAudioStream_requestStart failed");
    StopOutput();
    return false;
  }
  REXLOG_INFO("AndroidAudioSystem: AAudio {} Hz stereo float, {} frames/chunk", kSampleRate,
              kChunkFrames);
  return true;
}

void AndroidAudioSystem::StopOutput() {
  if (!output_) {
    return;
  }
  output_->stop.store(true);
  if (output_->thread.joinable()) {
    output_->thread.join();
  }
  if (output_->stream) {
    AAudioStream_requestStop(output_->stream);
    AAudioStream_close(output_->stream);
    output_->stream = nullptr;
  }
  output_.reset();
}

void AndroidAudioSystem::OutputThreadMain() {
  // Mix one guest frame (256 sample frames) per driver per chunk and fold the
  // sum to stereo float, mirroring the Switch audout mixer.
  std::vector<float> chunk(kChunkFrames * 2, 0.0f);
  std::vector<float> frame_stereo(kChunkFrames * 2);
  const StereoFold fold = GetStereoFold();
  const float gain = REXCVAR_GET(audio_mute) ? 0.0f : 1.0f;
  const bool pump = REXCVAR_GET(audio_android_pump);

  while (!output_->stop.load(std::memory_order_acquire)) {
    std::fill(chunk.begin(), chunk.end(), 0.0f);
    bool any = false;
    {
      std::lock_guard<std::mutex> guard(drivers_mutex_);
      for (AndroidAudioDriver* driver : drivers_) {
        std::fill(frame_stereo.begin(), frame_stereo.end(), 0.0f);
        if (driver->MixFrameInto(frame_stereo.data(), fold, gain, true)) {
          any = true;
          for (size_t i = 0; i < chunk.size(); ++i) {
            chunk[i] += frame_stereo[i];
          }
          if (pump) {
            driver->RequestFrame();
          }
        }
      }
    }
    if (!any) {
      // Silence keeps the stream running; sleep one chunk period.
      std::this_thread::sleep_for(std::chrono::milliseconds(
          1000 * kChunkFrames / kSampleRate));
    }
    if (output_->stream) {
      // Blocking write; AAudio paces the loop at the device rate.
      AAudioStream_write(output_->stream, chunk.data(), kChunkFrames,
                         kWaitTimeoutNs / 1000000);
    }
  }
}

}  // namespace rex::audio::android

namespace rex::audio::android {

std::unique_ptr<rex::system::IAudioSystem> AndroidAudioSystemShim::Create(
    rex::runtime::FunctionDispatcher* function_dispatcher) {
  return AndroidAudioSystem::Create(function_dispatcher);
}

}  // namespace rex::audio::android
