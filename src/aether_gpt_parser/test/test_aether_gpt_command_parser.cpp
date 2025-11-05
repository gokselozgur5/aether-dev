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
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>
#include <aether_interfaces/msg/command.hpp>

#include <memory>
#include <chrono>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <regex>
#include <unordered_map>
#include <unordered_set>

using namespace std::chrono_literals;

// Include the parser node (we'll need to expose parseCommand for testing)
// For now, we'll create a test fixture with a test node

class TestableCommandParser : public rclcpp::Node
{
public:
  TestableCommandParser() : Node("testable_parser")
  {
    // Simplified version of the parser for unit testing
    initializeActionMappings();
  }

  aether_interfaces::msg::Command parseCommand(const std::string& raw_command)
  {
    aether_interfaces::msg::Command cmd;

    if (raw_command.empty()) {
      return cmd;
    }

    std::string normalized = normalizeString(raw_command);
    extractCommandComponents(normalized, cmd);

    return cmd;
  }

private:
  void initializeActionMappings()
  {
    action_verbs_ = {
      {"play", "play"}, {"start", "play"}, {"begin", "play"}, {"resume", "play"},
      {"stop", "stop"}, {"pause", "stop"}, {"halt", "stop"},
      {"send", "send"}, {"transfer", "send"}, {"share", "send"}, {"transmit", "send"},
      {"open", "open"}, {"launch", "open"},
      {"close", "close"}, {"quit", "close"}, {"exit", "close"},
      {"set", "set"}, {"adjust", "set"}, {"change", "set"},
      {"get", "get"}, {"fetch", "get"}, {"retrieve", "get"},
      {"show", "show"}, {"display", "show"}, {"list", "show"},
    };

    prepositions_ = {"to", "from", "at", "in", "on", "with", "for", "of", "by"};
  }

  std::string normalizeString(const std::string& input)
  {
    std::string result = input;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    result.erase(
      std::remove_if(result.begin(), result.end(),
                     [](unsigned char c) { return std::ispunct(c); }),
      result.end()
    );
    size_t start = result.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) return "";
    size_t end = result.find_last_not_of(" \t\n\r");
    result = result.substr(start, end - start + 1);
    std::regex multi_space("\\s+");
    result = std::regex_replace(result, multi_space, " ");
    return result;
  }

  void extractCommandComponents(
    const std::string& normalized,
    aether_interfaces::msg::Command& cmd)
  {
    std::vector<std::string> tokens = tokenize(normalized);
    if (tokens.empty()) return;

    size_t action_idx = 0;
    for (size_t i = 0; i < tokens.size(); ++i) {
      auto it = action_verbs_.find(tokens[i]);
      if (it != action_verbs_.end()) {
        cmd.action = it->second;
        action_idx = i;
        break;
      }
    }

    if (cmd.action.empty() && !tokens.empty()) {
      cmd.action = tokens[0];
      action_idx = 0;
    }

    if (action_idx + 1 < tokens.size()) {
      size_t prep_idx = tokens.size();
      for (size_t i = action_idx + 1; i < tokens.size(); ++i) {
        if (prepositions_.find(tokens[i]) != prepositions_.end()) {
          prep_idx = i;
          break;
        }
      }

      std::vector<std::string> target_tokens;
      for (size_t i = action_idx + 1; i < prep_idx && i < tokens.size(); ++i) {
        target_tokens.push_back(tokens[i]);
      }
      cmd.target = join(target_tokens, " ");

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
    while (iss >> token) tokens.push_back(token);
    return tokens;
  }

  std::string join(const std::vector<std::string>& vec, const std::string& delim)
  {
    if (vec.empty()) return "";
    std::ostringstream oss;
    oss << vec[0];
    for (size_t i = 1; i < vec.size(); ++i) oss << delim << vec[i];
    return oss.str();
  }

  std::unordered_map<std::string, std::string> action_verbs_;
  std::unordered_set<std::string> prepositions_;
};

// Test fixture
class CommandParserTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    rclcpp::init(0, nullptr);
    parser_ = std::make_shared<TestableCommandParser>();
  }

  void TearDown() override
  {
    parser_.reset();
    rclcpp::shutdown();
  }

  std::shared_ptr<TestableCommandParser> parser_;
};

// Test 1: Basic send airdrop command
TEST_F(CommandParserTest, SendAirdropToMacBook)
{
  auto cmd = parser_->parseCommand("Send airdrop to MacBook");

  EXPECT_EQ(cmd.action, "send");
  EXPECT_EQ(cmd.target, "airdrop");
  EXPECT_EQ(cmd.parameters, "macbook");
}

