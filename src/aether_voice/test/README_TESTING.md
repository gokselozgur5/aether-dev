# WhisperBridge Unit Tests

## Overview

Comprehensive unit test suite for the `WhisperBridge` class using GoogleTest. The tests are production-ready, isolated, and compatible with Docker and ROS 2 Jazzy environments.

## Test Files

| File | Purpose | Test Count |
|------|---------|-----------|
| `test_whisper_bridge_comprehensive.cpp` | Comprehensive test suite covering all scenarios | 16+ tests |
| `test_spawn_bridge.cpp` | Original test suite with edge cases | 15 tests |
| `run_tests_docker.sh` | Docker-compatible test runner script | - |

## Test Scenarios Covered

### 0. ✅ Garbage Input Robustness

**Test**: `GarbageInputTest`

- Tests WhisperBridge robustness with malformed/invalid audio data
- Ensures no crashes or exceptions with bad input
- Tests 5 different garbage input types:
  1. Completely empty vector
  2. Vector with only one int16_t value
  3. Vector with alternating min/max int16_t values
  4. Vector with random binary data (not valid PCM)
  5. Extremely large vector (10M+ samples = ~19MB)
- Verifies process remains alive after each test
- Checks stderr for warnings (informational)
- Validates readText() behavior with garbage
- Confirms subprocess still responsive after all garbage inputs

```cpp
// Test 5 types of garbage input
std::vector<int16_t> empty_vector;
std::vector<int16_t> single_value = {12345};
std::vector<int16_t> alternating_extremes;  // INT16_MIN, INT16_MAX, ...
std::vector<int16_t> random_garbage;  // Pseudo-random data
std::vector<int16_t> extremely_large;  // 10 million samples

EXPECT_NO_THROW(bridge.writeAudio(garbage_input));
EXPECT_TRUE(bridge.isRunning());  // Still alive
```

### 1. ✅ Subprocess Lifecycle Management

**Test**: `Scenario1_SubprocessStartsAndIsAlive`

- Verifies subprocess launches successfully
- Checks subprocess remains alive after initialization
- Validates startup messages in stderr
- Tests graceful shutdown

```cpp
WhisperBridge bridge(config);
ASSERT_TRUE(bridge.start());
EXPECT_TRUE(bridge.isRunning());
EXPECT_TRUE(bridge.stop());
```

### 2. ✅ Audio Streaming (Non-Crash)

**Test**: `Scenario2_AudioChunksDontCrashProcess`

- Sends multiple audio chunks of varying sizes
- Verifies subprocess doesn't crash after repeated writes
- Tests different audio durations (0.1s, 1s, 3s, 10s)
- Validates process stability under load

```cpp
auto audio_3sec = MockScriptHelper::generateTestAudio(16000, 3.0);
for (int i = 0; i < 10; ++i) {
  EXPECT_TRUE(bridge.writeAudio(audio_3sec));
  EXPECT_TRUE(bridge.isRunning());
}
```

### 3. ✅ Line-by-Line Text Reading

**Test**: `Scenario3_TranscriptionReceivedLineByLine`

- Uses multiline mock script that outputs 3 lines per chunk
- Verifies each line is received separately
- Ensures lines don't contain newline characters
- Tests transcription buffering

```cpp
std::vector<std::string> lines;
std::string text;
while (bridge.readText(text)) {
  lines.push_back(text);
  EXPECT_EQ(text.find('\n'), std::string::npos);  // No newlines
}
```

### 4. ✅ Crash Recovery

**Test**: `Scenario4_SubprocessCrashHandledGracefully`

- Uses mock script that crashes after 2 chunks
- Verifies auto-restart functionality
- Checks restart count increments
- Validates error messages are logged

```cpp
bridge.writeAudio(audio_data);  // Chunk 1
bridge.writeAudio(audio_data);  // Chunk 2 - crashes
std::this_thread::sleep_for(std::chrono::milliseconds(500));
EXPECT_GT(bridge.getRestartCount(), 0);
```

### 5. ✅ Empty Data Handling

**Test**: `Scenario5_ReadTextReturnsEmptyWhenNoData`

- Tests `readText()` when no transcriptions available
- Verifies consistent behavior on multiple calls
- Ensures non-blocking operation

```cpp
std::string text;
EXPECT_FALSE(bridge.readText(text));  // No data available
EXPECT_FALSE(bridge.readText(text));  // Consistent behavior
```

### 6. ✅ Non-Blocking Write Operations

**Test**: `Scenario6_WriteAudioIsNonBlocking` and `Scenario6_WriteAudioAsyncNonBlocking`

