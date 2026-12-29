# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(padsketch_host LANGUAGES CXX)

# No C++20 modules here. Without this, Clang builds would need clang-scan-deps.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(PADSKETCH_HOST_RTSAN
    "Build for RealtimeSanitizer: require the nonblocking attribute and test the planted violation. The flag -fsanitize=realtime comes from the preset."
    OFF)

# The engine is the single top-level copy. Its tests stay off here because it is not the
# top-level CMake project.
add_subdirectory(
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine"
    "${CMAKE_CURRENT_BINARY_DIR}/engine"
)

add_library(padsketch_host_lib STATIC
    src/compare.cpp
    src/pattern.cpp
    src/wav.cpp
)
target_include_directories(padsketch_host_lib PUBLIC src)
# PUBLIC, because pattern.h returns the counters of the engine.
target_link_libraries(padsketch_host_lib PUBLIC padsketch::engine)
target_compile_features(padsketch_host_lib PUBLIC cxx_std_20)
target_compile_options(padsketch_host_lib PRIVATE -Wall -Wextra -Wpedantic -Werror)
set_target_properties(padsketch_host_lib PROPERTIES CXX_EXTENSIONS OFF)
if(PADSKETCH_HOST_RTSAN)
    target_compile_definitions(padsketch_host_lib PUBLIC PADSKETCH_REQUIRE_NONBLOCKING)
endif()

add_executable(padsketch_host src/main.cpp)
target_link_libraries(padsketch_host PRIVATE padsketch_host_lib)
target_compile_options(padsketch_host PRIVATE -Wall -Wextra -Wpedantic -Werror)
set_target_properties(padsketch_host PROPERTIES CXX_EXTENSIONS OFF)

enable_testing()
add_subdirectory(tests)
