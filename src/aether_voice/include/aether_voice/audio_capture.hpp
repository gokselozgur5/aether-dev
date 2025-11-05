// Copyright 2025 Goske
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef AETHER_VOICE__AUDIO_CAPTURE_HPP_
#define AETHER_VOICE__AUDIO_CAPTURE_HPP_

#include <portaudio.h>
#include <functional>
#include <string>
#include <vector>
#include <memory>
#include <stdexcept>

namespace aether_voice
{

/**
 * @brief Audio capture configuration
 */
struct AudioConfig
{
  int sample_rate = 16000;        // Hz
  int channels = 1;               // 1=mono, 2=stereo
  int frames_per_buffer = 512;    // Frames per callback
  PaSampleFormat sample_format = paInt16;  // 16-bit signed int
  double suggested_latency = 0.0; // 0.0 = use device default
};

/**
 * @brief Callback function type for audio data
 *
 * Parameters:
 *   - const int16_t* data: PCM audio buffer
 *   - size_t frame_count: Number of frames in buffer
 *   - void* user_data: User-provided context pointer
 *
 * Return:
 *   - true: Continue streaming
 *   - false: Stop streaming
 */
using AudioCallback = std::function<bool(const int16_t*, size_t, void*)>;

/**
 * @brief Real-time microphone audio capture using PortAudio
 *
 * This class initializes PortAudio, starts an audio stream, and delivers
 * real-time PCM audio buffers via a callback function. Designed for use
 * in ROS2 nodes that need to forward audio to subprocesses or process
 * audio in real-time.
 *
 * Example usage:
 * @code
 *   AudioCapture capture;
 *   AudioConfig config;
 *   config.sample_rate = 16000;
 *   config.channels = 1;
 *
 *   auto callback = [](const int16_t* data, size_t frames, void* user_data) {
 *     // Process audio data here
 *     return true;  // Continue streaming
 *   };
 *
 *   if (capture.initialize(config)) {
 *     capture.start(callback, nullptr);
 *   }
 * @endcode
 */
class AudioCapture
{
public:
  AudioCapture();
  ~AudioCapture();

  // Delete copy operations (resource management)
  AudioCapture(const AudioCapture&) = delete;
  AudioCapture& operator=(const AudioCapture&) = delete;

  /**
   * @brief Initialize PortAudio and configure the audio stream
   *
   * @param config Audio configuration parameters
   * @return true on success, false on failure
   */
  bool initialize(const AudioConfig& config);

  /**
   * @brief Start the audio stream with a callback
   *
   * @param callback Function to receive audio data
   * @param user_data Optional user data passed to callback
   * @return true on success, false on failure
   */
  bool start(AudioCallback callback, void* user_data = nullptr);

  /**
   * @brief Stop the audio stream
   *
   * @return true on success, false on failure
   */
  bool stop();

  /**
   * @brief Check if the stream is currently active
   *
   * @return true if active, false otherwise
   */
  bool isActive() const;

  /**
   * @brief Get the current configuration
   *
   * @return AudioConfig Current configuration
   */
  AudioConfig getConfig() const { return config_; }

  /**
   * @brief Get information about the input device
   *
   * @return std::string Device information
   */
  std::string getDeviceInfo() const;

  /**
   * @brief Get the last error message
   *
   * @return std::string Error message
   */
  std::string getLastError() const { return last_error_; }

  /**
   * @brief List all available input devices
   *
   * @return std::vector<std::string> Device names
   */
  static std::vector<std::string> listInputDevices();

private:
  /**
   * @brief PortAudio stream callback (static)
   *
   * This is the actual PortAudio callback that gets called from the audio thread.
   * It forwards the call to the user-provided callback.
   */
  static int portAudioCallback(
    const void* input_buffer,
    void* output_buffer,
    unsigned long frame_count,
    const PaStreamCallbackTimeInfo* time_info,
    PaStreamCallbackFlags status_flags,
    void* user_data
  );

  bool initialized_ = false;
  bool pa_initialized_ = false;
  AudioConfig config_;
  PaStream* stream_ = nullptr;
  AudioCallback user_callback_;
  void* user_data_ = nullptr;
  std::string last_error_;
  PaDeviceIndex device_index_ = paNoDevice;
};

}  // namespace aether_voice

#endif  // AETHER_VOICE__AUDIO_CAPTURE_HPP_
