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

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include "aether_voice/whisper_bridge.hpp"
#include "aether_voice/audio_capture.hpp"
#include "aether_logger/log_utils.hpp"

#include <memory>
#include <string>
#include <vector>
#include <chrono>
#include <filesystem>

namespace aether_voice
{

/**
 * @brief ROS 2 node for real-time voice transcription using WhisperBridge
 *
 * This node integrates WhisperBridge for subprocess-based audio transcription.
 * It captures audio from the system microphone (or can be extended to subscribe
 * to audio topics), streams it to a Whisper transcription subprocess, and
 * publishes transcribed text to a ROS 2 topic.
 *
 * Architecture:
 * - AudioCapture: Captures real-time PCM audio from microphone
 * - WhisperBridge: Manages Python subprocess for Whisper transcription
 * - Timer callback: Polls for transcriptions every 500ms
 * - Publisher: Publishes transcribed text to /voice_text
 *
 * The node is designed to be:
 * - Production-ready with comprehensive error handling
 * - Easy to extend (e.g., subscribe to audio topics instead of mic)
 * - Safe with automatic cleanup and graceful shutdown
 */
class AetherVoiceInputNode : public rclcpp::Node
{
public:
  AetherVoiceInputNode()
  : Node("aether_voice_input_node")
  {
    RCLCPP_INFO(this->get_logger(), "Initializing Aether Voice Input Node (WhisperBridge)");
    AETHER_LOG_INFO(this, "aether_voice_input", "Node initialization started");

    // Declare and get parameters
    declareParameters();
    loadParameters();

    // Log configuration
    RCLCPP_INFO(
      this->get_logger(),
      "Configuration: sample_rate=%dHz, channels=%d, model=%s",
      sample_rate_, channels_, whisper_model_.c_str()
    );

    // Create publisher for transcribed text
    voice_publisher_ = this->create_publisher<std_msgs::msg::String>(
      voice_topic_, 10
    );

    // Initialize WhisperBridge
    if (!initializeWhisperBridge()) {
      RCLCPP_FATAL(this->get_logger(), "Failed to initialize WhisperBridge");
      AETHER_LOG_ERROR(this, "aether_voice_input", "WhisperBridge initialization failed");
      throw std::runtime_error("WhisperBridge initialization failed");
    }
    AETHER_LOG_INFO(this, "aether_voice_input", "WhisperBridge initialized successfully");

    // Initialize audio capture (if enabled)
    if (enable_audio_capture_) {
      if (!initializeAudioCapture()) {
        RCLCPP_ERROR(this->get_logger(), "Failed to initialize audio capture");
        AETHER_LOG_ERROR(this, "aether_voice_input", "Audio capture initialization failed");
        RCLCPP_WARN(this->get_logger(), "Running in transcription-only mode");
        AETHER_LOG_WARN(this, "aether_voice_input", "Running in transcription-only mode");
      } else {
        AETHER_LOG_INFO(this, "aether_voice_input", "Audio capture initialized successfully");
      }
    } else {
      RCLCPP_INFO(this->get_logger(), "Audio capture disabled - waiting for audio topic subscription");
      AETHER_LOG_INFO(this, "aether_voice_input", "Audio capture disabled");
    }

    // Create timer to poll for transcriptions every 500ms
    poll_timer_ = this->create_wall_timer(
      std::chrono::milliseconds(500),
      std::bind(&AetherVoiceInputNode::pollTranscriptionCallback, this)
    );

    // Create timer to monitor subprocess health every 5 seconds
    health_timer_ = this->create_wall_timer(
      std::chrono::seconds(5),
      std::bind(&AetherVoiceInputNode::healthCheckCallback, this)
    );

    RCLCPP_INFO(this->get_logger(), "Voice input node ready - listening for transcriptions");
    AETHER_LOG_INFO(this, "aether_voice_input", "Node ready - listening for transcriptions on topic: " + voice_topic_);
    if (enable_audio_capture_) {
      RCLCPP_INFO(this->get_logger(), "Publishing transcriptions to topic: %s", voice_topic_.c_str());
    }
  }

