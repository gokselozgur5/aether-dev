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
 * Comprehensive WhisperBridge Unit Tests
 *
 * Production-ready test suite for WhisperBridge class.
 * Compatible with Docker and ROS 2 Jazzy environments.
 *
 * Test Coverage:
 * 1. Subprocess lifecycle management
 * 2. Audio streaming (blocking/non-blocking)
 * 3. Text transcription reading (line-by-line)
 * 4. Crash recovery and auto-restart
 * 5. Error handling and edge cases
 * 6. Stderr redirection for debugging
 * 7. Thread safety and concurrency
 */

#include <gtest/gtest.h>
#include "aether_voice/whisper_bridge.hpp"

#include <string>
#include <vector>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <thread>
#include <chrono>
#include <fstream>
#include <sstream>
#include <atomic>
#include <future>
#include <unistd.h>
#include <sys/stat.h>

using namespace aether_voice;

/**
 * @brief Helper class for creating mock Python scripts for testing
 *
 * Creates temporary Python scripts that simulate different subprocess behaviors.
 * Scripts are self-contained and don't require external dependencies.
 */
class MockScriptHelper
{
public:
  /**
   * @brief Create a mock Python script with specified behavior
   *
   * @param behavior Type of behavior (normal, crash_immediately, etc.)
   * @return std::string Path to the created script
   */
  static std::string createMockScript(const std::string& behavior = "normal")
  {
    std::string script_path = "/tmp/test_whisper_bridge_" + behavior + ".py";
    std::ofstream script(script_path);

    if (behavior == "normal") {
      // Normal behavior: read audio, output transcriptions
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "import time\n"
             << "import os\n"
             << "\n"
             << "# Ensure unbuffered output for real-time communication\n"
             << "sys.stdout.reconfigure(line_buffering=True)\n"
             << "sys.stderr.reconfigure(line_buffering=True)\n"
             << "\n"
             << "print('[TEST] Mock transcriber started', file=sys.stderr, flush=True)\n"
             << "counter = 0\n"
             << "\n"
             << "try:\n"
             << "    while True:\n"
             << "        # Read audio chunk (3 seconds at 16kHz = 96000 bytes)\n"
             << "        chunk = sys.stdin.buffer.read(96000)\n"
             << "        \n"
             << "        if not chunk or len(chunk) == 0:\n"
             << "            print('[TEST] No more data, exiting', file=sys.stderr, flush=True)\n"
             << "            break\n"
             << "        \n"
             << "        counter += 1\n"
             << "        output = f'Transcription {counter}'\n"
             << "        print(output, flush=True)\n"
             << "        print(f'[TEST] Processed chunk {counter} ({len(chunk)} bytes)', file=sys.stderr, flush=True)\n"
             << "        \n"
             << "except KeyboardInterrupt:\n"
             << "    print('[TEST] Interrupted by signal', file=sys.stderr, flush=True)\n"
             << "except Exception as e:\n"
             << "    print(f'[TEST ERROR] {e}', file=sys.stderr, flush=True)\n"
             << "    sys.exit(1)\n"
             << "\n"
             << "print('[TEST] Exiting normally', file=sys.stderr, flush=True)\n";

    } else if (behavior == "multiline") {
      // Output multiple lines per chunk for line-by-line testing
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "sys.stdout.reconfigure(line_buffering=True)\n"
             << "sys.stderr.reconfigure(line_buffering=True)\n"
             << "print('[TEST] Multiline transcriber started', file=sys.stderr, flush=True)\n"
             << "\n"
             << "counter = 0\n"
             << "while True:\n"
             << "    chunk = sys.stdin.buffer.read(96000)\n"
             << "    if not chunk:\n"
             << "        break\n"
             << "    \n"
             << "    counter += 1\n"
             << "    # Output 3 lines per chunk\n"
             << "    print(f'Line 1 of chunk {counter}', flush=True)\n"
             << "    print(f'Line 2 of chunk {counter}', flush=True)\n"
             << "    print(f'Line 3 of chunk {counter}', flush=True)\n";

    } else if (behavior == "slow_writer") {
      // Slow to write output (tests non-blocking read)
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "import time\n"
             << "sys.stdout.reconfigure(line_buffering=True)\n"
             << "print('[TEST] Slow writer started', file=sys.stderr, flush=True)\n"
             << "\n"
             << "counter = 0\n"
             << "while True:\n"
             << "    chunk = sys.stdin.buffer.read(96000)\n"
             << "    if not chunk:\n"
             << "        break\n"
             << "    \n"
             << "    counter += 1\n"
             << "    time.sleep(0.5)  # Delay before output\n"
             << "    print(f'Delayed output {counter}', flush=True)\n";

    } else if (behavior == "crash_immediately") {
      // Crash immediately after start
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "print('[TEST] Crashing immediately', file=sys.stderr, flush=True)\n"
             << "sys.exit(1)\n";

    } else if (behavior == "crash_after_delay") {
      // Crash after processing 2 chunks
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "sys.stdout.reconfigure(line_buffering=True)\n"
             << "sys.stderr.reconfigure(line_buffering=True)\n"
             << "print('[TEST] Will crash after 2 chunks', file=sys.stderr, flush=True)\n"
             << "\n"
             << "counter = 0\n"
             << "while True:\n"
             << "    chunk = sys.stdin.buffer.read(96000)\n"
             << "    if not chunk:\n"
             << "        break\n"
             << "    \n"
             << "    counter += 1\n"
             << "    print(f'Chunk {counter}', flush=True)\n"
             << "    \n"
             << "    if counter >= 2:\n"
             << "        print('[TEST] Crashing now!', file=sys.stderr, flush=True)\n"
             << "        sys.exit(1)\n";

    } else if (behavior == "nonblocking_test") {
      // Fast reader to test non-blocking write
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "sys.stdout.reconfigure(line_buffering=True)\n"
             << "print('[TEST] Fast reader started', file=sys.stderr, flush=True)\n"
             << "\n"
             << "counter = 0\n"
             << "while True:\n"
             << "    # Read small chunks quickly\n"
             << "    chunk = sys.stdin.buffer.read(1024)\n"
             << "    if not chunk:\n"
             << "        break\n"
             << "    counter += 1\n"
             << "    if counter % 10 == 0:\n"
             << "        print(f'Received {counter} chunks', flush=True)\n";

    } else if (behavior == "stderr_verbose") {
      // Verbose stderr output for debugging tests
      script << "#!/usr/bin/env python3\n"
             << "import sys\n"
             << "sys.stdout.reconfigure(line_buffering=True)\n"
             << "sys.stderr.reconfigure(line_buffering=True)\n"
             << "\n"
             << "print('[STDERR] Line 1: Script started', file=sys.stderr, flush=True)\n"
             << "print('[STDERR] Line 2: Configuration loaded', file=sys.stderr, flush=True)\n"
             << "print('[STDERR] Line 3: Ready to process', file=sys.stderr, flush=True)\n"
             << "\n"
             << "counter = 0\n"
             << "while True:\n"
             << "    chunk = sys.stdin.buffer.read(96000)\n"
             << "    if not chunk:\n"
             << "        break\n"
             << "    \n"
             << "    counter += 1\n"
             << "    print(f'Chunk {counter}', flush=True)\n"
             << "    print(f'[STDERR] Line {3 + counter}: Processed chunk {counter}', file=sys.stderr, flush=True)\n";
    }

    script.close();
    chmod(script_path.c_str(), 0755);
    return script_path;
  }

