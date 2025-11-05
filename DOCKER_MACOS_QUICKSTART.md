# Docker + macOS Audio Quick Start

**Goal**: Run AetherOS voice pipeline in Docker with macOS PulseAudio audio capture

## Prerequisites

✅ PulseAudio running on macOS (port 4713)  
✅ Docker Desktop installed  
✅ ROS2 workspace built locally

## Architecture

```
┌─────────────────────────────────────────────────┐
│ macOS Host (192.168.1.102)                      │
│                                                  │
│  Microphone → CoreAudio → PulseAudio :4713      │
│                              ↓ TCP               │
│  ┌───────────────────────────┴────────────────┐ │
│  │ Docker Container (aether_voice)            │ │
│  │                                             │ │
│  │  PulseAudio Client → PortAudio → Whisper   │ │
│  │         ↓                                   │ │
│  │  ROS2 /voice_text topic                    │ │
│  └─────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────┘
```

## Quick Start (5 minutes)

### 1. Verify Host Audio

```bash
# Check PulseAudio is running with TCP
./scripts/audio_check.sh

# Should show:
# ✅ PulseAudio running
# ✅ module-native-protocol-tcp loaded
```

### 2. Test Docker Audio Connection

```bash
# Run automated test
./scripts/test_docker_audio.sh

# This will:
# - Build the voice container
# - Test PulseAudio connection
# - List available audio devices
```

### 3. Start Voice Pipeline

```bash
# Start all services
docker-compose up -d

# Watch logs
docker-compose logs -f aether_voice
```

### 4. Monitor Transcriptions

```bash
# In another terminal
docker exec -it aether_voice bash -c "
  source /opt/ros/jazzy/setup.bash &&
  source /root/aether_ws/install/setup.bash &&
  ros2 topic echo /voice_text
"
```

### 5. Test the System

Speak into your Mac's microphone. You should see:
- Audio levels in voice container logs
- Whisper transcription processing
- Text output on `/voice_text` topic

## Configuration

### docker-compose.yml

Key settings for macOS audio:

```yaml
aether_voice:
  environment:
    - PULSE_SERVER=tcp:host.docker.internal:4713
    - PULSE_COOKIE=/tmp/pulse-cookie
  extra_hosts:
    - "host.docker.internal:host-gateway"
```

### Environment Variables

Inside container:
```bash
export PULSE_SERVER=tcp:host.docker.internal:4713
export PULSE_COOKIE=/tmp/pulse-cookie
```

## Troubleshooting

### Container can't connect to PulseAudio

```bash
# Test from container
docker-compose run --rm aether_voice bash
pactl -s tcp:host.docker.internal:4713 info

# If fails, check host:
pactl list modules short | grep tcp
# Should show: module-native-protocol-tcp
```

### No audio devices in container

```bash
# List sources from container
docker exec -it aether_voice pactl list sources short

# Compare with host
pactl list sources short

# Should see same devices
```

### Whisper subprocess fails

```bash
# Check Whisper installation
docker exec -it aether_voice python3 -c "import whisper; print(whisper.__version__)"

# Test Whisper manually
docker exec -it aether_voice bash
cd /tmp
parecord -d 5 test.wav
whisper test.wav --model base
```

### ROS2 topics not visible

```bash
# Check ROS_DOMAIN_ID matches
docker exec -it aether_voice env | grep ROS_DOMAIN_ID
# Should be: 42

# List nodes
docker exec -it aether_voice bash -c "
  source /opt/ros/jazzy/setup.bash &&
  source /root/aether_ws/install/setup.bash &&
  ros2 node list
"
```

## Commands Reference

### Container Management

```bash
# Build containers
docker-compose build

# Start all services
docker-compose up -d

# Stop all services
docker-compose down

# Restart voice service
docker-compose restart aether_voice

# View logs
docker-compose logs -f aether_voice

# Enter container shell
docker exec -it aether_voice bash
```

### Audio Testing

```bash
# Test PulseAudio from container
docker exec -it aether_voice pactl info

# List audio devices
docker exec -it aether_voice pactl list sources short

# Record test audio (5 seconds)
docker exec -it aether_voice parecord -d 5 /tmp/test.wav

# Play test audio
docker exec -it aether_voice paplay /tmp/test.wav
```

### ROS2 Monitoring

```bash
# List topics
docker exec -it aether_voice bash -c "
  source /opt/ros/jazzy/setup.bash &&
  source /root/aether_ws/install/setup.bash &&
  ros2 topic list
"

# Monitor voice output
docker exec -it aether_voice bash -c "
  source /opt/ros/jazzy/setup.bash &&
  source /root/aether_ws/install/setup.bash &&
  ros2 topic echo /voice_text
"

# Check node info
docker exec -it aether_voice bash -c "
  source /opt/ros/jazzy/setup.bash &&
  source /root/aether_ws/install/setup.bash &&
  ros2 node info /aether_voice_input_node
"
```

## Performance Notes

### Whisper Model Selection

| Model | Latency | Accuracy | Container RAM |
|-------|---------|----------|---------------|
| tiny  | ~1s     | Good     | 2GB           |
| base  | ~2s     | Better   | 2GB           |
| small | ~5s     | Great    | 4GB           |

Default: `base` (good balance)

Change in docker-compose.yml:
```yaml
command: >
  bash -c "... ros2 run aether_voice aether_voice_whisper_node
    --ros-args -p whisper_model:=tiny"
```

### Audio Latency

Network audio adds ~50-100ms latency. For lower latency:
- Use smaller Whisper model
- Reduce audio buffer size
- Run voice node on host instead of Docker

## Production Considerations

### Security

Current setup uses anonymous auth for development. For production:

1. **Disable anonymous auth**:
```bash
pulseaudio --exit-idle-time=-1 --load=module-native-protocol-tcp auth-ip-acl=127.0.0.1
```

2. **Use cookie authentication**:
```bash
# Copy cookie to container
docker cp ~/.config/pulse/cookie aether_voice:/tmp/pulse-cookie
```

3. **Use TLS** (advanced):
```bash
# Configure PulseAudio with SSL
module-native-protocol-tcp auth-cookie=/path/to/cookie use-ssl=true
```

### Resource Limits

Add to docker-compose.yml:
```yaml
aether_voice:
  deploy:
    resources:
      limits:
        cpus: '2.0'
        memory: 4G
      reservations:
        cpus: '1.0'
        memory: 2G
```

### Monitoring

```bash
# Watch resource usage
docker stats aether_voice

# Check audio buffer underruns
docker-compose logs aether_voice | grep -i "underrun\|overrun"
```

## Next Steps

1. ✅ Verify audio connection
2. ✅ Start voice pipeline
3. ⏳ Test with real speech
4. ⏳ Integrate with parser and dispatcher
5. ⏳ Add action handlers
6. ⏳ Deploy full system

## Files

- `docker-compose.yml` - Service orchestration
- `Dockerfile.voice` - Voice container image
- `scripts/voice_entrypoint.sh` - Container startup
- `scripts/test_docker_audio.sh` - Integration test
- `scripts/audio_check.sh` - Host audio diagnostics

## Support

Issues? Check:
1. `./scripts/audio_check.sh` - Host audio status
2. `./scripts/test_docker_audio.sh` - Docker integration
3. `docker-compose logs -f` - Container logs
4. `MACOS_AUDIO_SETUP.md` - Detailed audio setup

---

**Status**: Ready for testing  
**Managed by**: Kiro  
**System**: Aether  
**Lead**: Goske
