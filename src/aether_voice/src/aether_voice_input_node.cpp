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
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <poll.h>
#include <errno.h>
#include <cstring>

class AetherVoiceInputNode : public rclcpp::Node
{
public:
  AetherVoiceInputNode() : Node("aether_voice_input_node")
  {
    RCLCPP_INFO(this->get_logger(), "Initializing Aether Voice Input Node...");

    // Declare and get parameters
    this->declare_parameter<int>("sample_rate", 16000);
    this->declare_parameter<int>("channels", 1);
    this->declare_parameter<double>("chunk_duration", 3.0);
    this->declare_parameter<std::string>("whisper_model", "base");
    this->declare_parameter<std::string>("python_script_path",
      "/root/aether_ws/install/aether_voice/lib/aether_voice/aether_transcriber_bridge.py");
    this->declare_parameter<int>("audio_buffer_frames", 0);  // 0 = auto-calculate

    sample_rate_ = this->get_parameter("sample_rate").as_int();
    channels_ = this->get_parameter("channels").as_int();
    chunk_duration_ = this->get_parameter("chunk_duration").as_double();
    whisper_model_ = this->get_parameter("whisper_model").as_string();
    python_script_path_ = this->get_parameter("python_script_path").as_string();

    int buffer_frames_param = this->get_parameter("audio_buffer_frames").as_int();
    frames_per_buffer_ = (buffer_frames_param > 0)
      ? buffer_frames_param
      : static_cast<int>(sample_rate_ * chunk_duration_);

    RCLCPP_INFO(
      this->get_logger(),
      "Config: rate=%dHz, channels=%d, chunk=%.1fs (%d frames), model=%s",
      sample_rate_, channels_, chunk_duration_, frames_per_buffer_, whisper_model_.c_str()
    );

    // Create publisher
    publisher_ = this->create_publisher<std_msgs::msg::String>("/aether/voice_input", 10);

    // Initialize PortAudio
    if (!initPortAudio()) {
      RCLCPP_FATAL(this->get_logger(), "Failed to initialize PortAudio - aborting");
      throw std::runtime_error("PortAudio initialization failed");
    }

    // Start Python transcriber subprocess
    if (!startTranscriberProcess()) {
      RCLCPP_FATAL(this->get_logger(), "Failed to start transcriber subprocess - aborting");
      cleanupPortAudio();
      throw std::runtime_error("Transcriber process startup failed");
    }

    // Set pipes to non-blocking mode
    setNonBlocking(transcriber_stdin_);
    setNonBlocking(transcriber_stdout_);

    // Start worker threads
    running_ = true;
    audio_thread_ = std::thread(&AetherVoiceInputNode::audioThreadFunc, this);
    transcription_thread_ = std::thread(&AetherVoiceInputNode::transcriptionThreadFunc, this);

    RCLCPP_INFO(this->get_logger(), "Voice input node ready - listening for audio");
  }

