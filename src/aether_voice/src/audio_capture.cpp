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

#include "aether_voice/audio_capture.hpp"
#include <sstream>

namespace aether_voice
{

AudioCapture::AudioCapture()
{
}

AudioCapture::~AudioCapture()
{
  stop();

  if (stream_) {
    Pa_CloseStream(stream_);
    stream_ = nullptr;
  }

  if (pa_initialized_) {
    Pa_Terminate();
    pa_initialized_ = false;
  }
}

bool AudioCapture::initialize(const AudioConfig& config)
{
  // Initialize PortAudio
  if (!pa_initialized_) {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
      last_error_ = std::string("PortAudio initialization failed: ") + Pa_GetErrorText(err);
      return false;
    }
    pa_initialized_ = true;
  }

  // Store configuration
  config_ = config;

  // Get default input device
  device_index_ = Pa_GetDefaultInputDevice();
  if (device_index_ == paNoDevice) {
    last_error_ = "No default input device found";
    return false;
  }

  // Get device info
  const PaDeviceInfo* device_info = Pa_GetDeviceInfo(device_index_);
  if (!device_info) {
    last_error_ = "Failed to get device information";
    return false;
  }

  // Setup input parameters
  PaStreamParameters input_params;
  input_params.device = device_index_;
  input_params.channelCount = config_.channels;
  input_params.sampleFormat = config_.sample_format;
  input_params.suggestedLatency = (config_.suggested_latency > 0.0)
    ? config_.suggested_latency
    : device_info->defaultLowInputLatency;
  input_params.hostApiSpecificStreamInfo = nullptr;

  // Open the stream (but don't start it yet)
  PaError err = Pa_OpenStream(
    &stream_,
    &input_params,    // Input parameters
    nullptr,          // No output
    config_.sample_rate,
    config_.frames_per_buffer,
    paClipOff,        // Don't clip samples
    nullptr,          // No callback yet (will be set in start())
    nullptr           // No user data yet
  );

  if (err != paNoError) {
    last_error_ = std::string("Failed to open stream: ") + Pa_GetErrorText(err);
    stream_ = nullptr;
    return false;
  }

  initialized_ = true;
  return true;
}

bool AudioCapture::start(AudioCallback callback, void* user_data)
{
  if (!initialized_ || !stream_) {
    last_error_ = "AudioCapture not initialized. Call initialize() first.";
    return false;
  }

  if (isActive()) {
    last_error_ = "Stream is already active";
    return false;
  }

  // Store callback and user data
  user_callback_ = callback;
  user_data_ = user_data;

  // Close the stream and reopen with callback
  Pa_CloseStream(stream_);
  stream_ = nullptr;

  // Get device info again
  const PaDeviceInfo* device_info = Pa_GetDeviceInfo(device_index_);

  // Setup input parameters
  PaStreamParameters input_params;
  input_params.device = device_index_;
  input_params.channelCount = config_.channels;
  input_params.sampleFormat = config_.sample_format;
  input_params.suggestedLatency = (config_.suggested_latency > 0.0)
    ? config_.suggested_latency
    : device_info->defaultLowInputLatency;
  input_params.hostApiSpecificStreamInfo = nullptr;

  // Open stream with callback
  PaError err = Pa_OpenStream(
    &stream_,
    &input_params,
    nullptr,
    config_.sample_rate,
    config_.frames_per_buffer,
    paClipOff,
    &AudioCapture::portAudioCallback,
    this  // Pass 'this' pointer as user data
  );

  if (err != paNoError) {
    last_error_ = std::string("Failed to open stream with callback: ") + Pa_GetErrorText(err);
    stream_ = nullptr;
    return false;
  }

  // Start the stream
  err = Pa_StartStream(stream_);
  if (err != paNoError) {
    last_error_ = std::string("Failed to start stream: ") + Pa_GetErrorText(err);
    Pa_CloseStream(stream_);
    stream_ = nullptr;
    return false;
  }

  return true;
}

bool AudioCapture::stop()
{
  if (!stream_) {
    return true;  // Already stopped
  }

  if (isActive()) {
    PaError err = Pa_StopStream(stream_);
    if (err != paNoError) {
      last_error_ = std::string("Failed to stop stream: ") + Pa_GetErrorText(err);
      return false;
    }
  }

  return true;
}

bool AudioCapture::isActive() const
{
  if (!stream_) {
    return false;
  }

  PaError err = Pa_IsStreamActive(stream_);
  return (err == 1);  // 1 means active
}

std::string AudioCapture::getDeviceInfo() const
{
  if (device_index_ == paNoDevice) {
    return "No device selected";
  }

  const PaDeviceInfo* info = Pa_GetDeviceInfo(device_index_);
  if (!info) {
    return "Device information unavailable";
  }

  std::ostringstream oss;
  oss << "Device: " << info->name << "\n"
      << "  Max input channels: " << info->maxInputChannels << "\n"
      << "  Default sample rate: " << info->defaultSampleRate << " Hz\n"
      << "  Default low latency: " << info->defaultLowInputLatency << " s\n"
      << "  Default high latency: " << info->defaultHighInputLatency << " s";

  return oss.str();
}

std::vector<std::string> AudioCapture::listInputDevices()
{
  std::vector<std::string> devices;

  // Initialize PortAudio temporarily if not already initialized
  bool temp_init = false;
  if (Pa_GetVersion() == 0) {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
      return devices;
    }
    temp_init = true;
  }

  int num_devices = Pa_GetDeviceCount();
  if (num_devices < 0) {
    if (temp_init) Pa_Terminate();
    return devices;
  }

  for (int i = 0; i < num_devices; i++) {
    const PaDeviceInfo* info = Pa_GetDeviceInfo(i);
    if (info && info->maxInputChannels > 0) {
      std::ostringstream oss;
      oss << "[" << i << "] " << info->name
          << " (channels: " << info->maxInputChannels
          << ", rate: " << info->defaultSampleRate << " Hz)";
      devices.push_back(oss.str());
    }
  }

  if (temp_init) {
    Pa_Terminate();
  }

  return devices;
}

int AudioCapture::portAudioCallback(
  const void* input_buffer,
  void* output_buffer,
  unsigned long frame_count,
  const PaStreamCallbackTimeInfo* time_info,
  PaStreamCallbackFlags status_flags,
  void* user_data
)
{
  (void)output_buffer;  // Unused
  (void)time_info;      // Unused

  // Get the AudioCapture instance
  AudioCapture* self = static_cast<AudioCapture*>(user_data);

  // Check for input overflow/underflow
  if (status_flags & paInputOverflow) {
    // Input overflow occurred - some samples were dropped
    // Log this if needed, but continue processing
  }

  // Call user callback
  if (self->user_callback_) {
    const int16_t* audio_data = static_cast<const int16_t*>(input_buffer);
    bool should_continue = self->user_callback_(
      audio_data,
      frame_count,
      self->user_data_
    );

    // Return paContinue to keep streaming, paComplete to stop
    return should_continue ? paContinue : paComplete;
  }

  // No callback registered - stop streaming
  return paComplete;
}

}  // namespace aether_voice