  ~AetherVoiceInputNode()
  {
    RCLCPP_INFO(this->get_logger(), "Shutting down voice input node...");

    // Stop timers
    if (poll_timer_) {
      poll_timer_->cancel();
    }
    if (health_timer_) {
      health_timer_->cancel();
    }

    // Stop audio capture
    if (audio_capture_ && audio_capture_->isActive()) {
      RCLCPP_INFO(this->get_logger(), "Stopping audio capture");
      audio_capture_->stop();
    }

    // Stop WhisperBridge
    if (whisper_bridge_) {
      RCLCPP_INFO(this->get_logger(), "Stopping WhisperBridge subprocess");
      whisper_bridge_->stop();

      // Log final statistics
      RCLCPP_INFO(
        this->get_logger(),
        "WhisperBridge statistics: %d restarts, published %zu transcriptions",
        whisper_bridge_->getRestartCount(),
        transcription_count_
      );
    }

    RCLCPP_INFO(this->get_logger(), "Shutdown complete");
  }

private:
  /**
   * @brief Declare ROS 2 parameters with default values
   */
  void declareParameters()
  {
    // Audio parameters
    this->declare_parameter<int>("sample_rate", 16000);
    this->declare_parameter<int>("channels", 1);
    this->declare_parameter<int>("frames_per_buffer", 512);

    // Whisper parameters
    this->declare_parameter<std::string>("whisper_model", "base");
    this->declare_parameter<std::string>("python_executable", "python3");
    this->declare_parameter<std::string>(
      "script_path",
      "aether_transcriber_bridge.py"
    );

    // WhisperBridge parameters
    this->declare_parameter<bool>("auto_restart", true);
    this->declare_parameter<int>("max_restart_attempts", 3);
    this->declare_parameter<int>("restart_delay_ms", 1000);

    // Node parameters
    this->declare_parameter<std::string>("voice_topic", "/voice_text");
    this->declare_parameter<bool>("enable_audio_capture", true);
  }

  /**
   * @brief Load parameters from ROS 2 parameter server
   */
  void loadParameters()
  {
    // Audio parameters
    sample_rate_ = this->get_parameter("sample_rate").as_int();
    channels_ = this->get_parameter("channels").as_int();
    frames_per_buffer_ = this->get_parameter("frames_per_buffer").as_int();

    // Whisper parameters
    whisper_model_ = this->get_parameter("whisper_model").as_string();
    python_executable_ = this->get_parameter("python_executable").as_string();
    script_path_ = this->get_parameter("script_path").as_string();

    // WhisperBridge parameters
    auto_restart_ = this->get_parameter("auto_restart").as_bool();
    max_restart_attempts_ = this->get_parameter("max_restart_attempts").as_int();
    restart_delay_ms_ = this->get_parameter("restart_delay_ms").as_int();

    // Node parameters
    voice_topic_ = this->get_parameter("voice_topic").as_string();
    enable_audio_capture_ = this->get_parameter("enable_audio_capture").as_bool();
  }

  /**
   * @brief Initialize WhisperBridge subprocess
   */
  bool initializeWhisperBridge()
  {
    RCLCPP_INFO(this->get_logger(), "Initializing WhisperBridge subprocess...");

    // Resolve script path
    std::string resolved_script_path = resolveScriptPath(script_path_);
    if (resolved_script_path.empty()) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Could not find transcriber script: %s",
        script_path_.c_str()
      );
      return false;
    }

    RCLCPP_INFO(
      this->get_logger(),
      "Using transcriber script: %s",
      resolved_script_path.c_str()
    );

    // Configure WhisperBridge
    WhisperBridgeConfig config;
    config.python_executable = python_executable_;
    config.script_path = resolved_script_path;
    config.sample_rate = sample_rate_;
    config.channels = channels_;
    config.auto_restart = auto_restart_;
    config.max_restart_attempts = max_restart_attempts_;
    config.restart_delay_ms = restart_delay_ms_;

    // Create WhisperBridge
    whisper_bridge_ = std::make_unique<WhisperBridge>(config);

