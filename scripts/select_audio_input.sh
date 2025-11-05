#!/bin/bash
# Helper script to select and switch audio input devices for PulseAudio

echo "=== PulseAudio Audio Input Selector ==="
echo ""

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Check if PulseAudio is running
if ! pgrep -x pulseaudio > /dev/null; then
    echo "❌ PulseAudio is not running"
    echo "Start it first: ./start_aether.sh"
    exit 1
fi

echo -e "${GREEN}✅ PulseAudio is running${NC}"
echo ""

# Get current default source
CURRENT_DEFAULT=$(pactl info | grep "Default Source" | cut -d: -f2 | xargs)
echo -e "${BLUE}Current default source: ${CURRENT_DEFAULT}${NC}"
echo ""

# List all available sources with details
echo "Available audio input sources:"
echo ""

# Parse sources and create a menu
SOURCES=()
INDEX=1

while IFS= read -r line; do
    SOURCE_ID=$(echo "$line" | awk '{print $2}')
    SOURCE_NAME=$(echo "$line" | awk '{print $1}')
    
    # Get description
    DESCRIPTION=$(pactl list sources | grep -A 20 "Name: $SOURCE_NAME" | grep "Description:" | cut -d: -f2 | xargs)
    
    # Skip monitor sources (these are outputs, not inputs)
    if [[ "$DESCRIPTION" == *"Monitor of"* ]]; then
        continue
    fi
    
    # Mark current default
    if [[ "$SOURCE_NAME" == "$CURRENT_DEFAULT" ]]; then
        echo -e "  ${GREEN}[$INDEX] $DESCRIPTION (CURRENT)${NC}"
    else
        echo "  [$INDEX] $DESCRIPTION"
    fi
    
    SOURCES+=("$SOURCE_NAME")
    ((INDEX++))
done < <(pactl list sources short)

echo ""
echo "---"
echo ""
echo "Select audio source:"
echo "  Enter number (1-$((INDEX-1))) to switch"
echo "  Or press Enter to keep current"
echo ""
read -p "Choice: " CHOICE

if [[ -z "$CHOICE" ]]; then
    echo "No change made"
    exit 0
fi

# Validate input
if ! [[ "$CHOICE" =~ ^[0-9]+$ ]] || [ "$CHOICE" -lt 1 ] || [ "$CHOICE" -ge "$INDEX" ]; then
    echo "❌ Invalid choice"
    exit 1
fi

# Get selected source
SELECTED_SOURCE="${SOURCES[$((CHOICE-1))]}"

# Set as default
echo ""
echo "Setting default source to: $SELECTED_SOURCE"
pactl set-default-source "$SELECTED_SOURCE"

# Verify
sleep 1
NEW_DEFAULT=$(pactl info | grep "Default Source" | cut -d: -f2 | xargs)

if [[ "$NEW_DEFAULT" == "$SELECTED_SOURCE" ]]; then
    echo -e "${GREEN}✅ Successfully switched to: $SELECTED_SOURCE${NC}"
    echo ""
    echo "Restart Docker containers to use new source:"
    echo "  docker-compose restart aether_voice"
else
    echo -e "${YELLOW}⚠️  Default source is: $NEW_DEFAULT${NC}"
    echo "You may need to restart PulseAudio"
fi
echo ""
