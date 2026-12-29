# SPDX-License-Identifier: GPL-3.0-or-later
include(FetchContent)

# Update the tag, the hash and THIRD_PARTY.md together.
FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    SYSTEM
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(doctest)

add_executable(padsketch_engine_tests
    engine_test.cpp
)
target_link_libraries(padsketch_engine_tests PRIVATE padsketch::engine doctest::doctest)
target_compile_definitions(padsketch_engine_tests PRIVATE
    PADSKETCH_EXPECTED_ENGINE_VERSION="${PROJECT_VERSION}"
)
target_compile_options(padsketch_engine_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
set_target_properties(padsketch_engine_tests PROPERTIES CXX_EXTENSIONS OFF)

add_test(NAME padsketch_engine_tests COMMAND padsketch_engine_tests)
