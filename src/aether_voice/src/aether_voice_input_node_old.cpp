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

#include <portaudio.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <memory>
#include <cstdio>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

class AetherVoiceInputNode : public rclcpp::Node
{
public:
  AetherVoiceInputNode() : Node("aether_voice_input_node")
  {
    RCLCPP_INFO(this->get_logger(), "Aether Voice Input Node starting...");

    // Declare parameters
    this->declare_parameter<int>("sample_rate", 16000);
    this->declare_parameter<int>("channels", 1);
    this->declare_parameter<double>("chunk_duration", 3.0);
    this->declare_parameter<std::string>("whisper_model", "base");
    this->declare_parameter<std::string>("python_script_path",
      "/root/aether_ws/src/aether_voice/scripts/aether_transcriber_bridge.py");

    sample_rate_ = this->get_parameter("sample_rate").as_int();
    channels_ = this->get_parameter("channels").as_int();
    chunk_duration_ = this->get_parameter("chunk_duration").as_double();
    whisper_model_ = this->get_parameter("whisper_model").as_string();
    python_script_path_ = this->get_parameter("python_script_path").as_string();

    frames_per_buffer_ = static_cast<int>(sample_rate_ * chunk_duration_);

    RCLCPP_INFO(
      this->get_logger(),
      "Configuration: rate=%dHz, channels=%d, chunk=%.1fs (%d frames), model=%s",
      sample_rate_,
      channels_,
      chunk_duration_,
      frames_per_buffer_,
      whisper_model_.c_str()
    );

    // Create publisher
    publisher_ = this->create_publisher<std_msgs::msg::String>(
      "/aether/voice_input",
      10
    );

    // Initialize PortAudio
    if (!initPortAudio()) {
      RCLCPP_ERROR(this->get_logger(), "Failed to initialize PortAudio");
      return;
    }

    // Start Python transcriber process
    if (!startTranscriberProcess()) {
      RCLCPP_ERROR(this->get_logger(), "Failed to start transcriber process");
      cleanupPortAudio();
      return;
    }

    // Start audio capture and transcription threads
    running_ = true;
    audio_thread_ = std::thread(&AetherVoiceInputNode::audioThreadFunc, this);
    transcription_thread_ = std::thread(&AetherVoiceInputNode::transcriptionThreadFunc, this);

    RCLCPP_INFO(this->get_logger(), "Voice input node ready");
  }

  ~AetherVoiceInputNode()
  {
    RCLCPP_INFO(this->get_logger(), "Shutting down voice input node");

    running_ = false;

    // Wait for threads
    if (audio_thread_.joinable()) {
      audio_thread_.join();
    }
    if (transcription_thread_.joinable()) {
      transcription_thread_.join();
    }

    // Cleanup
    stopTranscriberProcess();
    cleanupPortAudio();

    RCLCPP_INFO(this->get_logger(), "Shutdown complete");
  }

private:
  bool initPortAudio()
  {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
      RCLCPP_ERROR(
        this->get_logger(),
        "PortAudio init failed: %s",
        Pa_GetErrorText(err)
      );
      return false;
    }

    PaStreamParameters input_params;
    input_params.device = Pa_GetDefaultInputDevice();

    if (input_params.device == paNoDevice) {
      RCLCPP_ERROR(this->get_logger(), "No default input device found");
      Pa_Terminate();
      return false;
    }

    const PaDeviceInfo* device_info = Pa_GetDeviceInfo(input_params.device);
    RCLCPP_INFO(
      this->get_logger(),
      "Using input device: %s",
      device_info->name
    );

    input_params.channelCount = channels_;
    input_params.sampleFormat = paInt16;
    input_params.suggestedLatency = device_info->defaultLowInputLatency;
    input_params.hostApiSpecificStreamInfo = nullptr;

    err = Pa_OpenStream(
      &stream_,
      &input_params,
      nullptr,  // No output
      sample_rate_,
      frames_per_buffer_,
      paClipOff,
      nullptr,  // No callback, we'll use blocking I/O
      nullptr
    );

