cmake_minimum_required(VERSION 3.20)

project(Bookstore2026
    VERSION 0.1.0
    DESCRIPTION "SJTU ACM Class 2026 Bookstore Management System"
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# Global C++ standard & tooling defaults
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate compile_commands.json for clangd / IDE navigation
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default to Release for single-config generators (Make / Ninja / OJ)
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo)" FORCE)
endif()

# Place all built executables at the top of the build directory:
# - Local out-of-source (`cmake -B build`): build/code
# - OJ in-source (`cmake . && make`):       ./code
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

# ---------------------------------------------------------------------------
# Project options (all OFF by default so OJ builds stay offline & minimal)
# ---------------------------------------------------------------------------
option(BOOKSTORE_BUILD_TESTS "Build unit and integration tests with GoogleTest" OFF)
option(BOOKSTORE_ENABLE_E2E_TESTS "Register E2E public testcase suite in CTest" OFF)
option(BOOKSTORE_BUILD_SERVER "Build the HTTP server executable for the Electron GUI" OFF)
option(BOOKSTORE_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(BOOKSTORE_ENABLE_PROFILING "Add debug symbols and frame pointers for samply profiling" OFF)

# ---------------------------------------------------------------------------
# Shared compiler flags target (target-scoped, modern CMake practice)
# ---------------------------------------------------------------------------
add_library(bookstore_build_options INTERFACE)

target_compile_options(bookstore_build_options INTERFACE
    "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>"
)

if(BOOKSTORE_ENABLE_SANITIZERS)
    target_compile_options(bookstore_build_options INTERFACE
        "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-fsanitize=address,undefined;-fno-omit-frame-pointer;-g>"
    )
    target_link_options(bookstore_build_options INTERFACE
        "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-fsanitize=address,undefined>"
    )
endif()

if(BOOKSTORE_ENABLE_PROFILING)
    # Keep frame pointers and DWARF debug info so `samply` resolves full call stacks cleanly
    target_compile_options(bookstore_build_options INTERFACE
        "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-g;-fno-omit-frame-pointer>"
    )
endif()

# ---------------------------------------------------------------------------
# Testing & subdirectories
# ---------------------------------------------------------------------------
if(BOOKSTORE_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(backend)