- Measures write operation duration for large audio (10 seconds)
- Verifies write completes in < 1 second (non-blocking)
- Tests concurrent writes from multiple threads
- Validates thread safety

```cpp
auto large_audio = MockScriptHelper::generateTestAudio(16000, 10.0);
auto start = std::chrono::steady_clock::now();
bridge.writeAudio(large_audio);
auto end = std::chrono::steady_clock::now();
auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
EXPECT_LT(duration_ms, 1000);  // Non-blocking
```

### 7. ✅ Stderr Redirection for Debugging

**Test**: `Scenario7_StderrRedirectedForDebugging`

- Uses verbose mock script with stderr markers
- Verifies stderr is captured correctly
- Tests stderr buffer management
- Validates `getStderrLines()` with limits

```cpp
auto stderr_lines = bridge.getStderrLines(0);  // All lines
EXPECT_GT(stderr_lines.size(), 0);

auto limited_lines = bridge.getStderrLines(3);  // Max 3 lines
EXPECT_LE(limited_lines.size(), 3);
```

### 8. ✅ Rapid-Fire Stress Test

**Test**: `RapidFireAudioChunksTest`

- Stress tests high-frequency write operations
- Simulates real-time audio streaming scenarios (30-60 Hz callback rates)
- Writes 100 small chunks (512 samples each) with minimal delay (1ms)
- Measures individual write times to verify non-blocking behavior
- Checks for pipe errors ("write error", "broken pipe") in stderr
- Validates subprocess stability under continuous load

Test characteristics:
- 100 audio chunks in rapid succession
- Single-threaded tight loop
- 1ms delay between writes
- Performance monitoring (avg/max write time)
- Process health checked every 10 iterations
- Optional transcription output verification

```cpp
const int num_chunks = 100;
const int samples_per_chunk = 512;

for (int i = 0; i < num_chunks; ++i) {
  auto write_start = std::chrono::steady_clock::now();

  EXPECT_NO_THROW(bridge.writeAudio(audio_chunks[i]));

  auto write_time = measure_duration();
  write_times_ms.push_back(write_time);

  if (i % 10 == 0) {
    EXPECT_TRUE(bridge.isRunning());
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

// Verify performance
EXPECT_LT(avg_write_time, 10);   // < 10ms average
EXPECT_LT(max_write_time, 100);  // < 100ms maximum

// Verify no pipe errors
auto stderr_lines = bridge.getStderrLines(0);
EXPECT_FALSE(contains(stderr_lines, "write error"));
EXPECT_FALSE(contains(stderr_lines, "broken pipe"));
```

Performance expectations:
- All 100 writes succeed
- Average write time: < 10ms
- Maximum write time: < 100ms
- No crashes, exceptions, or deadlocks
- Process remains alive and responsive

### 9. ✅ Long Silence Test

**Test**: `LongSilenceTest`

- Tests WhisperBridge stability with extended periods of silent audio
- Generates 30 seconds of complete silence (1,440,000 samples at 48kHz)
- Verifies process remains stable when no speech is detected
- Ensures read_text() returns empty (silence = no transcription)
- Checks stderr for unexpected warnings or errors
- Validates process responsiveness after processing silence

This simulates real-world scenarios like:
- Extended pauses in conversation
- Microphone muting
- Silent waiting periods
- Background noise suppression

Test characteristics:
- 30 seconds of silent audio (all zeros)
- ~2.75 MB of data
- Wait 1 second after writing
- 10 read attempts to verify no transcriptions
- Send normal audio afterward to verify responsiveness

```cpp
const int sample_rate = 48000;
const int duration_seconds = 30;
const size_t num_samples = sample_rate * duration_seconds;  // 1,440,000 samples

std::vector<int16_t> silent_audio(num_samples, 0);  // All zeros

EXPECT_NO_THROW(bridge.writeAudio(silent_audio));
EXPECT_TRUE(bridge.isRunning());

// Wait and try reading
std::this_thread::sleep_for(std::chrono::seconds(1));

std::string text;
for (int i = 0; i < 10; ++i) {
  bool has_text = bridge.readText(text);
  EXPECT_FALSE(has_text) << "Silent audio should not produce transcriptions";
}

// Verify stderr has no errors
auto stderr_lines = bridge.getStderrLines(0);
EXPECT_FALSE(contains(stderr_lines, "error"));
```

Assertions:
- Process remains alive throughout
- No crashes or exceptions
- read_text() returns false (no transcriptions)
- stderr contains no error messages
- Process still responsive after silence (can transcribe normal audio)

## Mock Scripts

The test suite includes a `MockScriptHelper` class that generates temporary Python scripts for testing:

### Available Mock Behaviors

