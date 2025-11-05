#!/bin/bash
# View AetherOS logs

SERVICE=${1:-all}

if [ "$SERVICE" = "all" ]; then
  echo "📋 Viewing all service logs (Ctrl+C to stop)..."
  docker-compose logs -f
else
  echo "📋 Viewing $SERVICE logs (Ctrl+C to stop)..."
  docker-compose logs -f $SERVICE
fi
