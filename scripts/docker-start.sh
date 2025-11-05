#!/bin/bash
# Start AetherOS services

set -e

echo "🚀 Starting AetherOS services..."

# Start services
docker-compose up -d

echo ""
echo "✅ Services started!"
echo ""
echo "Service status:"
docker-compose ps

echo ""
echo "Useful commands:"
echo "  docker-compose logs -f                    # View all logs"
echo "  docker-compose logs -f aether_voice       # View voice service logs"
echo "  ./scripts/docker-monitor.sh               # Monitor log events"
echo "  ./scripts/docker-test.sh                  # Test the pipeline"
echo "  docker-compose down                       # Stop all services"
