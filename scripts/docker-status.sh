#!/bin/bash
# Check AetherOS service status

set -e

echo "📊 AetherOS Service Status"
echo "=========================="
echo ""

# Service status
echo "🔹 Container Status:"
docker-compose ps

echo ""
echo "🔹 Resource Usage:"
docker stats --no-stream --format "table {{.Name}}\t{{.CPUPerc}}\t{{.MemUsage}}\t{{.NetIO}}"

echo ""
echo "🔹 ROS 2 Nodes:"
docker exec -it aether_logger bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 node list" 2>/dev/null || echo "  (Services may still be starting...)"

echo ""
echo "🔹 Active Topics:"
docker exec -it aether_logger bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 topic list" 2>/dev/null || echo "  (Services may still be starting...)"

echo ""
echo "🔹 Recent Logs (last 5 lines per service):"
for service in aether_logger aether_voice aether_parser aether_dispatcher; do
  echo ""
  echo "  $service:"
  docker-compose logs --tail=5 $service 2>/dev/null | sed 's/^/    /' || echo "    (not running)"
done
