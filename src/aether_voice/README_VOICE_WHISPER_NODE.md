# AetherVoiceInputNode - Production-Ready ROS 2 Voice Transcription Node

## Overview

`AetherVoiceInputNode` is a production-ready ROS 2 node that integrates the `WhisperBridge` class for real-time audio transcription. It captures audio from the system microphone, streams it to a Whisper-based Python subprocess, and publishes transcribed text to a ROS 2 topic.

## Features

- **WhisperBridge Integration**: Uses the robust WhisperBridge class for subprocess management
- **Real-time Audio Capture**: Captures audio using the AudioCapture library (PortAudio)
- **Timer-based Polling**: Polls for transcriptions every 500ms using ROS 2 timers
- **Health Monitoring**: Monitors subprocess health and auto-restarts on crash
- **Configurable Parameters**: Extensive ROS 2 parameter support
- **Production-Ready**: Comprehensive error handling and logging
- **Extensible Design**: Easy to extend for audio topic subscriptions

## Architecture

```
┌──────────────────────┐
│  Microphone Input    │
└──────────┬───────────┘
           │
           ▼
┌──────────────────────────────────────┐
│  AetherVoiceInputNode                │
│                                      │
│  ┌────────────────────────────────┐ │
│  │  AudioCapture (PortAudio)      │ │
│  │  - Captures PCM audio          │ │
│  │  - Calls callback on new data  │ │
│  └────────────┬───────────────────┘ │
│               │                      │
│               ▼                      │
│  ┌────────────────────────────────┐ │
│  │  WhisperBridge                 │ │
│  │  - Manages Python subprocess   │ │
│  │  - Streams audio to stdin      │ │
│  │  - Buffers stdout transcripts  │ │
│  └────────────┬───────────────────┘ │
│               │                      │
│               ▼                      │
│  ┌────────────────────────────────┐ │
│  │  Timer Callback (500ms)        │ │
│  │  - Polls for transcriptions    │ │
│  │  - Filters empty lines         │ │
│  └────────────┬───────────────────┘ │
│               │                      │
└───────────────┼──────────────────────┘
                │
                ▼
   ┌────────────────────────────┐
   │  /voice_text Topic         │
   │  (std_msgs::msg::String)   │
   └────────────────────────────┘
```

## Installation & Building

### Prerequisites

```bash
# Install ROS 2 dependencies
sudo apt install ros-humble-rclcpp ros-humble-std-msgs

# Install PortAudio
sudo apt install libportaudio2 portaudio19-dev

# Install Python dependencies for Whisper
pip install numpy openai-whisper torch
```

### Build

```bash
# Navigate to workspace
cd /path/to/aether_os

# Build the package
colcon build --packages-select aether_voice

# Source the workspace
source install/setup.bash
```

## Usage

### Basic Launch

```bash
# Launch with default parameters (base model, 16kHz, mono)
ros2 launch aether_os aether_voice_whisper.launch.py
```

### Custom Configuration

```bash
# Use a different Whisper model
ros2 launch aether_os aether_voice_whisper.launch.py whisper_model:=small

# Custom sample rate
ros2 launch aether_os aether_voice_whisper.launch.py sample_rate:=44100

# Custom topic
ros2 launch aether_os aether_voice_whisper.launch.py voice_topic:=/my_voice_topic

# Disable audio capture (useful for testing with simulated audio)
ros2 launch aether_os aether_voice_whisper.launch.py enable_audio_capture:=false
```

### Run Node Directly

```bash
# Run the node directly with default parameters
ros2 run aether_voice aether_voice_whisper_node

# Run with custom parameters
ros2 run aether_voice aether_voice_whisper_node \
  --ros-args \
  -p whisper_model:=tiny \
  -p sample_rate:=16000 \
  -p voice_topic:=/voice_text
```

## ROS 2 Parameters

### Audio Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `sample_rate` | int | `16000` | Audio sample rate in Hz |
| `channels` | int | `1` | Number of audio channels (1=mono, 2=stereo) |
| `frames_per_buffer` | int | `512` | Frames per audio buffer |

### Whisper Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `whisper_model` | string | `"base"` | Whisper model (tiny, base, small, medium, large) |
| `python_executable` | string | `"python3"` | Python interpreter path |
| `script_path` | string | `"aether_transcriber_bridge.py"` | Path to transcriber script |

