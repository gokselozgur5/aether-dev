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

#include <memory>
#include <string>
#include <chrono>
#include <vector>

using namespace std::chrono_literals;

// Testable dispatcher class (simplified for unit testing)
class TestableActionDispatcher : public rclcpp::Node
{
public:
  TestableActionDispatcher() : Node("testable_dispatcher")
  {
    initializeRoutes();
  }

  std::string getRouteTopic(const std::string& action, const std::string& target) const
  {
    std::string route_key = action + ":" + target;

    auto it = routes_.find(route_key);
    if (it != routes_.end()) {
      return it->second;
    }

    auto fallback_it = routes_.find(action + ":*");
    if (fallback_it != routes_.end()) {
      return fallback_it->second;
    }

    return "";
  }

  size_t getRouteCount() const
  {
    return routes_.size();
  }

private:
  void initializeRoutes()
  {
    routes_["send:airdrop"] = "/aether/actions/airdrop";
    routes_["send:file"] = "/aether/actions/send_file";
    routes_["send:message"] = "/aether/actions/send_message";

    routes_["play:music"] = "/aether/actions/play_music";
    routes_["play:video"] = "/aether/actions/play_video";
    routes_["play:podcast"] = "/aether/actions/play_podcast";
    routes_["play:*"] = "/aether/actions/play_media";

    routes_["open:app"] = "/aether/actions/open_app";
    routes_["open:application"] = "/aether/actions/open_app";
    routes_["open:file"] = "/aether/actions/open_file";
    routes_["open:url"] = "/aether/actions/open_url";
    routes_["open:browser"] = "/aether/actions/open_browser";

    routes_["close:app"] = "/aether/actions/close_app";
    routes_["close:application"] = "/aether/actions/close_app";
    routes_["close:window"] = "/aether/actions/close_window";

    routes_["stop:music"] = "/aether/actions/stop_music";
    routes_["stop:playback"] = "/aether/actions/stop_playback";
    routes_["stop:*"] = "/aether/actions/stop_media";

    routes_["set:volume"] = "/aether/actions/set_volume";
    routes_["set:brightness"] = "/aether/actions/set_brightness";
    routes_["set:timer"] = "/aether/actions/set_timer";
    routes_["set:alarm"] = "/aether/actions/set_alarm";

    routes_["get:weather"] = "/aether/actions/get_weather";
    routes_["get:time"] = "/aether/actions/get_time";
    routes_["get:date"] = "/aether/actions/get_date";

    routes_["show:notifications"] = "/aether/actions/show_notifications";
    routes_["show:calendar"] = "/aether/actions/show_calendar";
    routes_["show:reminders"] = "/aether/actions/show_reminders";

    routes_["shutdown:system"] = "/aether/actions/system_shutdown";
    routes_["restart:system"] = "/aether/actions/system_restart";
    routes_["sleep:system"] = "/aether/actions/system_sleep";
    routes_["lock:system"] = "/aether/actions/system_lock";
  }

  std::unordered_map<std::string, std::string> routes_;
};

// Test fixture
class ActionDispatcherTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    rclcpp::init(0, nullptr);
    dispatcher_ = std::make_shared<TestableActionDispatcher>();
  }

  void TearDown() override
  {
    dispatcher_.reset();
    rclcpp::shutdown();
  }

  std::shared_ptr<TestableActionDispatcher> dispatcher_;
};

// Test 1: Send airdrop routing
TEST_F(ActionDispatcherTest, SendAirdropRoute)
{
  std::string topic = dispatcher_->getRouteTopic("send", "airdrop");
  EXPECT_EQ(topic, "/aether/actions/airdrop");
}

// Test 2: Send file routing
TEST_F(ActionDispatcherTest, SendFileRoute)
{
  std::string topic = dispatcher_->getRouteTopic("send", "file");
  EXPECT_EQ(topic, "/aether/actions/send_file");
}

// Test 3: Send message routing
TEST_F(ActionDispatcherTest, SendMessageRoute)
{
  std::string topic = dispatcher_->getRouteTopic("send", "message");
  EXPECT_EQ(topic, "/aether/actions/send_message");
}

// Test 4: Play music routing
TEST_F(ActionDispatcherTest, PlayMusicRoute)
{
  std::string topic = dispatcher_->getRouteTopic("play", "music");
  EXPECT_EQ(topic, "/aether/actions/play_music");
}

// Test 5: Play video routing
TEST_F(ActionDispatcherTest, PlayVideoRoute)
{
  std::string topic = dispatcher_->getRouteTopic("play", "video");
  EXPECT_EQ(topic, "/aether/actions/play_video");
}

