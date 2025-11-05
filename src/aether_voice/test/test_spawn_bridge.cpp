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

#include <gtest/gtest.h>
#include "aether_voice/whisper_bridge.hpp"

#include <string>
#include <vector>
#include <cstdint>
#include <cmath>
#include <thread>
#include <chrono>
#include <fstream>
#include <unistd.h>
#include <sys/stat.h>

using namespace aether_voice;

// Helper function to create a mock Python script for testing
class MockScriptHelper
{
public:
  static std::string createMockScript(const std::string& behavior = "normal")
  {
    // Use unique path for each behavior to avoid collisions
    std::string script_path = "/tmp/test_whisper_bridge_" + behavior + ".py";
    std::ofstream script(script_path);

    if (behavior == "normal") {
      // Normal behavior: echo transcriptions
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "import time\n"
             << "print('Mock transcriber started', file=sys.stderr, flush=True)\n"
             << "sys.stderr.flush()\n"
             << "counter = 0\n"
             << "try:\n"
             << "    while True:\n"
             << "        chunk = sys.stdin.buffer.read(96000)  # 3 seconds at 16kHz\n"
             << "        if not chunk:\n"
             << "            break\n"
             << "        counter += 1\n"
             << "        output = f'Transcription {counter}'\n"
             << "        print(output, flush=True)\n"
             << "        print(f'Processed chunk {counter}', file=sys.stderr, flush=True)\n"
             << "except KeyboardInterrupt:\n"
             << "    print('Interrupted', file=sys.stderr)\n"
             << "except Exception as e:\n"
             << "    print(f'Error: {e}', file=sys.stderr)\n";
    } else if (behavior == "crash_immediately") {
      // Crash immediately after start
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "print('Crashing immediately', file=sys.stderr, flush=True)\n"
             << "sys.exit(1)\n";
    } else if (behavior == "crash_after_delay") {
      // Crash after processing some chunks
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "print('Will crash after 2 chunks', file=sys.stderr, flush=True)\n"
             << "counter = 0\n"
             << "try:\n"
             << "    while True:\n"
             << "        chunk = sys.stdin.buffer.read(96000)\n"
             << "        if not chunk:\n"
             << "            break\n"
             << "        counter += 1\n"
             << "        print(f'Chunk {counter}', flush=True)\n"
             << "        if counter >= 2:\n"
             << "            print('Crashing now', file=sys.stderr, flush=True)\n"
             << "            sys.exit(1)\n"
             << "except Exception as e:\n"
             << "    print(f'Error: {e}', file=sys.stderr)\n";
    } else if (behavior == "slow_start") {
      // Slow to start but works fine
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "import time\n"
             << "time.sleep(0.5)\n"
             << "print('Slow starter ready', file=sys.stderr, flush=True)\n"
             << "while True:\n"
             << "    chunk = sys.stdin.buffer.read(96000)\n"
             << "    if not chunk:\n"
             << "        break\n"
             << "    print('Got chunk', flush=True)\n";
    }

    script.close();
    chmod(script_path.c_str(), 0755);
    return script_path;
  }

  static void cleanup(const std::string& script_path)
  {
    unlink(script_path.c_str());
  }

  static std::vector<int16_t> generateTestAudio(int sample_rate, double duration, double frequency = 440.0)
  {
    int num_samples = static_cast<int>(sample_rate * duration);
    std::vector<int16_t> buffer(num_samples);

    for (int i = 0; i < num_samples; ++i) {
      double t = static_cast<double>(i) / sample_rate;
      double value = std::sin(2.0 * M_PI * frequency * t);
      buffer[i] = static_cast<int16_t>(value * 16000.0);  // 50% amplitude
    }

    return buffer;
  }
};

// Test fixture
class WhisperBridgeTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    // Create mock script for normal operation
    mock_script_path_ = MockScriptHelper::createMockScript("normal");
  }

  void TearDown() override
  {
    // Cleanup
    if (!mock_script_path_.empty()) {
      MockScriptHelper::cleanup(mock_script_path_);
    }
  }

  WhisperBridgeConfig createTestConfig()
  {
    WhisperBridgeConfig config;
    config.python_executable = "python3";
    config.script_path = mock_script_path_;
    config.sample_rate = 16000;
    config.channels = 1;
    config.auto_restart = true;
    config.max_restart_attempts = 3;
    config.restart_delay_ms = 100;
    config.stderr_buffer_size = 100;
    return config;
  }

  std::string mock_script_path_;
};

