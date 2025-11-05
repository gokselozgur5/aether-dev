#!/bin/bash
# Enter a service container shell

SERVICE=${1:-aether_voice}

echo "🐚 Entering $SERVICE container..."
echo ""

docker exec -it $SERVICE bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   bash"
