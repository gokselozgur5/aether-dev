# AudioCapture Class - Real-time Microphone Capture

A lightweight, callback-based C++ wrapper around PortAudio for real-time microphone audio capture in ROS2 nodes.

## Features

✅ **Simple API**: Initialize, start with callback, stop
✅ **Real-time Streaming**: Callback-based design with minimal latency
✅ **RAII**: Automatic resource cleanup
✅ **Thread-safe**: Callbacks run in PortAudio's audio thread
✅ **Configurable**: Sample rate, channels, buffer size, latency
✅ **Error Handling**: Detailed error messages and status checking

## Quick Start

### Basic Usage

```cpp
#include "aether_voice/audio_capture.hpp"

using namespace aether_voice;

// Define callback
bool myCallback(const int16_t* data, size_t frame_count, void* user_data) {
    // Process audio data here
    // data: PCM audio buffer (16-bit signed integers)
    // frame_count: number of frames (samples per channel)
    return true;  // Return true to continue, false to stop
}

int main() {
    AudioCapture capture;

    // Configure
    AudioConfig config;
    config.sample_rate = 16000;  // 16 kHz
    config.channels = 1;         // Mono
    config.frames_per_buffer = 512;

    // Initialize
    if (!capture.initialize(config)) {
        std::cerr << "Error: " << capture.getLastError() << "\n";
        return 1;
    }

    // Start streaming
    capture.start(myCallback);

    // Let it run...
    std::this_thread::sleep_for(std::chrono::seconds(10));

    // Stop (automatic in destructor, but can call explicitly)
    capture.stop();

    return 0;
}
```

## API Reference

### AudioConfig

Configuration structure for audio capture:

```cpp
struct AudioConfig {
    int sample_rate = 16000;        // Hz (e.g., 8000, 16000, 44100, 48000)
    int channels = 1;               // 1=mono, 2=stereo
    int frames_per_buffer = 512;    // Frames per callback (lower = less latency)
    PaSampleFormat sample_format = paInt16;  // Always 16-bit signed int
    double suggested_latency = 0.0; // 0.0 = use device default
};
```

### AudioCallback

Callback function type:

```cpp
using AudioCallback = std::function<bool(const int16_t*, size_t, void*)>;

// Parameters:
//   - const int16_t* data: PCM audio buffer
//   - size_t frame_count: Number of frames (samples per channel)
//   - void* user_data: User-provided context (optional)
// Return:
//   - true: Continue streaming
//   - false: Stop streaming
```

### AudioCapture Class

#### Constructor/Destructor

```cpp
AudioCapture();   // Default constructor
~AudioCapture();  // Automatically stops stream and cleans up resources
```

#### Methods

```cpp
// Initialize PortAudio and configure stream
bool initialize(const AudioConfig& config);

// Start streaming with callback
bool start(AudioCallback callback, void* user_data = nullptr);

// Stop streaming
bool stop();

// Check if stream is active
bool isActive() const;

// Get current configuration
AudioConfig getConfig() const;

// Get device information
std::string getDeviceInfo() const;

// Get last error message
std::string getLastError() const;

// Static: List all available input devices
static std::vector<std::string> listInputDevices();
```

## Examples

### Example 1: Calculate Audio Statistics

```cpp
std::atomic<size_t> total_frames{0};
std::atomic<int16_t> max_amplitude{0};

bool statsCallback(const int16_t* data, size_t frame_count, void* user_data) {
    total_frames += frame_count;

    // Find max amplitude
    for (size_t i = 0; i < frame_count; i++) {
        int16_t abs_val = std::abs(data[i]);
        if (abs_val > max_amplitude) {
            max_amplitude = abs_val;
        }
    }

    return true;
}

// Usage:
AudioCapture capture;
AudioConfig config;
config.sample_rate = 16000;
capture.initialize(config);
capture.start(statsCallback);
```

### Example 2: Forward to Subprocess

```cpp
struct Context {
    int pipe_fd;
    std::atomic<bool> pipe_broken{false};
};

bool forwardCallback(const int16_t* data, size_t frame_count, void* user_data) {
    Context* ctx = static_cast<Context*>(user_data);

    size_t bytes = frame_count * sizeof(int16_t);
    ssize_t written = write(ctx->pipe_fd, data, bytes);

    if (written < 0 && errno == EPIPE) {
        ctx->pipe_broken = true;
        return false;  // Stop streaming
    }

    return true;
}

// Usage:
Context ctx;
ctx.pipe_fd = /* your pipe fd */;
capture.start(forwardCallback, &ctx);
```

### Example 3: ROS2 Integration

```cpp
class AudioNode : public rclcpp::Node {
public:
    AudioNode() : Node("audio_node") {
        publisher_ = create_publisher<std_msgs::msg::Int16MultiArray>("/audio", 10);

        AudioConfig config;
        config.sample_rate = 16000;
        audio_capture_.initialize(config);

        auto cb = [this](const int16_t* data, size_t frames, void*) {
            auto msg = std_msgs::msg::Int16MultiArray();
            msg.data.assign(data, data + frames);
            publisher_->publish(msg);
            return rclcpp::ok();
        };

        audio_capture_.start(cb);
    }

private:
    AudioCapture audio_capture_;
    rclcpp::Publisher<std_msgs::msg::Int16MultiArray>::SharedPtr publisher_;
};
```

