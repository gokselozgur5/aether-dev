cmake_minimum_required(VERSION 3.8)
project(aether_actions)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(aether_interfaces REQUIRED)

# Action dispatcher node
add_executable(action_dispatcher_node src/action_dispatcher_node.cpp)
ament_target_dependencies(action_dispatcher_node
  rclcpp
  std_msgs
  aether_interfaces
)

# Install targets
install(TARGETS
  action_dispatcher_node
  DESTINATION lib/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
