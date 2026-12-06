/**
 * @file        android/native/android_audio_system.h
 * @brief       Audio output for Android through AAudio
 *
 * Structure adapted from rex/audio/switch/switch_audio_system.h of
 * nx-mod/rexglue-sdk-nx (BSD-3-Clause); the AAudio output follows
 * nxnative-android dm/android/coreaudio_aaudio.c (MIT, Copyright 2026 seedds),
 * https://github.com/RogelioLB/nxnative-android @ d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d
 *
 * @license     GPL-3.0-or-later (combined work); adapted portions keep their
 *              upstream notices (BSD-3-Clause / MIT).
 */

#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <queue>
#include <stack>
#include <vector>

#include <rex/audio/audio_driver.h>
#include <rex/audio/audio_system.h>
#include <rex/audio/downmix.h>
#include <rex/thread.h>

struct AAudioStream;

namespace rex::audio::android {

// One guest render client. SubmitFrame copies the guest frame and returns;
// the output thread of AndroidAudioSystem consumes it.
class AndroidAudioDriver final : public AudioDriver {
 public:
  static constexpr uint32_t kChannels = 6;
  static constexpr uint32_t kChannelSamples = 256;
  static constexpr uint32_t kFrameSamples = kChannels * kChannelSamples;

  AndroidAudioDriver(memory::Memory* memory, rex::thread::Semaphore* semaphore);
  ~AndroidAudioDriver() override;

  void SubmitFrame(uint32_t frame_ptr) override;

  // Output thread only. Folds the oldest queued frame to stereo and adds it to
  // stereo_out (kChannelSamples interleaved pairs), then releases the guest
  // semaphore for it if release is set. Returns false, touching nothing, if no
  // frame is queued.
  bool MixFrameInto(float* stereo_out, const StereoFold& fold, float gain, bool release);

  size_t QueuedFrames();
  void RequestFrame();

 private:
  rex::thread::Semaphore* semaphore_;
  std::mutex frames_mutex_;
  std::queue<float*> frames_queued_;
  std::stack<float*> frames_unused_;
};

// AAudio accepts one stereo stream per output; the guest may register several
// render clients. The system owns the stream and one output thread that mixes
// every client, like the Switch audout backend.
class AndroidAudioSystem final : public AudioSystem {
 public:
  explicit AndroidAudioSystem(runtime::FunctionDispatcher* function_dispatcher);
  ~AndroidAudioSystem() override;

  static bool IsAvailable() { return true; }
  static std::unique_ptr<AudioSystem> Create(runtime::FunctionDispatcher* function_dispatcher);

  X_STATUS CreateDriver(size_t index, rex::thread::Semaphore* semaphore,
                        AudioDriver** out_driver) override;
  void DestroyDriver(AudioDriver* driver) override;

 private:
  struct Output;

  bool StartOutput();
  void StopOutput();
  void OutputThreadMain();

  std::unique_ptr<Output> output_;
  // Guards drivers_. Held while mixing, so DestroyDriver never races a mix.
  std::mutex drivers_mutex_;
  std::vector<AndroidAudioDriver*> drivers_;
};

}  // namespace rex::audio::android
