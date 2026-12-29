# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(padsketch_jni LANGUAGES CXX)

# The engine is the single top-level copy. Its tests stay off here because it is not the
# top-level CMake project.
add_subdirectory(
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../../engine"
    "${CMAKE_CURRENT_BINARY_DIR}/engine"
)

# Update the tag, the hash and THIRD_PARTY.md together. Never use 1.11.0: it has a
# use-after-free in data callbacks.
include(FetchContent)
FetchContent_Declare(oboe
    URL https://github.com/google/oboe/archive/refs/tags/1.11.2.tar.gz
    URL_HASH SHA256=fcd94c23221770dd720c458c0f49794c4adbb94568ccdf5aaa05a3bcb1e46bf6
    SYSTEM
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(oboe)
# Oboe turns warnings into errors in its own debug build. A new NDK must not break the build
# through third-party code.
target_compile_options(oboe PRIVATE -Wno-error)

add_library(padsketch_jni SHARED
    audio_output.cpp
    engine_bridge.cpp
)
target_compile_options(padsketch_jni PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(padsketch_jni PRIVATE padsketch::engine oboe log)
set_target_properties(padsketch_jni PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES OFF
)

# NDK r28 and later already align for 16 KB pages. The flag states the intent, and
# scripts/check-16kb-alignment.sh checks the result in CI.
target_link_options(padsketch_jni PRIVATE "-Wl,-z,max-page-size=16384")
