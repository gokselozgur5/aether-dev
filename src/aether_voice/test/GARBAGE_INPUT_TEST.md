# GarbageInputTest - Robustness Testing

## Overview

The `GarbageInputTest` validates that WhisperBridge handles malformed, invalid, or extreme audio input gracefully without crashing, throwing exceptions, or leaving the subprocess in an unstable state.

## Test Coverage

### 5 Garbage Input Types

| Test # | Input Type | Size | Description |
|--------|------------|------|-------------|
| 1 | Empty vector | 0 samples | Completely empty `std::vector<int16_t>()` |
| 2 | Single value | 1 sample | Vector with only one int16_t value |
| 3 | Alternating extremes | 10,000 samples | Alternates between `INT16_MIN` and `INT16_MAX` |
| 4 | Random garbage | 50,000 samples (~3s) | Pseudo-random non-PCM data |
| 5 | Extremely large | 10,000,000 samples (~19MB) | Tests memory and pipe limits |

## Running the Test

### Run Only This Test

```bash
# Build
cd /path/to/aether_os
colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON

# Run only GarbageInputTest
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_filter=*GarbageInputTest*

# With verbose output
./build/aether_voice/test_whisper_bridge_comprehensive --gtest_filter=*GarbageInputTest* --gtest_print_time=1
```

### Expected Output

```
========================================
WhisperBridge Comprehensive Test Suite
========================================
Test Scenarios:
  0. Garbage input robustness
  ...
========================================
Note: GarbageInputTest includes 10M sample
      vector test (~19MB) - may take time
========================================
[==========] Running 1 test from 1 test suite.
[----------] Global test environment set-up.
[----------] 1 test from WhisperBridgeTest
[ RUN      ] WhisperBridgeTest.GarbageInputTest
[INFO] Testing extremely large vector: 10000000 samples (19 MB)
[INFO] Large write completed in XXXms
[INFO] Final subprocess state - stderr lines: X
[SUCCESS] GarbageInputTest completed - process handled all malformed inputs gracefully
[       OK ] WhisperBridgeTest.GarbageInputTest (XXXX ms)
[----------] 1 test from WhisperBridgeTest (XXXX ms total)

[==========] 1 test from 1 test suite ran. (XXXX ms total)
[  PASSED  ] 1 test.
```

## Test Logic

### For Each Garbage Input:

1. **Write garbage data**
   ```cpp
   EXPECT_NO_THROW(bridge.writeAudio(garbage_vector));
   ```

2. **Verify no crash**
   ```cpp
   EXPECT_TRUE(bridge.isRunning());
   ```

3. **Check stderr (optional)**
   ```cpp
   auto stderr_lines = bridge.getStderrLines(5);
   // Informational - not enforced
   ```

4. **Verify readText() doesn't crash**
   ```cpp
   std::string text;
   bridge.readText(text);  // May return true or false
   ```

### Final Verification

After all garbage inputs:

```cpp
// Verify subprocess still responsive
auto normal_audio = MockScriptHelper::generateTestAudio(16000, 1.0);
EXPECT_TRUE(bridge.writeAudio(normal_audio));
EXPECT_TRUE(bridge.isRunning());

// Clean shutdown
EXPECT_TRUE(bridge.stop());
```

## Assertions

| Requirement | Assertion | Status |
|-------------|-----------|--------|
| No crashes | `EXPECT_NO_THROW(...)` | ✅ Enforced |
| No exceptions | `EXPECT_NO_THROW(...)` | ✅ Enforced |
| Process alive | `EXPECT_TRUE(bridge.isRunning())` | ✅ Enforced |
| Stderr warnings | `bridge.getStderrLines()` | ℹ️ Checked (not enforced) |
| readText() works | `bridge.readText(text)` | ✅ No crash required |
| Still responsive | Normal audio write succeeds | ✅ Enforced |

## Example Test Output

