# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(padsketch_engine VERSION 0.3.0 LANGUAGES CXX)

# No C++20 modules here. Without this, Clang builds would need clang-scan-deps.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(PADSKETCH_ENGINE_BUILD_TESTS
    "Build the engine unit tests. This fetches doctest."
    ${PROJECT_IS_TOP_LEVEL})

add_library(padsketch_engine STATIC
    src/engine.cpp
    src/test_kit.cpp
)
add_library(padsketch::engine ALIAS padsketch_engine)

target_include_directories(padsketch_engine PUBLIC include)
target_compile_features(padsketch_engine PUBLIC cxx_std_20)
target_compile_definitions(padsketch_engine PRIVATE
    PADSKETCH_ENGINE_VERSION="${PROJECT_VERSION}"
)
target_compile_options(padsketch_engine PRIVATE -Wall -Wextra -Wpedantic -Werror)
set_target_properties(padsketch_engine PROPERTIES
    CXX_EXTENSIONS OFF
    # The app links this archive into a shared library.
    POSITION_INDEPENDENT_CODE ON
)

if(PADSKETCH_ENGINE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