| Behavior | Description | Use Case |
|----------|-------------|----------|
| `normal` | Standard transcription behavior | Basic functionality tests |
| `multiline` | Outputs 3 lines per chunk | Line-by-line reading tests |
| `slow_writer` | Delays output by 0.5s | Non-blocking read tests |
| `crash_immediately` | Exits immediately on start | Error handling tests |
| `crash_after_delay` | Crashes after 2 chunks | Auto-restart tests |
| `nonblocking_test` | Fast reader for large data | Non-blocking write tests |
| `stderr_verbose` | Verbose stderr output | Debugging tests |

### Mock Script Features

- **Self-contained**: No external dependencies
- **Unbuffered I/O**: Real-time communication
- **Stderr logging**: All scripts log to stderr with `[TEST]` prefix
- **Automatic cleanup**: Scripts deleted after tests complete

## Running Tests

### Local Development

```bash
# Build with tests enabled
cd /path/to/aether_os
colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON

# Run all tests
colcon test --packages-select aether_voice --event-handlers console_direct+

# Run specific test suite
./build/aether_voice/test_whisper_bridge_comprehensive

# Run specific test scenario
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_filter=Scenario1*

# Run with verbose output
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_print_time=1
```

### Docker/ROS 2 Jazzy

```bash
# Using the provided test runner
cd /path/to/aether_os/src/aether_voice/test
./run_tests_docker.sh

# With verbose output
./run_tests_docker.sh --verbose

# Run specific tests
./run_tests_docker.sh --gtest_filter=Scenario*
```

### Continuous Integration (CI)

```yaml
# Example GitHub Actions workflow
- name: Run WhisperBridge Tests
  run: |
    source /opt/ros/jazzy/setup.bash
    cd /workspace
    colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON
    colcon test --packages-select aether_voice
    colcon test-result --verbose
```

## Test Output

### Success

```
========================================
WhisperBridge Comprehensive Test Suite
========================================
Test Scenarios:
  1. Subprocess lifecycle management
  2. Audio streaming (non-crash)
  3. Line-by-line text reading
  4. Crash recovery
  5. Empty data handling
  6. Non-blocking operations
  7. Stderr debugging
========================================
[==========] Running 13 tests from 1 test suite.
[----------] Global test environment set-up.
[----------] 13 tests from WhisperBridgeTest
[ RUN      ] WhisperBridgeTest.Scenario1_SubprocessStartsAndIsAlive
[       OK ] WhisperBridgeTest.Scenario1_SubprocessStartsAndIsAlive (305 ms)
...
[----------] 13 tests from WhisperBridgeTest (2847 ms total)

[==========] 13 tests from 1 test suite ran. (2847 ms total)
[  PASSED  ] 13 tests.
```

### Failure

```
[ RUN      ] WhisperBridgeTest.Scenario4_SubprocessCrashHandledGracefully
/path/to/test.cpp:273: Failure
Expected: (bridge.getRestartCount()) > (0), actual: 0 vs 0
Subprocess should have restarted at least once
[  FAILED  ] WhisperBridgeTest.Scenario4_SubprocessCrashHandledGracefully (612 ms)
```

## Debugging Failed Tests

### Common Issues

#### 1. Python Not Found

```
[ERROR] python3 is not installed or not in PATH
```

**Solution**: Install Python 3
```bash
# Ubuntu/Debian
sudo apt install python3

# Check version
python3 --version
```

#### 2. Mock Scripts Not Executable

```
[ERROR] Failed to start subprocess
```

**Solution**: Verify /tmp is writable
```bash
ls -ld /tmp
# Should show drwxrwxrwt (world-writable with sticky bit)

# Test write access
touch /tmp/test_write && rm /tmp/test_write
```

#### 3. Subprocess Crashes Immediately

```
[FAILED] Subprocess should be running after start
```

**Solution**: Check stderr output
```cpp
auto stderr_lines = bridge.getStderrLines(10);
for (const auto& line : stderr_lines) {
  std::cout << "STDERR: " << line << std::endl;
}
```

#### 4. Timeout Waiting for Transcription

```
[FAILED] Should receive transcription from subprocess
```

**Solution**: Increase wait time or check subprocess is processing
```cpp
// Increase timeout
for (int i = 0; i < 100; ++i) {  // Was 50
  if (bridge.readText(text)) break;
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
}
```

### Debugging Tools

