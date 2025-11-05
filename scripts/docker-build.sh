#!/bin/bash
# Build AetherOS Docker images

set -e

echo "🔨 Building AetherOS Docker images..."

# Build with progress
docker-compose build --progress=plain

echo "✅ Build complete!"
echo ""
echo "Next steps:"
echo "  docker-compose up -d          # Start all services"
echo "  docker-compose logs -f        # View logs"
echo "  ./scripts/docker-status.sh    # Check status"
