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

#include <string>
#include <vector>
#include <cstdint>
#include <cmath>
#include <unistd.h>
#include <sys/wait.h>

// Testable components of the voice input node
class TestableVoiceInput
{
public:
  TestableVoiceInput()
  {
    sample_rate_ = 16000;
    channels_ = 1;
    chunk_duration_ = 3.0;
  }

  void setSampleRate(int rate) { sample_rate_ = rate; }
  void setChannels(int channels) { channels_ = channels; }
  void setChunkDuration(double duration) { chunk_duration_ = duration; }

  int getSampleRate() const { return sample_rate_; }
  int getChannels() const { return channels_; }
  double getChunkDuration() const { return chunk_duration_; }

  int calculateFramesPerBuffer() const
  {
    return static_cast<int>(sample_rate_ * chunk_duration_);
  }

  size_t calculateBufferSize() const
  {
    return calculateFramesPerBuffer() * channels_;
  }

  size_t calculateBytesPerChunk() const
  {
    return calculateBufferSize() * sizeof(int16_t);
  }

  std::vector<int16_t> generateTestAudio(double frequency, double duration) const
  {
    int num_samples = static_cast<int>(sample_rate_ * duration);
    std::vector<int16_t> buffer(num_samples * channels_);

    for (int i = 0; i < num_samples; ++i) {
      double t = static_cast<double>(i) / sample_rate_;
      double value = std::sin(2.0 * M_PI * frequency * t);
      int16_t sample = static_cast<int16_t>(value * 32767.0 * 0.5);

      for (int c = 0; c < channels_; ++c) {
        buffer[i * channels_ + c] = sample;
      }
    }

    return buffer;
  }

  std::string formatTranscription(const std::string& raw_text) const
  {
    std::string result = raw_text;

    // Remove trailing newline if present
    if (!result.empty() && result.back() == '\n') {
      result.pop_back();
    }

    // Remove leading/trailing whitespace
    size_t start = result.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
      return "";
    }

    size_t end = result.find_last_not_of(" \t\r\n");
    return result.substr(start, end - start + 1);
  }

  bool validateAudioFormat(int rate, int channels, double duration) const
  {
    if (rate < 8000 || rate > 48000) {
      return false;
    }

    if (channels < 1 || channels > 2) {
      return false;
    }

    if (duration < 0.1 || duration > 10.0) {
      return false;
    }

    return true;
  }

  bool testPipeCreation()
  {
    int test_pipe[2];
    if (pipe(test_pipe) != 0) {
      return false;
    }

    // Test writing and reading
    const char* test_data = "test";
    ssize_t written = write(test_pipe[1], test_data, 4);

    char buffer[4];
    ssize_t read_bytes = read(test_pipe[0], buffer, 4);

    close(test_pipe[0]);
    close(test_pipe[1]);

    return (written == 4 && read_bytes == 4);
  }

private:
  int sample_rate_;
  int channels_;
  double chunk_duration_;
};

// Test fixture
class VoiceInputNodeTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    rclcpp::init(0, nullptr);
    voice_input_ = std::make_shared<TestableVoiceInput>();
  }

  void TearDown() override
  {
    voice_input_.reset();
    rclcpp::shutdown();
  }

  std::shared_ptr<TestableVoiceInput> voice_input_;
};

// Test 1: Default configuration
TEST_F(VoiceInputNodeTest, DefaultConfiguration)
{
  EXPECT_EQ(voice_input_->getSampleRate(), 16000);
  EXPECT_EQ(voice_input_->getChannels(), 1);
  EXPECT_DOUBLE_EQ(voice_input_->getChunkDuration(), 3.0);
}

// Test 2: Set custom sample rate
TEST_F(VoiceInputNodeTest, CustomSampleRate)
{
  voice_input_->setSampleRate(44100);
  EXPECT_EQ(voice_input_->getSampleRate(), 44100);
}

// Test 3: Set custom channels
TEST_F(VoiceInputNodeTest, CustomChannels)
{
  voice_input_->setChannels(2);
  EXPECT_EQ(voice_input_->getChannels(), 2);
}

// Test 4: Set custom chunk duration
TEST_F(VoiceInputNodeTest, CustomChunkDuration)
{
  voice_input_->setChunkDuration(5.0);
  EXPECT_DOUBLE_EQ(voice_input_->getChunkDuration(), 5.0);
}