  /**
   * @brief Clean up created script file
   */
  static void cleanup(const std::string& script_path)
  {
    unlink(script_path.c_str());
  }

  /**
   * @brief Generate test audio data (sine wave)
   */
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

/**
 * @brief Test fixture for WhisperBridge tests
 */
class WhisperBridgeTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    // Create default mock script
    mock_script_path_ = MockScriptHelper::createMockScript("normal");
  }

  void TearDown() override
  {
    // Cleanup all scripts
    if (!mock_script_path_.empty()) {
      MockScriptHelper::cleanup(mock_script_path_);
    }

    for (const auto& script : additional_scripts_) {
      MockScriptHelper::cleanup(script);
    }
  }

  /**
   * @brief Create test configuration
   */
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

  /**
   * @brief Track additional scripts for cleanup
   */
  void trackScript(const std::string& path)
  {
    additional_scripts_.push_back(path);
  }

  std::string mock_script_path_;
  std::vector<std::string> additional_scripts_;
};

// ============================================================================
// SCENARIO 1: Subprocess starts and is alive
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario1_SubprocessStartsAndIsAlive)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  // Start subprocess
  ASSERT_TRUE(bridge.start()) << "Failed to start subprocess";
  EXPECT_TRUE(bridge.isRunning()) << "Subprocess should be running after start";

  // Wait for subprocess to initialize
  std::this_thread::sleep_for(std::chrono::milliseconds(300));

  // Verify subprocess is still alive
  EXPECT_TRUE(bridge.isRunning()) << "Subprocess should still be alive after initialization";

  // Check stderr for startup message
  auto stderr_lines = bridge.getStderrLines(10);
  bool found_startup = false;
  for (const auto& line : stderr_lines) {
    if (line.find("Mock transcriber started") != std::string::npos) {
      found_startup = true;
      break;
    }
  }
  EXPECT_TRUE(found_startup) << "Should find startup message in stderr";

  // Clean shutdown
  EXPECT_TRUE(bridge.stop()) << "Should stop successfully";
  EXPECT_FALSE(bridge.isRunning()) << "Should not be running after stop";
}

// ============================================================================
// SCENARIO 2: Audio chunks sent to stdin don't crash the process
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario2_AudioChunksDontCrashProcess)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Generate test audio chunks of varying sizes
  auto audio_3sec = MockScriptHelper::generateTestAudio(16000, 3.0);
  auto audio_1sec = MockScriptHelper::generateTestAudio(16000, 1.0);
  auto audio_small = MockScriptHelper::generateTestAudio(16000, 0.1);

  // Send multiple audio chunks
  for (int i = 0; i < 10; ++i) {
    EXPECT_TRUE(bridge.writeAudio(audio_3sec))
      << "Failed to write 3sec audio on iteration " << i;
    EXPECT_TRUE(bridge.isRunning())
      << "Subprocess crashed after writing 3sec audio on iteration " << i;
  }

  // Send different sized chunks
  EXPECT_TRUE(bridge.writeAudio(audio_1sec));
  EXPECT_TRUE(bridge.writeAudio(audio_small));
  EXPECT_TRUE(bridge.writeAudio(audio_3sec));

  // Verify subprocess is still running
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  EXPECT_TRUE(bridge.isRunning()) << "Subprocess should still be running after all writes";

  bridge.stop();
}

