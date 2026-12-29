// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Marks a real-time function for RealtimeSanitizer. Write it after the parameter list and after
// noexcept. Compilers without the attribute, such as gcc 13 and clang 18, see nothing.
#if __has_cpp_attribute(clang::nonblocking)
#define PADSKETCH_NONBLOCKING [[clang::nonblocking]]
#else
#define PADSKETCH_NONBLOCKING
#ifdef PADSKETCH_REQUIRE_NONBLOCKING
#error "The rtsan preset needs the attribute clang::nonblocking: use clang 20 or later."
#endif
#endif