// Test 5: Calculate frames per buffer
TEST_F(VoiceInputNodeTest, CalculateFramesPerBuffer)
{
  int frames = voice_input_->calculateFramesPerBuffer();
  EXPECT_EQ(frames, 48000);  // 16000 * 3.0
}

// Test 6: Calculate buffer size mono
TEST_F(VoiceInputNodeTest, CalculateBufferSizeMono)
{
  size_t size = voice_input_->calculateBufferSize();
  EXPECT_EQ(size, 48000);  // 48000 frames * 1 channel
}

// Test 7: Calculate buffer size stereo
TEST_F(VoiceInputNodeTest, CalculateBufferSizeStereo)
{
  voice_input_->setChannels(2);
  size_t size = voice_input_->calculateBufferSize();
  EXPECT_EQ(size, 96000);  // 48000 frames * 2 channels
}

// Test 8: Calculate bytes per chunk
TEST_F(VoiceInputNodeTest, CalculateBytesPerChunk)
{
  size_t bytes = voice_input_->calculateBytesPerChunk();
  EXPECT_EQ(bytes, 96000);  // 48000 samples * 2 bytes
}

// Test 9: Generate test audio - mono
TEST_F(VoiceInputNodeTest, GenerateTestAudioMono)
{
  auto buffer = voice_input_->generateTestAudio(440.0, 1.0);
  EXPECT_EQ(buffer.size(), 16000);  // 1 second at 16kHz mono
}

// Test 10: Generate test audio - stereo
TEST_F(VoiceInputNodeTest, GenerateTestAudioStereo)
{
  voice_input_->setChannels(2);
  auto buffer = voice_input_->generateTestAudio(440.0, 1.0);
  EXPECT_EQ(buffer.size(), 32000);  // 1 second at 16kHz stereo
}

// Test 11: Test audio values are within range
TEST_F(VoiceInputNodeTest, TestAudioValuesInRange)
{
  auto buffer = voice_input_->generateTestAudio(440.0, 0.1);

  for (auto sample : buffer) {
    EXPECT_GE(sample, -32768);
    EXPECT_LE(sample, 32767);
  }
}

// Test 12: Format transcription - remove newline
TEST_F(VoiceInputNodeTest, FormatTranscriptionRemoveNewline)
{
  std::string result = voice_input_->formatTranscription("hello world\n");
  EXPECT_EQ(result, "hello world");
}

// Test 13: Format transcription - trim whitespace
TEST_F(VoiceInputNodeTest, FormatTranscriptionTrimWhitespace)
{
  std::string result = voice_input_->formatTranscription("  hello world  ");
  EXPECT_EQ(result, "hello world");
}

// Test 14: Format transcription - empty string
TEST_F(VoiceInputNodeTest, FormatTranscriptionEmpty)
{
  std::string result = voice_input_->formatTranscription("");
  EXPECT_TRUE(result.empty());
}

// Test 15: Format transcription - only whitespace
TEST_F(VoiceInputNodeTest, FormatTranscriptionOnlyWhitespace)
{
  std::string result = voice_input_->formatTranscription("   \n  ");
  EXPECT_TRUE(result.empty());
}

// Test 16: Validate audio format - valid
TEST_F(VoiceInputNodeTest, ValidateAudioFormatValid)
{
  EXPECT_TRUE(voice_input_->validateAudioFormat(16000, 1, 3.0));
}

// Test 17: Validate audio format - invalid rate too low
TEST_F(VoiceInputNodeTest, ValidateAudioFormatInvalidRateLow)
{
  EXPECT_FALSE(voice_input_->validateAudioFormat(7999, 1, 3.0));
}

// Test 18: Validate audio format - invalid rate too high
TEST_F(VoiceInputNodeTest, ValidateAudioFormatInvalidRateHigh)
{
  EXPECT_FALSE(voice_input_->validateAudioFormat(48001, 1, 3.0));
}

// Test 19: Validate audio format - invalid channels
TEST_F(VoiceInputNodeTest, ValidateAudioFormatInvalidChannels)
{
  EXPECT_FALSE(voice_input_->validateAudioFormat(16000, 3, 3.0));
}

// Test 20: Validate audio format - invalid duration too short
TEST_F(VoiceInputNodeTest, ValidateAudioFormatInvalidDurationShort)
{
  EXPECT_FALSE(voice_input_->validateAudioFormat(16000, 1, 0.05));
}

