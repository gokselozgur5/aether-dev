#!/bin/bash
# Stop AetherOS services

set -e

echo "🛑 Stopping AetherOS services..."

# Stop services
docker-compose down

echo "✅ Services stopped!"
