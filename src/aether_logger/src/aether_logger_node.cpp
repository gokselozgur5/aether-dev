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

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <filesystem>

#include "rclcpp/rclcpp.hpp"
#include "aether_interfaces/msg/log_event.hpp"

namespace aether_logger
{

/**
 * @brief ANSI color codes for terminal output
 */
namespace Color
{
  constexpr const char * RESET = "\033[0m";
  constexpr const char * RED = "\033[31m";
  constexpr const char * YELLOW = "\033[33m";
  constexpr const char * GREEN = "\033[32m";
  constexpr const char * BLUE = "\033[34m";
  constexpr const char * GRAY = "\033[90m";
}

/**
 * @brief Logger node that subscribes to log events and outputs them
 */
class AetherLoggerNode : public rclcpp::Node
{
public:
  AetherLoggerNode()
  : Node("aether_logger_node")
  {
    // Declare parameters
    this->declare_parameter("min_log_level", "DEBUG");
    this->declare_parameter("enable_file_logging", true);
    this->declare_parameter("log_directory", "log");
    this->declare_parameter("enable_color", true);
    
    // Get parameters
    min_log_level_ = this->get_parameter("min_log_level").as_string();
    enable_file_logging_ = this->get_parameter("enable_file_logging").as_bool();
    log_directory_ = this->get_parameter("log_directory").as_string();
    enable_color_ = this->get_parameter("enable_color").as_bool();
    
    // Set log level priority
    setLogLevelPriority();
    
    // Create log directory if file logging is enabled
    if (enable_file_logging_) {
      createLogDirectory();
      openLogFile();
    }
    
    // Subscribe to log events
    log_subscription_ = this->create_subscription<aether_interfaces::msg::LogEvent>(
      "/aether/log_event",
      10,
      std::bind(&AetherLoggerNode::logCallback, this, std::placeholders::_1));
    
    RCLCPP_INFO(this->get_logger(), "AetherLogger started");
    RCLCPP_INFO(this->get_logger(), "Min log level: %s", min_log_level_.c_str());
    RCLCPP_INFO(this->get_logger(), "File logging: %s", enable_file_logging_ ? "enabled" : "disabled");
    
    if (enable_file_logging_) {
      RCLCPP_INFO(this->get_logger(), "Log file: %s", current_log_file_.c_str());
    }
  }
  
  ~AetherLoggerNode()
  {
    if (log_file_.is_open()) {
      log_file_.close();
    }
    RCLCPP_INFO(this->get_logger(), "AetherLogger stopped");
  }

private:
  void logCallback(const aether_interfaces::msg::LogEvent::SharedPtr msg)
  {
    try {
      // Check if log level meets minimum threshold
      if (!shouldLog(msg->level)) {
        return;
      }
      
      // Format timestamp
      std::string timestamp = formatTimestamp(msg->timestamp);
      
      // Output to console
      outputToConsole(timestamp, msg->level, msg->source, msg->message);
      
      // Output to file if enabled
      if (enable_file_logging_) {
        outputToFile(timestamp, msg->level, msg->source, msg->message);
      }
      
    } catch (const std::exception & e) {
      RCLCPP_ERROR(this->get_logger(), "Error processing log event: %s", e.what());
    }
  }
  
  void setLogLevelPriority()
  {
    log_level_priority_["DEBUG"] = 0;
    log_level_priority_["INFO"] = 1;
    log_level_priority_["WARN"] = 2;
    log_level_priority_["ERROR"] = 3;
    
    min_priority_ = log_level_priority_[min_log_level_];
  }
  
  bool shouldLog(const std::string & level)
  {
    auto it = log_level_priority_.find(level);
    if (it == log_level_priority_.end()) {
      return true;  // Unknown levels are always logged
    }
    return it->second >= min_priority_;
  }
  
  std::string formatTimestamp(const builtin_interfaces::msg::Time & time)
  {
    auto seconds = time.sec;
    auto nanoseconds = time.nanosec;
    
    std::time_t t = seconds;
    std::tm * tm_info = std::localtime(&t);
    
    std::ostringstream oss;
    oss << std::put_time(tm_info, "%Y-%m-%d %H:%M:%S");
    oss << "." << std::setfill('0') << std::setw(3) << (nanoseconds / 1000000);
    
    return oss.str();
  }
  
  void outputToConsole(
    const std::string & timestamp,
    const std::string & level,
    const std::string & source,
    const std::string & message)
  {
    std::string color = getColorForLevel(level);
    std::string reset = enable_color_ ? Color::RESET : "";
    
    if (!enable_color_) {
      color = "";
    }
    
    std::cout << Color::GRAY << "[" << timestamp << "] "
              << color << "[" << std::setw(5) << level << "] "
              << Color::BLUE << "[" << source << "] "
              << reset << message << std::endl;
  }
  
  void outputToFile(
    const std::string & timestamp,
    const std::string & level,
    const std::string & source,
    const std::string & message)
  {
    // Check if we need to rotate log file (daily rotation)
    checkLogRotation();
    
    if (log_file_.is_open()) {
      log_file_ << "[" << timestamp << "] "
                << "[" << std::setw(5) << level << "] "
                << "[" << source << "] "
                << message << std::endl;
      log_file_.flush();  // Ensure immediate write
    }
  }
  
  std::string getColorForLevel(const std::string & level)
  {
    if (level == "ERROR") {
      return Color::RED;
    } else if (level == "WARN") {
      return Color::YELLOW;
    } else if (level == "INFO") {
      return Color::GREEN;
    } else if (level == "DEBUG") {
      return Color::GRAY;
    }
    return Color::RESET;
  }
  
  void createLogDirectory()
  {
    try {
      std::filesystem::create_directories(log_directory_);
    } catch (const std::exception & e) {
      RCLCPP_ERROR(this->get_logger(), "Failed to create log directory: %s", e.what());
      enable_file_logging_ = false;
    }
  }
  
  void openLogFile()
  {
    current_log_date_ = getCurrentDate();
    current_log_file_ = log_directory_ + "/aetheros_" + current_log_date_ + ".log";
    
    log_file_.open(current_log_file_, std::ios::app);
    
    if (!log_file_.is_open()) {
      RCLCPP_ERROR(this->get_logger(), "Failed to open log file: %s", current_log_file_.c_str());
      enable_file_logging_ = false;
    }
  }
  
  void checkLogRotation()
  {
    std::string current_date = getCurrentDate();
    
    if (current_date != current_log_date_) {
      // Close current file
      if (log_file_.is_open()) {
        log_file_.close();
      }
      
      // Open new file for new day
      openLogFile();
    }
  }
  
  std::string getCurrentDate()
  {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm * tm_info = std::localtime(&t);
    
    std::ostringstream oss;
    oss << std::put_time(tm_info, "%Y-%m-%d");
    return oss.str();
  }
  
  // Member variables
  rclcpp::Subscription<aether_interfaces::msg::LogEvent>::SharedPtr log_subscription_;
  
  std::string min_log_level_;
  bool enable_file_logging_;
  std::string log_directory_;
  bool enable_color_;
  
  std::map<std::string, int> log_level_priority_;
  int min_priority_;
  
  std::ofstream log_file_;
  std::string current_log_file_;
  std::string current_log_date_;
};

}  // namespace aether_logger

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<aether_logger::AetherLoggerNode>();
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
