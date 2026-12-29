# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(padsketch_jni LANGUAGES CXX)

# The engine is the single top-level copy. Its tests stay off here because it is not the
# top-level CMake project.
add_subdirectory(
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../../engine"
    "${CMAKE_CURRENT_BINARY_DIR}/engine"
)

add_library(padsketch_jni SHARED
    engine_bridge.cpp
)
target_link_libraries(padsketch_jni PRIVATE padsketch::engine)
set_target_properties(padsketch_jni PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES OFF
)

# NDK r28 and later already align for 16 KB pages. The flag states the intent, and
# scripts/check-16kb-alignment.sh checks the result in CI.
target_link_options(padsketch_jni PRIVATE "-Wl,-z,max-page-size=16384")