```cpp
// Test 1: Empty vector
[INFO] Stderr after empty vector: [TEST] Mock transcriber started

// Test 2: Single value (1 sample)
// Process remains alive

// Test 3: Alternating extremes (10,000 samples)
[INFO] Stderr after alternating extremes: [TEST] Processed chunk 1 (20000 bytes)

// Test 4: Random garbage (~3 seconds)
[INFO] No transcription from garbage (expected)

// Test 5: Extremely large (10M samples)
[INFO] Testing extremely large vector: 10000000 samples (19 MB)
[INFO] Large write completed in 1247ms
```

## Performance Notes

### Memory Usage

- **Test 1-4**: < 1 MB total
- **Test 5**: ~19 MB allocated for large vector
- **Total peak**: ~25-30 MB during test execution

### Execution Time

| Test | Expected Duration |
|------|------------------|
| 1. Empty | < 100ms |
| 2. Single | < 100ms |
| 3. Alternating | < 200ms |
| 4. Random | < 300ms |
| 5. Extremely large | 1-3 seconds |
| **Total** | **~2-4 seconds** |

### System Requirements

- **RAM**: 50+ MB available
- **Disk**: /tmp writable
- **Python**: python3 in PATH

## What This Test Validates

### ✅ Robustness

- WhisperBridge handles any audio input without crashing
- Subprocess remains stable even with malformed data
- No memory leaks or resource exhaustion

### ✅ Error Handling

- Empty vectors don't cause pipe errors
- Single samples don't cause buffer issues
- Extreme values don't overflow
- Random data doesn't confuse subprocess
- Large data doesn't exceed pipe limits

### ✅ Production Readiness

- Can handle unexpected input from audio capture glitches
- Resilient to corrupted audio data
- Won't crash production systems on bad input

## Common Failure Modes (If Test Fails)

### 1. Process Crashes on Large Vector

```
Process should remain alive after extremely large vector (test 5)
```

**Cause**: Pipe buffer overflow or out-of-memory

**Fix**: Implement chunked writing or increase pipe buffer size

### 2. Exception Thrown

```
Extremely large vector should not throw exception
```

**Cause**: Memory allocation failure or write error

**Fix**: Add exception handling in writeAudio()

### 3. Process Becomes Unresponsive

```
Should still accept normal audio after garbage tests
```

**Cause**: Subprocess deadlocked or crashed

**Fix**: Check subprocess stderr for Python errors

## Integration with CI/CD

```yaml
# Example GitHub Actions
- name: Run Garbage Input Test
  run: |
    source /opt/ros/jazzy/setup.bash
    colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON
    ./build/aether_voice/test_whisper_bridge_comprehensive --gtest_filter=*GarbageInputTest*
  timeout-minutes: 5  # Large vector may take time
```

## Debugging Tips

### Enable Verbose Logging

```cpp
// In test file, add before test:
#define WHISPER_BRIDGE_DEBUG 1

// Or run with gtest verbose:
--gtest_print_time=1
```

### Check Subprocess State

```cpp
// After each garbage input:
auto stderr = bridge.getStderrLines(0);
for (const auto& line : stderr) {
  std::cout << "STDERR: " << line << std::endl;
}

std::cout << "Running: " << bridge.isRunning() << std::endl;
std::cout << "Restarts: " << bridge.getRestartCount() << std::endl;
std::cout << "Last error: " << bridge.getLastError() << std::endl;
```

### Monitor System Resources

```bash
# Watch memory usage during test
watch -n 1 'ps aux | grep test_whisper_bridge_comprehensive'

# Monitor /tmp space
df -h /tmp
```

## See Also

- [README_TESTING.md](README_TESTING.md) - Full test documentation
- [test_whisper_bridge_comprehensive.cpp](test_whisper_bridge_comprehensive.cpp) - Test implementation
- [README_WHISPER_BRIDGE.md](../README_WHISPER_BRIDGE.md) - WhisperBridge API
