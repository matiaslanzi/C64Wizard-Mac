cmake_minimum_required(VERSION 3.21)

# C64Wizard targets macOS only.
if(NOT CMAKE_HOST_APPLE)
  message(FATAL_ERROR "C64Wizard builds on macOS only.")
endif()

# Homebrew Qt 6.12 frameworks are built for macOS 14.4.
set(CMAKE_OSX_DEPLOYMENT_TARGET "14.4" CACHE STRING "Minimum macOS version")
if(NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}" CACHE STRING "Target architectures")
endif()

project(C64Wizard
  VERSION 0.1.0
  DESCRIPTION "A Commodore 64 IDE for macOS"
  LANGUAGES CXX OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT APPLE)
  message(FATAL_ERROR "C64Wizard builds on macOS only.")
endif()

option(C64W_BUILD_APP   "Build the Qt desktop application" ON)
option(C64W_BUILD_TESTS "Build unit tests"                 ON)

include(cmake/Dependencies.cmake)

# The app bundle and the c64w-build CLI go to build/bin (tests stay in build/tests).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_subdirectory(src/core)

if(C64W_BUILD_APP)
  add_subdirectory(src/app)
endif()
add_subdirectory(src/cli)   # after the app: --hwtest uses its Ultimate client

if(C64W_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
