#!/bin/bash
# Aether Voice Conversation System - One-Command Startup
# Handles PulseAudio, Docker build, and service startup

set -e

echo "=== Starting Aether Voice Conversation System ==="
echo ""

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m' # No Color

# Step 1: Check and start PulseAudio
echo "1. Setting up PulseAudio..."

# Kill any existing instances
echo "   Stopping any existing PulseAudio instances..."
pulseaudio --kill 2>/dev/null || true
killall pulseaudio 2>/dev/null || true
sleep 2

# Set required environment variable for modules
export PULSE_MODULE_PATH=/opt/homebrew/lib/pulseaudio/modules

# Start PulseAudio daemon (simple start, load modules after)
echo "   Starting PulseAudio daemon..."
pulseaudio --daemonize --exit-idle-time=-1 --log-target=syslog
sleep 3

# Verify it's running
if pgrep -x pulseaudio > /dev/null; then
    echo -e "${GREEN}✅ PulseAudio started${NC}"
else
    echo -e "${RED}❌ Failed to start PulseAudio${NC}"
    echo "Try manually: pulseaudio --start"
    exit 1
fi

# Load TCP module
echo "   Loading TCP module..."
if pactl list modules short 2>/dev/null | grep -q "module-native-protocol-tcp"; then
    echo -e "${GREEN}✅ TCP module already loaded${NC}"
else
    pactl load-module module-native-protocol-tcp auth-anonymous=1 2>/dev/null || true
    sleep 1
    if pactl list modules short 2>/dev/null | grep -q "module-native-protocol-tcp"; then
        echo -e "${GREEN}✅ TCP module loaded${NC}"
    else
        echo -e "${YELLOW}⚠️  TCP module not loaded (will retry)${NC}"
    fi
fi

# Get local IP
LOCAL_IP=$(ifconfig | grep "inet " | grep -v 127.0.0.1 | head -1 | awk '{print $2}')
echo -e "${GREEN}✅ Audio server: tcp:${LOCAL_IP}:4713${NC}"

# List available audio sources
echo ""
echo "Available audio sources:"
pactl list sources short 2>/dev/null | head -5 || echo "  (Unable to list sources)"
echo ""

# Step 2: Check .env file
echo "2. Checking environment..."
if [ ! -f .env ]; then
    echo -e "${RED}❌ .env file not found${NC}"
    echo "Create .env with: OPENAI_API_KEY=your_key_here"
    exit 1
fi

if grep -q "OPENAI_API_KEY" .env; then
    echo -e "${GREEN}✅ OpenAI API key configured${NC}"
else
    echo -e "${RED}❌ OPENAI_API_KEY not in .env${NC}"
    exit 1
fi
echo ""

# Step 3: Build Docker images (if needed)
echo "3. Building Docker images..."
if docker images | grep -q "aether_os-aether_voice"; then
    echo -e "${YELLOW}Images exist - checking if rebuild needed...${NC}"
    read -p "Rebuild images? (y/N): " -n 1 -r
    echo
    if [[ $REPLY =~ ^[Yy]$ ]]; then
        docker-compose build
    fi
else
    echo -e "${YELLOW}Building images (first time - may take 5-10 minutes)...${NC}"
    docker-compose build
fi
echo ""

# Step 4: Stop any running containers
echo "4. Cleaning up old containers..."
docker-compose down 2>/dev/null || true
echo -e "${GREEN}✅ Cleanup complete${NC}"
echo ""

# Step 5: Start services
echo "5. Starting Aether services..."
echo ""
echo -e "${GREEN}Services starting:${NC}"
echo "  • aether_logger      - Centralized logging"
echo "  • aether_voice       - Voice input (Whisper)"
echo "  • aether_gpt_agent   - AI intelligence (GPT-4)"
echo "  • aether_tts         - Voice output (Google TTS)"
echo "  • aether_parser      - Command parser"
echo "  • aether_dispatcher  - Action routing"
echo ""
echo -e "${YELLOW}Starting containers...${NC}"
echo ""

# Start in foreground so you can see logs
docker-compose --env-file .env up

# If user Ctrl+C, clean up
cleanup() {
    echo ""
    echo "Stopping Aether..."
    docker-compose down
    echo "Stopping PulseAudio..."
    pulseaudio --kill 2>/dev/null || true
    exit 0
}

trap cleanup INT TERM
