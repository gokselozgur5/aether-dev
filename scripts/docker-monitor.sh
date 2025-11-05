#!/bin/bash
# Monitor AetherOS log events in real-time

set -e

echo "📊 Monitoring AetherOS log events..."
echo "Press Ctrl+C to stop"
echo ""

docker exec -it aether_logger bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 topic echo /aether/log_event"
