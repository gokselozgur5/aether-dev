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
#include <chrono>
#include <string>
#include <cstdio>
#include <memory>
#include <array>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <cstdlib>

class VoiceListenerNode : public rclcpp::Node
{
public:
  VoiceListenerNode() : Node("voice_listener")
  {
    RCLCPP_INFO(this->get_logger(), "Voice listener node started");

    // Declare and get parameters
    this->declare_parameter<int>("capture_duration_sec", 5);
    this->declare_parameter<int>("timer_interval_sec", 6);
    this->declare_parameter<int>("sample_rate", 16000);
    this->declare_parameter<std::string>("whisper_model", "base");
    this->declare_parameter<std::string>("audio_device", "default");

    capture_duration_ = this->get_parameter("capture_duration_sec").as_int();
    timer_interval_ = this->get_parameter("timer_interval_sec").as_int();
    sample_rate_ = this->get_parameter("sample_rate").as_int();
    whisper_model_ = this->get_parameter("whisper_model").as_string();
    audio_device_ = this->get_parameter("audio_device").as_string();

    RCLCPP_INFO(this->get_logger(), "Configuration: duration=%ds, sample_rate=%dHz, model=%s",
                capture_duration_, sample_rate_, whisper_model_.c_str());

    // Create publisher for voice commands
    publisher_ = this->create_publisher<std_msgs::msg::String>("/voice_command", 10);

    // Verify required commands are available
    if (!verifyDependencies()) {
      RCLCPP_ERROR(this->get_logger(), "Required dependencies not found. Node will not function properly.");
    }

    // Create timer to periodically capture and transcribe audio
    timer_ = this->create_wall_timer(
      std::chrono::seconds(timer_interval_),
      std::bind(&VoiceListenerNode::captureAndTranscribe, this)
    );

    RCLCPP_INFO(this->get_logger(), "Voice listener initialized. Publishing to /voice_command");
  }

private:
  bool verifyDependencies()
  {
    bool arecord_available = (system("which arecord > /dev/null 2>&1") == 0);
    bool whisper_available = (system("which whisper > /dev/null 2>&1") == 0);

    if (!arecord_available) {
      RCLCPP_WARN(this->get_logger(), "arecord command not found");
    }
    if (!whisper_available) {
      RCLCPP_WARN(this->get_logger(), "whisper command not found");
    }

    return arecord_available && whisper_available;
  }

  void captureAndTranscribe()
  {
    RCLCPP_DEBUG(this->get_logger(), "Starting audio capture cycle");

    std::string temp_audio_file;
    std::string transcript_file;

    try {
      // Generate temporary filename with timestamp
      auto timestamp = std::chrono::system_clock::now().time_since_epoch().count();
      temp_audio_file = "/tmp/aether_audio_" + std::to_string(timestamp) + ".wav";

      // Record audio using arecord
      if (!recordAudio(temp_audio_file)) {
        RCLCPP_WARN(this->get_logger(), "Audio recording failed");
        cleanupFile(temp_audio_file);
        return;
      }

      // Verify the audio file was created
      if (!std::filesystem::exists(temp_audio_file)) {
        RCLCPP_ERROR(this->get_logger(), "Audio file was not created: %s", temp_audio_file.c_str());
        return;
      }

      RCLCPP_DEBUG(this->get_logger(), "Audio captured successfully: %s", temp_audio_file.c_str());

      // Transcribe with Whisper
      transcript_file = transcribeAudio(temp_audio_file);

      if (transcript_file.empty()) {
        RCLCPP_WARN(this->get_logger(), "Whisper transcription failed");
        cleanupFile(temp_audio_file);
        return;
      }

      // Read and publish transcription
      std::string transcription = readTranscription(transcript_file);

      if (!transcription.empty()) {
        RCLCPP_INFO(this->get_logger(), "Transcription: %s", transcription.c_str());

        auto message = std_msgs::msg::String();
        message.data = transcription;
        publisher_->publish(message);

        RCLCPP_INFO(this->get_logger(), "Published to /voice_command");
      } else {
        RCLCPP_DEBUG(this->get_logger(), "No speech detected or empty transcription");
      }

      // Cleanup temporary files
      cleanupFile(temp_audio_file);
      cleanupFile(transcript_file);

    } catch (const std::exception& e) {
      RCLCPP_ERROR(this->get_logger(), "Exception in captureAndTranscribe: %s", e.what());
      cleanupFile(temp_audio_file);
      cleanupFile(transcript_file);
    }
  }

  bool recordAudio(const std::string& output_file)
  {
    // Build arecord command
    // Format: 16-bit PCM, mono, 16kHz (optimized for Whisper)
    std::stringstream cmd;
    cmd << "arecord -D " << audio_device_
        << " -f S16_LE"
        << " -r " << sample_rate_
        << " -c 1"
        << " -d " << capture_duration_
        << " " << output_file
        << " 2>/dev/null";

    RCLCPP_DEBUG(this->get_logger(), "Recording command: %s", cmd.str().c_str());

    int result = system(cmd.str().c_str());

    if (result != 0) {
      RCLCPP_WARN(this->get_logger(), "arecord failed with exit code: %d", result);
      return false;
    }

    return true;
  }

  std::string transcribeAudio(const std::string& audio_file)
  {
    // Build Whisper command
    std::stringstream cmd;
    cmd << "whisper " << audio_file
        << " --model " << whisper_model_
        << " --output_format txt"
        << " --output_dir /tmp"
        << " 2>/dev/null";

    RCLCPP_DEBUG(this->get_logger(), "Whisper command: %s", cmd.str().c_str());

    int result = system(cmd.str().c_str());

    if (result != 0) {
      RCLCPP_WARN(this->get_logger(), "whisper failed with exit code: %d", result);
      return "";
    }

    // Whisper outputs to filename without extension + .txt
    std::filesystem::path audio_path(audio_file);
    return "/tmp/" + audio_path.stem().string() + ".txt";
  }

  std::string readTranscription(const std::string& filename)
  {
    if (filename.empty() || !std::filesystem::exists(filename)) {
      RCLCPP_DEBUG(this->get_logger(), "Transcription file does not exist: %s", filename.c_str());
      return "";
    }

    try {
      std::ifstream file(filename);
      if (!file.is_open()) {
        RCLCPP_WARN(this->get_logger(), "Could not open transcription file: %s", filename.c_str());
        return "";
      }

      std::stringstream buffer;
      buffer << file.rdbuf();
      std::string content = buffer.str();

      // Trim whitespace
      size_t start = content.find_first_not_of(" \n\r\t");
      if (start == std::string::npos) {
        return "";
      }

      size_t end = content.find_last_not_of(" \n\r\t");
      return content.substr(start, end - start + 1);

    } catch (const std::exception& e) {
      RCLCPP_ERROR(this->get_logger(), "Exception reading transcription: %s", e.what());
      return "";
    }
  }

  void cleanupFile(const std::string& filepath)
  {
    if (filepath.empty()) {
      return;
    }

    try {
      if (std::filesystem::exists(filepath)) {
        std::filesystem::remove(filepath);
        RCLCPP_DEBUG(this->get_logger(), "Cleaned up file: %s", filepath.c_str());
      }
    } catch (const std::exception& e) {
      RCLCPP_WARN(this->get_logger(), "Failed to cleanup file %s: %s", filepath.c_str(), e.what());
    }
  }

  // ROS2 members
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;

  // Configuration parameters
  int capture_duration_;
  int timer_interval_;
  int sample_rate_;
  std::string whisper_model_;
  std::string audio_device_;
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<VoiceListenerNode>());
  rclcpp::shutdown();
  return 0;
}