// ============================================================================
// SCENARIO 3: Transcribed text is received from stdout line-by-line
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario3_TranscriptionReceivedLineByLine)
{
  // Create multiline output script
  std::string multiline_script = MockScriptHelper::createMockScript("multiline");
  trackScript(multiline_script);

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = multiline_script;

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Send one audio chunk
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);
  ASSERT_TRUE(bridge.writeAudio(audio_data));

  // Wait for processing
  std::this_thread::sleep_for(std::chrono::milliseconds(300));

  // Read transcriptions line by line
  std::vector<std::string> lines;
  std::string text;

  while (bridge.readText(text)) {
    lines.push_back(text);
  }

  // Should have received 3 lines from one chunk
  EXPECT_GE(lines.size(), 3) << "Should receive at least 3 lines from multiline script";

  // Verify each line is separate
  for (size_t i = 0; i < std::min(lines.size(), size_t(3)); ++i) {
    EXPECT_FALSE(lines[i].empty()) << "Line " << i << " should not be empty";
    EXPECT_EQ(lines[i].find('\n'), std::string::npos)
      << "Line " << i << " should not contain newline character";
  }

  bridge.stop();
}

// ============================================================================
// SCENARIO 4: Subprocess crashes and is handled gracefully
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario4_SubprocessCrashHandledGracefully)
{
  std::string crash_script = MockScriptHelper::createMockScript("crash_after_delay");
  trackScript(crash_script);

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = crash_script;
  config.auto_restart = true;
  config.max_restart_attempts = 3;
  config.restart_delay_ms = 100;

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  int initial_restart_count = bridge.getRestartCount();
  EXPECT_EQ(initial_restart_count, 0) << "Should start with 0 restarts";

  // Send audio that will trigger crash
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);

  EXPECT_TRUE(bridge.writeAudio(audio_data));  // Chunk 1
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  EXPECT_TRUE(bridge.writeAudio(audio_data));  // Chunk 2 - will crash

  // Wait for crash detection and restart
  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  // Check restart occurred
  int final_restart_count = bridge.getRestartCount();
  EXPECT_GT(final_restart_count, initial_restart_count)
    << "Subprocess should have restarted after crash";

  // Verify error was logged
  std::string last_error = bridge.getLastError();
  EXPECT_FALSE(last_error.empty()) << "Should have error message after crash";

  // Subprocess should either be running again or have exceeded max restarts
  EXPECT_TRUE(bridge.isRunning() || bridge.isMaxRestartsExceeded())
    << "Should be running or have exceeded max restarts";

  bridge.stop();
}

// ============================================================================
// SCENARIO 5: read_text() returns empty if no new lines
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario5_ReadTextReturnsEmptyWhenNoData)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Try to read without sending any audio
  std::string text;
  bool result = bridge.readText(text);

  EXPECT_FALSE(result) << "readText should return false when no data available";

  // Read again to ensure it's consistent
  result = bridge.readText(text);
  EXPECT_FALSE(result) << "readText should consistently return false when no data";

  bridge.stop();
}

// ============================================================================
// SCENARIO 6: write_audio() is non-blocking
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario6_WriteAudioIsNonBlocking)
{
  std::string fast_reader_script = MockScriptHelper::createMockScript("nonblocking_test");
  trackScript(fast_reader_script);

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = fast_reader_script;

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Generate large audio data
  auto large_audio = MockScriptHelper::generateTestAudio(16000, 10.0);  // 10 seconds

  // Measure time for write operation
  auto start = std::chrono::steady_clock::now();

  bool write_success = bridge.writeAudio(large_audio);

  auto end = std::chrono::steady_clock::now();
  auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

  EXPECT_TRUE(write_success) << "Write should succeed";

  // Write should complete quickly (non-blocking)
  // Even for 10 seconds of audio, write should take < 1 second
  EXPECT_LT(duration_ms, 1000)
    << "writeAudio should be non-blocking and complete quickly (took "
    << duration_ms << "ms)";

  bridge.stop();
}

// Alternative non-blocking test using async operations
TEST_F(WhisperBridgeTest, Scenario6_WriteAudioAsyncNonBlocking)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);

  // Launch multiple concurrent writes
  std::vector<std::future<bool>> futures;

  for (int i = 0; i < 5; ++i) {
    futures.push_back(std::async(std::launch::async, [&bridge, &audio_data]() {
      return bridge.writeAudio(audio_data);
    }));
  }

  // All writes should complete without blocking each other
  for (auto& future : futures) {
    EXPECT_TRUE(future.get()) << "Concurrent write should succeed";
  }

  bridge.stop();
}

// ============================================================================
// SCENARIO 7: stderr can be redirected for debugging
// ============================================================================

TEST_F(WhisperBridgeTest, Scenario7_StderrRedirectedForDebugging)
{
  std::string verbose_script = MockScriptHelper::createMockScript("stderr_verbose");
  trackScript(verbose_script);

  WhisperBridgeConfig config = createTestConfig();
  config.script_path = verbose_script;
  config.stderr_buffer_size = 50;  // Large buffer to capture all lines

  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(300));

  // Send audio to trigger stderr output
  auto audio_data = MockScriptHelper::generateTestAudio(16000, 3.0);
  for (int i = 0; i < 3; ++i) {
    bridge.writeAudio(audio_data);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Retrieve stderr lines
  auto stderr_lines = bridge.getStderrLines(0);  // Get all available

  EXPECT_GT(stderr_lines.size(), 0) << "Should capture stderr output";

  // Verify stderr contains expected markers
  bool found_stderr_marker = false;
  for (const auto& line : stderr_lines) {
    if (line.find("[STDERR]") != std::string::npos) {
      found_stderr_marker = true;
      break;
    }
  }

  EXPECT_TRUE(found_stderr_marker) << "Should find stderr markers in captured output";

  // Verify we can get limited lines
  auto limited_lines = bridge.getStderrLines(3);
  EXPECT_LE(limited_lines.size(), 3) << "Should respect max_lines parameter";

  bridge.stop();
}

