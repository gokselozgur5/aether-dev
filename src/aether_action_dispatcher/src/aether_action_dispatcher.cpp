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

#include <rclcpp/rclcpp.hpp>
#include <aether_interfaces/msg/command.hpp>
#include "aether_logger/log_utils.hpp"

#include <string>
#include <unordered_map>
#include <memory>
#include <functional>

class AetherActionDispatcher : public rclcpp::Node
{
public:
  AetherActionDispatcher() : Node("aether_action_dispatcher")
  {
    RCLCPP_INFO(this->get_logger(), "Aether Action Dispatcher started");
    AETHER_LOG_INFO(this, "aether_action_dispatcher", "Action dispatcher node started");

    // Subscribe to parsed commands
    subscriber_ = this->create_subscription<aether_interfaces::msg::Command>(
      "/aether/voice/parsed_command",
      10,
      std::bind(&AetherActionDispatcher::commandCallback, this, std::placeholders::_1)
    );

    // Initialize routing table and create publishers
    initializeRoutes();

    RCLCPP_INFO(this->get_logger(), "Dispatcher ready with %zu routes", routes_.size());
    AETHER_LOG_INFO(this, "aether_action_dispatcher", 
      "Dispatcher ready with " + std::to_string(routes_.size()) + " routes");
  }

  // Public for testing
  std::string getRouteTopic(const std::string& action, const std::string& target) const
  {
    // Generate route key
    std::string route_key = action + ":" + target;

    auto it = routes_.find(route_key);
    if (it != routes_.end()) {
      return it->second;
    }

    // Try action-only fallback
    auto fallback_it = routes_.find(action + ":*");
    if (fallback_it != routes_.end()) {
      return fallback_it->second;
    }

    return "";  // No route found
  }

  size_t getRouteCount() const
  {
    return routes_.size();
  }

private:
  void initializeRoutes()
  {
    // Define action:target -> topic mappings
    // Format: "action:target" -> "/aether/actions/topic_name"

    // Send actions
    routes_["send:airdrop"] = "/aether/actions/airdrop";
    routes_["send:file"] = "/aether/actions/send_file";
    routes_["send:message"] = "/aether/actions/send_message";

    // Play actions
    routes_["play:music"] = "/aether/actions/play_music";
    routes_["play:video"] = "/aether/actions/play_video";
    routes_["play:podcast"] = "/aether/actions/play_podcast";
    routes_["play:*"] = "/aether/actions/play_media";  // Fallback for any play

    // Open actions
    routes_["open:app"] = "/aether/actions/open_app";
    routes_["open:application"] = "/aether/actions/open_app";
    routes_["open:file"] = "/aether/actions/open_file";
    routes_["open:url"] = "/aether/actions/open_url";
    routes_["open:browser"] = "/aether/actions/open_browser";

    // Close actions
    routes_["close:app"] = "/aether/actions/close_app";
    routes_["close:application"] = "/aether/actions/close_app";
    routes_["close:window"] = "/aether/actions/close_window";

    // Stop actions
    routes_["stop:music"] = "/aether/actions/stop_music";
    routes_["stop:playback"] = "/aether/actions/stop_playback";
    routes_["stop:*"] = "/aether/actions/stop_media";

    // Set actions
    routes_["set:volume"] = "/aether/actions/set_volume";
    routes_["set:brightness"] = "/aether/actions/set_brightness";
    routes_["set:timer"] = "/aether/actions/set_timer";
    routes_["set:alarm"] = "/aether/actions/set_alarm";

    // Get actions
    routes_["get:weather"] = "/aether/actions/get_weather";
    routes_["get:time"] = "/aether/actions/get_time";
    routes_["get:date"] = "/aether/actions/get_date";

    // Show actions
    routes_["show:notifications"] = "/aether/actions/show_notifications";
    routes_["show:calendar"] = "/aether/actions/show_calendar";
    routes_["show:reminders"] = "/aether/actions/show_reminders";

    // System actions
    routes_["shutdown:system"] = "/aether/actions/system_shutdown";
    routes_["restart:system"] = "/aether/actions/system_restart";
    routes_["sleep:system"] = "/aether/actions/system_sleep";
    routes_["lock:system"] = "/aether/actions/system_lock";

    // Create publishers for all routes
    for (const auto& [key, topic] : routes_) {
      // Only create publisher if we don't have one for this topic yet
      if (publishers_.find(topic) == publishers_.end()) {
        publishers_[topic] = this->create_publisher<aether_interfaces::msg::Command>(topic, 10);
        RCLCPP_DEBUG(this->get_logger(), "Created publisher for: %s", topic.c_str());
      }
    }
  }

  void commandCallback(const aether_interfaces::msg::Command::SharedPtr msg)
  {
    RCLCPP_INFO(
      this->get_logger(),
      "Received command - action: '%s', target: '%s', parameters: '%s'",
      msg->action.c_str(),
      msg->target.c_str(),
      msg->parameters.c_str()
    );
    AETHER_LOG_INFO(this, "aether_action_dispatcher",
      "Received command - action: " + msg->action + 
      ", target: " + msg->target + 
      ", params: " + msg->parameters);

    // Validate input
    if (msg->action.empty()) {
      RCLCPP_WARN(this->get_logger(), "Received command with empty action, ignoring");
      AETHER_LOG_WARN(this, "aether_action_dispatcher", "Received command with empty action");
      return;
    }

    // Get route topic
    std::string topic = getRouteTopic(msg->action, msg->target);

    if (topic.empty()) {
      RCLCPP_WARN(
        this->get_logger(),
        "No route found for action='%s', target='%s'",
        msg->action.c_str(),
        msg->target.c_str()
      );
      AETHER_LOG_WARN(this, "aether_action_dispatcher",
        "No route found for action: " + msg->action + ", target: " + msg->target);
      return;
    }

    // Dispatch to appropriate topic
    auto pub_it = publishers_.find(topic);
    if (pub_it != publishers_.end()) {
      pub_it->second->publish(*msg);

      RCLCPP_INFO(
        this->get_logger(),
        "Dispatched to %s - action='%s', target='%s', params='%s'",
        topic.c_str(),
        msg->action.c_str(),
        msg->target.c_str(),
        msg->parameters.c_str()
      );
      AETHER_LOG_INFO(this, "aether_action_dispatcher",
        "Dispatched to " + topic + " - action: " + msg->action + 
        ", target: " + msg->target + ", params: " + msg->parameters);
    } else {
      RCLCPP_ERROR(
        this->get_logger(),
        "Publisher not found for topic: %s (this should not happen)",
        topic.c_str()
      );
      AETHER_LOG_ERROR(this, "aether_action_dispatcher",
        "Publisher not found for topic: " + topic);
    }
  }

  // ROS2 members
  rclcpp::Subscription<aether_interfaces::msg::Command>::SharedPtr subscriber_;

  // Route mapping: "action:target" -> topic
  std::unordered_map<std::string, std::string> routes_;

  // Publishers for each unique topic
  std::unordered_map<std::string,
    rclcpp::Publisher<aether_interfaces::msg::Command>::SharedPtr> publishers_;
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<AetherActionDispatcher>());
  rclcpp::shutdown();
  return 0;
}