    if (err != paNoError) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Failed to open stream: %s",
        Pa_GetErrorText(err)
      );
      Pa_Terminate();
      return false;
    }

    err = Pa_StartStream(stream_);
    if (err != paNoError) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Failed to start stream: %s",
        Pa_GetErrorText(err)
      );
      Pa_CloseStream(stream_);
      Pa_Terminate();
      return false;
    }

    RCLCPP_INFO(this->get_logger(), "PortAudio initialized successfully");
    return true;
  }

  void cleanupPortAudio()
  {
    if (stream_) {
      Pa_StopStream(stream_);
      Pa_CloseStream(stream_);
      stream_ = nullptr;
    }
    Pa_Terminate();
  }

  bool startTranscriberProcess()
  {
    // Create pipes for stdin and stdout
    int stdin_pipe[2];
    int stdout_pipe[2];

    if (pipe(stdin_pipe) != 0 || pipe(stdout_pipe) != 0) {
      RCLCPP_ERROR(this->get_logger(), "Failed to create pipes");
      return false;
    }

    pid_t pid = fork();

    if (pid < 0) {
      RCLCPP_ERROR(this->get_logger(), "Failed to fork process");
      close(stdin_pipe[0]);
      close(stdin_pipe[1]);
      close(stdout_pipe[0]);
      close(stdout_pipe[1]);
      return false;
    }

    if (pid == 0) {
      // Child process
      close(stdin_pipe[1]);   // Close write end of stdin
      close(stdout_pipe[0]);  // Close read end of stdout

      // Redirect stdin and stdout
      dup2(stdin_pipe[0], STDIN_FILENO);
      dup2(stdout_pipe[1], STDOUT_FILENO);
      dup2(stdout_pipe[1], STDERR_FILENO);

      close(stdin_pipe[0]);
      close(stdout_pipe[1]);

      // Execute Python script
      std::string sample_rate_str = std::to_string(sample_rate_);
      std::string chunk_duration_str = std::to_string(chunk_duration_);

      execl(
        "/usr/bin/python3",
        "python3",
        python_script_path_.c_str(),
        whisper_model_.c_str(),
        sample_rate_str.c_str(),
        chunk_duration_str.c_str(),
        nullptr
      );

      // If execl fails
      RCLCPP_ERROR(this->get_logger(), "Failed to execute Python script");
      exit(1);
    }

    // Parent process
    close(stdin_pipe[0]);   // Close read end of stdin
    close(stdout_pipe[1]);  // Close write end of stdout

    transcriber_pid_ = pid;
    transcriber_stdin_ = stdin_pipe[1];
    transcriber_stdout_ = stdout_pipe[0];

    RCLCPP_INFO(
      this->get_logger(),
      "Started transcriber process (PID: %d)",
      transcriber_pid_
    );

    return true;
  }

  void stopTranscriberProcess()
  {
    if (transcriber_stdin_ >= 0) {
      close(transcriber_stdin_);
      transcriber_stdin_ = -1;
    }

    if (transcriber_stdout_ >= 0) {
      close(transcriber_stdout_);
      transcriber_stdout_ = -1;
    }

    if (transcriber_pid_ > 0) {
      RCLCPP_INFO(this->get_logger(), "Terminating transcriber process");
      kill(transcriber_pid_, SIGTERM);
      waitpid(transcriber_pid_, nullptr, 0);
      transcriber_pid_ = -1;
    }
  }

  void audioThreadFunc()
  {
    RCLCPP_INFO(this->get_logger(), "Audio capture thread started");

    std::vector<int16_t> buffer(frames_per_buffer_ * channels_);

    while (running_ && rclcpp::ok()) {
      PaError err = Pa_ReadStream(
        stream_,
        buffer.data(),
        frames_per_buffer_
      );

      if (err != paNoError) {
        if (err == paInputOverflowed) {
          RCLCPP_WARN(this->get_logger(), "Input overflow detected");
          continue;
        }
        RCLCPP_ERROR(
          this->get_logger(),
          "Error reading audio stream: %s",
          Pa_GetErrorText(err)
        );
        break;
      }

      // Write audio data to Python process
      ssize_t bytes_to_write = buffer.size() * sizeof(int16_t);
      ssize_t bytes_written = write(
        transcriber_stdin_,
        buffer.data(),
        bytes_to_write
      );

      if (bytes_written != bytes_to_write) {
        RCLCPP_ERROR(
          this->get_logger(),
          "Failed to write audio data to transcriber"
        );
        break;
      }
    }

    RCLCPP_INFO(this->get_logger(), "Audio capture thread stopped");
  }

  void transcriptionThreadFunc()
  {
    RCLCPP_INFO(this->get_logger(), "Transcription thread started");

    FILE* transcriber_output = fdopen(transcriber_stdout_, "r");
    if (!transcriber_output) {
      RCLCPP_ERROR(this->get_logger(), "Failed to open transcriber output stream");
      return;
    }

    char line[4096];
    while (running_ && rclcpp::ok()) {
      if (fgets(line, sizeof(line), transcriber_output) != nullptr) {
        std::string text(line);

        // Remove trailing newline
        if (!text.empty() && text.back() == '\n') {
          text.pop_back();
        }

        if (!text.empty()) {
          RCLCPP_INFO(this->get_logger(), "Transcribed: %s", text.c_str());

          // Publish to ROS2 topic
          auto msg = std_msgs::msg::String();
          msg.data = text;
          publisher_->publish(msg);
        }
      } else {
        // End of stream or error
        if (running_) {
          RCLCPP_WARN(this->get_logger(), "Transcriber output stream ended");
        }
        break;
      }
    }

    fclose(transcriber_output);
    RCLCPP_INFO(this->get_logger(), "Transcription thread stopped");
  }

  // ROS2 members
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;

  // Configuration
  int sample_rate_;
  int channels_;
  double chunk_duration_;
  int frames_per_buffer_;
  std::string whisper_model_;
  std::string python_script_path_;

  // PortAudio
  PaStream* stream_ = nullptr;

  // Transcriber process
  pid_t transcriber_pid_ = -1;
  int transcriber_stdin_ = -1;
  int transcriber_stdout_ = -1;

  // Threads
  std::atomic<bool> running_{false};
  std::thread audio_thread_;
  std::thread transcription_thread_;
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<AetherVoiceInputNode>());
  rclcpp::shutdown();
  return 0;
}