// ============================================================================
// Additional Edge Case Tests
// ============================================================================

TEST_F(WhisperBridgeTest, EdgeCase_EmptyAudioVector)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  std::vector<int16_t> empty_audio;
  EXPECT_TRUE(bridge.writeAudio(empty_audio)) << "Should handle empty audio gracefully";

  bridge.stop();
}

TEST_F(WhisperBridgeTest, EdgeCase_VeryLargeAudioChunk)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // 30 seconds of audio
  auto large_audio = MockScriptHelper::generateTestAudio(16000, 30.0);
  EXPECT_TRUE(bridge.writeAudio(large_audio)) << "Should handle large audio chunks";

  bridge.stop();
}

TEST_F(WhisperBridgeTest, EdgeCase_RapidStartStop)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  for (int i = 0; i < 3; ++i) {
    EXPECT_TRUE(bridge.start()) << "Start failed on iteration " << i;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_TRUE(bridge.stop()) << "Stop failed on iteration " << i;
  }
}

TEST_F(WhisperBridgeTest, EdgeCase_MultipleStopCalls)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  ASSERT_TRUE(bridge.start());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  EXPECT_TRUE(bridge.stop());
  EXPECT_TRUE(bridge.stop());  // Should handle multiple stop calls gracefully
  EXPECT_TRUE(bridge.stop());
}

// ============================================================================
// Docker/ROS 2 Jazzy Compatibility Tests
// ============================================================================

TEST_F(WhisperBridgeTest, Docker_PythonExecutableAvailable)
{
  // Verify python3 is available in environment
  int result = system("which python3 > /dev/null 2>&1");
  EXPECT_EQ(result, 0) << "python3 should be available in PATH for Docker/ROS2 environments";
}

TEST_F(WhisperBridgeTest, Docker_TempDirectoryWritable)
{
  // Verify /tmp is writable (required for mock scripts)
  std::string test_file = "/tmp/whisper_bridge_test_write.txt";
  std::ofstream ofs(test_file);
  ASSERT_TRUE(ofs.is_open()) << "/tmp should be writable";
  ofs << "test";
  ofs.close();
  unlink(test_file.c_str());
}

// ============================================================================
// GARBAGE INPUT TEST
// ============================================================================

/**
 * @brief Test WhisperBridge robustness with malformed/garbage audio input
 *
 * This test verifies that WhisperBridge handles various types of malformed
 * or invalid audio data gracefully without crashing or throwing exceptions.
 *
 * Test Cases:
 * 1. Completely empty vector
 * 2. Vector with only one int16_t value
 * 3. Vector with alternating min/max int16_t values
 * 4. Vector with random binary data (not valid PCM)
 * 5. Extremely large vector (10M+ samples)
 *
 * Requirements:
 * - Process must not crash
 * - No exceptions thrown
 * - Process remains alive (isRunning() returns true)
 * - stderr may log warnings (not enforced but checked)
 * - readText() returns empty or valid output
 */
