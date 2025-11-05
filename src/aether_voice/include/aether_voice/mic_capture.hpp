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

#ifndef AETHER_VOICE__MIC_CAPTURE_HPP_
#define AETHER_VOICE__MIC_CAPTURE_HPP_

#include <portaudio.h>
#include <functional>
#include <vector>
#include <mutex>
#include <atomic>
#include <cstdint>
#include <string>

namespace aether_voice
{

/**
 * @brief Callback function type for audio processing
 *
 * Called when ~100ms of audio data is ready.
 *
 * @param data Pointer to PCM audio buffer (16-bit signed integers)
 * @param byte_count Number of bytes in the buffer
 * @return true to continue capturing, false to stop
 */
using AudioProcessCallback = std::function<bool(const int16_t* data, size_t byte_count)>;

/**
 * @brief Production-ready microphone capture using PortAudio
 *
 * Designed for ROS2 nodes that need to forward audio to subprocesses
 * (e.g., Whisper transcription).
 *
 * Features:
 * - 16-bit mono PCM at 16kHz (optimized for Whisper)
 * - ~100ms chunks (1600 frames @ 16kHz)
 * - Ring buffer for reliable streaming
 * - RAII resource management
 * - Production-grade error handling
 *
 * Example usage:
 * @code
 *   MicrophoneCapture mic;
 *
 *   auto callback = [](const int16_t* data, size_t bytes) {
 *       write(subprocess_stdin, data, bytes);
 *       return true;
 *   };
 *
 *   if (mic.initialize()) {
 *       mic.start(callback);
 *   }
 * @endcode
 */
class MicrophoneCapture
{
public:
  MicrophoneCapture();
  ~MicrophoneCapture();

  // Delete copy/move operations (resource management)
  MicrophoneCapture(const MicrophoneCapture&) = delete;
  MicrophoneCapture& operator=(const MicrophoneCapture&) = delete;
  MicrophoneCapture(MicrophoneCapture&&) = delete;
  MicrophoneCapture& operator=(MicrophoneCapture&&) = delete;

  /**
   * @brief Initialize PortAudio and configure microphone stream
   *
   * Configures:
   * - Sample rate: 16000 Hz
   * - Channels: 1 (mono)
   * - Format: 16-bit signed PCM
   * - Chunk size: 1600 frames (~100ms)
   *
   * @return true on success, false on failure
   */
  bool initialize();

  /**
   * @brief Start capturing audio and forwarding to callback
   *
   * The callback will be invoked with ~100ms chunks of audio data.
   * Callback is called from a separate thread, so it must be thread-safe.
   *
   * @param callback Function to process audio chunks
   * @return true on success, false on failure
   */
  bool start(AudioProcessCallback callback);

  /**
   * @brief Stop capturing audio
   *
   * Gracefully stops the audio stream.
   *
   * @return true on success, false on failure
   */
  bool stop();

  /**
   * @brief Check if the stream is currently active
   *
   * @return true if capturing, false otherwise
   */
  bool isActive() const;

  /**
   * @brief Get the last error message
   *
   * @return Error description string
   */
  std::string getLastError() const { return last_error_; }

  /**
   * @brief Get information about the selected input device
   *
   * @return Device info string
   */
  std::string getDeviceInfo() const;

  /**
   * @brief Get statistics about captured audio
   *
   * @return Statistics string (frames captured, overruns, etc.)
   */
  std::string getStatistics() const;

  // Configuration constants
  static constexpr int SAMPLE_RATE = 16000;        // Hz (optimal for Whisper)
  static constexpr int CHANNELS = 1;               // Mono
  static constexpr int CHUNK_SIZE_MS = 100;        // Milliseconds
  static constexpr int FRAMES_PER_CHUNK = 1600;    // 16000 * 0.1 = 1600
  static constexpr int BYTES_PER_FRAME = 2;        // 16-bit = 2 bytes
  static constexpr int BYTES_PER_CHUNK = 3200;     // 1600 * 2

private:
  /**
   * @brief PortAudio callback (static)
   *
   * Called by PortAudio from audio thread.
   */
  static int portAudioCallback(
    const void* input_buffer,
    void* output_buffer,
    unsigned long frame_count,
    const PaStreamCallbackTimeInfo* time_info,
    PaStreamCallbackFlags status_flags,
    void* user_data
  );

  /**
   * @brief Process audio from PortAudio callback
   *
   * Accumulates frames into ~100ms chunks and calls user callback.
   */
  void processAudioChunk(const int16_t* input, size_t frame_count, PaStreamCallbackFlags flags);

  // PortAudio state
  bool pa_initialized_ = false;
  PaStream* stream_ = nullptr;
  PaDeviceIndex device_index_ = paNoDevice;

  // User callback
  AudioProcessCallback user_callback_;

  // Ring buffer for accumulating chunks
  std::vector<int16_t> chunk_buffer_;
  size_t chunk_buffer_pos_ = 0;

  // Thread safety
  mutable std::mutex mutex_;

  // Error tracking
  std::string last_error_;

  // Statistics
  std::atomic<uint64_t> total_frames_{0};
  std::atomic<uint64_t> total_chunks_{0};
  std::atomic<uint64_t> overflow_count_{0};
  std::atomic<bool> running_{false};
};

}  // namespace aether_voice

#endif  // AETHER_VOICE__MIC_CAPTURE_HPP_
