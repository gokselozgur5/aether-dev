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
#include <memory>
#include <chrono>
#include <fstream>
#include <filesystem>

using namespace std::chrono_literals;

// Mock VoiceListenerNode for testing (simplified version without audio capture)
class TestableVoiceListenerNode : public rclcpp::Node
{
public:
  TestableVoiceListenerNode() : Node("test_voice_listener")
  {
    publisher_ = this->create_publisher<std_msgs::msg::String>("/voice_command", 10);
  }

  void publishTestMessage(const std::string& text)
  {
    auto message = std_msgs::msg::String();
    message.data = text;
    publisher_->publish(message);
  }

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr getPublisher()
  {
    return publisher_;
  }

private:
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
};

// Test fixture
class VoiceListenerTest : public ::testing::Test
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

// Test 1: Node initialization
TEST_F(VoiceListenerTest, NodeInitialization)
{
  auto node = std::make_shared<TestableVoiceListenerNode>();
  ASSERT_NE(node, nullptr);
  EXPECT_STREQ(node->get_name(), "test_voice_listener");
}

// Test 2: Publisher creation
TEST_F(VoiceListenerTest, PublisherCreation)
{
  auto node = std::make_shared<TestableVoiceListenerNode>();
  auto publisher = node->getPublisher();

  ASSERT_NE(publisher, nullptr);
  EXPECT_STREQ(publisher->get_topic_name(), "/voice_command");
}

// Test 3: Message publishing
TEST_F(VoiceListenerTest, MessagePublishing)
{
  auto node = std::make_shared<TestableVoiceListenerNode>();

  // Create subscriber to receive published messages
  std::string received_message;
  bool message_received = false;

  auto subscriber = node->create_subscription<std_msgs::msg::String>(
    "/voice_command",
    10,
    [&](const std_msgs::msg::String::SharedPtr msg) {
      received_message = msg->data;
      message_received = true;
    }
  );

  // Publish test message
  std::string test_text = "test transcription";
  node->publishTestMessage(test_text);

  // Spin to process callbacks
  auto start = std::chrono::steady_clock::now();
  while (!message_received &&
         (std::chrono::steady_clock::now() - start) < 2s) {
    rclcpp::spin_some(node);
    std::this_thread::sleep_for(10ms);
  }

  EXPECT_TRUE(message_received);
  EXPECT_EQ(received_message, test_text);
}

// Test 4: Multiple message publishing
TEST_F(VoiceListenerTest, MultipleMessagePublishing)
{
  auto node = std::make_shared<TestableVoiceListenerNode>();

  std::vector<std::string> received_messages;

  auto subscriber = node->create_subscription<std_msgs::msg::String>(
    "/voice_command",
    10,
    [&](const std_msgs::msg::String::SharedPtr msg) {
      received_messages.push_back(msg->data);
    }
  );

  // Publish multiple test messages
  std::vector<std::string> test_messages = {
    "first command",
    "second command",
    "third command"
  };

  for (const auto& msg : test_messages) {
    node->publishTestMessage(msg);
  }

  // Spin to process callbacks
  auto start = std::chrono::steady_clock::now();
  while (received_messages.size() < test_messages.size() &&
         (std::chrono::steady_clock::now() - start) < 2s) {
    rclcpp::spin_some(node);
    std::this_thread::sleep_for(10ms);
  }

  EXPECT_EQ(received_messages.size(), test_messages.size());
  for (size_t i = 0; i < test_messages.size(); ++i) {
    EXPECT_EQ(received_messages[i], test_messages[i]);
  }
}

// Test 5: Empty message handling
TEST_F(VoiceListenerTest, EmptyMessageHandling)
{
  auto node = std::make_shared<TestableVoiceListenerNode>();

  std::string received_message;
  bool message_received = false;

  auto subscriber = node->create_subscription<std_msgs::msg::String>(
    "/voice_command",
    10,
    [&](const std_msgs::msg::String::SharedPtr msg) {
      received_message = msg->data;
      message_received = true;
    }
  );

  // Publish empty message
  node->publishTestMessage("");

  // Spin to process callbacks
  auto start = std::chrono::steady_clock::now();
  while (!message_received &&
         (std::chrono::steady_clock::now() - start) < 2s) {
    rclcpp::spin_some(node);
    std::this_thread::sleep_for(10ms);
  }

  EXPECT_TRUE(message_received);
  EXPECT_EQ(received_message, "");
}

// Test 6: File cleanup verification
TEST_F(VoiceListenerTest, FileCleanupVerification)
{
  // Create a temporary file
  std::string temp_file = "/tmp/test_aether_cleanup.txt";
  {
    std::ofstream file(temp_file);
    file << "test content";
  }

  ASSERT_TRUE(std::filesystem::exists(temp_file));

  // Cleanup
  std::filesystem::remove(temp_file);

  EXPECT_FALSE(std::filesystem::exists(temp_file));
}

// Test 7: Transcription file reading simulation
TEST_F(VoiceListenerTest, TranscriptionFileReading)
{
  // Create a mock transcription file
  std::string test_file = "/tmp/test_transcription.txt";
  std::string test_content = "  test transcription with whitespace  \n";

  {
    std::ofstream file(test_file);
    file << test_content;
  }

  ASSERT_TRUE(std::filesystem::exists(test_file));

  // Read and trim (simulate transcription reading)
  std::ifstream file(test_file);
  std::stringstream buffer;
  buffer << file.rdbuf();
  std::string content = buffer.str();

  // Trim whitespace
  size_t start = content.find_first_not_of(" \n\r\t");
  ASSERT_NE(start, std::string::npos);

  size_t end = content.find_last_not_of(" \n\r\t");
  std::string trimmed = content.substr(start, end - start + 1);

  EXPECT_EQ(trimmed, "test transcription with whitespace");

  // Cleanup
  std::filesystem::remove(test_file);
}

// Test 8: Whisper command output mock
TEST_F(VoiceListenerTest, WhisperCommandMock)
{
  // Create a mock audio file
  std::string audio_file = "/tmp/test_audio.wav";
  {
    std::ofstream file(audio_file);
    file << "mock audio data";
  }

  ASSERT_TRUE(std::filesystem::exists(audio_file));

  // Simulate Whisper output file creation
  std::filesystem::path audio_path(audio_file);
  std::string transcript_file = "/tmp/" + audio_path.stem().string() + ".txt";

  {
    std::ofstream file(transcript_file);
    file << "mocked whisper transcription";
  }

  ASSERT_TRUE(std::filesystem::exists(transcript_file));

  // Read the mock transcription
  std::ifstream file(transcript_file);
  std::string content;
  std::getline(file, content);

  EXPECT_EQ(content, "mocked whisper transcription");

  // Cleanup
  std::filesystem::remove(audio_file);
  std::filesystem::remove(transcript_file);
}

// Main function for running tests
int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
