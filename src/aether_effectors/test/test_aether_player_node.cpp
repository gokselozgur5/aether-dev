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
#include <aether_interfaces/msg/command.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <algorithm>

// Testable version of the player node
class TestablePlayerNode : public rclcpp::Node
{
public:
  TestablePlayerNode() : Node("testable_player")
  {
    music_dir_ = "/tmp/test_music";
    player_command_ = "afplay";
    music_library_.clear();
  }

  void setMusicDir(const std::string& dir)
  {
    music_dir_ = dir;
  }

  void setPlayerCommand(const std::string& cmd)
  {
    player_command_ = cmd;
  }

  void addToLibrary(const std::string& normalized_name, const std::string& path)
  {
    music_library_[normalized_name] = path;
  }

  std::string resolveMusic(const std::string& query)
  {
    if (query.empty()) {
      return "";
    }

    std::string normalized_query = normalizeString(query);

    // Try exact match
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

    // Try direct path
    if (std::filesystem::exists(query)) {
      return query;
    }

    // Try relative to music_dir
    std::filesystem::path full_path = std::filesystem::path(music_dir_) / query;
    if (std::filesystem::exists(full_path)) {
      return full_path.string();
    }

    return "";
  }

  std::string buildPlayCommand(const std::string& file_path)
  {
    std::string escaped_path = escapeShellPath(file_path);
    return player_command_ + " " + escaped_path;
  }

  std::string normalizeString(const std::string& input)
  {
    std::string result = input;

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

    size_t start = result.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) return "";
    size_t end = result.find_last_not_of(" \t\n\r");
    result = result.substr(start, end - start + 1);

    std::string::iterator new_end = std::unique(
      result.begin(), result.end(),
      [](char a, char b) { return a == ' ' && b == ' '; }
    );
    result.erase(new_end, result.end());

    return result;
  }

  std::string escapeShellPath(const std::string& path)
  {
    if (path.find(' ') != std::string::npos ||
        path.find('\t') != std::string::npos) {
      return "\"" + path + "\"";
    }
    return path;
  }

private:
  std::string music_dir_;
  std::string player_command_;
  std::unordered_map<std::string, std::string> music_library_;
};

// Test fixture
class PlayerNodeTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    rclcpp::init(0, nullptr);
    player_ = std::make_shared<TestablePlayerNode>();

    // Setup test music library
    player_->addToLibrary("song one", "/music/song_one.mp3");
    player_->addToLibrary("song two", "/music/song_two.mp3");
    player_->addToLibrary("the beatles hey jude", "/music/beatles/hey_jude.mp3");
    player_->addToLibrary("radiohead creep", "/music/radiohead/creep.mp3");
    player_->addToLibrary("bohemian rhapsody", "/music/queen/bohemian_rhapsody.mp3");
  }

  void TearDown() override
  {
    player_.reset();
    rclcpp::shutdown();
  }

  std::shared_ptr<TestablePlayerNode> player_;
};

// Test 1: Resolve exact song name
TEST_F(PlayerNodeTest, ResolveExactSongName)
{
  std::string result = player_->resolveMusic("Song One");
  EXPECT_EQ(result, "/music/song_one.mp3");
}

// Test 2: Resolve with different casing
TEST_F(PlayerNodeTest, ResolveCaseInsensitive)
{
  std::string result = player_->resolveMusic("SONG TWO");
  EXPECT_EQ(result, "/music/song_two.mp3");
}

// Test 3: Resolve with punctuation
TEST_F(PlayerNodeTest, ResolveWithPunctuation)
{
  std::string result = player_->resolveMusic("Song-One!");
  EXPECT_EQ(result, "/music/song_one.mp3");
}

// Test 4: Resolve partial match
TEST_F(PlayerNodeTest, ResolvePartialMatch)
{
  std::string result = player_->resolveMusic("beatles");
  EXPECT_EQ(result, "/music/beatles/hey_jude.mp3");
}

// Test 5: Resolve longer query
TEST_F(PlayerNodeTest, ResolveLongerQuery)
{
  std::string result = player_->resolveMusic("Hey Jude");
  EXPECT_EQ(result, "/music/beatles/hey_jude.mp3");
}

// Test 6: Unknown song
TEST_F(PlayerNodeTest, ResolveUnknownSong)
{
  std::string result = player_->resolveMusic("unknown song");
  EXPECT_TRUE(result.empty());
}

// Test 7: Empty query
TEST_F(PlayerNodeTest, ResolveEmptyQuery)
{
  std::string result = player_->resolveMusic("");
  EXPECT_TRUE(result.empty());
}

// Test 8: Build command with simple path
TEST_F(PlayerNodeTest, BuildCommandSimplePath)
{
  std::string command = player_->buildPlayCommand("/music/song.mp3");
  EXPECT_EQ(command, "afplay /music/song.mp3");
}

// Test 9: Build command with path containing spaces
TEST_F(PlayerNodeTest, BuildCommandPathWithSpaces)
{
  std::string command = player_->buildPlayCommand("/music/my song.mp3");
  EXPECT_EQ(command, "afplay \"/music/my song.mp3\"");
}

// Test 10: Build command with different player
TEST_F(PlayerNodeTest, BuildCommandDifferentPlayer)
{
  player_->setPlayerCommand("ffplay");
  std::string command = player_->buildPlayCommand("/music/song.mp3");
  EXPECT_EQ(command, "ffplay /music/song.mp3");
}

// Test 11: Normalize string - lowercase
TEST_F(PlayerNodeTest, NormalizeStringLowercase)
{
  std::string result = player_->normalizeString("HELLO WORLD");
  EXPECT_EQ(result, "hello world");
}

