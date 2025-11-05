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

/**
 * @file audio_capture_example.cpp
 * @brief Examples showing how to use AudioCapture class
 *
 * This file contains three examples:
 * 1. Basic usage - capture and print audio stats
 * 2. ROS2 integration - capture and publish to topic
 * 3. Subprocess forwarding - pipe audio to external process
 */

#include "aether_voice/audio_capture.hpp"
#include <iostream>
#include <chrono>
#include <thread>
#include <atomic>
#include <cmath>
#include <unistd.h>

using namespace aether_voice;

// ============================================================================
// EXAMPLE 1: Basic Usage - Print audio statistics
// ============================================================================

std::atomic<size_t> total_frames{0};
std::atomic<int16_t> max_amplitude{0};

bool audioStatsCallback(const int16_t* data, size_t frame_count, void* user_data)
{
  total_frames += frame_count;

  // Calculate max amplitude in this chunk
  int16_t local_max = 0;
  for (size_t i = 0; i < frame_count; i++) {
    int16_t abs_val = std::abs(data[i]);
    if (abs_val > local_max) {
      local_max = abs_val;
    }
  }

  // Update global max
  int16_t current_max = max_amplitude.load();
  while (local_max > current_max &&
         !max_amplitude.compare_exchange_weak(current_max, local_max)) {
    // Keep trying until we successfully update or local_max is no longer bigger
  }

  return true;  // Continue streaming
}

void example1_basic_usage()
{
  std::cout << "\n=== Example 1: Basic Audio Capture ===\n";

  AudioCapture capture;

  // Configure audio
  AudioConfig config;
  config.sample_rate = 16000;
  config.channels = 1;
  config.frames_per_buffer = 512;

  // Initialize
  if (!capture.initialize(config)) {
    std::cerr << "Failed to initialize: " << capture.getLastError() << "\n";
    return;
  }

  std::cout << capture.getDeviceInfo() << "\n\n";

  // Start capturing
  std::cout << "Starting capture for 5 seconds...\n";
  if (!capture.start(audioStatsCallback)) {
    std::cerr << "Failed to start: " << capture.getLastError() << "\n";
    return;
  }

  // Let it run for 5 seconds
  for (int i = 5; i > 0; i--) {
    std::cout << "Recording... " << i << "s remaining\r" << std::flush;
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }

  // Stop
  capture.stop();

  // Print statistics
  double duration = static_cast<double>(total_frames) / config.sample_rate;
  double amplitude_percent = (static_cast<double>(max_amplitude) / 32768.0) * 100.0;

  std::cout << "\n\nStatistics:\n"
            << "  Total frames: " << total_frames << "\n"
            << "  Duration: " << duration << " seconds\n"
            << "  Max amplitude: " << max_amplitude << " (" << amplitude_percent << "%)\n";
}

// ============================================================================
// EXAMPLE 2: ROS2 Integration (simulated)
// ============================================================================

struct ROS2Context {
  std::atomic<size_t> messages_published{0};
  std::vector<int16_t> buffer;
};

bool ros2PublishCallback(const int16_t* data, size_t frame_count, void* user_data)
{
  ROS2Context* ctx = static_cast<ROS2Context*>(user_data);

  // In a real ROS2 node, you would do:
  // auto msg = std_msgs::msg::Audio();
  // msg.data.assign(data, data + frame_count);
  // publisher_->publish(msg);

  // For this example, just count messages
  ctx->messages_published++;

  // Store last buffer for inspection
  ctx->buffer.assign(data, data + frame_count);

  return true;
}

void example2_ros2_integration()
{
  std::cout << "\n=== Example 2: ROS2 Integration (Simulated) ===\n";

  AudioCapture capture;
  AudioConfig config;
  config.sample_rate = 16000;
  config.channels = 1;
  config.frames_per_buffer = 1024;

  if (!capture.initialize(config)) {
    std::cerr << "Failed to initialize: " << capture.getLastError() << "\n";
    return;
  }

  ROS2Context context;

  std::cout << "Publishing audio for 3 seconds...\n";
  capture.start(ros2PublishCallback, &context);

  std::this_thread::sleep_for(std::chrono::seconds(3));

  capture.stop();

  std::cout << "Published " << context.messages_published << " audio messages\n";
  std::cout << "Last buffer had " << context.buffer.size() << " samples\n";
}