  ~AetherVoiceInputNode()
  {
    RCLCPP_INFO(this->get_logger(), "Shutting down voice input node...");

    running_ = false;

    // Wait for threads with timeout
    if (audio_thread_.joinable()) {
      audio_thread_.join();
    }
    if (transcription_thread_.joinable()) {
      transcription_thread_.join();
    }

    // Cleanup resources
    stopTranscriberProcess();
    cleanupPortAudio();

    RCLCPP_INFO(this->get_logger(), "Shutdown complete");
  }

private:
  bool initPortAudio()
  {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
      RCLCPP_ERROR(this->get_logger(), "PortAudio init failed: %s", Pa_GetErrorText(err));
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
    RCLCPP_INFO(this->get_logger(), "Using input device: %s", device_info->name);

    input_params.channelCount = channels_;
    input_params.sampleFormat = paInt16;
    input_params.suggestedLatency = device_info->defaultLowInputLatency;
    input_params.hostApiSpecificStreamInfo = nullptr;

    err = Pa_OpenStream(
      &stream_,
      &input_params,
      nullptr,
      sample_rate_,
      frames_per_buffer_,
      paClipOff,
      nullptr,
      nullptr
    );

    if (err != paNoError) {
      RCLCPP_ERROR(this->get_logger(), "Failed to open stream: %s", Pa_GetErrorText(err));
      Pa_Terminate();
      return false;
    }

    err = Pa_StartStream(stream_);
    if (err != paNoError) {
      RCLCPP_ERROR(this->get_logger(), "Failed to start stream: %s", Pa_GetErrorText(err));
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
    int stdin_pipe[2];
    int stdout_pipe[2];

    if (pipe(stdin_pipe) != 0) {
      RCLCPP_ERROR(this->get_logger(), "Failed to create stdin pipe: %s", strerror(errno));
      return false;
    }

    if (pipe(stdout_pipe) != 0) {
      RCLCPP_ERROR(this->get_logger(), "Failed to create stdout pipe: %s", strerror(errno));
      close(stdin_pipe[0]);
      close(stdin_pipe[1]);
      return false;
    }

    pid_t pid = fork();

    if (pid < 0) {
      RCLCPP_ERROR(this->get_logger(), "Failed to fork: %s", strerror(errno));
      close(stdin_pipe[0]);
      close(stdin_pipe[1]);
      close(stdout_pipe[0]);
      close(stdout_pipe[1]);
      return false;
    }

    if (pid == 0) {
      // Child process
      close(stdin_pipe[1]);
      close(stdout_pipe[0]);

      dup2(stdin_pipe[0], STDIN_FILENO);
      dup2(stdout_pipe[1], STDOUT_FILENO);
      dup2(stdout_pipe[1], STDERR_FILENO);

      close(stdin_pipe[0]);
      close(stdout_pipe[1]);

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

      // If we reach here, exec failed
      perror("execl failed");
      exit(1);
    }

    // Parent process
    close(stdin_pipe[0]);
    close(stdout_pipe[1]);

    transcriber_pid_ = pid;
    transcriber_stdin_ = stdin_pipe[1];
    transcriber_stdout_ = stdout_pipe[0];

    RCLCPP_INFO(this->get_logger(), "Started transcriber process (PID: %d)", transcriber_pid_);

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
      RCLCPP_INFO(this->get_logger(), "Terminating transcriber process (PID: %d)", transcriber_pid_);
      kill(transcriber_pid_, SIGTERM);

      // Wait for process to exit (with timeout)
      int status;
      int wait_count = 0;
      while (wait_count < 50) {  // 5 seconds max
        pid_t result = waitpid(transcriber_pid_, &status, WNOHANG);
        if (result == transcriber_pid_) {
          RCLCPP_INFO(this->get_logger(), "Transcriber process exited gracefully");
          break;
        } else if (result < 0) {
          RCLCPP_WARN(this->get_logger(), "waitpid error: %s", strerror(errno));
          break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        wait_count++;
      }

      if (wait_count >= 50) {
        RCLCPP_WARN(this->get_logger(), "Transcriber did not exit, sending SIGKILL");
        kill(transcriber_pid_, SIGKILL);
        waitpid(transcriber_pid_, &status, 0);
      }

      transcriber_pid_ = -1;
    }
  }

  void setNonBlocking(int fd)
  {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
      RCLCPP_WARN(this->get_logger(), "Failed to get fd flags: %s", strerror(errno));
      return;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
      RCLCPP_WARN(this->get_logger(), "Failed to set non-blocking: %s", strerror(errno));
    }
  }

