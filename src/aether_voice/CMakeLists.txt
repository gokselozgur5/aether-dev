cmake_minimum_required(VERSION 3.8)
project(aether_voice)

# Set C++ standard for filesystem support
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(aether_interfaces REQUIRED)
find_package(aether_logger REQUIRED)
find_package(PkgConfig REQUIRED)

# Find PortAudio
pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)

# AudioCapture library
add_library(audio_capture src/audio_capture.cpp)
target_include_directories(audio_capture PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
  ${PORTAUDIO_INCLUDE_DIRS}
)
target_link_libraries(audio_capture ${PORTAUDIO_LIBRARIES})

# WhisperBridge library
add_library(whisper_bridge src/whisper_bridge.cpp)
target_include_directories(whisper_bridge PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)
target_link_libraries(whisper_bridge pthread)

# Voice listener node
add_executable(voice_listener_node src/voice_listener_node.cpp)
ament_target_dependencies(voice_listener_node
  rclcpp
  std_msgs
  aether_interfaces
)

# Link filesystem library (may be needed for some compilers)
target_link_libraries(voice_listener_node stdc++fs)

# Voice input node with PortAudio (original implementation)
add_executable(aether_voice_input_node src/aether_voice_input_node.cpp)
ament_target_dependencies(aether_voice_input_node
  rclcpp
  std_msgs
)

target_include_directories(aether_voice_input_node PUBLIC
  ${PORTAUDIO_INCLUDE_DIRS}
)

target_link_libraries(aether_voice_input_node
  ${PORTAUDIO_LIBRARIES}
  pthread
)

# Voice input node with WhisperBridge (production-ready implementation)
add_executable(aether_voice_whisper_node src/aether_voice_whisper_node.cpp)
ament_target_dependencies(aether_voice_whisper_node
  rclcpp
  std_msgs
  aether_logger
)

target_include_directories(aether_voice_whisper_node PUBLIC
  ${PORTAUDIO_INCLUDE_DIRS}
)

target_link_libraries(aether_voice_whisper_node
  whisper_bridge
  audio_capture
  ${PORTAUDIO_LIBRARIES}
  pthread
  stdc++fs
)

# Install targets
install(TARGETS
  voice_listener_node
  aether_voice_input_node
  aether_voice_whisper_node
  DESTINATION lib/${PROJECT_NAME}
)

# Install Python scripts
install(PROGRAMS
  scripts/aether_transcriber_bridge.py
  DESTINATION lib/${PROJECT_NAME}
)

# Install libraries
install(TARGETS audio_capture whisper_bridge
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

# Install headers
install(DIRECTORY include/
  DESTINATION include
)

# Example executables (optional, not installed by default)
option(BUILD_EXAMPLES "Build example programs" OFF)
if(BUILD_EXAMPLES)
  # Standalone example
  add_executable(audio_capture_example examples/audio_capture_example.cpp)
  target_link_libraries(audio_capture_example audio_capture)

  # ROS2 example
  add_executable(ros2_audio_publisher_example examples/ros2_audio_publisher_node.cpp)
  target_link_libraries(ros2_audio_publisher_example audio_capture)
  ament_target_dependencies(ros2_audio_publisher_example
    rclcpp
    std_msgs
  )
endif()

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  find_package(ament_cmake_gtest REQUIRED)

  ament_lint_auto_find_test_dependencies()

  # Add gtest for voice listener
  ament_add_gtest(test_voice_listener
    test/test_voice_listener.cpp
  )

  if(TARGET test_voice_listener)
    target_include_directories(test_voice_listener PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    )

    ament_target_dependencies(test_voice_listener
      rclcpp
      std_msgs
      aether_interfaces
    )

    target_link_libraries(test_voice_listener stdc++fs)
  endif()

  # Add gtest for voice input node
  ament_add_gtest(test_aether_voice_input_node
    test/test_aether_voice_input_node.cpp
  )

  if(TARGET test_aether_voice_input_node)
    target_include_directories(test_aether_voice_input_node PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    )

    ament_target_dependencies(test_aether_voice_input_node
      rclcpp
      std_msgs
    )
  endif()

  # Add gtest for whisper bridge
  ament_add_gtest(test_spawn_bridge
    test/test_spawn_bridge.cpp
  )

  if(TARGET test_spawn_bridge)
    target_include_directories(test_spawn_bridge PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    )

    target_link_libraries(test_spawn_bridge whisper_bridge)
  endif()

  # Add comprehensive whisper bridge tests
  ament_add_gtest(test_whisper_bridge_comprehensive
    test/test_whisper_bridge_comprehensive.cpp
  )

  if(TARGET test_whisper_bridge_comprehensive)
    target_include_directories(test_whisper_bridge_comprehensive PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    )

    target_link_libraries(test_whisper_bridge_comprehensive whisper_bridge pthread)
  endif()
endif()

ament_package()
