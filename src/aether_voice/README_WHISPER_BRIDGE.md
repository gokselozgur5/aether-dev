# WhisperBridge - Production-Ready Subprocess Audio Transcription

## Overview

`WhisperBridge` is a production-ready C++ class that manages a bidirectional subprocess running a Python-based Whisper transcription script. It provides robust, thread-safe communication for real-time audio transcription in the AetherOS voice processing pipeline.

## Features

- **Bidirectional Communication**: Streams raw PCM audio to subprocess via stdin, reads transcribed text from stdout
- **Thread-Safe**: All operations are protected by mutexes, safe for multi-threaded environments
- **Auto-Restart**: Automatically restarts crashed subprocesses with configurable retry limits
- **Cross-Platform**: Works on macOS and Linux using POSIX APIs
- **Graceful Shutdown**: Clean process termination with SIGTERM followed by SIGKILL if needed
- **Error Logging**: Captures stderr for debugging and diagnostics
- **Production-Ready**: Minimal dependencies, clean API, comprehensive error handling

## Architecture

```
┌─────────────────────┐
│  WhisperBridge      │
│  (C++ Process)      │
│                     │
│  ┌───────────────┐  │
│  │ Audio Buffer  │  │
│  └───────┬───────┘  │
│          │          │
│          ▼          │
│     stdin pipe      │
└──────────┬──────────┘
           │
           ▼
┌─────────────────────┐
│  Python Subprocess  │
│  aether_transcriber │
│  _bridge.py         │
│                     │
│  ┌───────────────┐  │
│  │ Whisper Model │  │
│  └───────┬───────┘  │
│          │          │
│          ▼          │
│    stdout pipe      │
└──────────┬──────────┘
           │
           ▼
┌─────────────────────┐
│  WhisperBridge      │
│  ┌───────────────┐  │
│  │ Text Buffer   │  │
│  └───────────────┘  │
│                     │
└─────────────────────┘
```

## Files

### Core Implementation
- **include/aether_voice/whisper_bridge.hpp** - Header file with class definition
- **src/whisper_bridge.cpp** - Implementation with subprocess management
- **scripts/aether_transcriber_bridge.py** - Python subprocess script

### Testing
- **test/test_spawn_bridge.cpp** - Comprehensive GoogleTest suite with 15 test cases

## Usage

### Basic Example

```cpp
#include "aether_voice/whisper_bridge.hpp"

using namespace aether_voice;

// Configure the bridge
WhisperBridgeConfig config;
config.python_executable = "python3";
config.script_path = "/path/to/aether_transcriber_bridge.py";
config.sample_rate = 16000;
config.auto_restart = true;

// Create and start the bridge
WhisperBridge bridge(config);
if (!bridge.start()) {
  std::cerr << "Failed to start: " << bridge.getLastError() << std::endl;
  return;
}

// Stream audio data (16-bit PCM)
std::vector<int16_t> audio_chunk = get_audio_from_microphone();
if (!bridge.writeAudio(audio_chunk)) {
  std::cerr << "Write failed: " << bridge.getLastError() << std::endl;
}

// Poll for transcriptions
std::string transcription;
if (bridge.readText(transcription)) {
  std::cout << "Transcribed: " << transcription << std::endl;
}

// Check subprocess logs
auto errors = bridge.getStderrLines(10);
for (const auto& line : errors) {
  std::cerr << "Subprocess: " << line << std::endl;
}

// Clean shutdown
bridge.stop();
```

### Integration with AudioCapture

```cpp
#include "aether_voice/audio_capture.hpp"
#include "aether_voice/whisper_bridge.hpp"

// Setup audio capture
AudioConfig audio_config;
audio_config.sample_rate = 16000;
audio_config.channels = 1;

AudioCapture capture;
WhisperBridge bridge;

// Start both systems
capture.initialize(audio_config);
bridge.start();

// Audio callback - forward to bridge
auto callback = [&bridge](const int16_t* data, size_t frames, void* user_data) {
  std::vector<int16_t> audio_data(data, data + frames);
  bridge.writeAudio(audio_data);
  return true;  // Continue streaming
};

capture.start(callback);

// Poll for transcriptions in main loop
while (running) {
  std::string text;
  if (bridge.readText(text)) {
    process_transcription(text);
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
}
```

## Configuration