### WhisperBridge Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `auto_restart` | bool | `true` | Enable automatic subprocess restart |
| `max_restart_attempts` | int | `3` | Max restart attempts before giving up |
| `restart_delay_ms` | int | `1000` | Delay between restart attempts (ms) |

### Node Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `voice_topic` | string | `"/voice_text"` | Topic to publish transcriptions |
| `enable_audio_capture` | bool | `true` | Enable microphone capture |

## ROS 2 Topics

### Published Topics

| Topic | Type | Rate | Description |
|-------|------|------|-------------|
| `/voice_text` | `std_msgs/msg/String` | Variable | Transcribed text from Whisper |

### Subscribed Topics

None (currently captures from microphone only)

*Note: The node is designed to be easily extended to subscribe to audio topics instead of capturing from the microphone.*

## Logging

The node provides comprehensive logging at different levels:

### INFO Level (Normal Operation)

```
[INFO] [aether_voice_input_node]: Initializing Aether Voice Input Node (WhisperBridge)
[INFO] [aether_voice_input_node]: Configuration: sample_rate=16000Hz, channels=1, model=base
[INFO] [aether_voice_input_node]: WhisperBridge started successfully (model: base)
[INFO] [aether_voice_input_node]: Audio capture started successfully
[INFO] [aether_voice_input_node]: Transcribed: "hello world"
[INFO] [aether_voice_input_node]: Statistics: 42 transcriptions published, 0 subprocess restarts
```

### WARN Level (Recoverable Issues)

```
[WARN] [aether_voice_input_node]: WhisperBridge not running - audio data dropped (100 callbacks)
[WARN] [aether_voice_input_node]: Running in transcription-only mode
```

### ERROR Level (Serious Issues)

```
[ERROR] [aether_voice_input_node]: Failed to write audio to WhisperBridge: Broken pipe
[ERROR] [aether_voice_input_node]: WhisperBridge subprocess is not running!
```

### FATAL Level (Critical Failures)

```
[FATAL] [aether_voice_input_node]: Max restart attempts (3) exceeded - subprocess will not auto-restart
[FATAL] [aether_voice_input_node]: Failed to initialize WhisperBridge
```

## Monitoring & Debugging

### Check Node Status

```bash
# List running nodes
ros2 node list

# Check node info
ros2 node info /aether_voice_input

# Monitor published topics
ros2 topic list
ros2 topic echo /voice_text
```

### View Logs

```bash
# Real-time logs
ros2 run aether_voice aether_voice_whisper_node

# With debug logging
ros2 run aether_voice aether_voice_whisper_node --ros-args --log-level debug
```

### Monitor Subprocess Health

The node automatically monitors subprocess health every 5 seconds and logs:
- Subprocess running status
- Restart count
- Recent stderr output from Python subprocess
- Max restarts exceeded warnings

## Error Handling

### Common Errors and Solutions

#### 1. "Failed to initialize WhisperBridge"

**Cause**: Python script not found or cannot be executed

**Solution**:
```bash
# Check script exists
ls install/aether_voice/lib/aether_voice/aether_transcriber_bridge.py

# Make it executable
chmod +x install/aether_voice/lib/aether_voice/aether_transcriber_bridge.py

# Verify Python dependencies
pip install openai-whisper numpy torch
```

#### 2. "Failed to initialize audio capture"

**Cause**: No microphone detected or PortAudio not installed

**Solution**:
```bash
# Install PortAudio
sudo apt install libportaudio2 portaudio19-dev

# List audio devices
pactl list sources

# Test audio capture
arecord -l
```

#### 3. "WhisperBridge subprocess is not running"

**Cause**: Python subprocess crashed

**Solution**:
- Check subprocess stderr logs (printed by health monitor)
- Verify Python dependencies are installed
- Try a smaller Whisper model (e.g., "tiny" instead of "base")
- Increase `max_restart_attempts` parameter

#### 4. "Max restart attempts exceeded"

**Cause**: Subprocess keeps crashing repeatedly

**Solution**:
- Check Python script manually: `python3 scripts/aether_transcriber_bridge.py`
- Verify Whisper model can be loaded: `python3 -c "import whisper; whisper.load_model('base')"`
- Check system resources (memory, CPU)
- Review subprocess stderr output for Python errors

## Performance Considerations

### Latency

- **Audio capture**: ~10-50ms (depends on buffer size)
- **Transcription**: 0.5-4s per chunk (depends on model and hardware)
- **Publishing**: <1ms
- **Total latency**: Primarily determined by Whisper model

