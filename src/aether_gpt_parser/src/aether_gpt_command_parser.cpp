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
#include <std_msgs/msg/string.hpp>
#include <aether_interfaces/msg/command.hpp>
#include "aether_logger/log_utils.hpp"

#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <regex>
#include <unordered_map>

class AetherGPTCommandParser : public rclcpp::Node
{
public:
  AetherGPTCommandParser() : Node("aether_gpt_command_parser")
  {
    RCLCPP_INFO(this->get_logger(), "Aether GPT Command Parser started");
    AETHER_LOG_INFO(this, "aether_gpt_parser", "Command parser node started");

    // Create subscriber to raw voice commands
    subscriber_ = this->create_subscription<std_msgs::msg::String>(
      "/aether/voice/raw_command",
      10,
      std::bind(&AetherGPTCommandParser::commandCallback, this, std::placeholders::_1)
    );

    // Create publisher for parsed commands
    publisher_ = this->create_publisher<aether_interfaces::msg::Command>(
      "/aether/voice/parsed_command",
      10
    );

    // Initialize action verb mappings
    initializeActionMappings();

    RCLCPP_INFO(this->get_logger(), "Ready to parse commands");
    AETHER_LOG_INFO(this, "aether_gpt_parser", "Ready to parse commands");
  }

  // Make parseCommand public for testing
  aether_interfaces::msg::Command parseCommand(const std::string& raw_command)
  {
    aether_interfaces::msg::Command cmd;

    if (raw_command.empty()) {
      RCLCPP_WARN(this->get_logger(), "Received empty command");
      return cmd;
    }

    // Normalize the input
    std::string normalized = normalizeString(raw_command);

    RCLCPP_DEBUG(this->get_logger(), "Parsing: '%s'", normalized.c_str());

    // Extract action, target, and parameters
    extractCommandComponents(normalized, cmd);

    RCLCPP_INFO(
      this->get_logger(),
      "Parsed command - action: '%s', target: '%s', parameters: '%s'",
      cmd.action.c_str(),
      cmd.target.c_str(),
      cmd.parameters.c_str()
    );

    return cmd;
  }

private:
  void commandCallback(const std_msgs::msg::String::SharedPtr msg)
  {
    RCLCPP_DEBUG(this->get_logger(), "Received raw command: '%s'", msg->data.c_str());
    AETHER_LOG_INFO(this, "aether_gpt_parser", "Received raw command: " + msg->data);

    auto parsed_cmd = parseCommand(msg->data);

    // Only publish if we extracted an action
    if (!parsed_cmd.action.empty()) {
      publisher_->publish(parsed_cmd);
      RCLCPP_INFO(this->get_logger(), "Published parsed command");
      AETHER_LOG_INFO(this, "aether_gpt_parser", 
        "Parsed command - action: " + parsed_cmd.action + 
        ", target: " + parsed_cmd.target + 
        ", params: " + parsed_cmd.parameters);
    } else {
      RCLCPP_WARN(this->get_logger(), "Could not parse command: '%s'", msg->data.c_str());
      AETHER_LOG_WARN(this, "aether_gpt_parser", "Could not parse command: " + msg->data);
    }
  }

  void initializeActionMappings()
  {
    // Map common verbs to canonical actions
    action_verbs_ = {
      {"play", "play"},
      {"start", "play"},
      {"begin", "play"},
      {"resume", "play"},

      {"stop", "stop"},
      {"pause", "stop"},
      {"halt", "stop"},

      {"send", "send"},
      {"transfer", "send"},
      {"share", "send"},
      {"transmit", "send"},

      {"open", "open"},
      {"launch", "open"},
      {"start", "open"},

      {"close", "close"},
      {"quit", "close"},
      {"exit", "close"},

      {"set", "set"},
      {"adjust", "set"},
      {"change", "set"},

      {"get", "get"},
      {"fetch", "get"},
      {"retrieve", "get"},

      {"show", "show"},
      {"display", "show"},
      {"list", "show"},
    };

    // Common prepositions to filter out
    prepositions_ = {"to", "from", "at", "in", "on", "with", "for", "of", "by"};
  }

  std::string normalizeString(const std::string& input)
  {
    std::string result = input;

    // Convert to lowercase
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });

    // Remove punctuation except spaces
    result.erase(
      std::remove_if(result.begin(), result.end(),
                     [](unsigned char c) { return std::ispunct(c); }),
      result.end()
    );

    // Trim leading/trailing spaces
    size_t start = result.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) {
      return "";
    }
    size_t end = result.find_last_not_of(" \t\n\r");
    result = result.substr(start, end - start + 1);

    // Collapse multiple spaces into one
    std::regex multi_space("\\s+");
    result = std::regex_replace(result, multi_space, " ");

    return result;
  }

  void extractCommandComponents(
    const std::string& normalized,
    aether_interfaces::msg::Command& cmd)
  {
    // Split into tokens
    std::vector<std::string> tokens = tokenize(normalized);

    if (tokens.empty()) {
      return;
    }

    // Extract action (first verb)
    size_t action_idx = 0;
    for (size_t i = 0; i < tokens.size(); ++i) {
      auto it = action_verbs_.find(tokens[i]);
      if (it != action_verbs_.end()) {
        cmd.action = it->second;
        action_idx = i;
        break;
      }
    }

    // If no action found, use first token as action
    if (cmd.action.empty() && !tokens.empty()) {
      cmd.action = tokens[0];
      action_idx = 0;
    }

    // Extract target and parameters
    if (action_idx + 1 < tokens.size()) {
      // Look for preposition to split target and parameters
      size_t prep_idx = tokens.size();
      for (size_t i = action_idx + 1; i < tokens.size(); ++i) {
        if (prepositions_.find(tokens[i]) != prepositions_.end()) {
          prep_idx = i;
          break;
        }
      }

      // Target is between action and preposition (or end)
      std::vector<std::string> target_tokens;
      for (size_t i = action_idx + 1; i < prep_idx && i < tokens.size(); ++i) {
        target_tokens.push_back(tokens[i]);
      }
      cmd.target = join(target_tokens, " ");

      // Parameters are after preposition
      if (prep_idx < tokens.size()) {
        std::vector<std::string> param_tokens;
        for (size_t i = prep_idx + 1; i < tokens.size(); ++i) {
          param_tokens.push_back(tokens[i]);
        }
        cmd.parameters = join(param_tokens, " ");
      }
    }
  }

  std::vector<std::string> tokenize(const std::string& str)
  {
    std::vector<std::string> tokens;
    std::istringstream iss(str);
    std::string token;

    while (iss >> token) {
      tokens.push_back(token);
    }

    return tokens;
  }

  std::string join(const std::vector<std::string>& vec, const std::string& delim)
  {
    if (vec.empty()) {
      return "";
    }

    std::ostringstream oss;
    oss << vec[0];
    for (size_t i = 1; i < vec.size(); ++i) {
      oss << delim << vec[i];
    }
    return oss.str();
  }

  // ROS2 members
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscriber_;
  rclcpp::Publisher<aether_interfaces::msg::Command>::SharedPtr publisher_;

  // Parsing data structures
  std::unordered_map<std::string, std::string> action_verbs_;
  std::unordered_set<std::string> prepositions_;
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<AetherGPTCommandParser>());
  rclcpp::shutdown();
  return 0;
}
