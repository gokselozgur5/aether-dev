cmake_minimum_required(VERSION 3.8)
project(aether_effectors)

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

# Player node
add_executable(aether_player_node src/aether_player_node.cpp)
ament_target_dependencies(aether_player_node
  rclcpp
  aether_interfaces
)

# Install targets
install(TARGETS
  aether_player_node
  DESTINATION lib/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  find_package(ament_cmake_gtest REQUIRED)

  ament_lint_auto_find_test_dependencies()

  # Add gtest
  ament_add_gtest(test_aether_player_node
    test/test_aether_player_node.cpp
  )

  if(TARGET test_aether_player_node)
    target_include_directories(test_aether_player_node PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    )

    ament_target_dependencies(test_aether_player_node
      rclcpp
      aether_interfaces
    )
  endif()
endif()

ament_package()
