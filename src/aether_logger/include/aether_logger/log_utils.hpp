// Copyright 2025 Goske
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef AETHER_LOGGER__LOG_UTILS_HPP_
#define AETHER_LOGGER__LOG_UTILS_HPP_

#include <string>
#include <memory>
#include "rclcpp/rclcpp.hpp"
#include "aether_interfaces/msg/log_event.hpp"

namespace aether_logger
{

/**
 * @brief Helper function to publish structured log events
 * 
 * This is a convenience function for ROS2 nodes to publish log events
 * to the centralized logging system.
 * 
 * @param node Pointer to the ROS2 node
 * @param level Log level (DEBUG, INFO, WARN, ERROR)
 * @param source Source component name
 * @param message Log message
 */
inline void publish_log(
  rclcpp::Node * node,
  const std::string & level,
  const std::string & source,
  const std::string & message)
{
  static rclcpp::Publisher<aether_interfaces::msg::LogEvent>::SharedPtr log_publisher;
  
  // Lazy initialization of publisher
  if (!log_publisher) {
    log_publisher = node->create_publisher<aether_interfaces::msg::LogEvent>(
      "/aether/log_event", 10);
  }
  
  auto log_msg = aether_interfaces::msg::LogEvent();
  log_msg.timestamp = node->now();
  log_msg.level = level;
  log_msg.source = source;
  log_msg.message = message;
  
  log_publisher->publish(log_msg);
}

/**
 * @brief Log level constants
 */
namespace LogLevel
{
  constexpr const char * DEBUG = "DEBUG";
  constexpr const char * INFO = "INFO";
  constexpr const char * WARN = "WARN";
  constexpr const char * ERROR = "ERROR";
}

/**
 * @brief Convenience macros for logging
 */
#define AETHER_LOG_DEBUG(node, source, message) \
  aether_logger::publish_log(node, aether_logger::LogLevel::DEBUG, source, message)

#define AETHER_LOG_INFO(node, source, message) \
  aether_logger::publish_log(node, aether_logger::LogLevel::INFO, source, message)

#define AETHER_LOG_WARN(node, source, message) \
  aether_logger::publish_log(node, aether_logger::LogLevel::WARN, source, message)

#define AETHER_LOG_ERROR(node, source, message) \
  aether_logger::publish_log(node, aether_logger::LogLevel::ERROR, source, message)

}  // namespace aether_logger

#endif  // AETHER_LOGGER__LOG_UTILS_HPP_