### WhisperBridgeConfig Options

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `python_executable` | string | `"python3"` | Python interpreter path |
| `script_path` | string | `"aether_transcriber_bridge.py"` | Transcription script path |
| `sample_rate` | int | `16000` | Audio sample rate in Hz |
| `channels` | int | `1` | Number of audio channels |
| `auto_restart` | bool | `true` | Enable automatic restart on crash |
| `max_restart_attempts` | int | `3` | Maximum restart attempts |
| `restart_delay_ms` | int | `1000` | Delay between restart attempts |
| `stderr_buffer_size` | size_t | `1024` | Max stderr lines to keep |

## API Reference

### Core Methods

#### `bool start()`
Launch the subprocess and start background monitoring threads.
- **Returns**: `true` on success, `false` on failure
- **Thread-safe**: No
- **Note**: Can only be called once unless `stop()` is called first

#### `bool stop()`
Stop the subprocess gracefully and cleanup resources.
- **Returns**: `true` on success
- **Thread-safe**: No
- **Note**: Always call before destruction to ensure clean shutdown

#### `bool isRunning() const`
Check if subprocess is currently running.
- **Returns**: `true` if running, `false` otherwise
- **Thread-safe**: Yes

#### `bool writeAudio(const std::vector<int16_t>& audio_data)`
Stream audio data to subprocess stdin.
- **Parameters**: Vector of 16-bit PCM samples
- **Returns**: `true` on success, `false` on failure
- **Thread-safe**: Yes
- **Auto-restart**: Attempts restart if enabled and subprocess crashed

#### `bool readText(std::string& text)`
Read a line of transcribed text from subprocess stdout.
- **Parameters**: Output string to receive text
- **Returns**: `true` if text available, `false` if buffer empty
- **Thread-safe**: Yes
- **Non-blocking**: Returns immediately

### Diagnostics

#### `std::vector<std::string> getStderrLines(size_t max_lines = 0) const`
Get recent stderr output from subprocess.
- **Parameters**: Max lines to return (0 = all available)
- **Returns**: Vector of stderr lines
- **Thread-safe**: Yes

#### `std::string getLastError() const`
Get the most recent error message.
- **Returns**: Error string
- **Thread-safe**: Yes

#### `int getRestartCount() const`
Get number of times subprocess has restarted.
- **Returns**: Restart count
- **Thread-safe**: Yes

#### `bool isMaxRestartsExceeded() const`
Check if max restart attempts exceeded.
- **Returns**: `true` if limit reached
- **Thread-safe**: Yes

## Python Bridge Script

The `aether_transcriber_bridge.py` script:
- Reads raw PCM audio from stdin
- Processes audio in chunks (default 3 seconds)
- Transcribes using OpenAI Whisper model
- Outputs text to stdout (one line per transcription)
- Logs diagnostics to stderr

### Command-line Arguments

```bash
python3 aether_transcriber_bridge.py [model] [sample_rate] [chunk_duration]
```

- `model`: Whisper model name (tiny, base, small, medium, large) - default: `base`
- `sample_rate`: Audio sample rate in Hz - default: `16000`
- `chunk_duration`: Processing chunk duration in seconds - default: `3.0`

## Testing

### Running Tests

```bash
# Build with tests enabled
cd /path/to/aether_os
colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON

# Run all tests
colcon test --packages-select aether_voice

# Run only WhisperBridge tests
./build/aether_voice/test_spawn_bridge
```

### Test Coverage

The test suite includes 15 comprehensive test cases:

1. **SubprocessStartsAndResponds** - Verifies subprocess launches and logs startup
2. **AudioWrittenWithoutCrashing** - Streams audio repeatedly without crashes
3. **TranscriptionReadCorrectly** - Validates transcription output
4. **SubprocessAutoRestartsOnCrash** - Tests auto-restart functionality
5. **ErrorsLoggedOnPipeFailure** - Verifies error handling for invalid scripts
6. **ConfigurationPreserved** - Ensures config is stored correctly
7. **MultipleAudioWritesInSequence** - Tests sustained audio streaming
8. **StderrBufferManagement** - Validates stderr buffer size limits
9. **StopBeforeStart** - Tests graceful handling of invalid state
10. **WriteAudioWhenNotRunning** - Tests error handling for inactive bridge
11. **MaxRestartAttemptsExceeded** - Validates restart limit enforcement
12. **GracefulShutdownWithPendingData** - Tests clean shutdown during processing
13. **EmptyAudioData** - Handles edge case of empty audio vectors
14. **SlowStartingSubprocess** - Tests patience with slow-starting scripts
15. **ReadTextNoDataAvailable** - Validates non-blocking read behavior