TEST_F(WhisperBridgeTest, GarbageInputTest)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  // Start subprocess
  ASSERT_TRUE(bridge.start()) << "Failed to start subprocess for garbage input test";
  std::this_thread::sleep_for(std::chrono::milliseconds(300));

  ASSERT_TRUE(bridge.isRunning()) << "Subprocess should be running at test start";

  // -------------------------------------------------------------------------
  // Test 1: Completely empty vector
  // -------------------------------------------------------------------------
  {
    std::vector<int16_t> empty_vector;

    EXPECT_NO_THROW({
      bool result = bridge.writeAudio(empty_vector);
      EXPECT_TRUE(result) << "writeAudio should handle empty vector gracefully";
    }) << "Empty vector should not throw exception";

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_TRUE(bridge.isRunning())
      << "Process should remain alive after empty vector (test 1)";

    // Check if stderr logged anything (non-fatal if not)
    auto stderr_lines = bridge.getStderrLines(5);
    if (!stderr_lines.empty()) {
      std::cout << "[INFO] Stderr after empty vector: " << stderr_lines.back() << std::endl;
    }
  }

  // -------------------------------------------------------------------------
  // Test 2: Vector with only one int16_t value
  // -------------------------------------------------------------------------
  {
    std::vector<int16_t> single_value = {12345};

    EXPECT_NO_THROW({
      bool result = bridge.writeAudio(single_value);
      EXPECT_TRUE(result) << "writeAudio should handle single value vector";
    }) << "Single value vector should not throw exception";

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_TRUE(bridge.isRunning())
      << "Process should remain alive after single value (test 2)";
  }

  // -------------------------------------------------------------------------
  // Test 3: Vector with alternating min/max int16_t values
  // -------------------------------------------------------------------------
  {
    std::vector<int16_t> alternating_extremes;
    alternating_extremes.reserve(10000);

    for (int i = 0; i < 10000; ++i) {
      alternating_extremes.push_back((i % 2 == 0) ? INT16_MIN : INT16_MAX);
    }

    EXPECT_NO_THROW({
      bool result = bridge.writeAudio(alternating_extremes);
      EXPECT_TRUE(result) << "writeAudio should handle alternating extremes";
    }) << "Alternating min/max values should not throw exception";

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_TRUE(bridge.isRunning())
      << "Process should remain alive after alternating extremes (test 3)";

    // Check stderr for potential warnings about clipping
    auto stderr_lines = bridge.getStderrLines(5);
    if (!stderr_lines.empty()) {
      std::cout << "[INFO] Stderr after alternating extremes: " << stderr_lines.back() << std::endl;
    }
  }

  // -------------------------------------------------------------------------
  // Test 4: Vector with random binary data (not valid PCM)
  // -------------------------------------------------------------------------
  {
    std::vector<int16_t> random_garbage;
    random_garbage.reserve(50000);  // ~3 seconds at 16kHz

    // Fill with pseudo-random garbage data
    std::srand(12345);  // Fixed seed for reproducibility
    for (int i = 0; i < 50000; ++i) {
      // Generate random int16_t value (not a valid sine wave)
      int16_t random_value = static_cast<int16_t>(std::rand() % 65536 - 32768);
      random_garbage.push_back(random_value);
    }

    EXPECT_NO_THROW({
      bool result = bridge.writeAudio(random_garbage);
      EXPECT_TRUE(result) << "writeAudio should handle random garbage data";
    }) << "Random garbage data should not throw exception";

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_TRUE(bridge.isRunning())
      << "Process should remain alive after random garbage (test 4)";

    // Try to read transcription (may be empty or gibberish)
    std::string text;
    bool has_output = bridge.readText(text);

    // We don't enforce what the output is, just that readText() doesn't crash
    if (has_output) {
      std::cout << "[INFO] Transcription from garbage: '" << text << "'" << std::endl;
    } else {
      std::cout << "[INFO] No transcription from garbage (expected)" << std::endl;
    }
  }

  // -------------------------------------------------------------------------
  // Test 5: Extremely large vector (10M+ samples)
  // -------------------------------------------------------------------------
  {
    // 10 million samples = ~625 seconds at 16kHz = ~10.4 minutes of audio
    // This tests memory handling and pipe capacity
    const size_t large_size = 10000000;
    std::vector<int16_t> extremely_large;
    extremely_large.reserve(large_size);

    // Fill with simple pattern to avoid excessive memory usage in test
    // Use a repeating pattern instead of pure random
    for (size_t i = 0; i < large_size; ++i) {
      extremely_large.push_back(static_cast<int16_t>(i % 32768));
    }

    std::cout << "[INFO] Testing extremely large vector: "
              << extremely_large.size() << " samples ("
              << (extremely_large.size() * sizeof(int16_t)) / (1024 * 1024) << " MB)"
              << std::endl;

    EXPECT_NO_THROW({
      // This write may take some time but should not crash
      auto start = std::chrono::steady_clock::now();

      bool result = bridge.writeAudio(extremely_large);

      auto end = std::chrono::steady_clock::now();
      auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

      EXPECT_TRUE(result) << "writeAudio should handle extremely large vector";

      std::cout << "[INFO] Large write completed in " << duration_ms << "ms" << std::endl;

    }) << "Extremely large vector should not throw exception";

    // Give subprocess time to process (or queue) the data
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    EXPECT_TRUE(bridge.isRunning())
      << "Process should remain alive after extremely large vector (test 5)";
  }

  // -------------------------------------------------------------------------
  // Final Verification
  // -------------------------------------------------------------------------

  // Verify process is still responsive
  auto normal_audio = MockScriptHelper::generateTestAudio(16000, 1.0);
  EXPECT_NO_THROW({
    bool result = bridge.writeAudio(normal_audio);
    EXPECT_TRUE(result) << "Should still accept normal audio after garbage tests";
  }) << "Process should still be responsive after all garbage inputs";

  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  EXPECT_TRUE(bridge.isRunning()) << "Process should still be running at end of test";

  // Check final stderr state
  auto final_stderr = bridge.getStderrLines(10);
  std::cout << "[INFO] Final subprocess state - stderr lines: " << final_stderr.size() << std::endl;

  // Try final read
  std::string final_text;
  while (bridge.readText(final_text)) {
    std::cout << "[INFO] Final transcription: '" << final_text << "'" << std::endl;
  }

  // Clean shutdown
  EXPECT_TRUE(bridge.stop()) << "Should stop cleanly after garbage input tests";
  EXPECT_FALSE(bridge.isRunning()) << "Should not be running after stop";

  std::cout << "[SUCCESS] GarbageInputTest completed - process handled all malformed inputs gracefully" << std::endl;
}

// ============================================================================
// RAPID FIRE AUDIO CHUNKS TEST
// ============================================================================

/**
 * @brief Stress test for high-frequency write_audio() calls
 *
 * This test validates that WhisperBridge can handle rapid, consecutive
 * write_audio() calls without deadlocks, crashes, or pipe errors.
 *
 * Test Strategy:
 * - Generate 100 small audio chunks (512 samples each)
 * - Call write_audio() in a tight loop with minimal delay (1ms)
 * - Measure timing to ensure non-blocking behavior
 * - Verify process stability throughout
 * - Check stderr for pipe errors or write failures
 *
 * This simulates real-time audio streaming scenarios where audio chunks
 * arrive at high frequency (e.g., 30-60 Hz callback rates).
 */
