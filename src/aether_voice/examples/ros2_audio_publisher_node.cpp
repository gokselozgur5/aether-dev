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

/**
 * @file ros2_audio_publisher_node.cpp
 * @brief Example ROS2 node using AudioCapture to publish raw audio data
 *
 * This demonstrates how to integrate the AudioCapture class into a ROS2 node.
 */

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/int16_multi_array.hpp>
#include "aether_voice/audio_capture.hpp"

using namespace aether_voice;

class AudioPublisherNode : public rclcpp::Node
{
public:
  AudioPublisherNode() : Node("audio_publisher_node")
  {
    RCLCPP_INFO(this->get_logger(), "Initializing Audio Publisher Node");

    // Declare parameters
    this->declare_parameter<int>("sample_rate", 16000);
    this->declare_parameter<int>("channels", 1);
    this->declare_parameter<int>("frames_per_buffer", 1024);
    this->declare_parameter<std::string>("topic_name", "/audio/raw");

    // Get parameters
    int sample_rate = this->get_parameter("sample_rate").as_int();
    int channels = this->get_parameter("channels").as_int();
    int frames_per_buffer = this->get_parameter("frames_per_buffer").as_int();
    std::string topic_name = this->get_parameter("topic_name").as_string();

    // Create publisher
    publisher_ = this->create_publisher<std_msgs::msg::Int16MultiArray>(topic_name, 10);

    // Configure audio
    AudioConfig config;
    config.sample_rate = sample_rate;
    config.channels = channels;
    config.frames_per_buffer = frames_per_buffer;

    // Initialize audio capture
    if (!audio_capture_.initialize(config)) {
      RCLCPP_FATAL(
        this->get_logger(),
        "Failed to initialize audio: %s",
        audio_capture_.getLastError().c_str()
      );
      throw std::runtime_error("Audio initialization failed");
    }

    RCLCPP_INFO(this->get_logger(), "Audio device info:\n%s",
                audio_capture_.getDeviceInfo().c_str());

    // Start capturing with callback
    auto callback = [this](const int16_t* data, size_t frame_count, void* user_data) {
      return this->audioCallback(data, frame_count, user_data);
    };

    if (!audio_capture_.start(callback, this)) {
      RCLCPP_FATAL(
        this->get_logger(),
        "Failed to start audio: %s",
        audio_capture_.getLastError().c_str()
      );
      throw std::runtime_error("Audio start failed");
    }

    RCLCPP_INFO(
      this->get_logger(),
      "Publishing audio to '%s' at %d Hz, %d channel(s)",
      topic_name.c_str(),
      sample_rate,
      channels
    );
  }

  ~AudioPublisherNode()
  {
    RCLCPP_INFO(this->get_logger(), "Shutting down Audio Publisher Node");
    audio_capture_.stop();

    RCLCPP_INFO(
      this->get_logger(),
      "Published %zu audio messages",
      message_count_.load()
    );
  }

private:
  bool audioCallback(const int16_t* data, size_t frame_count, void* user_data)
  {
    // Create and populate message
    auto msg = std_msgs::msg::Int16MultiArray();
    msg.data.assign(data, data + frame_count);

    // Add metadata in layout
    msg.layout.dim.resize(2);
    msg.layout.dim[0].label = "channels";
    msg.layout.dim[0].size = audio_capture_.getConfig().channels;
    msg.layout.dim[0].stride = frame_count;
    msg.layout.dim[1].label = "frames";
    msg.layout.dim[1].size = frame_count / audio_capture_.getConfig().channels;
    msg.layout.dim[1].stride = audio_capture_.getConfig().channels;

    // Publish
    publisher_->publish(msg);
    message_count_++;

    // Log every 100 messages
    if (message_count_ % 100 == 0) {
      RCLCPP_INFO(
        this->get_logger(),
        "Published %zu messages (%zu frames total)",
        message_count_.load(),
        message_count_.load() * frame_count
      );
    }

    return rclcpp::ok();  // Continue while ROS is running
  }

  AudioCapture audio_capture_;
  rclcpp::Publisher<std_msgs::msg::Int16MultiArray>::SharedPtr publisher_;
  std::atomic<size_t> message_count_{0};
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);

  try {
    auto node = std::make_shared<AudioPublisherNode>();
    rclcpp::spin(node);
  } catch (const std::exception& e) {
    RCLCPP_FATAL(
      rclcpp::get_logger("audio_publisher_node"),
      "Fatal error: %s",
      e.what()
    );
    rclcpp::shutdown();
    return 1;
  }

  rclcpp::shutdown();
  return 0;
}
