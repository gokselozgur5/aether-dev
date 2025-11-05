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

#include "aether_voice/whisper_bridge.hpp"

#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <cstring>
#include <chrono>
#include <sstream>
#include <algorithm>
#include <iostream>

namespace aether_voice
{

WhisperBridge::WhisperBridge(const WhisperBridgeConfig& config)
: config_(config)
{
}

WhisperBridge::~WhisperBridge()
{
  stop();
}

bool WhisperBridge::start()
{
  std::lock_guard<std::mutex> lock(restart_mutex_);

  if (running_.load()) {
    setLastError("Bridge already running");
    return false;
  }

  if (!launchSubprocess()) {
    return false;
  }

  // Start background threads
  should_stop_.store(false);
  stdout_thread_ = std::make_unique<std::thread>(&WhisperBridge::stdoutReaderThread, this);
  stderr_thread_ = std::make_unique<std::thread>(&WhisperBridge::stderrReaderThread, this);
  monitor_thread_ = std::make_unique<std::thread>(&WhisperBridge::monitorThread, this);

  running_.store(true);
  return true;
}

bool WhisperBridge::stop()
{
  if (!running_.load()) {
    return true;
  }

  should_stop_.store(true);

  // Close stdin to signal subprocess to exit
  if (stdin_fd_ >= 0) {
    close(stdin_fd_);
    stdin_fd_ = -1;
  }

  // Give subprocess time to exit gracefully
  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  // Kill subprocess if still running
  if (pid_ > 0) {
    killSubprocess(false);  // SIGTERM first

    // Wait up to 2 seconds for graceful exit
    for (int i = 0; i < 20; ++i) {
      int status;
      pid_t result = waitpid(pid_, &status, WNOHANG);
      if (result == pid_) {
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Force kill if still alive
    int status;
    pid_t result = waitpid(pid_, &status, WNOHANG);
    if (result == 0) {
      killSubprocess(true);  // SIGKILL
      waitpid(pid_, &status, 0);
    }

    pid_ = -1;
  }

  // Wait for threads to finish
  if (stdout_thread_ && stdout_thread_->joinable()) {
    stdout_thread_->join();
  }
  if (stderr_thread_ && stderr_thread_->joinable()) {
    stderr_thread_->join();
  }
  if (monitor_thread_ && monitor_thread_->joinable()) {
    monitor_thread_->join();
  }

  // Close remaining file descriptors
  if (stdout_fd_ >= 0) {
    close(stdout_fd_);
    stdout_fd_ = -1;
  }
  if (stderr_fd_ >= 0) {
    close(stderr_fd_);
    stderr_fd_ = -1;
  }

  running_.store(false);
  return true;
}

bool WhisperBridge::isRunning() const
{
  return running_.load();
}

bool WhisperBridge::writeAudio(const std::vector<int16_t>& audio_data)
{
  if (!running_.load()) {
    if (config_.auto_restart && !isMaxRestartsExceeded()) {
      if (!restartSubprocess()) {
        setLastError("Failed to restart subprocess");
        return false;
      }
    } else {
      setLastError("Subprocess not running");
      return false;
    }
  }

  if (stdin_fd_ < 0) {
    setLastError("Stdin pipe not open");
    return false;
  }

  // Write raw PCM data to subprocess stdin
  const uint8_t* data = reinterpret_cast<const uint8_t*>(audio_data.data());
  size_t bytes_to_write = audio_data.size() * sizeof(int16_t);
  size_t bytes_written = 0;

  while (bytes_written < bytes_to_write) {
    ssize_t result = write(stdin_fd_, data + bytes_written, bytes_to_write - bytes_written);

    if (result < 0) {
      if (errno == EINTR) {
        continue;  // Interrupted, retry
      } else if (errno == EPIPE) {
        setLastError("Broken pipe - subprocess crashed");
        running_.store(false);
        return false;
      } else {
        setLastError(std::string("Write failed: ") + strerror(errno));
        return false;
      }
    }

    bytes_written += result;
  }

  return true;
}

bool WhisperBridge::readText(std::string& text)
{
  std::unique_lock<std::mutex> lock(stdout_mutex_);

  if (stdout_buffer_.empty()) {
    return false;
  }

  text = stdout_buffer_.front();
  stdout_buffer_.pop_front();
  return true;
}

std::vector<std::string> WhisperBridge::getStderrLines(size_t max_lines) const
{
  std::lock_guard<std::mutex> lock(stderr_mutex_);

  std::vector<std::string> result;

  size_t count = max_lines == 0 ? stderr_buffer_.size() : std::min(max_lines, stderr_buffer_.size());

  auto it = stderr_buffer_.end() - count;
  for (; it != stderr_buffer_.end(); ++it) {
    result.push_back(*it);
  }

  return result;
}

std::string WhisperBridge::getLastError() const
{
  std::lock_guard<std::mutex> lock(error_mutex_);
  return last_error_;
}

bool WhisperBridge::isMaxRestartsExceeded() const
{
  return restart_count_.load() >= config_.max_restart_attempts;
}

bool WhisperBridge::launchSubprocess()
{
  // Validate script exists and is accessible
  if (access(config_.script_path.c_str(), F_OK) != 0) {
    setLastError(std::string("Script not found: ") + config_.script_path);
    return false;
  }

  if (access(config_.script_path.c_str(), R_OK) != 0) {
    setLastError(std::string("Script not readable: ") + config_.script_path);
    return false;
  }

  // Create pipes: [read_end, write_end]
  int stdin_pipe[2];
  int stdout_pipe[2];
  int stderr_pipe[2];

  if (pipe(stdin_pipe) < 0 || pipe(stdout_pipe) < 0 || pipe(stderr_pipe) < 0) {
    setLastError(std::string("Failed to create pipes: ") + strerror(errno));
    return false;
  }

  pid_ = fork();

  if (pid_ < 0) {
    setLastError(std::string("Fork failed: ") + strerror(errno));
    close(stdin_pipe[0]);
    close(stdin_pipe[1]);
    close(stdout_pipe[0]);
    close(stdout_pipe[1]);
    close(stderr_pipe[0]);
    close(stderr_pipe[1]);
    return false;
  }

  if (pid_ == 0) {
    // Child process

    // Redirect stdin, stdout, stderr
    dup2(stdin_pipe[0], STDIN_FILENO);
    dup2(stdout_pipe[1], STDOUT_FILENO);
    dup2(stderr_pipe[1], STDERR_FILENO);

    // Close unused pipe ends
    close(stdin_pipe[0]);
    close(stdin_pipe[1]);
    close(stdout_pipe[0]);
    close(stdout_pipe[1]);
    close(stderr_pipe[0]);
    close(stderr_pipe[1]);

    // Build command arguments
    std::string sample_rate_str = std::to_string(config_.sample_rate);

    const char* args[] = {
      config_.python_executable.c_str(),
      config_.script_path.c_str(),
      "base",  // model name
      sample_rate_str.c_str(),
      "3.0",   // chunk duration
      nullptr
    };

    execvp(args[0], const_cast<char* const*>(args));

    // If exec fails
    std::cerr << "Failed to exec: " << strerror(errno) << std::endl;
    _exit(1);
  }

  // Parent process

  // Close unused pipe ends
  close(stdin_pipe[0]);
  close(stdout_pipe[1]);
  close(stderr_pipe[1]);

  stdin_fd_ = stdin_pipe[1];
  stdout_fd_ = stdout_pipe[0];
  stderr_fd_ = stderr_pipe[0];

  // Set non-blocking mode for stdout and stderr
  fcntl(stdout_fd_, F_SETFL, O_NONBLOCK);
  fcntl(stderr_fd_, F_SETFL, O_NONBLOCK);

  return true;
}

void WhisperBridge::killSubprocess(bool force)
{
  if (pid_ > 0) {
    kill(pid_, force ? SIGKILL : SIGTERM);
  }
}

bool WhisperBridge::restartSubprocess()
{
  std::lock_guard<std::mutex> lock(restart_mutex_);

  if (isMaxRestartsExceeded()) {
    setLastError("Max restart attempts exceeded");
    return false;
  }

  // Enforce restart delay
  auto now = std::chrono::steady_clock::now();
  auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
    now - last_restart_time_
  ).count();

  if (elapsed < config_.restart_delay_ms) {
    std::this_thread::sleep_for(
      std::chrono::milliseconds(config_.restart_delay_ms - elapsed)
    );
  }

  // Clean up old process
  if (pid_ > 0) {
    killSubprocess(true);
    waitpid(pid_, nullptr, 0);
  }

  if (stdin_fd_ >= 0) close(stdin_fd_);
  if (stdout_fd_ >= 0) close(stdout_fd_);
  if (stderr_fd_ >= 0) close(stderr_fd_);

  stdin_fd_ = -1;
  stdout_fd_ = -1;
  stderr_fd_ = -1;

  // Launch new subprocess
  if (!launchSubprocess()) {
    return false;
  }

  restart_count_++;
  last_restart_time_ = std::chrono::steady_clock::now();
  running_.store(true);

  return true;
}

void WhisperBridge::stdoutReaderThread()
{
  try {
    char buffer[4096];
    std::string line_buffer;

    while (!should_stop_.load()) {
      if (stdout_fd_ < 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        continue;
      }

      ssize_t bytes_read = read(stdout_fd_, buffer, sizeof(buffer) - 1);

      if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        line_buffer += buffer;

        // Process complete lines
        size_t pos;
        while ((pos = line_buffer.find('\n')) != std::string::npos) {
          std::string line = line_buffer.substr(0, pos);
          line_buffer.erase(0, pos + 1);

          if (!line.empty()) {
            std::lock_guard<std::mutex> lock(stdout_mutex_);
            stdout_buffer_.push_back(line);
            stdout_cv_.notify_one();
          }
        }
      } else if (bytes_read == 0) {
        // EOF - subprocess closed stdout
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      } else {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
          // No data available (non-blocking mode)
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
        } else if (errno != EINTR) {
          // Error
          break;
        }
      }
    }
  } catch (...) {
    // Silently catch all exceptions to prevent thread termination
  }
}