TEST_F(WhisperBridgeTest, RapidFireAudioChunksTest)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  // Start subprocess
  ASSERT_TRUE(bridge.start()) << "Failed to start subprocess for rapid fire test";
  std::this_thread::sleep_for(std::chrono::milliseconds(300));

  ASSERT_TRUE(bridge.isRunning()) << "Subprocess should be running at test start";

  // -------------------------------------------------------------------------
  // Generate 100 small audio chunks (512 samples each)
  // -------------------------------------------------------------------------

  const int num_chunks = 100;
  const int samples_per_chunk = 512;
  const double frequency = 440.0;  // A4 note

  std::vector<std::vector<int16_t>> audio_chunks;
  audio_chunks.reserve(num_chunks);

  std::cout << "[INFO] Generating " << num_chunks << " audio chunks ("
            << samples_per_chunk << " samples each)" << std::endl;

  for (int i = 0; i < num_chunks; ++i) {
    // Generate small chunks with varying frequencies for variety
    double chunk_frequency = frequency + (i % 10) * 10.0;  // 440Hz to 530Hz
    auto chunk = MockScriptHelper::generateTestAudio(
      16000,
      static_cast<double>(samples_per_chunk) / 16000.0,
      chunk_frequency
    );
    audio_chunks.push_back(chunk);
  }

  ASSERT_EQ(audio_chunks.size(), num_chunks) << "Should generate all chunks";

  // -------------------------------------------------------------------------
  // Rapid-fire write loop
  // -------------------------------------------------------------------------

  std::cout << "[INFO] Starting rapid-fire write test..." << std::endl;

  int successful_writes = 0;
  int failed_writes = 0;
  std::vector<long long> write_times_ms;  // Track individual write times

  auto test_start = std::chrono::steady_clock::now();

  for (int i = 0; i < num_chunks; ++i) {
    // Measure individual write time
    auto write_start = std::chrono::steady_clock::now();

    // Write audio chunk
    bool result = false;
    EXPECT_NO_THROW({
      result = bridge.writeAudio(audio_chunks[i]);
    }) << "Write should not throw exception on iteration " << i;

    auto write_end = std::chrono::steady_clock::now();
    auto write_duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      write_end - write_start
    ).count();

    write_times_ms.push_back(write_duration_ms);

    if (result) {
      successful_writes++;
    } else {
      failed_writes++;
      std::cout << "[WARNING] Write failed on iteration " << i << std::endl;
    }

    // Verify process is still alive every 10 iterations
    if (i % 10 == 0) {
      EXPECT_TRUE(bridge.isRunning())
        << "Subprocess should still be alive at iteration " << i;
    }

    // Minimal delay between writes (simulates high-frequency audio callback)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }

  auto test_end = std::chrono::steady_clock::now();
  auto total_duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
    test_end - test_start
  ).count();

  // -------------------------------------------------------------------------
  // Verify results
  // -------------------------------------------------------------------------

  std::cout << "[INFO] Rapid-fire test completed:" << std::endl;
  std::cout << "  Total time: " << total_duration_ms << "ms" << std::endl;
  std::cout << "  Successful writes: " << successful_writes << "/" << num_chunks << std::endl;
  std::cout << "  Failed writes: " << failed_writes << std::endl;

  // All writes should succeed
  EXPECT_EQ(successful_writes, num_chunks)
    << "All write_audio() calls should succeed";
  EXPECT_EQ(failed_writes, 0)
    << "No write_audio() calls should fail";

  // Process should still be running
  EXPECT_TRUE(bridge.isRunning())
    << "Subprocess should still be alive after rapid-fire writes";

  // -------------------------------------------------------------------------
  // Verify write performance (non-blocking)
  // -------------------------------------------------------------------------

  // Calculate statistics
  long long max_write_time = 0;
  long long total_write_time = 0;

  for (auto time : write_times_ms) {
    max_write_time = std::max(max_write_time, time);
    total_write_time += time;
  }

  long long avg_write_time = total_write_time / write_times_ms.size();

  std::cout << "  Write timing:" << std::endl;
  std::cout << "    Average: " << avg_write_time << "ms" << std::endl;
  std::cout << "    Maximum: " << max_write_time << "ms" << std::endl;

  // Each write should complete quickly (non-blocking)
  EXPECT_LT(max_write_time, 100)
    << "Maximum write time should be < 100ms (non-blocking behavior)";

  EXPECT_LT(avg_write_time, 10)
    << "Average write time should be < 10ms";

  // -------------------------------------------------------------------------
  // Check stderr for errors
  // -------------------------------------------------------------------------

  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  auto stderr_lines = bridge.getStderrLines(0);  // Get all stderr

  bool found_write_error = false;
  bool found_broken_pipe = false;

  for (const auto& line : stderr_lines) {
    std::string line_lower = line;
    std::transform(line_lower.begin(), line_lower.end(), line_lower.begin(), ::tolower);

    if (line_lower.find("write error") != std::string::npos) {
      found_write_error = true;
      std::cout << "[ERROR] Found write error in stderr: " << line << std::endl;
    }

    if (line_lower.find("broken pipe") != std::string::npos) {
      found_broken_pipe = true;
      std::cout << "[ERROR] Found broken pipe in stderr: " << line << std::endl;
    }
  }

  EXPECT_FALSE(found_write_error)
    << "stderr should not contain 'write error' messages";
  EXPECT_FALSE(found_broken_pipe)
    << "stderr should not contain 'broken pipe' messages";

  // -------------------------------------------------------------------------
  // Optionally check transcriptions
  // -------------------------------------------------------------------------

  std::cout << "[INFO] Checking for transcriptions..." << std::endl;

  int transcription_count = 0;
  std::string text;

  // Read all available transcriptions
  while (bridge.readText(text)) {
    transcription_count++;
    if (transcription_count <= 5) {  // Print first 5
      std::cout << "  [" << transcription_count << "] " << text << std::endl;
    }
  }

  std::cout << "  Total transcriptions received: " << transcription_count << std::endl;

  // We don't enforce a specific count, but there should be some transcriptions
  // from 100 chunks (depending on mock script processing speed)
  if (transcription_count > 0) {
    std::cout << "[INFO] Received " << transcription_count
              << " transcriptions from " << num_chunks << " chunks" << std::endl;
  } else {
    std::cout << "[WARNING] No transcriptions received (subprocess may still be processing)" << std::endl;
  }

  // -------------------------------------------------------------------------
  // Verify no deadlocks
  // -------------------------------------------------------------------------

  // Try one more write to ensure pipe is still responsive
  auto final_chunk = MockScriptHelper::generateTestAudio(16000, 0.1);

  EXPECT_NO_THROW({
    bool result = bridge.writeAudio(final_chunk);
    EXPECT_TRUE(result) << "Final write after rapid-fire should succeed";
  }) << "Should still be able to write after rapid-fire test";

  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  EXPECT_TRUE(bridge.isRunning()) << "Process should still be running after final write";

  // -------------------------------------------------------------------------
  // Clean shutdown
  // -------------------------------------------------------------------------

  EXPECT_TRUE(bridge.stop()) << "Should stop cleanly after rapid-fire test";
  EXPECT_FALSE(bridge.isRunning()) << "Should not be running after stop";

  std::cout << "[SUCCESS] RapidFireAudioChunksTest completed - handled "
            << num_chunks << " rapid writes without issues" << std::endl;
}

