cmake_minimum_required(VERSION 3.8)
project(aether_logger)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(aether_interfaces REQUIRED)
find_package(builtin_interfaces REQUIRED)

# Include directories
include_directories(include)

# Logger node executable
add_executable(aether_logger_node
  src/aether_logger_node.cpp
)

ament_target_dependencies(aether_logger_node
  rclcpp
  aether_interfaces
  builtin_interfaces
)

# Install targets
install(TARGETS
  aether_logger_node
  DESTINATION lib/${PROJECT_NAME}
)

# Install header files (preserve directory structure)
install(DIRECTORY include/
  DESTINATION include
)

# Export include directories for other packages
ament_export_include_directories(include)
ament_export_dependencies(rclcpp aether_interfaces builtin_interfaces)

# Testing
if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  find_package(ament_cmake_gtest REQUIRED)
  
  ament_lint_auto_find_test_dependencies()
  
  # Unit tests
  ament_add_gtest(test_aether_logger
    test/test_aether_logger.cpp
  )
  
  if(TARGET test_aether_logger)
    target_include_directories(test_aether_logger PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    ament_target_dependencies(test_aether_logger
      rclcpp
      aether_interfaces
      builtin_interfaces
    )
  endif()
endif()

ament_package()