```cpp
// Enable verbose logging in tests
#define WHISPER_BRIDGE_TEST_VERBOSE 1

// Check subprocess status
EXPECT_TRUE(bridge.isRunning()) << "Subprocess not running!";
std::cout << "Last error: " << bridge.getLastError() << std::endl;
std::cout << "Restart count: " << bridge.getRestartCount() << std::endl;

// Dump stderr
auto stderr = bridge.getStderrLines(0);
std::cout << "=== Subprocess stderr ===" << std::endl;
for (const auto& line : stderr) {
  std::cout << line << std::endl;
}
```

## Test Coverage

### Code Coverage Report

To generate code coverage:

```bash
# Build with coverage flags
colcon build --packages-select aether_voice \
  --cmake-args -DBUILD_TESTING=ON \
               -DCMAKE_CXX_FLAGS="--coverage" \
               -DCMAKE_C_FLAGS="--coverage"

# Run tests
colcon test --packages-select aether_voice

# Generate coverage report
lcov --capture --directory build/aether_voice --output-file coverage.info
lcov --remove coverage.info '/usr/*' '*/test/*' --output-file coverage_filtered.info
genhtml coverage_filtered.info --output-directory coverage_html
```

### Expected Coverage

- **WhisperBridge class**: > 90% line coverage
- **Public API methods**: 100% coverage
- **Error handling paths**: > 85% coverage

## Best Practices

### Writing New Tests

1. **Use descriptive names**
   ```cpp
   TEST_F(WhisperBridgeTest, Scenario_NewFeature_ExpectedBehavior)
   ```

2. **Create specific mock scripts**
   ```cpp
   std::string custom_script = MockScriptHelper::createMockScript("custom_behavior");
   trackScript(custom_script);  // Ensure cleanup
   ```

3. **Wait for async operations**
   ```cpp
   std::this_thread::sleep_for(std::chrono::milliseconds(300));
   ```

4. **Clean up resources**
   ```cpp
   bridge.stop();
   MockScriptHelper::cleanup(script_path);
   ```

5. **Use ASSERT vs EXPECT**
   - `ASSERT_*`: Fatal - stops test on failure
   - `EXPECT_*`: Non-fatal - continues test on failure

   ```cpp
   ASSERT_TRUE(bridge.start());  // Must succeed to continue
   EXPECT_TRUE(bridge.isRunning());  // Can fail but test continues
   ```

### Performance Testing

```cpp
// Measure operation latency
auto start = std::chrono::steady_clock::now();
bridge.writeAudio(audio_data);
auto end = std::chrono::steady_clock::now();
auto latency_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

EXPECT_LT(latency_ms, 100) << "Operation took too long: " << latency_ms << "ms";
```

## Docker Integration

### Dockerfile Example

```dockerfile
FROM ros:jazzy

# Install dependencies
RUN apt-get update && apt-get install -y \
    python3 \
    python3-pip \
    libgtest-dev \
    cmake \
    && rm -rf /var/lib/apt/lists/*

# Copy workspace
COPY . /workspace
WORKDIR /workspace

# Build and test
RUN source /opt/ros/jazzy/setup.bash && \
    colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON && \
    colcon test --packages-select aether_voice --event-handlers console_direct+

# Run tests on container start
CMD ["bash", "-c", "source /opt/ros/jazzy/setup.bash && ./src/aether_voice/test/run_tests_docker.sh"]
```

### Docker Compose

```yaml
version: '3.8'

services:
  aether-voice-tests:
    build: .
    volumes:
      - ./src/aether_voice:/workspace/src/aether_voice
    environment:
      - ROS_DOMAIN_ID=42
    command: bash -c "source /opt/ros/jazzy/setup.bash && ./src/aether_voice/test/run_tests_docker.sh --verbose"
```

## Troubleshooting

| Issue | Symptom | Solution |
|-------|---------|----------|
| Subprocess never starts | `isRunning()` returns false | Check python3 is in PATH |
| Immediate crash | Restart count increases | Check mock script syntax |
| Transcription timeout | `readText()` never succeeds | Increase wait time, check stderr |
| Pipe broken (EPIPE) | Write fails after crash | Enable auto-restart |
| Test hangs | Never completes | Check for deadlocks, add timeouts |

## Contributing

When adding new tests:

1. Follow existing test naming conventions
2. Add mock script behavior if needed
3. Update this README with test description
4. Ensure tests pass in Docker environment
5. Add to CI pipeline if applicable

## License

Copyright 2025 Goske

Licensed under the Apache License, Version 2.0. See LICENSE for details.

## See Also

- [README_WHISPER_BRIDGE.md](../README_WHISPER_BRIDGE.md) - WhisperBridge documentation
- [whisper_bridge.hpp](../include/aether_voice/whisper_bridge.hpp) - Class header
- [whisper_bridge.cpp](../src/whisper_bridge.cpp) - Implementation