// Test 2: Play music command
TEST_F(CommandParserTest, PlayMusic)
{
  auto cmd = parser_->parseCommand("Play music");

  EXPECT_EQ(cmd.action, "play");
  EXPECT_EQ(cmd.target, "music");
  EXPECT_TRUE(cmd.parameters.empty());
}

// Test 3: Open application
TEST_F(CommandParserTest, OpenApplication)
{
  auto cmd = parser_->parseCommand("Open Safari");

  EXPECT_EQ(cmd.action, "open");
  EXPECT_EQ(cmd.target, "safari");
  EXPECT_TRUE(cmd.parameters.empty());
}

// Test 4: Set volume with parameters
TEST_F(CommandParserTest, SetVolumeLevel)
{
  auto cmd = parser_->parseCommand("Set volume to 50");

  EXPECT_EQ(cmd.action, "set");
  EXPECT_EQ(cmd.target, "volume");
  EXPECT_EQ(cmd.parameters, "50");
}

// Test 5: Empty command
TEST_F(CommandParserTest, EmptyCommand)
{
  auto cmd = parser_->parseCommand("");

  EXPECT_TRUE(cmd.action.empty());
  EXPECT_TRUE(cmd.target.empty());
  EXPECT_TRUE(cmd.parameters.empty());
}

// Test 6: Punctuation handling
TEST_F(CommandParserTest, CommandWithPunctuation)
{
  auto cmd = parser_->parseCommand("Play! the music, please.");

  EXPECT_EQ(cmd.action, "play");
  EXPECT_FALSE(cmd.target.empty());
}

// Test 7: Case insensitivity
TEST_F(CommandParserTest, CaseInsensitivity)
{
  auto cmd = parser_->parseCommand("PLAY MUSIC");

  EXPECT_EQ(cmd.action, "play");
  EXPECT_EQ(cmd.target, "music");
}

// Test 8: Multiple word target
TEST_F(CommandParserTest, MultipleWordTarget)
{
  auto cmd = parser_->parseCommand("Open Google Chrome");

  EXPECT_EQ(cmd.action, "open");
  EXPECT_EQ(cmd.target, "google chrome");
}

// Test 9: Transfer file command
TEST_F(CommandParserTest, TransferFile)
{
  auto cmd = parser_->parseCommand("Transfer document to iPhone");

  EXPECT_EQ(cmd.action, "send");  // "transfer" maps to "send"
  EXPECT_EQ(cmd.target, "document");
  EXPECT_EQ(cmd.parameters, "iphone");
}

// Test 10: Show/list command
TEST_F(CommandParserTest, ShowNotifications)
{
  auto cmd = parser_->parseCommand("Show notifications");

  EXPECT_EQ(cmd.action, "show");
  EXPECT_EQ(cmd.target, "notifications");
}

// Test 11: Stop command
TEST_F(CommandParserTest, StopPlayback)
{
  auto cmd = parser_->parseCommand("Stop playback");

  EXPECT_EQ(cmd.action, "stop");
  EXPECT_EQ(cmd.target, "playback");
}

// Test 12: Complex command with multiple prepositions
TEST_F(CommandParserTest, ComplexCommandWithPrepositions)
{
  auto cmd = parser_->parseCommand("Send file from downloads to iPad");

  EXPECT_EQ(cmd.action, "send");
  EXPECT_EQ(cmd.target, "file");
  // First preposition "from" splits, so parameters start after it
  EXPECT_FALSE(cmd.parameters.empty());
}

// Test 13: Unknown action verb
TEST_F(CommandParserTest, UnknownActionVerb)
{
  auto cmd = parser_->parseCommand("Blabla something");

  // Should use first token as action
  EXPECT_EQ(cmd.action, "blabla");
  EXPECT_EQ(cmd.target, "something");
}

// Test 14: Whitespace normalization
TEST_F(CommandParserTest, ExtraWhitespace)
{
  auto cmd = parser_->parseCommand("  Play    music   ");

  EXPECT_EQ(cmd.action, "play");
  EXPECT_EQ(cmd.target, "music");
}

// Test 15: Launch synonym for open
TEST_F(CommandParserTest, LaunchApplication)
{
  auto cmd = parser_->parseCommand("Launch Spotify");

  EXPECT_EQ(cmd.action, "open");  // "launch" maps to "open"
  EXPECT_EQ(cmd.target, "spotify");
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