void WhisperBridge::stderrReaderThread()
{
  try {
    char buffer[4096];
    std::string line_buffer;

    while (!should_stop_.load()) {
      if (stderr_fd_ < 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        continue;
      }

      ssize_t bytes_read = read(stderr_fd_, buffer, sizeof(buffer) - 1);

      if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        line_buffer += buffer;

        // Process complete lines
        size_t pos;
        while ((pos = line_buffer.find('\n')) != std::string::npos) {
          std::string line = line_buffer.substr(0, pos);
          line_buffer.erase(0, pos + 1);

          if (!line.empty()) {
            std::lock_guard<std::mutex> lock(stderr_mutex_);
            stderr_buffer_.push_back(line);

            // Limit buffer size
            if (stderr_buffer_.size() > config_.stderr_buffer_size) {
              stderr_buffer_.pop_front();
            }
          }
        }
      } else if (bytes_read == 0) {
        // EOF
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      } else {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
        } else if (errno != EINTR) {
          break;
        }
      }
    }
  } catch (...) {
    // Silently catch all exceptions to prevent thread termination
  }
}

void WhisperBridge::monitorThread()
{
  try {
    while (!should_stop_.load()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(500));

      if (pid_ > 0) {
        int status;
        pid_t result = waitpid(pid_, &status, WNOHANG);

        if (result == pid_) {
          // Process exited
          running_.store(false);

          if (WIFEXITED(status)) {
            int exit_code = WEXITSTATUS(status);
            std::ostringstream oss;
            oss << "Subprocess exited with code " << exit_code;
            setLastError(oss.str());
          } else if (WIFSIGNALED(status)) {
            int signal = WTERMSIG(status);
            std::ostringstream oss;
            oss << "Subprocess killed by signal " << signal;
            setLastError(oss.str());
          }

          // Attempt restart if enabled
          if (config_.auto_restart && !should_stop_.load() && !isMaxRestartsExceeded()) {
            try {
              if (restartSubprocess()) {
                std::ostringstream oss;
                oss << "Subprocess restarted (attempt " << restart_count_.load() << ")";
                setLastError(oss.str());
              }
            } catch (const std::exception& e) {
              std::ostringstream oss;
              oss << "Restart failed with exception: " << e.what();
              setLastError(oss.str());
            } catch (...) {
              setLastError("Restart failed with unknown exception");
            }
          }
        }
      }
    }
  } catch (const std::exception& e) {
    std::ostringstream oss;
    oss << "Monitor thread exception: " << e.what();
    setLastError(oss.str());
  } catch (...) {
    setLastError("Monitor thread caught unknown exception");
  }
}

void WhisperBridge::setLastError(const std::string& error)
{
  std::lock_guard<std::mutex> lock(error_mutex_);
  last_error_ = error;
}

}  // namespace aether_voice
