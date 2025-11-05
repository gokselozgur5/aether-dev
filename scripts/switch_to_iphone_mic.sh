#!/bin/bash
# Quick switch to iPhone microphone

echo "Switching to iPhone Microphone..."

# Find iPhone mic (contains "iPhone" in description)
IPHONE_MIC=$(pactl list sources short | grep -v monitor | awk '{print $2}' | while read source; do
    DESC=$(pactl list sources | grep -A 10 "Name: $source" | grep "Description:" | grep -i "iphone")
    if [ ! -z "$DESC" ]; then
        echo "$source"
        break
    fi
done)

if [ -z "$IPHONE_MIC" ]; then
    echo "❌ iPhone microphone not found"
    echo "Make sure iPhone is connected and Continuity is enabled"
    echo ""
    echo "Available sources:"
    pactl list sources short
    exit 1
fi

pactl set-default-source "$IPHONE_MIC"
echo "✅ Switched to: $IPHONE_MIC"
echo ""
echo "Restart voice container:"
echo "  docker-compose restart aether_voice"
