#!/bin/bash
# AetherOS Audio System Check
# Quick diagnostic script for macOS PulseAudio setup

set -e

echo "=== AetherOS Audio System Check ==="
echo ""

# Check PulseAudio installation
echo "1. PulseAudio Installation"
if command -v pulseaudio &> /dev/null; then
    echo "   ✅ PulseAudio installed: $(pulseaudio --version)"
else
    echo "   ❌ PulseAudio not found"
    exit 1
fi

# Check if PulseAudio is running
echo ""
echo "2. PulseAudio Status"
if pgrep -x pulseaudio > /dev/null; then
    echo "   ✅ PulseAudio is running"
    ps aux | grep pulseaudio | grep -v grep | head -1
else
    echo "   ⚠️  PulseAudio is not running"
    echo "   Start with: pulseaudio --exit-idle-time=-1 --load=module-native-protocol-tcp auth-anonymous=1"
fi

# Check modules
echo ""
echo "3. Module Path"
MODULE_PATH="/opt/homebrew/lib/pulseaudio/modules"
if [ -d "$MODULE_PATH" ]; then
    echo "   ✅ Module path exists: $MODULE_PATH"
    echo "   CoreAudio modules:"
    ls -1 "$MODULE_PATH" | grep coreaudio | sed 's/^/      - /'
    echo "   Network modules:"
    ls -1 "$MODULE_PATH" | grep native-protocol | sed 's/^/      - /'
else
    echo "   ❌ Module path not found: $MODULE_PATH"
fi

# Check loaded modules
echo ""
echo "4. Loaded Modules"
if pactl list modules short &> /dev/null; then
    echo "   CoreAudio:"
    pactl list modules short | grep coreaudio | sed 's/^/      /'
    echo "   Network:"
    pactl list modules short | grep native-protocol | sed 's/^/      /'
else
    echo "   ⚠️  Cannot query modules (PulseAudio not running?)"
fi

# Check audio devices
echo ""
echo "5. Audio Devices"
if pactl list sinks short &> /dev/null; then
    echo "   Sinks (output):"
    pactl list sinks short | sed 's/^/      /'
    echo "   Sources (input):"
    pactl list sources short | sed 's/^/      /'
else
    echo "   ⚠️  Cannot query devices"
fi

# Check network configuration
echo ""
echo "6. Network Configuration"
LOCAL_IP=$(ifconfig | grep "inet " | grep -v 127.0.0.1 | head -1 | awk '{print $2}')
echo "   Local IP: $LOCAL_IP"
echo "   PulseAudio TCP: tcp:$LOCAL_IP:4713"
echo "   Set with: export PULSE_SERVER=tcp:$LOCAL_IP:4713"

# Check environment variables
echo ""
echo "7. Environment Variables"
if [ -n "$PULSE_MODULE_PATH" ]; then
    echo "   ✅ PULSE_MODULE_PATH=$PULSE_MODULE_PATH"
else
    echo "   ⚠️  PULSE_MODULE_PATH not set"
    echo "      Set with: export PULSE_MODULE_PATH=/opt/homebrew/lib/pulseaudio/modules"
fi

if [ -n "$PULSE_SERVER" ]; then
    echo "   ✅ PULSE_SERVER=$PULSE_SERVER"
else
    echo "   ⚠️  PULSE_SERVER not set (using default)"
fi

if [ -n "$RMW_IMPLEMENTATION" ]; then
    echo "   ✅ RMW_IMPLEMENTATION=$RMW_IMPLEMENTATION"
else
    echo "   ℹ️  RMW_IMPLEMENTATION not set (using FastDDS default)"
    echo "      Recommend: export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp"
fi

# Check ROS2
echo ""
echo "8. ROS2 Status"
if [ -f "install/setup.bash" ]; then
    echo "   ✅ ROS2 workspace built"
    if command -v ros2 &> /dev/null; then
        echo "   ✅ ROS2 CLI available"
    else
        echo "   ⚠️  ROS2 CLI not in PATH"
        echo "      Source with: source install/setup.bash"
    fi
else
    echo "   ❌ ROS2 workspace not built"
    echo "      Build with: colcon build"
fi

echo ""
echo "=== Check Complete ==="
echo ""
echo "For detailed setup: see MACOS_AUDIO_SETUP.md"
