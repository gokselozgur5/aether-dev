# Quick Start - WhisperBridge Testing

## Run All Tests (Recommended)

```bash
cd /path/to/aether_os

# Build with tests
colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON

# Run all tests
colcon test --packages-select aether_voice --event-handlers console_direct+
```

## Run Specific Test Suite

```bash
# Comprehensive tests (13 tests - all required scenarios)
./build/aether_voice/test_whisper_bridge_comprehensive

# Basic tests (15 tests - edge cases and additional scenarios)
./build/aether_voice/test_spawn_bridge
```

## Run Individual Test

```bash
# Run only Scenario 1 (subprocess starts)
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_filter=Scenario1*

# Run only non-blocking tests
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_filter=*NonBlocking*

# Run with verbose output
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_print_time=1
```

## Docker/ROS 2 Jazzy

```bash
cd /path/to/aether_os/src/aether_voice/test

# Run all tests with dependency checks
./run_tests_docker.sh

# Verbose output
./run_tests_docker.sh --verbose

# Specific tests
./run_tests_docker.sh --gtest_filter=Scenario*
```

## Test Scenarios

✅ **Scenario 1**: Subprocess starts and is alive
✅ **Scenario 2**: Audio chunks don't crash the process
✅ **Scenario 3**: Text received line-by-line
✅ **Scenario 4**: Crash handled gracefully
✅ **Scenario 5**: read_text() returns empty when no data
✅ **Scenario 6**: write_audio() is non-blocking
✅ **Scenario 7**: stderr redirected for debugging

## Expected Output

```
========================================
WhisperBridge Comprehensive Test Suite
========================================
[==========] Running 13 tests from 1 test suite.
[----------] 13 tests from WhisperBridgeTest
[ RUN      ] WhisperBridgeTest.Scenario1_SubprocessStartsAndIsAlive
[       OK ] WhisperBridgeTest.Scenario1_SubprocessStartsAndIsAlive (305 ms)
...
[  PASSED  ] 13 tests.
```

## Quick Debugging

```bash
# If tests fail, check:
1. python3 --version  # Should be 3.7+
2. ls -ld /tmp        # Should be writable
3. which python3      # Should be in PATH

# View detailed test output
./build/aether_voice/test_whisper_bridge_comprehensive 2>&1 | tee test_output.log
```

## Requirements

- Python 3.7+ (for mock scripts)
- GoogleTest (installed with ament_cmake_gtest)
- Writable /tmp directory
- ROS 2 environment (for colcon)

## Common Issues

| Issue | Solution |
|-------|----------|
| "python3 not found" | `sudo apt install python3` |
| "/tmp not writable" | Check permissions: `chmod 1777 /tmp` |
| "Tests timeout" | Increase wait times in tests |
| "Build failed" | Check PortAudio: `sudo apt install libportaudio2 portaudio19-dev` |

## Full Documentation

For complete test documentation, see:
- [README_TESTING.md](README_TESTING.md) - Comprehensive guide
- Test files:
  - `test_whisper_bridge_comprehensive.cpp` - Main test suite
  - `test_spawn_bridge.cpp` - Additional tests
  - `run_tests_docker.sh` - Docker test runner