// Test 6: Play podcast routing
TEST_F(ActionDispatcherTest, PlayPodcastRoute)
{
  std::string topic = dispatcher_->getRouteTopic("play", "podcast");
  EXPECT_EQ(topic, "/aether/actions/play_podcast");
}

// Test 7: Play fallback for unknown target
TEST_F(ActionDispatcherTest, PlayFallbackRoute)
{
  std::string topic = dispatcher_->getRouteTopic("play", "song");
  EXPECT_EQ(topic, "/aether/actions/play_media");
}

// Test 8: Open app routing
TEST_F(ActionDispatcherTest, OpenAppRoute)
{
  std::string topic = dispatcher_->getRouteTopic("open", "app");
  EXPECT_EQ(topic, "/aether/actions/open_app");
}

// Test 9: Open application routing (synonym)
TEST_F(ActionDispatcherTest, OpenApplicationRoute)
{
  std::string topic = dispatcher_->getRouteTopic("open", "application");
  EXPECT_EQ(topic, "/aether/actions/open_app");
}

// Test 10: Open file routing
TEST_F(ActionDispatcherTest, OpenFileRoute)
{
  std::string topic = dispatcher_->getRouteTopic("open", "file");
  EXPECT_EQ(topic, "/aether/actions/open_file");
}

// Test 11: Open URL routing
TEST_F(ActionDispatcherTest, OpenUrlRoute)
{
  std::string topic = dispatcher_->getRouteTopic("open", "url");
  EXPECT_EQ(topic, "/aether/actions/open_url");
}

// Test 12: Open browser routing
TEST_F(ActionDispatcherTest, OpenBrowserRoute)
{
  std::string topic = dispatcher_->getRouteTopic("open", "browser");
  EXPECT_EQ(topic, "/aether/actions/open_browser");
}

// Test 13: Close app routing
TEST_F(ActionDispatcherTest, CloseAppRoute)
{
  std::string topic = dispatcher_->getRouteTopic("close", "app");
  EXPECT_EQ(topic, "/aether/actions/close_app");
}

// Test 14: Close window routing
TEST_F(ActionDispatcherTest, CloseWindowRoute)
{
  std::string topic = dispatcher_->getRouteTopic("close", "window");
  EXPECT_EQ(topic, "/aether/actions/close_window");
}

// Test 15: Stop music routing
TEST_F(ActionDispatcherTest, StopMusicRoute)
{
  std::string topic = dispatcher_->getRouteTopic("stop", "music");
  EXPECT_EQ(topic, "/aether/actions/stop_music");
}

// Test 16: Stop playback routing
TEST_F(ActionDispatcherTest, StopPlaybackRoute)
{
  std::string topic = dispatcher_->getRouteTopic("stop", "playback");
  EXPECT_EQ(topic, "/aether/actions/stop_playback");
}

// Test 17: Stop fallback for unknown target
TEST_F(ActionDispatcherTest, StopFallbackRoute)
{
  std::string topic = dispatcher_->getRouteTopic("stop", "everything");
  EXPECT_EQ(topic, "/aether/actions/stop_media");
}

// Test 18: Set volume routing
TEST_F(ActionDispatcherTest, SetVolumeRoute)
{
  std::string topic = dispatcher_->getRouteTopic("set", "volume");
  EXPECT_EQ(topic, "/aether/actions/set_volume");
}

// Test 19: Set brightness routing
TEST_F(ActionDispatcherTest, SetBrightnessRoute)
{
  std::string topic = dispatcher_->getRouteTopic("set", "brightness");
  EXPECT_EQ(topic, "/aether/actions/set_brightness");
}

// Test 20: Set timer routing
TEST_F(ActionDispatcherTest, SetTimerRoute)
{
  std::string topic = dispatcher_->getRouteTopic("set", "timer");
  EXPECT_EQ(topic, "/aether/actions/set_timer");
}

// Test 21: Set alarm routing
TEST_F(ActionDispatcherTest, SetAlarmRoute)
{
  std::string topic = dispatcher_->getRouteTopic("set", "alarm");
  EXPECT_EQ(topic, "/aether/actions/set_alarm");
}

// Test 22: Get weather routing
TEST_F(ActionDispatcherTest, GetWeatherRoute)
{
  std::string topic = dispatcher_->getRouteTopic("get", "weather");
  EXPECT_EQ(topic, "/aether/actions/get_weather");
}

// Test 23: Get time routing
TEST_F(ActionDispatcherTest, GetTimeRoute)
{
  std::string topic = dispatcher_->getRouteTopic("get", "time");
  EXPECT_EQ(topic, "/aether/actions/get_time");
}