// ============================================================================
// EXAMPLE 3: Subprocess Forwarding
// ============================================================================

struct SubprocessContext {
  int pipe_fd;
  std::atomic<size_t> bytes_written{0};
  std::atomic<bool> pipe_broken{false};
};

bool subprocessForwardCallback(const int16_t* data, size_t frame_count, void* user_data)
{
  SubprocessContext* ctx = static_cast<SubprocessContext*>(user_data);

  if (ctx->pipe_broken) {
    return false;  // Stop streaming
  }

  size_t bytes_to_write = frame_count * sizeof(int16_t);
  ssize_t written = write(ctx->pipe_fd, data, bytes_to_write);

  if (written < 0) {
    if (errno == EPIPE) {
      std::cerr << "Pipe broken!\n";
      ctx->pipe_broken = true;
      return false;
    }
    return true;  // Try again next time
  }

  ctx->bytes_written += written;
  return true;
}

void example3_subprocess_forwarding()
{
  std::cout << "\n=== Example 3: Subprocess Forwarding ===\n";

  // Create a pipe
  int pipefd[2];
  if (pipe(pipefd) != 0) {
    std::cerr << "Failed to create pipe\n";
    return;
  }

  // Fork a child process to consume the audio
  pid_t pid = fork();
  if (pid == 0) {
    // Child process - read from pipe
    close(pipefd[1]);  // Close write end

    std::cout << "[Child] Ready to receive audio data...\n";

    size_t total_bytes = 0;
    char buffer[4096];
    while (true) {
      ssize_t n = read(pipefd[0], buffer, sizeof(buffer));
      if (n <= 0) break;
      total_bytes += n;
    }

    std::cout << "[Child] Received " << total_bytes << " bytes total\n";
    close(pipefd[0]);
    exit(0);
  } else {
    // Parent process - capture and forward audio
    close(pipefd[0]);  // Close read end

    AudioCapture capture;
    AudioConfig config;
    config.sample_rate = 16000;
    config.channels = 1;
    config.frames_per_buffer = 512;

    if (!capture.initialize(config)) {
      std::cerr << "Failed to initialize: " << capture.getLastError() << "\n";
      close(pipefd[1]);
      return;
    }

    SubprocessContext context;
    context.pipe_fd = pipefd[1];

    std::cout << "[Parent] Starting audio capture and forwarding...\n";
    capture.start(subprocessForwardCallback, &context);

    std::this_thread::sleep_for(std::chrono::seconds(3));

    capture.stop();
    close(pipefd[1]);

    std::cout << "[Parent] Forwarded " << context.bytes_written << " bytes to subprocess\n";

    // Wait for child
    wait(nullptr);
  }
}

// ============================================================================
// EXAMPLE 4: List available devices
// ============================================================================

void example4_list_devices()
{
  std::cout << "\n=== Example 4: List Available Input Devices ===\n";

  auto devices = AudioCapture::listInputDevices();

  if (devices.empty()) {
    std::cout << "No input devices found!\n";
    return;
  }

  std::cout << "Found " << devices.size() << " input device(s):\n";
  for (const auto& device : devices) {
    std::cout << "  " << device << "\n";
  }
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char** argv)
{
  std::cout << "AudioCapture Usage Examples\n";
  std::cout << "===========================\n";

  // List devices first
  example4_list_devices();

  // Run examples
  if (argc > 1) {
    int example = std::atoi(argv[1]);
    switch (example) {
      case 1: example1_basic_usage(); break;
      case 2: example2_ros2_integration(); break;
      case 3: example3_subprocess_forwarding(); break;
      case 4: example4_list_devices(); break;
      default:
        std::cout << "\nUsage: " << argv[0] << " [1|2|3|4]\n"
                  << "  1: Basic usage\n"
                  << "  2: ROS2 integration\n"
                  << "  3: Subprocess forwarding\n"
                  << "  4: List devices\n";
        return 1;
    }
  } else {
    // Run all examples
    example1_basic_usage();
    example2_ros2_integration();
    example3_subprocess_forwarding();
  }

  return 0;
}
