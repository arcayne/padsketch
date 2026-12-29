# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs PROGRAM and passes only if it exits with a failure and RealtimeSanitizer reported an
# unsafe library call.
# Usage: cmake -DPROGRAM=<path> -P expect_rtsan_report.cmake
cmake_minimum_required(VERSION 3.28)

execute_process(
    COMMAND "${PROGRAM}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output
)
message("${output}")
message("exit code: ${result}")

if(result EQUAL 0)
    message(FATAL_ERROR "The planted violation did not make the program fail.")
endif()
if(NOT output MATCHES "RealtimeSanitizer: unsafe-library-call")
    message(FATAL_ERROR "The program failed without a report from RealtimeSanitizer.")
endif()
message("The planted violation was reported.")