    // Start subprocess
    if (!whisper_bridge_->start()) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Failed to start WhisperBridge: %s",
        whisper_bridge_->getLastError().c_str()
      );
      return false;
    }

    RCLCPP_INFO(
      this->get_logger(),
      "WhisperBridge started successfully (model: %s)",
      whisper_model_.c_str()
    );

    return true;
  }

  /**
   * @brief Initialize audio capture from microphone
   */
  bool initializeAudioCapture()
  {
    RCLCPP_INFO(this->get_logger(), "Initializing audio capture...");

    // Configure AudioCapture
    AudioConfig audio_config;
    audio_config.sample_rate = sample_rate_;
    audio_config.channels = channels_;
    audio_config.frames_per_buffer = frames_per_buffer_;

    // Create AudioCapture
    audio_capture_ = std::make_unique<AudioCapture>();

    if (!audio_capture_->initialize(audio_config)) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Failed to initialize audio capture: %s",
        audio_capture_->getLastError().c_str()
      );
      return false;
    }

    // Log device info
    std::string device_info = audio_capture_->getDeviceInfo();
    RCLCPP_INFO(this->get_logger(), "Audio device: %s", device_info.c_str());

    // Start audio capture with callback
    auto audio_callback = [this](const int16_t* data, size_t frame_count, void* user_data) -> bool {
      return this->audioCallback(data, frame_count, user_data);
    };

    if (!audio_capture_->start(audio_callback)) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Failed to start audio capture: %s",
        audio_capture_->getLastError().c_str()
      );
      return false;
    }

    RCLCPP_INFO(this->get_logger(), "Audio capture started successfully");
    return true;
  }

  /**
   * @brief Resolve script path (check relative, absolute, and install paths)
   */
  std::string resolveScriptPath(const std::string& script_path)
  {
    namespace fs = std::filesystem;

    RCLCPP_INFO(this->get_logger(), "Searching for script: %s", script_path.c_str());

    // Try as-is (absolute or relative)
    if (fs::exists(script_path)) {
      RCLCPP_INFO(this->get_logger(), "Found script (as-is): %s", script_path.c_str());
      return fs::absolute(script_path).string();
    }

    // Try in ROS 2 jazzy install directory
    std::string install_path_jazzy = "/opt/ros/jazzy/lib/aether_voice/" + script_path;
    if (fs::exists(install_path_jazzy)) {
      RCLCPP_INFO(this->get_logger(), "Found script (jazzy): %s", install_path_jazzy.c_str());
      return install_path_jazzy;
    }

    // Try in ROS 2 humble install directory (fallback)
    std::string install_path = "/opt/ros/humble/lib/aether_voice/" + script_path;
    if (fs::exists(install_path)) {
      RCLCPP_INFO(this->get_logger(), "Found script (humble): %s", install_path.c_str());
      return install_path;
    }

    // Try in local install directory (colcon build)
    std::string local_install = std::string(std::getenv("HOME")) +
      "/aether_ws/install/aether_voice/lib/aether_voice/" + script_path;
    if (fs::exists(local_install)) {
      RCLCPP_INFO(this->get_logger(), "Found script (local): %s", local_install.c_str());
      return local_install;
    }

    // Try in workspace install
    std::string workspace_install = "/root/aether_ws/install/aether_voice/lib/aether_voice/" + script_path;
    if (fs::exists(workspace_install)) {
      RCLCPP_INFO(this->get_logger(), "Found script (workspace): %s", workspace_install.c_str());
      return workspace_install;
    }

    // Try in scripts directory relative to executable
    std::string scripts_path = "../lib/aether_voice/" + script_path;
    if (fs::exists(scripts_path)) {
      RCLCPP_INFO(this->get_logger(), "Found script (relative): %s", scripts_path.c_str());
      return fs::absolute(scripts_path).string();
    }

    RCLCPP_ERROR(this->get_logger(), "Script not found in any location!");
    RCLCPP_ERROR(this->get_logger(), "Searched paths:");
    RCLCPP_ERROR(this->get_logger(), "  - %s", script_path.c_str());
    RCLCPP_ERROR(this->get_logger(), "  - %s", install_path_jazzy.c_str());
    RCLCPP_ERROR(this->get_logger(), "  - %s", install_path.c_str());
    RCLCPP_ERROR(this->get_logger(), "  - %s", local_install.c_str());
    RCLCPP_ERROR(this->get_logger(), "  - %s", workspace_install.c_str());
    RCLCPP_ERROR(this->get_logger(), "  - %s", scripts_path.c_str());

    return "";  // Not found
  }

  /**
   * @brief Audio callback - called when new audio data is available
   *
   * This callback is called from the PortAudio thread, so it should be fast
   * and non-blocking.
   */
  bool audioCallback(const int16_t* data, size_t frame_count, void* /*user_data*/)
  {
    if (!whisper_bridge_ || !whisper_bridge_->isRunning()) {
      // Subprocess not running - log error periodically
      audio_error_count_++;
      if (audio_error_count_ % 100 == 0) {  // Log every 100 callbacks
        RCLCPP_WARN(
          this->get_logger(),
          "WhisperBridge not running - audio data dropped (%zu callbacks)",
          audio_error_count_
        );
      }
      return true;  // Continue capturing
    }

    // Convert to vector
    std::vector<int16_t> audio_data(data, data + frame_count);

    // Write to WhisperBridge
    if (!whisper_bridge_->writeAudio(audio_data)) {
      audio_error_count_++;
      if (audio_error_count_ % 100 == 0) {
        RCLCPP_ERROR(
          this->get_logger(),
          "Failed to write audio to WhisperBridge: %s (error count: %zu)",
          whisper_bridge_->getLastError().c_str(),
          audio_error_count_
        );
      }
    } else {
      audio_error_count_ = 0;  // Reset error count on success
    }

    return true;  // Continue capturing
  }

  /**
   * @brief Timer callback to poll for transcriptions (500ms interval)
   */
  void pollTranscriptionCallback()
  {
    if (!whisper_bridge_) {
      return;
    }

    // Read all available transcriptions
    std::string transcription;
    size_t transcriptions_read = 0;

    while (whisper_bridge_->readText(transcription)) {
      transcriptions_read++;

      // Trim whitespace
      transcription.erase(0, transcription.find_first_not_of(" \t\r\n"));
      transcription.erase(transcription.find_last_not_of(" \t\r\n") + 1);

      // Ignore empty lines
      if (transcription.empty()) {
        continue;
      }

      // Log and publish
      RCLCPP_INFO(this->get_logger(), "Transcribed: \"%s\"", transcription.c_str());
      AETHER_LOG_INFO(this, "aether_voice_input", "Transcription: " + transcription);

      auto msg = std_msgs::msg::String();
      msg.data = transcription;
      voice_publisher_->publish(msg);

      transcription_count_++;
    }

    // Log statistics periodically (every 10 seconds = 20 polls)
    poll_count_++;
    if (poll_count_ % 20 == 0 && transcription_count_ > 0) {
      RCLCPP_INFO(
        this->get_logger(),
        "Statistics: %zu transcriptions published, %d subprocess restarts",
        transcription_count_,
        whisper_bridge_->getRestartCount()
      );
    }
  }

  /**
   * @brief Health check callback to monitor subprocess status
   */
  void healthCheckCallback()
  {
    if (!whisper_bridge_) {
      return;
    }

    // Check if subprocess is running
    if (!whisper_bridge_->isRunning()) {
      RCLCPP_ERROR(
        this->get_logger(),
        "WhisperBridge subprocess is not running! Last error: %s",
        whisper_bridge_->getLastError().c_str()
      );
      AETHER_LOG_ERROR(this, "aether_voice_input", "WhisperBridge subprocess not running: " + whisper_bridge_->getLastError());

      // Check if max restarts exceeded
      if (whisper_bridge_->isMaxRestartsExceeded()) {
        RCLCPP_FATAL(
          this->get_logger(),
          "Max restart attempts (%d) exceeded - subprocess will not auto-restart",
          max_restart_attempts_
        );
        AETHER_LOG_ERROR(this, "aether_voice_input", "Max restart attempts exceeded - subprocess will not auto-restart");
        RCLCPP_FATAL(this->get_logger(), "Please check subprocess logs and restart the node");
      }
    }

    // Log recent stderr from subprocess
    auto stderr_lines = whisper_bridge_->getStderrLines(5);
    if (!stderr_lines.empty()) {
      RCLCPP_DEBUG(this->get_logger(), "Recent subprocess logs:");
      for (const auto& line : stderr_lines) {
        RCLCPP_DEBUG(this->get_logger(), "  | %s", line.c_str());
      }
    }
  }

  // ROS 2 members
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr voice_publisher_;
  rclcpp::TimerBase::SharedPtr poll_timer_;
  rclcpp::TimerBase::SharedPtr health_timer_;

  // Core components
  std::unique_ptr<WhisperBridge> whisper_bridge_;
  std::unique_ptr<AudioCapture> audio_capture_;

  // Configuration parameters
  int sample_rate_;
  int channels_;
  int frames_per_buffer_;
  std::string whisper_model_;
  std::string python_executable_;
  std::string script_path_;
  bool auto_restart_;
  int max_restart_attempts_;
  int restart_delay_ms_;
  std::string voice_topic_;
  bool enable_audio_capture_;

  // Statistics
  size_t transcription_count_{0};
  size_t audio_error_count_{0};
  size_t poll_count_{0};
};

}  // namespace aether_voice

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);

  try {
    auto node = std::make_shared<aether_voice::AetherVoiceInputNode>();
    rclcpp::spin(node);
  } catch (const std::exception& e) {
    RCLCPP_FATAL(
      rclcpp::get_logger("aether_voice_input_node"),
      "Fatal error during initialization: %s",
      e.what()
    );
    rclcpp::shutdown();
    return 1;
  }

  rclcpp::shutdown();
  return 0;
}
