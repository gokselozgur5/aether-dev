# AetherOS Docker Setup Guide

## Overview

AetherOS runs in Docker containers with full ROS 2 Jazzy support, audio capture, and Whisper transcription. The system is split into microservices for better scalability and debugging.

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    Docker Network (aether_net)               │
│                                                              │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐     │
│  │   Logger     │  │    Voice     │  │   Parser     │     │
│  │   Service    │  │   Service    │  │   Service    │     │
│  └──────┬───────┘  └──────┬───────┘  └──────┬───────┘     │
│         │                 │                  │              │
│         │                 │                  │              │
│         └─────────────────┴──────────────────┘              │
│                           │                                 │
│                  ┌────────┴────────┐                       │
│                  │   Dispatcher    │                       │
│                  │    Service      │                       │
│                  └─────────────────┘                       │
│                                                              │
└─────────────────────────────────────────────────────────────┘
         │                                    │
         ▼                                    ▼
    Host Audio                           Shared Logs
    (/dev/snd)                          (./log/)
```

## Services

### 1. aether_logger
- **Purpose**: Centralized logging for all components
- **Subscribes**: `/aether/log_event`
- **Outputs**: Console + `log/aetheros_YYYY-MM-DD.log`
- **Config**: DEBUG level, colored output, file logging enabled

### 2. aether_voice
- **Purpose**: Audio capture and Whisper transcription
- **Publishes**: `/voice_text` (transcribed text)
- **Requires**: Host audio device access (`/dev/snd`)
- **Config**: Base Whisper model, 16kHz mono audio

### 3. aether_parser
- **Purpose**: Natural language command parsing
- **Subscribes**: `/aether/voice/raw_command`
- **Publishes**: `/aether/voice/parsed_command`
- **Config**: Rule-based NLP with synonym mapping

### 4. aether_dispatcher
- **Purpose**: Route commands to action handlers
- **Subscribes**: `/aether/voice/parsed_command`
- **Publishes**: `/aether/actions/*` (35+ action topics)
- **Config**: Static routing table

## Prerequisites

### System Requirements
- Docker Engine 20.10+
- Docker Compose 2.0+
- Linux host with audio device (or macOS with Docker Desktop)
- 4GB RAM minimum (8GB recommended for Whisper)
- 10GB disk space

### Audio Setup (Linux)

```bash
# Check audio devices
arecord -l

# Test recording
arecord -d 5 -f S16_LE -r 16000 -c 1 test.wav
aplay test.wav

# Add user to audio group
sudo usermod -aG audio $USER
newgrp audio
```

### Audio Setup (macOS)

Docker Desktop on macOS doesn't support direct audio device access. Options:

1. **Use network audio streaming** (recommended)
2. **Run voice service on host**, other services in Docker
3. **Use Docker on Linux VM**

## Quick Start

### 1. Build Images

```bash
# Build the voice agent image
docker-compose build

# Or build specific service
docker-compose build aether_voice
```

### 2. Start All Services

```bash
# Start all services in background
docker-compose up -d

# View logs
docker-compose logs -f

# View specific service logs
docker-compose logs -f aether_voice
```

### 3. Monitor System

```bash
# Check service status
docker-compose ps

# Monitor log events
docker exec -it aether_logger bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 topic echo /aether/log_event"

# Monitor transcriptions
docker exec -it aether_voice bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 topic echo /voice_text"
```

### 4. Test the Pipeline

```bash
# Publish test command
docker exec -it aether_parser bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 topic pub /aether/voice/raw_command std_msgs/msg/String \
   'data: play some music' --once"

# Check logs
tail -f log/aetheros_$(date +%Y-%m-%d).log
```

### 5. Stop Services

```bash
# Stop all services
docker-compose down

# Stop and remove volumes
docker-compose down -v

# Stop specific service
docker-compose stop aether_voice
```

## Development Workflow

### Rebuild After Code Changes

```bash
# Rebuild and restart all services
docker-compose up -d --build

# Rebuild specific service
docker-compose up -d --build aether_voice
```

### Interactive Debugging

```bash
# Enter container shell
docker exec -it aether_voice bash

# Inside container:
source /opt/ros/jazzy/setup.bash
source /root/aether_ws/install/setup.bash

# List topics
ros2 topic list

# Check node info
ros2 node info /aether_voice_input_node

# Monitor specific topic
ros2 topic echo /voice_text
```

### View Service Logs

```bash
# All services
docker-compose logs -f

# Specific service
docker-compose logs -f aether_voice

# Last 100 lines
docker-compose logs --tail=100 aether_parser

# Since timestamp
docker-compose logs --since 2025-10-10T16:00:00
```

## Configuration

### Environment Variables

Edit `docker-compose.yml` to customize:

```yaml
environment:
  - ROS_DOMAIN_ID=42              # ROS 2 domain (0-101)
  - ROS_LOCALHOST_ONLY=0          # Allow network discovery
  - WHISPER_MODEL=base            # tiny/base/small/medium/large
  - SAMPLE_RATE=16000             # Audio sample rate
  - LOG_LEVEL=DEBUG               # DEBUG/INFO/WARN/ERROR
```

### Volume Mounts

```yaml
volumes:
  - ./log:/root/aether_ws/log                    # Shared logs
  - ./src:/root/aether_ws/src                    # Source code (dev)
  - /dev/snd:/dev/snd                            # Audio device
```

### Network Configuration

```yaml
networks:
  aether_net:
    driver: bridge
    ipam:
      config:
        - subnet: 172.20.0.0/16
```

## Troubleshooting

### Audio Device Not Found

```bash
# Check host audio
arecord -l

# Check container audio access
docker exec -it aether_voice arecord -l

# Verify device permissions
ls -la /dev/snd/

# Add privileged mode (docker-compose.yml)
privileged: true
```

### Whisper Subprocess Fails

```bash
# Check Python dependencies
docker exec -it aether_voice pip3 list | grep whisper

# Test Whisper manually
docker exec -it aether_voice python3 -c "import whisper; print(whisper.__version__)"

# Check subprocess logs
docker-compose logs aether_voice | grep -i whisper
```

### ROS 2 Communication Issues

```bash
# Check ROS_DOMAIN_ID matches across services
docker exec -it aether_voice env | grep ROS_DOMAIN_ID

# List nodes
docker exec -it aether_voice bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 node list"

# Check topic connections
docker exec -it aether_voice bash -c \
  "source /opt/ros/jazzy/setup.bash && \
   source /root/aether_ws/install/setup.bash && \
   ros2 topic info /voice_text"
```

### Container Won't Start

```bash
# Check logs
docker-compose logs aether_voice

# Check build errors
docker-compose build aether_voice 2>&1 | tee build.log

# Remove and rebuild
docker-compose down
docker-compose build --no-cache
docker-compose up -d
```

### High CPU/Memory Usage

```bash
# Check resource usage
docker stats

# Limit resources (docker-compose.yml)
deploy:
  resources:
    limits:
      cpus: '2.0'
      memory: 4G
    reservations:
      memory: 2G
```

## Production Deployment

### Resource Limits

```yaml
services:
  aether_voice:
    deploy:
      resources:
        limits:
          cpus: '2.0'
          memory: 4G
        reservations:
          cpus: '1.0'
          memory: 2G
```

### Health Checks

```yaml
services:
  aether_voice:
    healthcheck:
      test: ["CMD", "ros2", "node", "list"]
      interval: 30s
      timeout: 10s
      retries: 3
      start_period: 40s
```

### Restart Policies

```yaml
services:
  aether_voice:
    restart: unless-stopped  # or always, on-failure, no
```

### Logging Configuration

```yaml
services:
  aether_voice:
    logging:
      driver: "json-file"
      options:
        max-size: "10m"
        max-file: "3"
```

## Performance Optimization

### Whisper Model Selection

| Model | Size | Speed | Accuracy | RAM |
|-------|------|-------|----------|-----|
| tiny | 39M | Fast | Low | 1GB |
| base | 74M | Fast | Good | 1GB |
| small | 244M | Medium | Better | 2GB |
| medium | 769M | Slow | High | 5GB |
| large | 1550M | Very Slow | Best | 10GB |

### Build Optimization

```dockerfile
# Use build cache
RUN --mount=type=cache,target=/root/.cache/pip \
    pip3 install openai-whisper

# Multi-stage build
FROM ros:jazzy-ros-base AS builder
# ... build steps ...
FROM ros:jazzy-ros-base AS runtime
COPY --from=builder /root/aether_ws/install /root/aether_ws/install
```

## Monitoring & Observability

### Prometheus Metrics (Future)

```yaml
services:
  prometheus:
    image: prom/prometheus
    volumes:
      - ./prometheus.yml:/etc/prometheus/prometheus.yml
    ports:
      - "9090:9090"
```

### Grafana Dashboard (Future)

```yaml
services:
  grafana:
    image: grafana/grafana
    ports:
      - "3000:3000"
    depends_on:
      - prometheus
```

## Security Considerations

### Non-Root User

```dockerfile
# Create non-root user
RUN useradd -m -u 1000 aether && \
    usermod -aG audio aether

USER aether
```

### Network Isolation

```yaml
networks:
  aether_net:
    internal: true  # No external access
```

### Secrets Management

```yaml
services:
  aether_voice:
    secrets:
      - openai_api_key

secrets:
  openai_api_key:
    file: ./secrets/openai_key.txt
```

## Useful Commands

```bash
# Build without cache
docker-compose build --no-cache

# Start with specific service
docker-compose up aether_logger aether_voice

# Scale service (if stateless)
docker-compose up --scale aether_parser=2

# View resource usage
docker-compose top

# Export logs
docker-compose logs > aether_logs_$(date +%Y%m%d).txt

# Clean up everything
docker-compose down -v --rmi all
docker system prune -a
```

## License

Apache-2.0 © 2025 Goske
