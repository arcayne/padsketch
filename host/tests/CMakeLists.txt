# SPDX-License-Identifier: GPL-3.0-or-later
include(FetchContent)

# The same tag and hash as in engine/tests/CMakeLists.txt. The two places must stay in step.
# Update both and THIRD_PARTY.md together.
FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    SYSTEM
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(doctest)

set(tone_golden_file "${PROJECT_SOURCE_DIR}/golden/tone-pattern.wav")
set(pad_golden_file "${PROJECT_SOURCE_DIR}/golden/pad-pattern.wav")

add_executable(padsketch_host_tests
    compare_test.cpp
    pad_pattern_test.cpp
    pattern_test.cpp
    test_main.cpp
    wav_test.cpp
)
target_link_libraries(padsketch_host_tests PRIVATE
    padsketch_host_lib
    doctest::doctest
)
target_compile_definitions(padsketch_host_tests PRIVATE
    PADSKETCH_TONE_GOLDEN_FILE="${tone_golden_file}"
    PADSKETCH_PAD_GOLDEN_FILE="${pad_golden_file}"
)
target_compile_options(padsketch_host_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
set_target_properties(padsketch_host_tests PROPERTIES CXX_EXTENSIONS OFF)

add_test(NAME padsketch_host_tests COMMAND padsketch_host_tests)
add_test(NAME golden_check_tone COMMAND padsketch_host check tone "${tone_golden_file}")
add_test(NAME golden_check_pads COMMAND padsketch_host check pads "${pad_golden_file}")

# Built in every preset, so that every compiler sees it, but only RealtimeSanitizer can report it.
add_executable(planted_violation planted_violation.cpp)
target_link_libraries(planted_violation PRIVATE padsketch_host_lib)
target_compile_options(planted_violation PRIVATE -Wall -Wextra -Wpedantic -Werror)
set_target_properties(planted_violation PROPERTIES CXX_EXTENSIONS OFF)

if(PADSKETCH_HOST_RTSAN)
    # ctest properties cannot require both a failing exit code and a text in the output.
    add_test(NAME planted_violation_is_reported
        COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:planted_violation>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_rtsan_report.cmake"
    )
endif()
