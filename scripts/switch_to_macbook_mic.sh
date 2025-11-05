#!/bin/bash
# Quick switch to MacBook Pro built-in microphone

echo "Switching to MacBook Pro Microphone..."

# Find MacBook mic (contains "MacBook" in description)
MACBOOK_MIC=$(pactl list sources short | grep -v monitor | awk '{print $2}' | while read source; do
    DESC=$(pactl list sources | grep -A 10 "Name: $source" | grep "Description:" | grep -i "macbook")
    if [ ! -z "$DESC" ]; then
        echo "$source"
        break
    fi
done)

if [ -z "$MACBOOK_MIC" ]; then
    echo "❌ MacBook microphone not found"
    echo "Available sources:"
    pactl list sources short
    exit 1
fi

pactl set-default-source "$MACBOOK_MIC"
echo "✅ Switched to: $MACBOOK_MIC"
echo ""
echo "Restart voice container:"
echo "  docker-compose restart aether_voice"