### Example 4: List Available Devices

```cpp
auto devices = AudioCapture::listInputDevices();

std::cout << "Available input devices:\n";
for (const auto& device : devices) {
    std::cout << "  " << device << "\n";
}

// Output:
//   [0] Built-in Microphone (channels: 2, rate: 44100 Hz)
//   [1] USB Audio Device (channels: 1, rate: 48000 Hz)
```

## Performance Considerations

### Buffer Size vs Latency

```cpp
// Low latency (real-time applications)
config.frames_per_buffer = 256;   // ~16 ms @ 16kHz
config.suggested_latency = 0.01;  // 10 ms

// Balanced
config.frames_per_buffer = 512;   // ~32 ms @ 16kHz
config.suggested_latency = 0.0;   // Use device default

// High throughput (less sensitive to latency)
config.frames_per_buffer = 2048;  // ~128 ms @ 16kHz
config.suggested_latency = 0.1;   // 100 ms
```

### Sample Rate Selection

| Sample Rate | Use Case |
|-------------|----------|
| 8000 Hz | Telephony, basic voice |
| 16000 Hz | **Voice recognition (Whisper)** ⭐ |
| 44100 Hz | CD quality, music |
| 48000 Hz | Professional audio |

### CPU Usage

Callback execution time should be minimal:
- **Good**: < 50% of buffer duration
- **Acceptable**: < 80% of buffer duration
- **Bad**: > 80% (risk of buffer overruns)

Example: With 512 frames @ 16kHz = 32ms buffer duration
- Callback should complete in < 16ms (50%)
- If callback takes > 25ms (80%), you'll get dropouts

## Error Handling

```cpp
AudioCapture capture;
AudioConfig config;

if (!capture.initialize(config)) {
    // Initialization failed
    std::cerr << "Init error: " << capture.getLastError() << "\n";

    // Common errors:
    // - "No default input device found"
    // - "Failed to open stream: Invalid sample rate"
    return;
}

if (!capture.start(callback)) {
    std::cerr << "Start error: " << capture.getLastError() << "\n";

    // Common errors:
    // - "AudioCapture not initialized"
    // - "Stream is already active"
    return;
}

// Check if stream is still active
if (!capture.isActive()) {
    // Stream stopped (possibly due to callback returning false)
}
```

## Thread Safety

⚠️ **Important**: The callback runs in PortAudio's audio thread, NOT your main thread!

```cpp
// ✅ GOOD: Thread-safe operations
bool callback(const int16_t* data, size_t frames, void* user_data) {
    // Atomic operations
    counter.fetch_add(frames);

    // Lock-free queue
    queue.push(data, frames);

    // Write to pipe (usually okay)
    write(fd, data, frames * sizeof(int16_t));

    return true;
}

// ❌ BAD: Not thread-safe
bool callback(const int16_t* data, size_t frames, void* user_data) {
    // Don't do heavy computation
    processComplexFFT(data, frames);  // Too slow!

    // Don't allocate memory
    std::vector<int16_t> copy(data, data + frames);  // Allocation!

    // Don't use non-thread-safe ROS2 calls without protection
    publisher->publish(msg);  // May not be thread-safe!

    return true;
}

// ✅ BETTER: Offload heavy work
bool callback(const int16_t* data, size_t frames, void* user_data) {
    // Just copy to a lock-free queue
    audio_queue.push(data, frames);
    return true;
}

// Process in a separate thread:
void processingThread() {
    while (true) {
        auto chunk = audio_queue.pop();
        publisher->publish(chunk);  // Safe in this thread
    }
}
```

## Building

### With CMake

```cmake
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)

add_library(audio_capture src/audio_capture.cpp)
target_include_directories(audio_capture PUBLIC
    ${PORTAUDIO_INCLUDE_DIRS}
    include
)
target_link_libraries(audio_capture ${PORTAUDIO_LIBRARIES})

# Your application
add_executable(my_app src/my_app.cpp)
target_link_libraries(my_app audio_capture)
```

### Standalone Compilation

```bash
g++ -std=c++17 \
    -I/path/to/include \
    src/audio_capture.cpp \
    your_app.cpp \
    -lportaudio \
    -o your_app
```

## Debugging

### Enable Verbose Logging

```cpp
// In your callback:
static int call_count = 0;
if (++call_count % 100 == 0) {
    std::cout << "Callback #" << call_count
              << ", frames: " << frame_count << "\n";
}
```

### Check for Overflows

```cpp
// PortAudio will pass status flags to the callback
// (Currently not exposed, but you can modify portAudioCallback to log them)
if (status_flags & paInputOverflow) {
    std::cerr << "WARNING: Input overflow detected!\n";
}
```

### Test Audio Input

```bash
# Test that audio device works
arecord -d 5 -f S16_LE -r 16000 test.wav

# Play it back
aplay test.wav
```

## Troubleshooting

| Problem | Solution |
|---------|----------|
| No audio devices listed | Check `arecord -l`, ensure drivers installed |
| "Invalid sample rate" | Device doesn't support that rate, try 44100 or 48000 |
| Input overflows | Increase `frames_per_buffer` or reduce callback processing time |
| Choppy audio | Callback taking too long, offload work to separate thread |
| Permission denied | Add user to `audio` group: `sudo usermod -a -G audio $USER` |

## License

Apache-2.0 © 2025 Goske
