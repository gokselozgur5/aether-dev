# Aether Voice Input Node

Real-time voice transcription node using PortAudio + Whisper for AetherOS.

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│  aether_voice_input_node (C++ ROS2)                         │
│                                                              │
│  ┌──────────────┐         ┌─────────────────┐               │
│  │ Audio Thread │────────▶│ PortAudio Stream│               │
│  │              │         │  (Microphone)   │               │
│  └──────┬───────┘         └─────────────────┘               │
│         │                                                    │
│         │ PCM Audio (stdin pipe)                             │
│         ▼                                                    │
│  ┌──────────────────────────────────────┐                   │
│  │  Python Subprocess                   │                   │
│  │  aether_transcriber_bridge.py        │                   │
│  │  ┌────────────────────────────────┐  │                   │
│  │  │  Whisper Model (base/small)    │  │                   │
│  │  └────────────────────────────────┘  │                   │
│  └──────────┬───────────────────────────┘                   │
│             │ Transcribed Text (stdout pipe)                │
│             ▼                                                │
│  ┌────────────────────┐                                     │
│  │ Transcription      │                                     │
│  │ Thread             │                                     │
│  └──────────┬─────────┘                                     │
│             │                                                │
└─────────────┼────────────────────────────────────────────────┘
              │
              ▼
       /aether/voice_input (std_msgs/String)
```

## Features

✅ **Non-Blocking I/O**: Uses `poll()` and `fcntl()` for async pipe operations
✅ **Robust Error Handling**: EPIPE detection, consecutive error tracking, graceful degradation
✅ **Resource Management**: RAII pattern, graceful shutdown with SIGTERM → SIGKILL fallback
✅ **Production Ready**: Throttled logging, partial write handling, exception safety
✅ **Configurable**: All parameters exposed via ROS2 parameters

## Installation

### Prerequisites

```bash
# Install PortAudio
sudo apt-get install portaudio19-dev

# Install Python dependencies
pip3 install openai-whisper numpy
```

### Build

```bash
cd ~/aether_ws
colcon build --packages-select aether_voice
source install/setup.bash
```

## Usage

### Basic Launch

```bash
ros2 run aether_voice aether_voice_input_node
```

### With Custom Parameters

```bash
ros2 run aether_voice aether_voice_input_node \
  --ros-args \
  -p sample_rate:=16000 \
  -p channels:=1 \
  -p chunk_duration:=3.0 \
  -p whisper_model:=base
```

### Launch File Example

```xml
<launch>
  <node pkg="aether_voice" exec="aether_voice_input_node" name="voice_input">
    <param name="sample_rate" value="16000"/>
    <param name="channels" value="1"/>
    <param name="chunk_duration" value="3.0"/>
    <param name="whisper_model" value="base"/>
    <param name="python_script_path" value="/path/to/aether_transcriber_bridge.py"/>
  </node>
</launch>
```

## Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `sample_rate` | int | 16000 | Audio sample rate (Hz) |
| `channels` | int | 1 | Number of audio channels (1=mono, 2=stereo) |
| `chunk_duration` | double | 3.0 | Audio chunk duration (seconds) |
| `whisper_model` | string | "base" | Whisper model (tiny/base/small/medium/large) |
| `python_script_path` | string | (auto) | Path to transcriber bridge script |
| `audio_buffer_frames` | int | 0 | Buffer size (0=auto-calculate) |

## Topics

### Published

- `/aether/voice_input` (`std_msgs/String`)
  - Transcribed text from microphone input
  - Published whenever Whisper completes transcription of an audio chunk

## Performance Tuning

### Low Latency

```bash
# Smaller chunks = faster response, higher CPU usage
-p chunk_duration:=1.5
-p whisper_model:=tiny
```

### High Accuracy

```bash
# Larger chunks = better context, slower response
-p chunk_duration:=5.0
-p whisper_model:=small
```

### CPU-Constrained

```bash
# Minimal model for embedded systems
-p whisper_model:=tiny
-p chunk_duration:=2.0
```

## Error Handling

### Common Issues

**1. No audio input device**
```
[ERROR] No default input device found
```
**Solution**: Check `arecord -l` or configure default device in ALSA

**2. Whisper model download slow**
```
Downloading model from OpenAI...
```
**Solution**: Pre-download model: `python3 -c "import whisper; whisper.load_model('base')"`

**3. Pipe broken (EPIPE)**
```
[ERROR] Transcriber process pipe broken (EPIPE)
```
**Solution**: Python script crashed - check logs with `journalctl -f`

**4. Input overflow**
```
[WARN] Input overflow detected (audio buffer overrun)
```
**Solution**: Increase `audio_buffer_frames` or reduce system load

## Diagnostics

### Test Audio Input

```bash
# List audio devices
ros2 run aether_voice aether_voice_input_node --ros-args -p sample_rate:=16000

# Monitor transcriptions
ros2 topic echo /aether/voice_input
```

### Check Process Health

```bash
# View node logs
ros2 run aether_voice aether_voice_input_node --ros-args --log-level debug

# Check Python subprocess
ps aux | grep aether_transcriber_bridge
```

## Development

### Run Unit Tests

```bash
colcon test --packages-select aether_voice
colcon test-result --verbose
```

### Debug Mode

```bash
# Enable verbose logging
ros2 run aether_voice aether_voice_input_node \
  --ros-args --log-level debug
```

## Architecture Details

### Thread Safety

- **Audio Thread**: Blocks on `Pa_ReadStream()`, writes to pipe (blocking with backpressure handling)
- **Transcription Thread**: Uses `poll()` for non-blocking reads, publishes to ROS2 topic
- **Main Thread**: Handles ROS2 spin and signal handling

### IPC Mechanism

- **stdin pipe**: C++ → Python (raw PCM audio)
- **stdout pipe**: Python → C++ (UTF-8 text lines)
- **Non-blocking**: `fcntl(fd, F_SETFL, O_NONBLOCK)`

### Resource Lifecycle

```
Constructor:
  ├─ Initialize PortAudio
  ├─ Fork & exec Python subprocess
  ├─ Set pipes to non-blocking
  └─ Start audio + transcription threads

Destructor:
  ├─ Set running_ = false
  ├─ Join threads
  ├─ SIGTERM → wait 5s → SIGKILL
  └─ Cleanup PortAudio
```

## License

Apache-2.0 © 2025 Goske

## See Also

- [Whisper Documentation](https://github.com/openai/whisper)
- [PortAudio API Reference](http://portaudio.com/docs/v19-doxydocs/)
- [ROS2 Humble Documentation](https://docs.ros.org/en/humble/)
