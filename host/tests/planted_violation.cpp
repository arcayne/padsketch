// SPDX-License-Identifier: GPL-3.0-or-later
//
// Breaks a real-time rule on purpose, to show that the rtsan preset notices it. Without the
// sanitizer this program exits with 0.
#include <cstdlib>

#include "nonblocking.h"

namespace {

// The compiler must store the pointer here and read it back, so it cannot remove the allocation.
void* volatile allocation = nullptr;

void allocateInRealTimeContext() noexcept PADSKETCH_NONBLOCKING {
    allocation = std::malloc(64);
    std::free(allocation);
}

}  // namespace

int main() {
    allocateInRealTimeContext();
    return 0;
}