### Resource Usage

| Model | RAM Usage | CPU Usage | GPU Usage | Latency (3s chunk) |
|-------|-----------|-----------|-----------|-------------------|
| tiny  | ~1 GB     | Moderate  | Low       | ~0.5-1s          |
| base  | ~1.5 GB   | High      | Medium    | ~1-2s            |
| small | ~2.5 GB   | Very High | High      | ~2-4s            |

**Recommendation**: Use `tiny` or `base` model for real-time applications

### Optimization Tips

1. **Use GPU acceleration**: Install PyTorch with CUDA
   ```bash
   pip install torch torchvision torchaudio --index-url https://download.pytorch.org/whl/cu118
   ```

2. **Reduce buffer size**: Lower `frames_per_buffer` for lower latency
   ```bash
   ros2 run aether_voice aether_voice_whisper_node --ros-args -p frames_per_buffer:=256
   ```

3. **Use smaller model**: `tiny` model is 10x faster than `large`
   ```bash
   ros2 launch aether_os aether_voice_whisper.launch.py whisper_model:=tiny
   ```

## Extending the Node

### Add Audio Topic Subscription

To subscribe to an audio topic instead of capturing from mic:

```cpp
// In AetherVoiceInputNode class

// Declare subscriber
audio_subscription_ = this->create_subscription<std_msgs::msg::Int16MultiArray>(
  "/audio_input",
  10,
  std::bind(&AetherVoiceInputNode::audioTopicCallback, this, std::placeholders::_1)
);

// Callback handler
void audioTopicCallback(const std_msgs::msg::Int16MultiArray::SharedPtr msg)
{
  if (whisper_bridge_ && whisper_bridge_->isRunning()) {
    std::vector<int16_t> audio_data(msg->data.begin(), msg->data.end());
    whisper_bridge_->writeAudio(audio_data);
  }
}
```

### Add Transcription Confidence Scores

Modify the Python script to return confidence along with text:

```python
# In aether_transcriber_bridge.py
result = model.transcribe(audio_float)
output = json.dumps({
  'text': result['text'],
  'confidence': result.get('avg_logprob', 0.0)
})
print(output, flush=True)
```

### Add Language Detection

Enable automatic language detection:

```python
# In aether_transcriber_bridge.py
result = model.transcribe(audio_float, language=None)  # Auto-detect
```

## Comparison: Old vs New Node

| Feature | Old Node | New Node (WhisperBridge) |
|---------|----------|--------------------------|
| Subprocess Management | Manual fork/exec | WhisperBridge class |
| Audio Capture | PortAudio threads | AudioCapture class |
| Transcription Polling | Dedicated thread | Timer callback (500ms) |
| Auto-restart | Manual | Built-in with limits |
| Error Handling | Basic | Comprehensive |
| Health Monitoring | None | Every 5s timer |
| Stderr Logging | Limited | Full buffer |
| Code Lines | ~500 | ~450 (cleaner) |
| Extensibility | Hard | Easy (modular) |

## Testing

```bash
# Build with tests
colcon build --packages-select aether_voice --cmake-args -DBUILD_TESTING=ON

# Run all tests
colcon test --packages-select aether_voice

# Run specific test
./build/aether_voice/test_spawn_bridge
```

## Troubleshooting

### No transcriptions appearing

1. Check microphone is working: `arecord -d 5 test.wav`
2. Verify node is running: `ros2 node list`
3. Check topic is publishing: `ros2 topic echo /voice_text`
4. Enable debug logging: `--ros-args --log-level debug`

### High latency

1. Use smaller Whisper model (tiny/base)
2. Enable GPU acceleration
3. Reduce chunk duration in Python script
4. Lower sample rate (if acceptable)

### Subprocess keeps crashing

1. Test Python script manually
2. Check Python dependencies versions
3. Verify system has enough RAM
4. Review stderr logs from health monitor

## License

Copyright 2025 Goske

Licensed under the Apache License, Version 2.0. See LICENSE file for details.

## See Also

- [README_WHISPER_BRIDGE.md](README_WHISPER_BRIDGE.md) - WhisperBridge documentation
- [README_AUDIO_CAPTURE.md](README_AUDIO_CAPTURE.md) - AudioCapture documentation
- [aether_voice_whisper.launch.py](../../launch/aether_voice_whisper.launch.py) - Launch file
