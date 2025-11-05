# AetherLogger - Structured Logging System

## Overview

AetherLogger provides a centralized, structured logging system for the AetherOS voice agent. It collects log events from all components via ROS2 topics and outputs them to console and rotating log files.

## Features

- **Centralized Logging**: All components publish to `/aether/log_event` topic
- **Colored Console Output**: Color-coded log levels for easy reading
- **File Logging**: Daily rotating log files in `log/aetheros_YYYY-MM-DD.log`
- **Log Level Filtering**: Configurable minimum log level (DEBUG, INFO, WARN, ERROR)
- **Header-Only Utilities**: Easy integration with `log_utils.hpp`
- **Robust Error Handling**: Graceful handling of malformed log messages

## Architecture

```
┌─────────────────┐
│  Voice Input    │──┐
└─────────────────┘  │
                     │
┌─────────────────┐  │    ┌──────────────────┐
│  Command Parser │──┼───▶│  /aether/        │
└─────────────────┘  │    │  log_event       │
                     │    │  (LogEvent.msg)  │
┌─────────────────┐  │    └────────┬─────────┘
│  Effectors      │──┘             │
└─────────────────┘                │
                                   ▼
                          ┌─────────────────┐
                          │  Logger Node    │
                          └────────┬────────┘
                                   │
                     ┌─────────────┴─────────────┐
                     ▼                           ▼
              ┌─────────────┐           ┌──────────────┐
              │   Console   │           │  Log Files   │
              │   (colored) │           │  (rotating)  │
              └─────────────┘           └──────────────┘
```

## Message Format

Uses `aether_interfaces/msg/LogEvent.msg`:

```
builtin_interfaces/Time timestamp  # Event timestamp
string level                       # Log level (DEBUG, INFO, WARN, ERROR)
string source                      # Component source name
string message                     # Log message
```

## Usage

### Starting the Logger Node

```bash
# Basic usage
ros2 run aether_logger aether_logger_node

# With custom parameters
ros2 run aether_logger aether_logger_node \
  --ros-args \
  -p min_log_level:=INFO \
  -p enable_file_logging:=true \
  -p log_directory:=log \
  -p enable_color:=true
```

### Publishing Logs from C++ Nodes

Include the header-only utility:

```cpp
#include "aether_logger/log_utils.hpp"

class MyNode : public rclcpp::Node
{
public:
  MyNode() : Node("my_node")
  {
    // Using the helper function
    aether_logger::publish_log(
      this, 
      aether_logger::LogLevel::INFO, 
      "my_node", 
      "Node initialized"
    );
    
    // Or using macros
    AETHER_LOG_INFO(this, "my_node", "Node started");
    AETHER_LOG_WARN(this, "my_node", "Warning message");
    AETHER_LOG_ERROR(this, "my_node", "Error occurred");
  }
};
```

### Configuration Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `min_log_level` | string | "DEBUG" | Minimum log level to output |
| `enable_file_logging` | bool | true | Enable file logging |
| `log_directory` | string | "log" | Directory for log files |
| `enable_color` | bool | true | Enable colored console output |

### Log Levels

- **DEBUG**: Detailed diagnostic information
- **INFO**: General informational messages
- **WARN**: Warning messages for potential issues
- **ERROR**: Error messages for failures

## Console Output Format

```
[2025-10-10 16:58:39.123] [INFO ] [aether_voice_input] Audio capture started
[2025-10-10 16:58:40.456] [WARN ] [aether_parser] Ambiguous command detected
[2025-10-10 16:58:41.789] [ERROR] [aether_effector] Failed to execute command
```

## File Output Format

Log files are stored in `log/aetheros_YYYY-MM-DD.log`:

```
[2025-10-10 16:58:39.123] [INFO ] [aether_voice_input] Audio capture started
[2025-10-10 16:58:40.456] [WARN ] [aether_parser] Ambiguous command detected
[2025-10-10 16:58:41.789] [ERROR] [aether_effector] Failed to execute command
```

Files rotate daily at midnight automatically.

## Integration with Other Components

### Voice Input Node

```cpp
#include "aether_logger/log_utils.hpp"

void VoiceInputNode::audioCallback(const int16_t* data, size_t frames)
{
  AETHER_LOG_DEBUG(this, "aether_voice_input", "Processing audio frame");
  
  if (error_occurred) {
    AETHER_LOG_ERROR(this, "aether_voice_input", "Audio processing failed");
  }
}
```

### Command Parser

```cpp
#include "aether_logger/log_utils.hpp"

void CommandParser::parseCommand(const std::string& text)
{
  AETHER_LOG_INFO(this, "aether_parser", "Parsing command: " + text);
  
  if (ambiguous) {
    AETHER_LOG_WARN(this, "aether_parser", "Ambiguous command detected");
  }
}
```

### Effectors

```cpp
#include "aether_logger/log_utils.hpp"

void Effector::executeAction(const Action& action)
{
  AETHER_LOG_INFO(this, "aether_effector", "Executing: " + action.name);
  
  if (!success) {
    AETHER_LOG_ERROR(this, "aether_effector", "Execution failed: " + error);
  }
}
```

## Building

```bash
# Build the logger package
colcon build --packages-select aether_logger

# Source the workspace
source install/setup.bash

# Run tests
colcon test --packages-select aether_logger
colcon test-result --verbose
```

## Testing

The package includes comprehensive unit tests:

```bash
# Run all tests
colcon test --packages-select aether_logger

# Run specific test
./build/aether_logger/test_aether_logger

# View test results
colcon test-result --verbose
```

Test coverage includes:
- Log utility function
- Log level constants
- Log macros
- Message structure validation
- Multiple publishers
- Edge cases (empty messages, special characters, long messages)
- Different log levels
- Custom log levels

## Error Handling

The logger is designed to be robust:

- **Malformed Messages**: Gracefully handled, logged to ROS2 logger
- **File System Errors**: Falls back to console-only logging
- **Invalid Log Levels**: Unknown levels are always logged
- **Disk Full**: Continues console logging if file write fails

## Performance Considerations

- **Asynchronous Publishing**: Log publishing is non-blocking
- **Lazy Initialization**: Publishers created on first use
- **Buffered File I/O**: Log files are flushed after each write
- **Minimal Overhead**: Header-only utilities have zero runtime cost

## License

Apache-2.0 © 2025 Goske
