#!/bin/bash
# Copyright 2025 Goske
# Licensed under the Apache License, Version 2.0

# ============================================================================
# WhisperBridge Test Runner for Docker/ROS 2 Jazzy
# ============================================================================
#
# This script runs WhisperBridge tests in a Docker-compatible environment.
# It ensures all dependencies are available and tests run in isolation.
#
# Usage:
#   ./run_tests_docker.sh              # Run all tests
#   ./run_tests_docker.sh --verbose    # Run with verbose output
#   ./run_tests_docker.sh --gtest_filter=Scenario1*  # Run specific tests
#
# Requirements:
#   - Docker (if running in container)
#   - python3 (for mock scripts)
#   - colcon (ROS 2 build system)
#   - GoogleTest (ament_cmake_gtest)
#
# Exit codes:
#   0 - All tests passed
#   1 - Test failures
#   2 - Build failures
#   3 - Missing dependencies
# ============================================================================

set -e  # Exit on error

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Configuration
SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
WORKSPACE_ROOT="$(cd "$SCRIPT_DIR/../../../.." && pwd)"
PACKAGE_NAME="aether_voice"
VERBOSE=false
GTEST_ARGS=""

# Parse command line arguments
while [[ $# -gt 0 ]]; do
  case $1 in
    --verbose|-v)
      VERBOSE=true
      shift
      ;;
    --gtest_filter=*)
      GTEST_ARGS="${GTEST_ARGS} $1"
      shift
      ;;
    --help|-h)
      echo "Usage: $0 [OPTIONS]"
      echo ""
      echo "Options:"
      echo "  --verbose, -v              Enable verbose output"
      echo "  --gtest_filter=PATTERN     Run specific tests matching pattern"
      echo "  --help, -h                 Show this help message"
      exit 0
      ;;
    *)
      echo "Unknown option: $1"
      exit 1
      ;;
  esac
done

# ============================================================================
# Helper Functions
# ============================================================================

log_info() {
  echo -e "${BLUE}[INFO]${NC} $1"
}

log_success() {
  echo -e "${GREEN}[SUCCESS]${NC} $1"
}

log_warning() {
  echo -e "${YELLOW}[WARNING]${NC} $1"
}

log_error() {
  echo -e "${RED}[ERROR]${NC} $1"
}

check_dependency() {
  local cmd=$1
  local name=$2

  if ! command -v "$cmd" &> /dev/null; then
    log_error "$name is not installed or not in PATH"
    return 1
  fi

  if [ "$VERBOSE" = true ]; then
    log_info "$name found: $(command -v $cmd)"
  fi
  return 0
}

# ============================================================================
# Dependency Checks
# ============================================================================

log_info "Checking dependencies..."

MISSING_DEPS=false

if ! check_dependency "python3" "Python 3"; then
  MISSING_DEPS=true
fi

if ! check_dependency "colcon" "colcon (ROS 2 build tool)"; then
  log_warning "colcon not found - tests must be run manually"
fi

# Check if we're in a ROS 2 environment
if [ -z "$AMENT_PREFIX_PATH" ]; then
  log_warning "AMENT_PREFIX_PATH not set - not in a ROS 2 environment"
  log_warning "Make sure to source ROS 2 setup: source /opt/ros/jazzy/setup.bash"
fi

# Check Python version
PYTHON_VERSION=$(python3 --version 2>&1 | awk '{print $2}')
log_info "Python version: $PYTHON_VERSION"

if [ "$MISSING_DEPS" = true ]; then
  log_error "Missing required dependencies"
  exit 3
fi

log_success "All dependencies found"

# ============================================================================
# Environment Setup
# ============================================================================

log_info "Setting up test environment..."

# Ensure /tmp is writable (required for mock scripts)
if [ ! -w "/tmp" ]; then
  log_error "/tmp is not writable - tests will fail"
  exit 3
fi

# Create test directory if needed
TEST_OUTPUT_DIR="/tmp/whisper_bridge_tests"
mkdir -p "$TEST_OUTPUT_DIR"

# Clean up old test artifacts
log_info "Cleaning up old test artifacts..."
rm -f /tmp/test_whisper_bridge_*.py
rm -f "$TEST_OUTPUT_DIR"/*.xml

log_success "Test environment ready"

# ============================================================================
# Build Tests
# ============================================================================

log_info "Building tests..."

cd "$WORKSPACE_ROOT"

if command -v colcon &> /dev/null; then
  BUILD_CMD="colcon build --packages-select $PACKAGE_NAME --cmake-args -DBUILD_TESTING=ON"

  if [ "$VERBOSE" = true ]; then
    BUILD_CMD="$BUILD_CMD --event-handlers console_direct+"
  fi

  if ! eval "$BUILD_CMD"; then
    log_error "Build failed"
    exit 2
  fi

  log_success "Build completed successfully"
else
  log_warning "colcon not available - skipping build step"
  log_warning "Make sure tests are already built"
fi

# ============================================================================
# Run Tests
# ============================================================================

log_info "Running WhisperBridge tests..."

# Find test executables
if [ -d "build/$PACKAGE_NAME" ]; then
  TEST_EXEC_COMPREHENSIVE="build/$PACKAGE_NAME/test_whisper_bridge_comprehensive"
  TEST_EXEC_BASIC="build/$PACKAGE_NAME/test_spawn_bridge"
else
  log_error "Build directory not found - please build the package first"
  exit 2
fi

# Test execution function
run_test() {
  local test_exec=$1
  local test_name=$2

  if [ ! -x "$test_exec" ]; then
    log_warning "$test_name not found or not executable: $test_exec"
    return 1
  fi

  log_info "Running $test_name..."

  TEST_CMD="$test_exec $GTEST_ARGS"

  if [ "$VERBOSE" = true ]; then
    TEST_CMD="$TEST_CMD --gtest_print_time=1"
  fi

  # Run test and capture output
  if $TEST_CMD; then
    log_success "$test_name passed"
    return 0
  else
    log_error "$test_name failed"
    return 1
  fi
}

# Run tests
TESTS_PASSED=true

if ! run_test "$TEST_EXEC_COMPREHENSIVE" "Comprehensive WhisperBridge Tests"; then
  TESTS_PASSED=false
fi

if ! run_test "$TEST_EXEC_BASIC" "Basic WhisperBridge Tests"; then
  TESTS_PASSED=false
fi

# ============================================================================
# Test Summary
# ============================================================================

echo ""
echo "========================================"
echo "          Test Summary"
echo "========================================"

if [ "$TESTS_PASSED" = true ]; then
  log_success "All tests passed!"
  echo ""
  echo "Test artifacts:"
  echo "  - Mock scripts: /tmp/test_whisper_bridge_*.py"
  echo "  - Output dir: $TEST_OUTPUT_DIR"
  echo ""
  exit 0
else
  log_error "Some tests failed!"
  echo ""
  echo "Debugging tips:"
  echo "  1. Run with --verbose for detailed output"
  echo "  2. Check /tmp/test_whisper_bridge_*.py for mock scripts"
  echo "  3. Verify python3 is accessible: which python3"
  echo "  4. Check stderr output from failed tests"
  echo ""
  exit 1
fi
