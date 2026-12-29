// SPDX-License-Identifier: GPL-3.0-or-later
//
// The tests that run two threads at once. They are a program of their own, so that ctest names
// them in its output, also in the log of the `tsan` preset.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <thread>

#include "padsketch/spsc_queue.h"

TEST_CASE("one thread pushes while another pops") {
    constexpr int kValues = 200000;
    padsketch::SpscQueue<int, 256> queue;

    std::thread producer([&queue] {
        for (int i = 0; i < kValues; ++i) {
            while (!queue.push(i)) {
                std::this_thread::yield();
            }
        }
    });

    int wrongValues = 0;  // Written by the consumer, read after it has ended.
    std::thread consumer([&queue, &wrongValues] {
        for (int expected = 0; expected < kValues; ++expected) {
            int value = -1;
            while (!queue.pop(value)) {
                std::this_thread::yield();
            }
            if (value != expected) {
                ++wrongValues;
            }
        }
    });

    producer.join();
    consumer.join();
    CHECK(wrongValues == 0);
    int value = -1;
    CHECK_FALSE(queue.pop(value));
}
