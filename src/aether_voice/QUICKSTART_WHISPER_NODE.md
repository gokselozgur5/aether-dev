# Quick Start Guide - AetherVoiceInputNode

## 1. Build the Package

```bash
cd /path/to/aether_os

# Build
colcon build --packages-select aether_voice

# Source
source install/setup.bash
```

## 2. Install Python Dependencies

```bash
# Install Whisper and dependencies
pip install numpy openai-whisper torch

# Optional: GPU acceleration (NVIDIA CUDA)
pip install torch torchvision torchaudio --index-url https://download.pytorch.org/whl/cu118
```

## 3. Launch the Node

```bash
# Default configuration (base model, 16kHz)
ros2 launch aether_os aether_voice_whisper.launch.py

# Recommended for testing: Use tiny model (faster)
ros2 launch aether_os aether_voice_whisper.launch.py whisper_model:=tiny
```

## 4. Test Transcription

```bash
# In another terminal, echo the topic
ros2 topic echo /voice_text

# Speak into your microphone
# You should see transcriptions appear like:
# data: "hello world"
```

## 5. Monitor Node Health

```bash
# Check node is running
ros2 node list | grep aether_voice

# View node info
ros2 node info /aether_voice_input

# Monitor logs
ros2 run aether_voice aether_voice_whisper_node
```

## Common Issues

### No transcriptions appearing?

1. **Check microphone**: `arecord -l`
2. **Test Python script**:
   ```bash
   python3 install/aether_voice/lib/aether_voice/aether_transcriber_bridge.py
   ```
3. **View logs**: Add `--ros-args --log-level debug`

### Subprocess keeps crashing?

1. **Use smaller model**: `whisper_model:=tiny`
2. **Check Python deps**: `pip list | grep whisper`
3. **Check system RAM**: Whisper base model needs ~1.5GB

### High latency?

1. **Use tiny model**: Fastest, lowest latency
2. **Enable GPU**: Install CUDA + GPU PyTorch
3. **Lower sample rate**: `sample_rate:=8000`

## Next Steps

- Read [README_VOICE_WHISPER_NODE.md](README_VOICE_WHISPER_NODE.md) for full documentation
- Read [README_WHISPER_BRIDGE.md](README_WHISPER_BRIDGE.md) for WhisperBridge API
- Customize parameters in launch file
- Extend node to subscribe to audio topics

## Example Launch Configurations

```bash
# Fast & responsive (recommended for development)
ros2 launch aether_os aether_voice_whisper.launch.py \
  whisper_model:=tiny \
  sample_rate:=16000

# High accuracy (slower, needs more resources)
ros2 launch aether_os aether_voice_whisper.launch.py \
  whisper_model:=small \
  sample_rate:=16000

# Custom topic
ros2 launch aether_os aether_voice_whisper.launch.py \
  voice_topic:=/my_custom_voice_topic

# Testing mode (no audio capture)
ros2 launch aether_os aether_voice_whisper.launch.py \
  enable_audio_capture:=false
```

## Whisper Model Comparison

| Model | Size | Speed | Accuracy | RAM  | Recommended Use |
|-------|------|-------|----------|------|----------------|
| tiny  | 39M  | ⚡⚡⚡  | ⭐⭐    | ~1GB | Development, testing |
| base  | 74M  | ⚡⚡   | ⭐⭐⭐  | ~1.5GB | Production (default) |
| small | 244M | ⚡    | ⭐⭐⭐⭐ | ~2.5GB | High accuracy needed |

## Architecture Overview

```
Microphone → AudioCapture → WhisperBridge → Python/Whisper → /voice_text
              (PortAudio)    (Subprocess)     (ML Model)       (ROS Topic)
```

## Support

- Issues: Check [README_VOICE_WHISPER_NODE.md](README_VOICE_WHISPER_NODE.md)
- Tests: Run `colcon test --packages-select aether_voice`
- Logs: Enable with `--ros-args --log-level debug`
