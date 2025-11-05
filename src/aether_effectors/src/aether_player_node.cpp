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

#include <string>
#include <vector>
#include <filesystem>
#include <algorithm>
#include <unordered_map>
#include <cstdlib>
#include <sstream>

class AetherPlayerNode : public rclcpp::Node
{
public:
  AetherPlayerNode() : Node("aether_player_node")
  {
    RCLCPP_INFO(this->get_logger(), "Aether Player Node started");

    // Declare and get parameters
    this->declare_parameter<std::string>("music_dir", "/Users/Music");
    this->declare_parameter<std::string>("player_command", "afplay");  // afplay for macOS, ffplay for Linux

    music_dir_ = this->get_parameter("music_dir").as_string();
    player_command_ = this->get_parameter("player_command").as_string();

    RCLCPP_INFO(
      this->get_logger(),
      "Configuration: music_dir='%s', player='%s'",
      music_dir_.c_str(),
      player_command_.c_str()
    );

    // Verify music directory exists
    if (!std::filesystem::exists(music_dir_)) {
      RCLCPP_WARN(
        this->get_logger(),
        "Music directory does not exist: %s",
        music_dir_.c_str()
      );
    }

    // Verify player is available
    if (!verifyPlayer()) {
      RCLCPP_WARN(
        this->get_logger(),
        "Audio player '%s' not found in PATH",
        player_command_.c_str()
      );
    }

    // Subscribe to play music commands
    subscriber_ = this->create_subscription<aether_interfaces::msg::Command>(
      "/aether/actions/play_music",
      10,
      std::bind(&AetherPlayerNode::playMusicCallback, this, std::placeholders::_1)
    );

    // Index music files
    indexMusicLibrary();

    RCLCPP_INFO(
      this->get_logger(),
      "Ready to play music. Library contains %zu songs",
      music_library_.size()
    );
  }

  // Public for testing
  std::string resolveMusic(const std::string& query)
  {
    if (query.empty()) {
      return "";
    }

    // Normalize query
    std::string normalized_query = normalizeString(query);

    // Try exact filename match first
    for (const auto& [name, path] : music_library_) {
      if (name == normalized_query) {
        return path;
      }
    }

    // Try partial match
    for (const auto& [name, path] : music_library_) {
      if (name.find(normalized_query) != std::string::npos ||
          normalized_query.find(name) != std::string::npos) {
        return path;
      }
    }

    // Try direct path if it exists
    if (std::filesystem::exists(query)) {
      return query;
    }

    // Try path relative to music_dir
    std::filesystem::path full_path = std::filesystem::path(music_dir_) / query;
    if (std::filesystem::exists(full_path)) {
      return full_path.string();
    }

    return "";  // Not found
  }

  std::string buildPlayCommand(const std::string& file_path)
  {
    // Escape spaces and special characters in path
    std::string escaped_path = escapeShellPath(file_path);

    // Build command: player_command file_path
    // For background play, could add " &" at the end
    return player_command_ + " " + escaped_path;
  }

private:
  void playMusicCallback(const aether_interfaces::msg::Command::SharedPtr msg)
  {
    RCLCPP_INFO(
      this->get_logger(),
      "Received play music command: action='%s', target='%s', parameters='%s'",
      msg->action.c_str(),
      msg->target.c_str(),
      msg->parameters.c_str()
    );

    // Determine what to play from parameters or target
    std::string query = !msg->parameters.empty() ? msg->parameters : msg->target;

    if (query.empty()) {
      RCLCPP_WARN(this->get_logger(), "No song specified in command");
      return;
    }

    // Resolve music file
    std::string music_path = resolveMusic(query);

    if (music_path.empty()) {
      RCLCPP_ERROR(
        this->get_logger(),
        "Could not find music file for query: '%s'",
        query.c_str()
      );
      return;
    }

    RCLCPP_INFO(
      this->get_logger(),
      "Resolved '%s' to file: %s",
      query.c_str(),
      music_path.c_str()
    );

    // Build and execute play command
    std::string command = buildPlayCommand(music_path);

    RCLCPP_INFO(this->get_logger(), "Executing: %s", command.c_str());

    int result = std::system(command.c_str());

    if (result == 0) {
      RCLCPP_INFO(this->get_logger(), "Successfully played: %s", music_path.c_str());
    } else {
      RCLCPP_ERROR(
        this->get_logger(),
        "Failed to play music (exit code: %d): %s",
        result,
        music_path.c_str()
      );
    }
  }

  bool verifyPlayer()
  {
    std::string check_cmd = "which " + player_command_ + " > /dev/null 2>&1";
    return (std::system(check_cmd.c_str()) == 0);
  }

  void indexMusicLibrary()
  {
    if (!std::filesystem::exists(music_dir_)) {
      RCLCPP_WARN(this->get_logger(), "Cannot index library: directory does not exist");
      return;
    }

    try {
      for (const auto& entry : std::filesystem::recursive_directory_iterator(music_dir_)) {
        if (entry.is_regular_file()) {
          std::string ext = entry.path().extension().string();
          std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

          // Index common audio formats
          if (ext == ".mp3" || ext == ".m4a" || ext == ".wav" ||
              ext == ".flac" || ext == ".ogg" || ext == ".aac") {
            std::string filename = entry.path().stem().string();
            std::string normalized = normalizeString(filename);

            music_library_[normalized] = entry.path().string();

            RCLCPP_DEBUG(
              this->get_logger(),
              "Indexed: '%s' -> %s",
              normalized.c_str(),
              entry.path().string().c_str()
            );
          }
        }
      }

      RCLCPP_INFO(this->get_logger(), "Indexed %zu music files", music_library_.size());

    } catch (const std::filesystem::filesystem_error& e) {
      RCLCPP_ERROR(this->get_logger(), "Error indexing music library: %s", e.what());
    }
  }

  std::string normalizeString(const std::string& input)
  {
    std::string result = input;

    // Convert to lowercase
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });

    // First: Replace dashes and underscores with spaces
    std::replace(result.begin(), result.end(), '-', ' ');
    std::replace(result.begin(), result.end(), '_', ' ');

    // Then: Remove other punctuation
    result.erase(
      std::remove_if(result.begin(), result.end(),
                     [](unsigned char c) {
                       return c == '.' || c == ',' || c == '!' ||
                              c == '?' || c == '\'' || c == '"';
                     }),
      result.end()
    );

    // Trim whitespace
    size_t start = result.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) {
      return "";
    }
    size_t end = result.find_last_not_of(" \t\n\r");
    result = result.substr(start, end - start + 1);

    // Collapse multiple spaces
    std::string::iterator new_end = std::unique(
      result.begin(), result.end(),
      [](char a, char b) { return a == ' ' && b == ' '; }
    );
    result.erase(new_end, result.end());

    return result;
  }

  std::string escapeShellPath(const std::string& path)
  {
    // Simple shell escaping: wrap in quotes if contains spaces
    if (path.find(' ') != std::string::npos ||
        path.find('\t') != std::string::npos) {
      return "\"" + path + "\"";
    }
    return path;
  }

  // ROS2 members
  rclcpp::Subscription<aether_interfaces::msg::Command>::SharedPtr subscriber_;

  // Configuration
  std::string music_dir_;
  std::string player_command_;

  // Music library index: normalized_name -> full_path
  std::unordered_map<std::string, std::string> music_library_;
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<AetherPlayerNode>());
  rclcpp::shutdown();
  return 0;
}
