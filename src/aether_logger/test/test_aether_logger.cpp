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

#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <chrono>
#include <thread>

#include "rclcpp/rclcpp.hpp"
#include "aether_interfaces/msg/log_event.hpp"
#include "aether_logger/log_utils.hpp"

class LoggerTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    rclcpp::init(0, nullptr);
  }

  void TearDown() override
  {
    rclcpp::shutdown();
  }
};

/**
 * Test log utility function
 */
TEST_F(LoggerTest, PublishLogFunction)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  
  // Should not throw
  EXPECT_NO_THROW({
    aether_logger::publish_log(node.get(), "INFO", "test_source", "test message");
  });
}

/**
 * Test log level constants
 */
TEST_F(LoggerTest, LogLevelConstants)
{
  EXPECT_STREQ(aether_logger::LogLevel::DEBUG, "DEBUG");
  EXPECT_STREQ(aether_logger::LogLevel::INFO, "INFO");
  EXPECT_STREQ(aether_logger::LogLevel::WARN, "WARN");
  EXPECT_STREQ(aether_logger::LogLevel::ERROR, "ERROR");
}

/**
 * Test log macros
 */
TEST_F(LoggerTest, LogMacros)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  
  EXPECT_NO_THROW({
    AETHER_LOG_DEBUG(node.get(), "test", "debug message");
    AETHER_LOG_INFO(node.get(), "test", "info message");
    AETHER_LOG_WARN(node.get(), "test", "warn message");
    AETHER_LOG_ERROR(node.get(), "test", "error message");
  });
}

/**
 * Test log message structure
 */
TEST_F(LoggerTest, LogMessageStructure)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  auto publisher = node->create_publisher<aether_interfaces::msg::LogEvent>(
    "/aether/log_event", 10);
  
  auto log_msg = aether_interfaces::msg::LogEvent();
  log_msg.timestamp = node->now();
  log_msg.level = "INFO";
  log_msg.source = "test_source";
  log_msg.message = "test message";
  
  EXPECT_NO_THROW({
    publisher->publish(log_msg);
  });
  
  EXPECT_EQ(log_msg.level, "INFO");
  EXPECT_EQ(log_msg.source, "test_source");
  EXPECT_EQ(log_msg.message, "test message");
}

/**
 * Test multiple log publishers
 */
TEST_F(LoggerTest, MultiplePublishers)
{
  auto node1 = std::make_shared<rclcpp::Node>("test_node_1");
  auto node2 = std::make_shared<rclcpp::Node>("test_node_2");
  
  EXPECT_NO_THROW({
    aether_logger::publish_log(node1.get(), "INFO", "node1", "message from node1");
    aether_logger::publish_log(node2.get(), "INFO", "node2", "message from node2");
  });
}

/**
 * Test log with empty message
 */
TEST_F(LoggerTest, EmptyMessage)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  
  EXPECT_NO_THROW({
    aether_logger::publish_log(node.get(), "INFO", "test", "");
  });
}

/**
 * Test log with special characters
 */
TEST_F(LoggerTest, SpecialCharacters)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  
  EXPECT_NO_THROW({
    aether_logger::publish_log(node.get(), "INFO", "test", "Message with\nnewline");
    aether_logger::publish_log(node.get(), "INFO", "test", "Message with\ttab");
    aether_logger::publish_log(node.get(), "INFO", "test", "Message with \"quotes\"");
  });
}

/**
 * Test log with long message
 */
TEST_F(LoggerTest, LongMessage)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  std::string long_message(1000, 'x');
  
  EXPECT_NO_THROW({
    aether_logger::publish_log(node.get(), "INFO", "test", long_message);
  });
}

/**
 * Test log with different levels
 */
TEST_F(LoggerTest, DifferentLevels)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  
  std::vector<std::string> levels = {"DEBUG", "INFO", "WARN", "ERROR"};
  
  for (const auto & level : levels) {
    EXPECT_NO_THROW({
      aether_logger::publish_log(node.get(), level, "test", "test message");
    });
  }
}

/**
 * Test log with custom level
 */
TEST_F(LoggerTest, CustomLevel)
{
  auto node = std::make_shared<rclcpp::Node>("test_node");
  
  EXPECT_NO_THROW({
    aether_logger::publish_log(node.get(), "CUSTOM", "test", "custom level message");
  });
}

int main(int argc, char ** argv)
{
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
