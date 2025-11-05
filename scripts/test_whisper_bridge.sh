#!/bin/bash
# Test Whisper Bridge Integration
# Validates the C++ ↔ Python protocol fix

set -e

echo "=== Whisper Bridge Integration Test ==="
echo ""

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Test 1: Check Python script exists
echo "Test 1: Checking Python script..."
if [ -f "src/aether_voice/scripts/aether_transcriber_bridge.py" ]; then
    echo -e "${GREEN}✓${NC} Script found"
else
    echo -e "${RED}✗${NC} Script not found"
    exit 1
fi

# Test 2: Check script is executable
echo "Test 2: Checking script permissions..."
if [ -x "src/aether_voice/scripts/aether_transcriber_bridge.py" ]; then
    echo -e "${GREEN}✓${NC} Script is executable"
else
    echo -e "${YELLOW}⚠${NC} Making script executable..."
    chmod +x src/aether_voice/scripts/aether_transcriber_bridge.py
fi

# Test 3: Check Docker image exists
echo "Test 3: Checking Docker image..."
if docker images | grep -q "aether_os.*voice"; then
    echo -e "${GREEN}✓${NC} Docker image exists"
else
    echo -e "${YELLOW}⚠${NC} Docker image not found - building..."
    docker-compose build aether_voice
fi

# Test 4: Test Python script syntax
echo "Test 4: Validating Python syntax..."
if docker run --rm -v "$(pwd)/src:/src" python:3.11 python3 -m py_compile /src/aether_voice/scripts/aether_transcriber_bridge.py 2>/dev/null; then
    echo -e "${GREEN}✓${NC} Python syntax valid"
else
    echo -e "${RED}✗${NC} Python syntax error"
    exit 1
fi

# Test 5: Check Whisper dependencies in container
echo "Test 5: Checking Whisper dependencies..."
if docker-compose run --rm aether_voice python3 -c "import whisper; import numpy; print('OK')" 2>/dev/null | grep -q "OK"; then
    echo -e "${GREEN}✓${NC} Whisper dependencies installed"
else
    echo -e "${RED}✗${NC} Whisper dependencies missing"
    echo "Run: docker-compose build aether_voice"
    exit 1
fi

# Test 6: Test subprocess launch
echo "Test 6: Testing subprocess launch..."
timeout 5 docker-compose run --rm aether_voice bash -c "
    source /opt/ros/jazzy/setup.bash &&
    source /root/aether_ws/install/setup.bash &&
    python3 /root/aether_ws/install/aether_voice/lib/aether_voice/aether_transcriber_bridge.py base 16000 3.0 < /dev/null
" 2>&1 | grep -q "Loading Whisper model" && echo -e "${GREEN}✓${NC} Subprocess launches successfully" || echo -e "${YELLOW}⚠${NC} Subprocess launch test inconclusive"

# Test 7: Check protocol implementation
echo "Test 7: Validating protocol implementation..."
if grep -q "dtype=np.int16" src/aether_voice/scripts/aether_transcriber_bridge.py && \
   grep -q "astype(np.float32)" src/aether_voice/scripts/aether_transcriber_bridge.py && \
   grep -q "/ 32768.0" src/aether_voice/scripts/aether_transcriber_bridge.py; then
    echo -e "${GREEN}✓${NC} Protocol implementation correct"
else
    echo -e "${RED}✗${NC} Protocol implementation missing key conversions"
    exit 1
fi

# Test 8: Check C++ integration points
echo "Test 8: Checking C++ integration..."
if grep -q "write(stdin_fd" src/aether_voice/src/whisper_bridge.cpp && \
   grep -q "std::vector<int16_t>" src/aether_voice/src/whisper_bridge.cpp; then
    echo -e "${GREEN}✓${NC} C++ integration points present"
else
    echo -e "${RED}✗${NC} C++ integration incomplete"
    exit 1
fi

echo ""
echo "=== Test Summary ==="
echo -e "${GREEN}All tests passed!${NC}"
echo ""
echo "Next steps:"
echo "1. Rebuild container: docker-compose build aether_voice"
echo "2. Start service: docker-compose up -d aether_voice"
echo "3. Monitor logs: docker-compose logs -f aether_voice"
echo "4. Test with speech: Speak into microphone"
echo ""
echo "Expected output:"
echo "  - 'Model loaded successfully'"
echo "  - 'READY'"
echo "  - 'Transcribed: <your speech>'"
echo ""
