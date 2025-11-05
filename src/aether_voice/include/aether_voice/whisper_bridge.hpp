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

#ifndef AETHER_VOICE__WHISPER_BRIDGE_HPP_
#define AETHER_VOICE__WHISPER_BRIDGE_HPP_

#include <functional>
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <thread>
#include <atomic>
#include <deque>
#include <condition_variable>

namespace aether_voice
{

/**
 * @brief Configuration for WhisperBridge subprocess
 */
struct WhisperBridgeConfig
{
  std::string python_executable = "python3";
  std::string script_path = "aether_transcriber_bridge.py";
  int sample_rate = 16000;
  int channels = 1;
  bool auto_restart = true;
  int max_restart_attempts = 3;
  int restart_delay_ms = 1000;
  size_t stderr_buffer_size = 1024;  // Lines to keep in stderr buffer
};

/**
 * @brief Bidirectional subprocess bridge for Whisper-based transcription
 *
 * This class manages a Python subprocess that performs real-time audio transcription.
 * It provides thread-safe bidirectional communication with the subprocess:
 * - Streams raw 16-bit PCM audio data to the subprocess via stdin
 * - Reads transcribed text from the subprocess via stdout
 * - Captures stderr for debugging
 * - Automatically restarts the subprocess on crash
 * - Implements graceful shutdown on destruction
 *
 * The class is thread-safe and can be used from multiple threads simultaneously.
 *
 * Example usage:
 * @code
 *   WhisperBridgeConfig config;
 *   config.script_path = "/path/to/aether_transcriber_bridge.py";
 *
 *   WhisperBridge bridge(config);
 *   if (!bridge.start()) {
 *     std::cerr << "Failed to start bridge: " << bridge.getLastError() << std::endl;
 *     return;
 *   }
 *
 *   // Stream audio
 *   std::vector<int16_t> audio_chunk = get_audio_data();
 *   bridge.writeAudio(audio_chunk);
 *
 *   // Read transcription
 *   std::string text;
 *   if (bridge.readText(text)) {
 *     std::cout << "Transcribed: " << text << std::endl;
 *   }
 *
 *   // Check stderr for errors
 *   auto errors = bridge.getStderrLines(10);
 *   for (const auto& line : errors) {
 *     std::cerr << "Subprocess: " << line << std::endl;
 *   }
 * @endcode
 */
class WhisperBridge
{
public:
  /**
   * @brief Construct a new WhisperBridge
   *
   * @param config Configuration parameters
   */
  explicit WhisperBridge(const WhisperBridgeConfig& config = WhisperBridgeConfig());

  /**
   * @brief Destroy the WhisperBridge and cleanup subprocess
   */
  ~WhisperBridge();

  // Delete copy operations (resource management)
  WhisperBridge(const WhisperBridge&) = delete;
  WhisperBridge& operator=(const WhisperBridge&) = delete;

  /**
   * @brief Start the subprocess
   *
   * Launches the Python subprocess and sets up bidirectional pipes.
   * Starts background threads for monitoring stdout and stderr.
   *
   * @return true on success, false on failure
   */
  bool start();

  /**
   * @brief Stop the subprocess gracefully
   *
   * Sends SIGTERM to the subprocess and waits for it to exit.
   * If it doesn't exit within a timeout, sends SIGKILL.
   *
   * @return true on success, false on failure
   */
  bool stop();

  /**
   * @brief Check if the subprocess is currently running
   *
   * @return true if running, false otherwise
   */
  bool isRunning() const;

  /**
   * @brief Write audio data to the subprocess stdin
   *
   * Thread-safe. Audio data is sent as raw 16-bit PCM samples.
   * If the subprocess is not running and auto_restart is enabled,
   * it will attempt to restart it.
   *
   * @param audio_data Vector of 16-bit PCM audio samples
   * @return true on success, false on failure
   */
  bool writeAudio(const std::vector<int16_t>& audio_data);

  /**
   * @brief Read a line of transcribed text from subprocess stdout
   *
   * Thread-safe. Non-blocking - returns immediately if no data is available.
   *
   * @param text Output parameter for the transcribed text
   * @return true if text was read, false if no data available
   */
  bool readText(std::string& text);

  /**
   * @brief Get recent stderr lines from the subprocess
   *
   * Thread-safe. Returns up to max_lines most recent stderr lines.
   *
   * @param max_lines Maximum number of lines to return (0 = all)
   * @return Vector of stderr lines
   */
  std::vector<std::string> getStderrLines(size_t max_lines = 0) const;

  /**
   * @brief Get the last error message
   *
   * @return std::string Error message
   */
  std::string getLastError() const;

  /**
   * @brief Get the current configuration
   *
   * @return WhisperBridgeConfig Current configuration
   */
  WhisperBridgeConfig getConfig() const { return config_; }

  /**
   * @brief Get the number of times the subprocess has restarted
   *
   * @return int Restart count
   */
  int getRestartCount() const { return restart_count_.load(); }

  /**
   * @brief Check if the subprocess has exceeded max restart attempts
   *
   * @return true if max restarts exceeded, false otherwise
   */
  bool isMaxRestartsExceeded() const;

private:
  /**
   * @brief Internal function to launch the subprocess
   *
   * @return true on success, false on failure
   */
  bool launchSubprocess();

  /**
   * @brief Internal function to kill the subprocess
   *
   * @param force If true, send SIGKILL, otherwise SIGTERM
   */
  void killSubprocess(bool force = false);

  /**
   * @brief Attempt to restart the subprocess
   *
   * @return true on success, false on failure
   */
  bool restartSubprocess();

  /**
   * @brief Background thread function to read stdout
   */
  void stdoutReaderThread();

  /**
   * @brief Background thread function to read stderr
   */
  void stderrReaderThread();

  /**
   * @brief Background thread function to monitor subprocess health
   */
  void monitorThread();

  /**
   * @brief Set the last error message (thread-safe)
   *
   * @param error Error message
   */
  void setLastError(const std::string& error);

  // Configuration
  WhisperBridgeConfig config_;

  // Process management
  pid_t pid_ = -1;
  int stdin_fd_ = -1;
  int stdout_fd_ = -1;
  int stderr_fd_ = -1;

  // Thread management
  std::atomic<bool> running_{false};
  std::atomic<bool> should_stop_{false};
  std::unique_ptr<std::thread> stdout_thread_;
  std::unique_ptr<std::thread> stderr_thread_;
  std::unique_ptr<std::thread> monitor_thread_;

  // Data buffers (protected by mutexes)
  mutable std::mutex stdout_mutex_;
  std::deque<std::string> stdout_buffer_;
  std::condition_variable stdout_cv_;

  mutable std::mutex stderr_mutex_;
  std::deque<std::string> stderr_buffer_;

  mutable std::mutex error_mutex_;
  std::string last_error_;

  // Restart tracking
  std::atomic<int> restart_count_{0};
  std::chrono::steady_clock::time_point last_restart_time_;
  mutable std::mutex restart_mutex_;
};

}  // namespace aether_voice

#endif  // AETHER_VOICE__WHISPER_BRIDGE_HPP_