// Test 24: Get date routing
TEST_F(ActionDispatcherTest, GetDateRoute)
{
  std::string topic = dispatcher_->getRouteTopic("get", "date");
  EXPECT_EQ(topic, "/aether/actions/get_date");
}

// Test 25: Show notifications routing
TEST_F(ActionDispatcherTest, ShowNotificationsRoute)
{
  std::string topic = dispatcher_->getRouteTopic("show", "notifications");
  EXPECT_EQ(topic, "/aether/actions/show_notifications");
}

// Test 26: Show calendar routing
TEST_F(ActionDispatcherTest, ShowCalendarRoute)
{
  std::string topic = dispatcher_->getRouteTopic("show", "calendar");
  EXPECT_EQ(topic, "/aether/actions/show_calendar");
}

// Test 27: Show reminders routing
TEST_F(ActionDispatcherTest, ShowRemindersRoute)
{
  std::string topic = dispatcher_->getRouteTopic("show", "reminders");
  EXPECT_EQ(topic, "/aether/actions/show_reminders");
}

// Test 28: Shutdown system routing
TEST_F(ActionDispatcherTest, ShutdownSystemRoute)
{
  std::string topic = dispatcher_->getRouteTopic("shutdown", "system");
  EXPECT_EQ(topic, "/aether/actions/system_shutdown");
}

// Test 29: Restart system routing
TEST_F(ActionDispatcherTest, RestartSystemRoute)
{
  std::string topic = dispatcher_->getRouteTopic("restart", "system");
  EXPECT_EQ(topic, "/aether/actions/system_restart");
}

// Test 30: Sleep system routing
TEST_F(ActionDispatcherTest, SleepSystemRoute)
{
  std::string topic = dispatcher_->getRouteTopic("sleep", "system");
  EXPECT_EQ(topic, "/aether/actions/system_sleep");
}

// Test 31: Lock system routing
TEST_F(ActionDispatcherTest, LockSystemRoute)
{
  std::string topic = dispatcher_->getRouteTopic("lock", "system");
  EXPECT_EQ(topic, "/aether/actions/system_lock");
}

// Test 32: Unsupported action
TEST_F(ActionDispatcherTest, UnsupportedAction)
{
  std::string topic = dispatcher_->getRouteTopic("dance", "tango");
  EXPECT_TRUE(topic.empty());
}

// Test 33: Unsupported target for send
TEST_F(ActionDispatcherTest, UnsupportedSendTarget)
{
  std::string topic = dispatcher_->getRouteTopic("send", "rocket");
  EXPECT_TRUE(topic.empty());
}

// Test 34: Unsupported target for open (no fallback)
TEST_F(ActionDispatcherTest, UnsupportedOpenTarget)
{
  std::string topic = dispatcher_->getRouteTopic("open", "unknown");
  EXPECT_TRUE(topic.empty());
}

// Test 35: Empty action
TEST_F(ActionDispatcherTest, EmptyAction)
{
  std::string topic = dispatcher_->getRouteTopic("", "target");
  EXPECT_TRUE(topic.empty());
}

// Test 36: Empty target with valid action (no wildcard)
TEST_F(ActionDispatcherTest, EmptyTargetNoWildcard)
{
  std::string topic = dispatcher_->getRouteTopic("send", "");
  EXPECT_TRUE(topic.empty());
}

// Test 37: Empty target with wildcard support
TEST_F(ActionDispatcherTest, EmptyTargetWithWildcard)
{
  std::string topic = dispatcher_->getRouteTopic("play", "");
  EXPECT_EQ(topic, "/aether/actions/play_media");  // Should fall back to play:*
}

// Test 38: Route count validation
TEST_F(ActionDispatcherTest, RouteCountValidation)
{
  size_t count = dispatcher_->getRouteCount();
  EXPECT_GT(count, 30);  // We have more than 30 routes defined
}

// Test 39: Case sensitivity check (should be case-sensitive by default)
TEST_F(ActionDispatcherTest, CaseSensitivity)
{
  std::string topic = dispatcher_->getRouteTopic("PLAY", "music");
  EXPECT_TRUE(topic.empty());  // Should not match due to case
}

// Test 40: Multiple fallback resolution
TEST_F(ActionDispatcherTest, StopUnknownTarget)
{
  std::string topic = dispatcher_->getRouteTopic("stop", "recording");
  EXPECT_EQ(topic, "/aether/actions/stop_media");  // Should use stop:* fallback
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