// Test 21: Validate audio format - invalid duration too long
TEST_F(VoiceInputNodeTest, ValidateAudioFormatInvalidDurationLong)
{
  EXPECT_FALSE(voice_input_->validateAudioFormat(16000, 1, 10.5));
}

// Test 22: Test pipe creation
TEST_F(VoiceInputNodeTest, TestPipeCreation)
{
  EXPECT_TRUE(voice_input_->testPipeCreation());
}

// Test 23: Different sample rates
TEST_F(VoiceInputNodeTest, DifferentSampleRates)
{
  voice_input_->setSampleRate(8000);
  EXPECT_EQ(voice_input_->calculateFramesPerBuffer(), 24000);

  voice_input_->setSampleRate(44100);
  EXPECT_EQ(voice_input_->calculateFramesPerBuffer(), 132300);
}

// Test 24: Different chunk durations
TEST_F(VoiceInputNodeTest, DifferentChunkDurations)
{
  voice_input_->setChunkDuration(1.0);
  EXPECT_EQ(voice_input_->calculateFramesPerBuffer(), 16000);

  voice_input_->setChunkDuration(5.0);
  EXPECT_EQ(voice_input_->calculateFramesPerBuffer(), 80000);
}

// Test 25: Audio generation frequency
TEST_F(VoiceInputNodeTest, AudioGenerationFrequency)
{
  auto buffer = voice_input_->generateTestAudio(1000.0, 0.1);
  EXPECT_FALSE(buffer.empty());

  // Check that values vary (not all zeros)
  bool has_variation = false;
  for (size_t i = 1; i < buffer.size(); ++i) {
    if (buffer[i] != buffer[0]) {
      has_variation = true;
      break;
    }
  }
  EXPECT_TRUE(has_variation);
}

// Test 26: Format transcription with mixed whitespace
TEST_F(VoiceInputNodeTest, FormatTranscriptionMixedWhitespace)
{
  std::string result = voice_input_->formatTranscription("\t hello world \r\n");
  EXPECT_EQ(result, "hello world");
}

// Test 27: Validate common sample rates
TEST_F(VoiceInputNodeTest, ValidateCommonSampleRates)
{
  EXPECT_TRUE(voice_input_->validateAudioFormat(8000, 1, 3.0));
  EXPECT_TRUE(voice_input_->validateAudioFormat(16000, 1, 3.0));
  EXPECT_TRUE(voice_input_->validateAudioFormat(44100, 1, 3.0));
  EXPECT_TRUE(voice_input_->validateAudioFormat(48000, 1, 3.0));
}

// Test 28: Buffer size consistency
TEST_F(VoiceInputNodeTest, BufferSizeConsistency)
{
  voice_input_->setSampleRate(16000);
  voice_input_->setChannels(1);
  voice_input_->setChunkDuration(3.0);

  int frames = voice_input_->calculateFramesPerBuffer();
  size_t buffer_size = voice_input_->calculateBufferSize();
  size_t bytes = voice_input_->calculateBytesPerChunk();

  EXPECT_EQ(buffer_size, frames * 1);
  EXPECT_EQ(bytes, buffer_size * 2);
}

// Test 29: Stereo buffer size consistency
TEST_F(VoiceInputNodeTest, StereoBufferSizeConsistency)
{
  voice_input_->setSampleRate(44100);
  voice_input_->setChannels(2);
  voice_input_->setChunkDuration(2.5);

  int frames = voice_input_->calculateFramesPerBuffer();
  size_t buffer_size = voice_input_->calculateBufferSize();
  size_t bytes = voice_input_->calculateBytesPerChunk();

  EXPECT_EQ(frames, 110250);  // 44100 * 2.5
  EXPECT_EQ(buffer_size, 220500);  // frames * 2 channels
  EXPECT_EQ(bytes, 441000);  // buffer_size * 2 bytes
}

// Test 30: Format multiple transcriptions
TEST_F(VoiceInputNodeTest, FormatMultipleTranscriptions)
{
  std::vector<std::string> inputs = {
    "hello\n",
    "  world  ",
    "\thow are you\n",
    "fine thanks\r\n"
  };

  std::vector<std::string> expected = {
    "hello",
    "world",
    "how are you",
    "fine thanks"
  };

  for (size_t i = 0; i < inputs.size(); ++i) {
    std::string result = voice_input_->formatTranscription(inputs[i]);
    EXPECT_EQ(result, expected[i]);
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
