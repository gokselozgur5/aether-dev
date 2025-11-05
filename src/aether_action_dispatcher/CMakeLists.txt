cmake_minimum_required(VERSION 3.8)
project(aether_action_dispatcher)

# Set C++ standard
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(aether_interfaces REQUIRED)
find_package(aether_logger REQUIRED)

# Action dispatcher node
add_executable(aether_action_dispatcher src/aether_action_dispatcher.cpp)
ament_target_dependencies(aether_action_dispatcher
  rclcpp
  aether_interfaces
  aether_logger
)

# Install targets
install(TARGETS
  aether_action_dispatcher
  DESTINATION lib/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  find_package(ament_cmake_gtest REQUIRED)

  ament_lint_auto_find_test_dependencies()

  # Add gtest
  ament_add_gtest(test_aether_action_dispatcher
    test/test_aether_action_dispatcher.cpp
  )

  if(TARGET test_aether_action_dispatcher)
    target_include_directories(test_aether_action_dispatcher PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    )

    ament_target_dependencies(test_aether_action_dispatcher
      rclcpp
      aether_interfaces
    )
  endif()
endif()

ament_package()
