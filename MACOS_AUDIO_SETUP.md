# macOS Audio & ROS2 Integration Setup

**Status**: ✅ PulseAudio configured and running  
**Date**: 2025-10-10  
**System**: macOS (darwin) with Homebrew

## Current Status

### PulseAudio - ✅ OPERATIONAL
- **Version**: 17.0
- **Installation**: Homebrew (`/opt/homebrew/Cellar/pulseaudio/17.0`)
- **Status**: Running with TCP support
- **Process**: `pulseaudio --exit-idle-time=-1 --load=module-native-protocol-tcp auth-anonymous=1 --verbose`

### Modules - ✅ ALL PRESENT
Located at: `/opt/homebrew/Cellar/pulseaudio/17.0/lib/pulseaudio/modules/`

**CoreAudio Modules** (macOS native):
- ✅ `module-coreaudio-detect.dylib` - Auto-detects CoreAudio devices
- ✅ `module-coreaudio-device.dylib` - CoreAudio device interface

**Network Modules**:
- ✅ `module-native-protocol-tcp.dylib` - TCP network protocol
- ✅ `module-native-protocol-unix.dylib` - Unix socket protocol
- ✅ `module-native-protocol-fd.dylib` - File descriptor protocol

### Active Configuration
**Loaded Modules**:
```
5  - module-coreaudio-detect
6  - module-coreaudio-device (object_id=94)
7  - module-coreaudio-device (object_id=89)
8  - module-coreaudio-device (object_id=82)
9  - module-coreaudio-device (object_id=49)
19 - module-native-protocol-tcp (auth-anonymous=1)
```

**Audio Devices**:
- Sinks (output): 2 devices @ 44.1kHz and 48kHz
- Sources (input): 5 devices @ 44.1kHz and 48kHz
- Default format: float32le stereo

**Network Access**:
- Local IP: `192.168.1.102`
- TCP Port: `4713` (default)
- Auth: Anonymous (enabled for testing)

### ROS2 Status
- **Workspace**: ✅ Built (`install/setup.bash` exists)
- **ROS2 CLI**: ⚠️ Not in PATH (needs sourcing)
- **RMW Implementation**: Not set (defaults to FastDDS)
- **CycloneDDS**: Not installed

## Setup Tasks

### 1. Environment Configuration

Add to `~/.zshrc`:
```bash
# PulseAudio
export PULSE_MODULE_PATH=/opt/homebrew/lib/pulseaudio/modules
export PULSE_SERVER=tcp:192.168.1.102:4713

# ROS2 Workspace
source ~/path/to/aether_os/install/setup.bash

# Optional: Use CycloneDDS for better macOS performance
export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp
```

### 2. Install CycloneDDS (Recommended)

CycloneDDS provides better performance on macOS compared to FastDDS:

```bash
# Install via Homebrew (if available)
brew install cyclonedds

# Or build from source in ROS2 workspace
cd ~/aether_os/src
git clone https://github.com/ros2/rmw_cyclonedds.git -b jazzy
cd ..
colcon build --packages-select rmw_cyclonedds_cpp
```

### 3. Auto-start PulseAudio (Optional)

Create launchd service at `~/Library/LaunchAgents/org.pulseaudio.plist`:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key>
    <string>org.pulseaudio</string>
    <key>ProgramArguments</key>
    <array>
        <string>/opt/homebrew/bin/pulseaudio</string>
        <string>--exit-idle-time=-1</string>
        <string>--load=module-native-protocol-tcp</string>
        <string>auth-anonymous=1</string>
    </array>
    <key>RunAtLoad</key>
    <true/>
    <key>KeepAlive</key>
    <true/>
</dict>
</plist>
```

Load the service:
```bash
launchctl load ~/Library/LaunchAgents/org.pulseaudio.plist
```

Or use Homebrew services:
```bash
brew services start pulseaudio
```

### 4. Docker Integration

For ROS2 nodes running in Docker containers:

**docker-compose.yml**:
```yaml
environment:
  - PULSE_SERVER=tcp:host.docker.internal:4713
  - PULSE_COOKIE=/tmp/pulse-cookie
```

**Copy pulse cookie to container**:
```bash
docker cp ~/.config/pulse/cookie container_name:/tmp/pulse-cookie
```

## Testing

### Test PulseAudio
```bash
# Check server info
pactl info

# List audio devices
pactl list sinks short
pactl list sources short

# Test playback
paplay /System/Library/Sounds/Ping.aiff

# Test recording (5 seconds)
parecord --channels=1 --rate=16000 test.wav
```

### Test ROS2 Audio Integration
```bash
# Source workspace
source install/setup.bash

# Launch voice system
ros2 launch aether_os aether_voice_whisper.launch.py

# Monitor voice output
ros2 topic echo /voice_text
```

### Test Network Audio (from Docker/remote)
```bash
# Set server
export PULSE_SERVER=tcp:192.168.1.102:4713

# Test connection
pactl info

# Play audio remotely
paplay test.wav
```

## Troubleshooting

### PulseAudio not starting
```bash
# Kill existing instances
killall pulseaudio

# Start with verbose logging
pulseaudio --exit-idle-time=-1 --verbose --log-level=debug

# Check logs
tail -f ~/.config/pulse/*.log
```

### Module not found
```bash
# Verify module path
ls /opt/homebrew/lib/pulseaudio/modules/

# Set environment variable
export PULSE_MODULE_PATH=/opt/homebrew/lib/pulseaudio/modules
```

### ROS2 audio issues
```bash
# Check RMW implementation
echo $RMW_IMPLEMENTATION

# Try CycloneDDS if FastDDS has issues
export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp

# Check ROS2 diagnostics
ros2 doctor
```

### Network audio latency
Edit `/opt/homebrew/etc/pulse/daemon.conf`:
```
default-fragments = 4
default-fragment-size-msec = 5
```

## Architecture Notes

### Local Development (macOS)
```
Microphone → CoreAudio → PulseAudio → aether_voice → ROS2 topics
```

### Docker Development
```
Microphone → CoreAudio → PulseAudio (macOS) 
                ↓ TCP (port 4713)
         PulseAudio client (Docker) → aether_voice → ROS2 topics
```

### Hybrid Setup
- **macOS**: Development, testing, audio capture
- **Docker**: Whisper processing, GPT integration, action dispatch
- **Network**: PulseAudio TCP bridge between environments

## Next Steps

1. ✅ PulseAudio modules verified
2. ✅ TCP network protocol enabled
3. ⏳ Install CycloneDDS for ROS2
4. ⏳ Configure environment variables
5. ⏳ Test audio capture with aether_voice
6. ⏳ Verify Docker audio bridge
7. ⏳ Set up launchd auto-start (optional)

## References

- PulseAudio: https://www.freedesktop.org/wiki/Software/PulseAudio/
- ROS2 Jazzy: https://docs.ros.org/en/jazzy/
- CycloneDDS: https://github.com/eclipse-cyclonedds/cyclonedds
- macOS CoreAudio: https://developer.apple.com/documentation/coreaudio
