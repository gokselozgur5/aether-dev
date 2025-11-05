#!/bin/bash
# Test AetherOS pipeline with sample commands

set -e

echo "🧪 Testing AetherOS pipeline..."
echo ""

# Test commands
commands=(
  "play some music"
  "open file manager"
  "send airdrop to MacBook"
  "set volume to 50"
  "stop playback"
)

for cmd in "${commands[@]}"; do
  echo "📤 Testing command: '$cmd'"
  
  docker exec -it aether_parser bash -c \
    "source /opt/ros/jazzy/setup.bash && \
     source /root/aether_ws/install/setup.bash && \
     ros2 topic pub /aether/voice/raw_command std_msgs/msg/String \
     \"data: '$cmd'\" --once" 2>/dev/null
  
  echo "   ✅ Published"
  sleep 1
done

echo ""
echo "✅ Test complete!"
echo ""
echo "Check logs:"
echo "  docker-compose logs aether_parser"
echo "  docker-compose logs aether_dispatcher"
echo "  tail -f log/aetheros_\$(date +%Y-%m-%d).log"