// ============================================================================
// LONG SILENCE TEST
// ============================================================================

/**
 * @brief Test WhisperBridge stability with long duration silent audio
 *
 * This test verifies that WhisperBridge can handle extended periods of
 * silent audio (30+ seconds) without crashing, hanging, or producing
 * unexpected behavior.
 *
 * Test Strategy:
 * - Generate 30 seconds of complete silence (all zeros)
 * - Write to subprocess stdin
 * - Verify process stability
 * - Ensure read_text() returns empty (silence = no transcription)
 * - Check stderr for unexpected warnings
 *
 * This simulates scenarios where no speech occurs for extended periods,
 * such as pauses in conversation or microphone muting.
 */
TEST_F(WhisperBridgeTest, LongSilenceTest)
{
  auto config = createTestConfig();
  WhisperBridge bridge(config);

  // Start subprocess
  ASSERT_TRUE(bridge.start()) << "Failed to start subprocess for long silence test";
  std::this_thread::sleep_for(std::chrono::milliseconds(300));

  ASSERT_TRUE(bridge.isRunning()) << "Subprocess should be running at test start";

  // -------------------------------------------------------------------------
  // Generate 30 seconds of silence
  // -------------------------------------------------------------------------

  const int sample_rate = 48000;
  const int duration_seconds = 30;
  const size_t num_samples = sample_rate * duration_seconds;  // 1,440,000 samples

  std::cout << "[INFO] Generating " << duration_seconds << " seconds of silent audio ("
            << num_samples << " samples, "
            << (num_samples * sizeof(int16_t)) / (1024 * 1024) << " MB)"
            << std::endl;

  std::vector<int16_t> silent_audio(num_samples, 0);  // All zeros = silence

  ASSERT_EQ(silent_audio.size(), num_samples) << "Silent audio vector should be correct size";

  // Verify it's actually silent (all zeros)
  bool all_zeros = std::all_of(silent_audio.begin(), silent_audio.end(),
                                [](int16_t val) { return val == 0; });
  ASSERT_TRUE(all_zeros) << "Silent audio should contain all zeros";

  // -------------------------------------------------------------------------
  // Write silent audio to subprocess
  // -------------------------------------------------------------------------

  std::cout << "[INFO] Writing silent audio to subprocess..." << std::endl;

  auto write_start = std::chrono::steady_clock::now();

  EXPECT_NO_THROW({
    bool result = bridge.writeAudio(silent_audio);
    EXPECT_TRUE(result) << "writeAudio should succeed for silent audio";
  }) << "Writing silent audio should not throw exception";

  auto write_end = std::chrono::steady_clock::now();
  auto write_duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
    write_end - write_start
  ).count();

  std::cout << "[INFO] Silent audio write completed in " << write_duration_ms << "ms" << std::endl;

  // Process should still be alive
  EXPECT_TRUE(bridge.isRunning())
    << "Process should remain alive after writing silent audio";

  // -------------------------------------------------------------------------
  // Wait and attempt to read transcription
  // -------------------------------------------------------------------------

  std::cout << "[INFO] Waiting 1 second before reading..." << std::endl;
  std::this_thread::sleep_for(std::chrono::seconds(1));

  // Process should still be alive after waiting
  EXPECT_TRUE(bridge.isRunning())
    << "Process should remain alive after waiting period";

  // Try reading text multiple times (should return empty)
  std::cout << "[INFO] Attempting to read transcription..." << std::endl;

  int read_attempts = 0;
  int successful_reads = 0;
  std::vector<std::string> transcriptions;

  for (int i = 0; i < 10; ++i) {
    std::string text;
    read_attempts++;

    bool has_text = bridge.readText(text);

    if (has_text) {
      successful_reads++;
      transcriptions.push_back(text);
      std::cout << "[WARNING] Unexpected transcription from silence: '" << text << "'" << std::endl;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::cout << "[INFO] Read attempts: " << read_attempts
            << ", Transcriptions received: " << successful_reads << std::endl;

  // Silence should produce no transcriptions (or at most very few)
  EXPECT_EQ(successful_reads, 0)
    << "Silent audio should not produce transcriptions (expected 0, got "
    << successful_reads << ")";

  // Process should still be alive
  EXPECT_TRUE(bridge.isRunning())
    << "Process should remain alive after read attempts";

  // -------------------------------------------------------------------------
  // Check stderr for warnings
  // -------------------------------------------------------------------------

  auto stderr_lines = bridge.getStderrLines(0);  // Get all stderr

  std::cout << "[INFO] Stderr lines captured: " << stderr_lines.size() << std::endl;

  // Check for unexpected warnings or errors
  bool found_warning = false;
  bool found_error = false;

  for (const auto& line : stderr_lines) {
    std::string line_lower = line;
    std::transform(line_lower.begin(), line_lower.end(), line_lower.begin(), ::tolower);

    if (line_lower.find("warning") != std::string::npos) {
      found_warning = true;
      std::cout << "[INFO] Warning in stderr: " << line << std::endl;
    }

    if (line_lower.find("error") != std::string::npos &&
        line_lower.find("[test") == std::string::npos) {  // Ignore [TEST] markers
      found_error = true;
      std::cout << "[ERROR] Error in stderr: " << line << std::endl;
    }
  }

  // Stderr should not contain unexpected warnings or errors
  EXPECT_FALSE(found_error)
    << "stderr should not contain error messages for silent audio";

  // Warnings are acceptable but worth noting
  if (found_warning) {
    std::cout << "[INFO] Warnings found in stderr (acceptable but noted)" << std::endl;
  }

  // -------------------------------------------------------------------------
  // Verify process still responsive
  // -------------------------------------------------------------------------

  std::cout << "[INFO] Verifying process is still responsive..." << std::endl;

  // Send a small chunk of normal audio to verify subprocess is still working
  auto normal_audio = MockScriptHelper::generateTestAudio(16000, 1.0);

  EXPECT_NO_THROW({
    bool result = bridge.writeAudio(normal_audio);
    EXPECT_TRUE(result) << "Should still accept normal audio after silence";
  }) << "Process should still be responsive after processing silence";

  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  EXPECT_TRUE(bridge.isRunning()) << "Process should still be alive after normal audio";

  // Try to read transcription from normal audio
  std::string normal_text;
  bool has_normal_transcription = false;

  for (int i = 0; i < 20; ++i) {
    if (bridge.readText(normal_text)) {
      has_normal_transcription = true;
      std::cout << "[INFO] Received transcription after silence: '" << normal_text << "'" << std::endl;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }

  // Process should be able to transcribe normal audio after silence
  EXPECT_TRUE(has_normal_transcription)
    << "Process should still produce transcriptions after processing silence";

  // -------------------------------------------------------------------------
  // Clean shutdown
  // -------------------------------------------------------------------------

  EXPECT_TRUE(bridge.stop()) << "Should stop cleanly after silence test";
  EXPECT_FALSE(bridge.isRunning()) << "Should not be running after stop";

  std::cout << "[SUCCESS] LongSilenceTest completed - handled "
            << duration_seconds << " seconds of silence without issues" << std::endl;
}

// ============================================================================
// Main Test Runner
// ============================================================================

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);

  std::cout << "========================================" << std::endl;
  std::cout << "WhisperBridge Comprehensive Test Suite" << std::endl;
  std::cout << "========================================" << std::endl;
  std::cout << "Test Scenarios:" << std::endl;
  std::cout << "  0. Garbage input robustness" << std::endl;
  std::cout << "  1. Subprocess lifecycle management" << std::endl;
  std::cout << "  2. Audio streaming (non-crash)" << std::endl;
  std::cout << "  3. Line-by-line text reading" << std::endl;
  std::cout << "  4. Crash recovery" << std::endl;
  std::cout << "  5. Empty data handling" << std::endl;
  std::cout << "  6. Non-blocking operations" << std::endl;
  std::cout << "  7. Stderr debugging" << std::endl;
  std::cout << "  8. Rapid-fire stress test (100 chunks)" << std::endl;
  std::cout << "  9. Long silence test (30 seconds)" << std::endl;
  std::cout << "========================================" << std::endl;
  std::cout << "Note: GarbageInputTest includes 10M sample" << std::endl;
  std::cout << "      vector test (~19MB) - may take time" << std::endl;
  std::cout << "      RapidFireTest sends 100 chunks rapidly" << std::endl;
  std::cout << "      LongSilenceTest processes 30s silence" << std::endl;
  std::cout << "========================================" << std::endl;

  return RUN_ALL_TESTS();
}