### Mock Test Scripts

The test suite includes a `MockScriptHelper` that generates Python scripts for testing:
- **normal**: Standard transcription behavior
- **crash_immediately**: Immediate crash for testing error handling
- **crash_after_delay**: Delayed crash for testing auto-restart
- **slow_start**: Delayed startup for testing patience

## Thread Safety

### Internal Mutexes

- `stdout_mutex_`: Protects stdout buffer and transcription queue
- `stderr_mutex_`: Protects stderr log buffer
- `error_mutex_`: Protects last error message
- `restart_mutex_`: Protects restart operations

### Background Threads

1. **stdoutReaderThread**: Reads transcriptions from subprocess stdout
2. **stderrReaderThread**: Reads logs from subprocess stderr
3. **monitorThread**: Monitors subprocess health and triggers restarts

All threads are automatically managed and cleaned up during `stop()`.

## Error Handling

### Common Errors

| Error | Cause | Solution |
|-------|-------|----------|
| "Failed to create pipes" | System pipe creation failed | Check system limits (`ulimit -n`) |
| "Fork failed" | Cannot create subprocess | Check system process limits |
| "Broken pipe" | Subprocess crashed | Check stderr logs, verify Python script |
| "Subprocess not running" | Wrote audio to inactive bridge | Check `isRunning()` before write |
| "Max restart attempts exceeded" | Subprocess keeps crashing | Fix Python script, check dependencies |

### Best Practices

1. **Always check return values** from `start()`, `writeAudio()`, etc.
2. **Monitor stderr** regularly for subprocess diagnostics
3. **Call stop()** before destroying WhisperBridge
4. **Check isRunning()** before critical operations
5. **Handle restarts** by checking `getRestartCount()`

## Performance Considerations

### Memory

- Stdout buffer: Unbounded (grows with transcriptions)
- Stderr buffer: Limited by `stderr_buffer_size` (default 1024 lines)
- Audio: No internal buffering (immediate write to pipe)

### Latency

- Pipe I/O: Sub-millisecond for writes
- Transcription: Depends on Whisper model and chunk size
  - `tiny`: ~0.5-1.0s per 3s chunk
  - `base`: ~1.0-2.0s per 3s chunk
  - `small`: ~2.0-4.0s per 3s chunk

### CPU

- C++ overhead: Minimal (3 background threads)
- Python subprocess: Depends on Whisper model
  - Recommend GPU acceleration for real-time performance

## Dependencies

### C++ (Minimal)

- **Standard Library**: `<thread>`, `<mutex>`, `<vector>`, `<string>`, etc.
- **POSIX**: `<unistd.h>`, `<sys/wait.h>`, `<signal.h>`, `<fcntl.h>`
- **C++17**: For std::atomic, std::unique_ptr

### Python Script

- **Python 3.7+**
- **numpy**: Audio array processing
- **openai-whisper**: Transcription model
- **Optional**: torch (with CUDA for GPU acceleration)

## Limitations

1. **Platform**: POSIX-only (macOS, Linux) - no Windows support
2. **Audio Format**: Only 16-bit PCM supported
3. **Subprocess**: Must be Python (or compatible stdin/stdout protocol)
4. **Restart Logic**: Simple exponential backoff may not suit all use cases

## Future Enhancements

- [ ] Windows support using CreateProcess API
- [ ] Support for 32-bit float audio format
- [ ] Configurable restart backoff strategy (exponential, linear, etc.)
- [ ] Built-in latency monitoring
- [ ] Process affinity control for CPU pinning
- [ ] Memory usage limits for subprocess

## License

Copyright 2025 Goske

Licensed under the Apache License, Version 2.0. See LICENSE file for details.

## See Also

- [README_AUDIO_CAPTURE.md](README_AUDIO_CAPTURE.md) - AudioCapture documentation
- [README_VOICE_INPUT.md](README_VOICE_INPUT.md) - Voice input node documentation
- [scripts/aether_transcriber_bridge.py](scripts/aether_transcriber_bridge.py) - Python bridge script
