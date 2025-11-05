#!/bin/bash
# Voice Container Entrypoint
# Sets up audio and launches ROS2 voice node

set -e

echo "=== AetherOS Voice Container Starting ==="
echo ""

# Source ROS2 environment
source /opt/ros/jazzy/setup.bash
source /root/aether_ws/install/setup.bash

# Setup PulseAudio connection
echo "1. Configuring PulseAudio..."
export PULSE_SERVER="${PULSE_SERVER:-tcp:host.docker.internal:4713}"
export PULSE_COOKIE="${PULSE_COOKIE:-/tmp/pulse-cookie}"

# Copy cookie if available on host
if [ -f "/root/.config/pulse/cookie" ]; then
    cp /root/.config/pulse/cookie "$PULSE_COOKIE"
    chmod 600 "$PULSE_COOKIE"
    echo "   ✅ Cookie configured"
else
    echo "   ℹ️  Using anonymous auth"
fi

# Test PulseAudio connection
echo ""
echo "2. Testing audio connection..."
if pactl info &> /dev/null; then
    echo "   ✅ PulseAudio connected"
    echo "   Server: $(pactl info | grep 'Server String' | cut -d: -f2-)"
    echo "   Version: $(pactl info | grep 'Server Version' | cut -d: -f2-)"
    
    # List available devices
    echo ""
    echo "3. Available audio devices:"
    echo "   Sources (microphones):"
    pactl list sources short | sed 's/^/      /'
    
    # Get default source
    DEFAULT_SOURCE=$(pactl info | grep 'Default Source' | cut -d: -f2- | xargs)
    echo ""
    echo "   Default source: $DEFAULT_SOURCE"
else
    echo "   ⚠️  PulseAudio connection failed"
    echo "   Attempting to continue anyway..."
fi

# Launch ROS2 node
echo ""
echo "4. Launching ROS2 voice node..."
echo "   Node: aether_voice_whisper_node"
echo "   Topic: /voice_text"
echo ""

# Execute the command passed to the container
exec "$@"