  void audioThreadFunc()
  {
    RCLCPP_INFO(this->get_logger(), "Audio capture thread started");

    std::vector<int16_t> buffer(frames_per_buffer_ * channels_);
    size_t consecutive_errors = 0;
    const size_t max_consecutive_errors = 10;

    while (running_ && rclcpp::ok()) {
      PaError err = Pa_ReadStream(stream_, buffer.data(), frames_per_buffer_);

      if (err != paNoError) {
        if (err == paInputOverflowed) {
          RCLCPP_WARN_THROTTLE(
            this->get_logger(),
            *this->get_clock(),
            5000,
            "Input overflow detected (audio buffer overrun)"
          );
          consecutive_errors = 0;
          continue;
        }

        RCLCPP_ERROR(
          this->get_logger(),
          "Error reading audio stream: %s",
          Pa_GetErrorText(err)
        );

        consecutive_errors++;
        if (consecutive_errors >= max_consecutive_errors) {
          RCLCPP_FATAL(
            this->get_logger(),
            "Too many consecutive audio errors (%zu), stopping",
            consecutive_errors
          );
          running_ = false;
          break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        continue;
      }

      consecutive_errors = 0;

      // Write audio to transcriber subprocess (non-blocking)
      size_t bytes_to_write = buffer.size() * sizeof(int16_t);
      const uint8_t* data_ptr = reinterpret_cast<const uint8_t*>(buffer.data());
      size_t total_written = 0;

      while (total_written < bytes_to_write && running_) {
        ssize_t written = write(
          transcriber_stdin_,
          data_ptr + total_written,
          bytes_to_write - total_written
        );

        if (written > 0) {
          total_written += written;
        } else if (written < 0) {
          if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // Pipe is full, wait a bit
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
          } else if (errno == EPIPE) {
            RCLCPP_ERROR(this->get_logger(), "Transcriber process pipe broken (EPIPE)");
            running_ = false;
            break;
          } else {
            RCLCPP_ERROR(
              this->get_logger(),
              "Error writing to transcriber: %s",
              strerror(errno)
            );
            running_ = false;
            break;
          }
        }
      }

      if (total_written < bytes_to_write) {
        RCLCPP_WARN(
          this->get_logger(),
          "Incomplete audio write: %zu/%zu bytes",
          total_written,
          bytes_to_write
        );
      }
    }

    RCLCPP_INFO(this->get_logger(), "Audio capture thread stopped");
  }

  void transcriptionThreadFunc()
  {
    RCLCPP_INFO(this->get_logger(), "Transcription thread started");

    struct pollfd pfd;
    pfd.fd = transcriber_stdout_;
    pfd.events = POLLIN;

    std::string line_buffer;
    char read_buffer[4096];

    while (running_ && rclcpp::ok()) {
      // Poll with timeout
      int poll_result = poll(&pfd, 1, 1000);  // 1 second timeout

      if (poll_result < 0) {
        if (errno == EINTR) {
          continue;
        }
        RCLCPP_ERROR(this->get_logger(), "Poll error: %s", strerror(errno));
        break;
      }

      if (poll_result == 0) {
        // Timeout, no data available
        continue;
      }

      if (pfd.revents & POLLIN) {
        ssize_t bytes_read = read(transcriber_stdout_, read_buffer, sizeof(read_buffer) - 1);

        if (bytes_read > 0) {
          read_buffer[bytes_read] = '\0';
          line_buffer.append(read_buffer, bytes_read);

          // Process complete lines
          size_t newline_pos;
          while ((newline_pos = line_buffer.find('\n')) != std::string::npos) {
            std::string line = line_buffer.substr(0, newline_pos);
            line_buffer.erase(0, newline_pos + 1);

            // Trim whitespace
            line.erase(0, line.find_first_not_of(" \t\r\n"));
            line.erase(line.find_last_not_of(" \t\r\n") + 1);

            if (!line.empty()) {
              RCLCPP_INFO(this->get_logger(), "Transcribed: '%s'", line.c_str());

              auto msg = std_msgs::msg::String();
              msg.data = line;
              publisher_->publish(msg);
            }
          }
        } else if (bytes_read == 0) {
          RCLCPP_WARN(this->get_logger(), "Transcriber stdout closed (EOF)");
          break;
        } else {
          if (errno == EAGAIN || errno == EWOULDBLOCK) {
            continue;
          }
          RCLCPP_ERROR(this->get_logger(), "Read error: %s", strerror(errno));
          break;
        }
      }

      if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        RCLCPP_WARN(
          this->get_logger(),
          "Poll event error: ERR=%d HUP=%d NVAL=%d",
          !!(pfd.revents & POLLERR),
          !!(pfd.revents & POLLHUP),
          !!(pfd.revents & POLLNVAL)
        );
        break;
      }
    }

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

  // Transcriber subprocess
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

  try {
    auto node = std::make_shared<AetherVoiceInputNode>();
    rclcpp::spin(node);
  } catch (const std::exception& e) {
    RCLCPP_FATAL(rclcpp::get_logger("aether_voice_input_node"), "Fatal error: %s", e.what());
    rclcpp::shutdown();
    return 1;
  }

  rclcpp::shutdown();
  return 0;
}
