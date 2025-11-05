#!/bin/bash
# Test Docker Audio Integration
# Validates PulseAudio connection from Docker container

set -e

echo "=== Docker Audio Integration Test ==="
echo ""

# Check if PulseAudio is running on host
echo "1. Checking host PulseAudio..."
if pgrep -x pulseaudio > /dev/null; then
    echo "   ✅ PulseAudio running on host"
    HOST_IP=$(ifconfig | grep "inet " | grep -v 127.0.0.1 | head -1 | awk '{print $2}')
    echo "   Host IP: $HOST_IP"
else
    echo "   ❌ PulseAudio not running on host"
    echo "   Start with: pulseaudio --exit-idle-time=-1 --load=module-native-protocol-tcp auth-anonymous=1"
    exit 1
fi

# Check if Docker is running
echo ""
echo "2. Checking Docker..."
if docker info &> /dev/null; then
    echo "   ✅ Docker is running"
else
    echo "   ❌ Docker is not running"
    exit 1
fi

# Build the voice container
echo ""
echo "3. Building voice container..."
docker-compose build aether_voice

# Test PulseAudio connection from container
echo ""
echo "4. Testing PulseAudio connection from container..."
docker-compose run --rm aether_voice bash -c "
    export PULSE_SERVER=tcp:host.docker.internal:4713
    echo 'Testing pactl info...'
    if pactl info; then
        echo ''
        echo '✅ PulseAudio connection successful'
        echo ''
        echo 'Available sources:'
        pactl list sources short
        echo ''
        echo 'Available sinks:'
        pactl list sinks short
        exit 0
    else
        echo '❌ PulseAudio connection failed'
        exit 1
    fi
"

if [ $? -eq 0 ]; then
    echo ""
    echo "=== Audio Integration Test PASSED ==="
    echo ""
    echo "Next steps:"
    echo "1. Start all services: docker-compose up -d"
    echo "2. Monitor voice output: docker-compose logs -f aether_voice"
    echo "3. Test transcription: speak into microphone"
else
    echo ""
    echo "=== Audio Integration Test FAILED ==="
    echo ""
    echo "Troubleshooting:"
    echo "1. Verify PulseAudio TCP module: pactl list modules short | grep tcp"
    echo "2. Check firewall: sudo lsof -i :4713"
    echo "3. Test from host: pactl -s tcp:$HOST_IP:4713 info"
fi