// Test 1: Subprocess starts and responds
TEST_F(WhisperBridgeTest, SubprocessStartsAndResponds)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  EXPECT_TRUE(bridge.start());
  EXPECT_TRUE(bridge.isRunning());

  // Give subprocess time to start
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Check stderr for startup message
  auto stderr_lines = bridge.getStderrLines(10);
  bool found_startup = false;
  for (const auto& line : stderr_lines) {
    if (line.find("Mock transcriber started") != std::string::npos) {
      found_startup = true;
      break;
    }
  }
  EXPECT_TRUE(found_startup) << "Subprocess should log startup message to stderr";

  EXPECT_TRUE(bridge.stop());
  EXPECT_FALSE(bridge.isRunning());
}

// Test 2: Audio is written without crashing
TEST_F(WhisperBridgeTest, AudioWrittenWithoutCrashing)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Generate test audio (3 seconds at 16kHz)
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);

  // Write audio multiple times
  for (int i = 0; i < 5; ++i) {
    EXPECT_TRUE(bridge.writeAudio(audio_data))
      << "Failed to write audio on iteration " << i;
  }

  EXPECT_TRUE(bridge.isRunning()) << "Subprocess should still be running after audio writes";

  bridge.stop();
}

// Test 3: Transcription is read correctly
TEST_F(WhisperBridgeTest, TranscriptionReadCorrectly)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Generate and send test audio
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);
  ASSERT_TRUE(bridge.writeAudio(audio_data));

  // Wait for transcription
  std::string transcription;
  bool got_transcription = false;

  for (int i = 0; i < 50; ++i) {  // Wait up to 5 seconds
    if (bridge.readText(transcription)) {
      got_transcription = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  EXPECT_TRUE(got_transcription) << "Should receive transcription from subprocess";
  EXPECT_FALSE(transcription.empty()) << "Transcription should not be empty";
  EXPECT_EQ(transcription, "Transcription 1") << "Should receive expected transcription text";

  bridge.stop();
}

// Test 4: Subprocess auto-restarts on crash
TEST_F(WhisperBridgeTest, SubprocessAutoRestartsOnCrash)
{
  // Create a script that crashes after processing 2 chunks
  std::string crash_script = MockScriptHelper::createMockScript("crash_after_delay");

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = crash_script;
  config.auto_restart = true;
  config.max_restart_attempts = 3;
  config.restart_delay_ms = 100;

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  EXPECT_EQ(bridge.getRestartCount(), 0) << "Should start with 0 restarts";

  // Send audio chunks that will trigger crash
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);

  // Send first chunk
  EXPECT_TRUE(bridge.writeAudio(audio_data));
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  // Send second chunk (will cause crash)
  EXPECT_TRUE(bridge.writeAudio(audio_data));

  // Wait for crash and restart
  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  // Check that restart occurred
  EXPECT_GT(bridge.getRestartCount(), 0) << "Subprocess should have restarted at least once";
  EXPECT_TRUE(bridge.isRunning() || bridge.isMaxRestartsExceeded())
    << "Should either be running after restart or have exceeded max restarts";

  bridge.stop();
  MockScriptHelper::cleanup(crash_script);
}

// Test 5: Errors are logged if pipe fails
TEST_F(WhisperBridgeTest, ErrorsLoggedOnPipeFailure)
{
  WhisperBridgeConfig config = createTestConfig();
  config.script_path = "/nonexistent/path/to/script.py";

  WhisperBridge bridge(config);

  // Attempt to start with invalid script path
  EXPECT_FALSE(bridge.start()) << "Should fail to start with invalid script path";
  EXPECT_FALSE(bridge.isRunning());

  std::string error = bridge.getLastError();
  EXPECT_FALSE(error.empty()) << "Should have error message when start fails";
}

// Test 6: Configuration is preserved
TEST_F(WhisperBridgeTest, ConfigurationPreserved)
{
  WhisperBridgeConfig config = createTestConfig();
  config.sample_rate = 44100;
  config.max_restart_attempts = 5;

  WhisperBridge bridge(config);

  auto retrieved_config = bridge.getConfig();
  EXPECT_EQ(retrieved_config.sample_rate, 44100);
  EXPECT_EQ(retrieved_config.max_restart_attempts, 5);
  EXPECT_EQ(retrieved_config.script_path, mock_script_path_);
}

// Test 7: Multiple audio writes in sequence
TEST_F(WhisperBridgeTest, MultipleAudioWritesInSequence)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);

  // Write multiple chunks
  for (int i = 0; i < 10; ++i) {
    EXPECT_TRUE(bridge.writeAudio(audio_data)) << "Write failed at iteration " << i;
  }

  // Verify we can read multiple transcriptions
  int transcription_count = 0;
  std::string text;

  // Wait for transcriptions
  for (int wait = 0; wait < 100; ++wait) {
    while (bridge.readText(text)) {
      transcription_count++;
    }
    if (transcription_count >= 5) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  EXPECT_GT(transcription_count, 0) << "Should receive at least some transcriptions";

  bridge.stop();
}