// Test 12: Normalize string - remove punctuation
TEST_F(PlayerNodeTest, NormalizeStringRemovePunctuation)
{
  std::string result = player_->normalizeString("Hello, World!");
  EXPECT_EQ(result, "hello world");
}

// Test 13: Normalize string - remove dashes and underscores
TEST_F(PlayerNodeTest, NormalizeStringRemoveDashUnderscore)
{
  std::string result = player_->normalizeString("hello-world_test");
  EXPECT_EQ(result, "hello world test");
}

// Test 14: Normalize string - trim whitespace
TEST_F(PlayerNodeTest, NormalizeStringTrimWhitespace)
{
  std::string result = player_->normalizeString("  hello world  ");
  EXPECT_EQ(result, "hello world");
}

// Test 15: Normalize string - collapse multiple spaces
TEST_F(PlayerNodeTest, NormalizeStringCollapseSpaces)
{
  std::string result = player_->normalizeString("hello    world");
  EXPECT_EQ(result, "hello world");
}

// Test 16: Normalize string - empty input
TEST_F(PlayerNodeTest, NormalizeStringEmpty)
{
  std::string result = player_->normalizeString("");
  EXPECT_TRUE(result.empty());
}

// Test 17: Normalize string - only whitespace
TEST_F(PlayerNodeTest, NormalizeStringOnlyWhitespace)
{
  std::string result = player_->normalizeString("   ");
  EXPECT_TRUE(result.empty());
}

// Test 18: Escape path - no spaces
TEST_F(PlayerNodeTest, EscapePathNoSpaces)
{
  std::string result = player_->escapeShellPath("/music/song.mp3");
  EXPECT_EQ(result, "/music/song.mp3");
}

// Test 19: Escape path - with spaces
TEST_F(PlayerNodeTest, EscapePathWithSpaces)
{
  std::string result = player_->escapeShellPath("/music/my song.mp3");
  EXPECT_EQ(result, "\"/music/my song.mp3\"");
}

// Test 20: Escape path - with tab
TEST_F(PlayerNodeTest, EscapePathWithTab)
{
  std::string result = player_->escapeShellPath("/music/my\tsong.mp3");
  EXPECT_EQ(result, "\"/music/my\tsong.mp3\"");
}

// Test 21: Resolve direct file path
TEST_F(PlayerNodeTest, ResolveDirectFilePath)
{
  // Create a temporary test file
  std::string test_file = "/tmp/test_music_file.mp3";
  std::ofstream(test_file).close();

  std::string result = player_->resolveMusic(test_file);
  EXPECT_EQ(result, test_file);

  std::filesystem::remove(test_file);
}

// Test 22: Resolve relative path
TEST_F(PlayerNodeTest, ResolveRelativePath)
{
  // Setup music dir and create test file
  std::filesystem::create_directories("/tmp/test_music_dir");
  std::string test_file = "/tmp/test_music_dir/relative_song.mp3";
  std::ofstream(test_file).close();

  player_->setMusicDir("/tmp/test_music_dir");

  std::string result = player_->resolveMusic("relative_song.mp3");
  EXPECT_EQ(result, test_file);

  std::filesystem::remove(test_file);
  std::filesystem::remove("/tmp/test_music_dir");
}

// Test 23: Command string format for macOS afplay
TEST_F(PlayerNodeTest, CommandFormatAfplay)
{
  player_->setPlayerCommand("afplay");
  std::string command = player_->buildPlayCommand("/Users/Music/song.mp3");
  EXPECT_EQ(command, "afplay /Users/Music/song.mp3");
}

// Test 24: Command string format for ffplay
TEST_F(PlayerNodeTest, CommandFormatFfplay)
{
  player_->setPlayerCommand("ffplay");
  std::string command = player_->buildPlayCommand("/home/music/song.mp3");
  EXPECT_EQ(command, "ffplay /home/music/song.mp3");
}

// Test 25: Complex song name resolution
TEST_F(PlayerNodeTest, ResolveComplexSongName)
{
  std::string result = player_->resolveMusic("Bohemian Rhapsody");
  EXPECT_EQ(result, "/music/queen/bohemian_rhapsody.mp3");
}

// Test 26: Artist + song name resolution
TEST_F(PlayerNodeTest, ResolveArtistAndSong)
{
  std::string result = player_->resolveMusic("radiohead creep");
  EXPECT_EQ(result, "/music/radiohead/creep.mp3");
}

// Test 27: Partial artist name
TEST_F(PlayerNodeTest, ResolvePartialArtistName)
{
  std::string result = player_->resolveMusic("radio");
  EXPECT_EQ(result, "/music/radiohead/creep.mp3");
}

// Test 28: Multiple spaces in query
TEST_F(PlayerNodeTest, ResolveMultipleSpaces)
{
  std::string result = player_->resolveMusic("song    one");
  EXPECT_EQ(result, "/music/song_one.mp3");
}

// Test 29: Query with quotes
TEST_F(PlayerNodeTest, ResolveQueryWithQuotes)
{
  std::string result = player_->resolveMusic("\"Song One\"");
  EXPECT_EQ(result, "/music/song_one.mp3");
}

// Test 30: Build command validates proper escaping for complex paths
TEST_F(PlayerNodeTest, BuildCommandComplexPath)
{
  std::string path = "/Music/My Playlists/Favorite Songs/song.mp3";
  std::string command = player_->buildPlayCommand(path);
  EXPECT_EQ(command, "afplay \"/Music/My Playlists/Favorite Songs/song.mp3\"");
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
