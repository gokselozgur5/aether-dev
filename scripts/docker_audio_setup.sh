#!/bin/bash
# Docker Audio Setup for macOS PulseAudio Integration
# Prepares container environment for TCP audio connection

set -e

echo "=== Docker Audio Setup ==="
echo ""

# Configuration
PULSE_SERVER="${PULSE_SERVER:-tcp:host.docker.internal:4713}"
PULSE_COOKIE="${PULSE_COOKIE:-/tmp/pulse-cookie}"
HOST_COOKIE="$HOME/.config/pulse/cookie"

# Function to test PulseAudio connection
test_pulse_connection() {
    echo "Testing PulseAudio connection..."
    if pactl -s "$PULSE_SERVER" info &> /dev/null; then
        echo "✅ PulseAudio connection successful"
        pactl -s "$PULSE_SERVER" info | grep -E "(Server String|Server Version|Default Sink|Default Source)"
        return 0
    else
        echo "❌ PulseAudio connection failed"
        return 1
    fi
}

# Function to copy pulse cookie
setup_pulse_cookie() {
    if [ -f "$HOST_COOKIE" ]; then
        echo "Copying PulseAudio cookie..."
        cp "$HOST_COOKIE" "$PULSE_COOKIE"
        chmod 600 "$PULSE_COOKIE"
        echo "✅ Cookie copied to $PULSE_COOKIE"
    else
        echo "⚠️  No host cookie found at $HOST_COOKIE"
        echo "   Anonymous auth should work for development"
    fi
}

# Function to list audio devices
list_audio_devices() {
    echo ""
    echo "Available Audio Devices:"
    echo "Sinks (output):"
    pactl -s "$PULSE_SERVER" list sinks short 2>/dev/null | sed 's/^/  /' || echo "  (none)"
    echo "Sources (input):"
    pactl -s "$PULSE_SERVER" list sources short 2>/dev/null | sed 's/^/  /' || echo "  (none)"
}

# Main setup
echo "1. Environment Configuration"
echo "   PULSE_SERVER=$PULSE_SERVER"
echo "   PULSE_COOKIE=$PULSE_COOKIE"
echo ""

echo "2. Cookie Setup"
setup_pulse_cookie
echo ""

echo "3. Connection Test"
if test_pulse_connection; then
    list_audio_devices
    echo ""
    echo "✅ Audio setup complete - ready for ROS2 voice nodes"
    exit 0
else
    echo ""
    echo "❌ Audio setup failed"
    echo ""
    echo "Troubleshooting:"
    echo "1. Ensure PulseAudio is running on host:"
    echo "   pulseaudio --exit-idle-time=-1 --load=module-native-protocol-tcp auth-anonymous=1"
    echo ""
    echo "2. Check host IP is accessible:"
    echo "   ping host.docker.internal"
    echo ""
    echo "3. Verify TCP port 4713 is open:"
    echo "   nc -zv host.docker.internal 4713"
    echo ""
    echo "4. Check host firewall settings"
    exit 1
fi