// Test 8: Stderr buffer management
TEST_F(WhisperBridgeTest, StderrBufferManagement)
{
  auto config = createTestConfig();
  config.stderr_buffer_size = 5;  // Small buffer for testing

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Send multiple audio chunks to generate stderr messages
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);
  for (int i = 0; i < 10; ++i) {
    bridge.writeAudio(audio_data);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  auto stderr_lines = bridge.getStderrLines(0);  // Get all lines
  EXPECT_LE(stderr_lines.size(), config.stderr_buffer_size)
    << "Stderr buffer should not exceed configured size";

  bridge.stop();
}

// Test 9: Stop before start
TEST_F(WhisperBridgeTest, StopBeforeStart)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  EXPECT_FALSE(bridge.isRunning());
  EXPECT_TRUE(bridge.stop());  // Should handle stop gracefully even if not started
}

// Test 10: Write audio when not running
TEST_F(WhisperBridgeTest, WriteAudioWhenNotRunning)
{
  auto config = createTestConfig();
  config.auto_restart = false;  // Disable auto-restart

  WhisperBridge bridge(config);

  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);
  EXPECT_FALSE(bridge.writeAudio(audio_data))
    << "Should fail to write audio when subprocess not running";

  std::string error = bridge.getLastError();
  EXPECT_FALSE(error.empty()) << "Should have error message";
}

// Test 11: Max restart attempts exceeded
TEST_F(WhisperBridgeTest, MaxRestartAttemptsExceeded)
{
  std::string crash_script = MockScriptHelper::createMockScript("crash_immediately");

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = crash_script;
  config.auto_restart = true;
  config.max_restart_attempts = 2;
  config.restart_delay_ms = 50;

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  EXPECT_EQ(bridge.getRestartCount(), 0) << "Should start with 0 restarts";

  // Wait for multiple crash/restart cycles
  // Monitor thread checks every 500ms, so we need:
  // - ~500ms for first crash detection and restart (restart_count = 1)
  // - ~1000ms for second crash detection and restart (restart_count = 2)
  // - ~1500ms for third crash detection (no restart, exceeded limit)
  // Wait 2500ms to be safe
  std::this_thread::sleep_for(std::chrono::milliseconds(2500));

  // After multiple crashes, should have exceeded max restart attempts
  EXPECT_TRUE(bridge.isMaxRestartsExceeded())
    << "Should exceed max restart attempts with crashing script. "
    << "Restart count: " << bridge.getRestartCount()
    << ", Max attempts: " << config.max_restart_attempts;

  // Restart count should equal or exceed max_restart_attempts
  EXPECT_GE(bridge.getRestartCount(), config.max_restart_attempts)
    << "Restart count should reach max attempts";

  // Process should not be running after exceeding max restarts
  EXPECT_FALSE(bridge.isRunning())
    << "Process should not be running after exceeding max restarts";

  bridge.stop();
  MockScriptHelper::cleanup(crash_script);
}

// Test 12: Graceful shutdown with pending data
TEST_F(WhisperBridgeTest, GracefulShutdownWithPendingData)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Send audio data
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);
  bridge.writeAudio(audio_data);

  // Stop immediately without waiting for processing
  EXPECT_TRUE(bridge.stop());
  EXPECT_FALSE(bridge.isRunning());
}

// Test 13: Empty audio data
TEST_F(WhisperBridgeTest, EmptyAudioData)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  std::vector<int16_t> empty_audio;
  EXPECT_TRUE(bridge.writeAudio(empty_audio))
    << "Should handle empty audio vector gracefully";

  bridge.stop();
}

// Test 14: Slow starting subprocess
TEST_F(WhisperBridgeTest, SlowStartingSubprocess)
{
  std::string slow_script = MockScriptHelper::createMockScript("slow_start");

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = slow_script;

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());

  // Give extra time for slow start
  std::this_thread::sleep_for(std::chrono::milliseconds(1000));

  auto stderr_lines = bridge.getStderrLines(10);
  bool found_ready = false;
  for (const auto& line : stderr_lines) {
    if (line.find("Slow starter ready") != std::string::npos) {
      found_ready = true;
      break;
    }
  }

  EXPECT_TRUE(found_ready) << "Should eventually start even if slow";
  EXPECT_TRUE(bridge.isRunning());

  bridge.stop();
  MockScriptHelper::cleanup(slow_script);
}

// Test 15: Read text when no data available
TEST_F(WhisperBridgeTest, ReadTextNoDataAvailable)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  std::string text;
  EXPECT_FALSE(bridge.readText(text))
    << "Should return false when no transcription data available";

  bridge.stop();
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
