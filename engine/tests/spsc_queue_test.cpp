// SPDX-License-Identifier: GPL-3.0-or-later
#include "padsketch/spsc_queue.h"

#include <doctest/doctest.h>

#include <cstddef>

using padsketch::SpscQueue;

TEST_CASE("an empty queue pops nothing") {
    SpscQueue<int, 4> queue;
    int value = 7;
    CHECK_FALSE(queue.pop(value));
    CHECK(value == 7);

    REQUIRE(queue.push(1));
    REQUIRE(queue.pop(value));
    CHECK_FALSE(queue.pop(value));
}

TEST_CASE("values come out in the order they went in") {
    SpscQueue<int, 8> queue;
    for (int i = 0; i < 5; ++i) {
        REQUIRE(queue.push(i));
    }
    for (int i = 0; i < 5; ++i) {
        int value = -1;
        REQUIRE(queue.pop(value));
        CHECK(value == i);
    }
}

TEST_CASE("exactly Capacity pushes fit") {
    constexpr std::size_t kCapacity = 8;
    SpscQueue<std::size_t, kCapacity> queue;
    for (std::size_t i = 0; i < kCapacity; ++i) {
        REQUIRE(queue.push(i));
    }
    CHECK_FALSE(queue.push(99));

    // The refused value changed nothing, and one pop makes room for one push.
    std::size_t value = 99;
    REQUIRE(queue.pop(value));
    CHECK(value == 0);
    CHECK(queue.push(kCapacity));
    CHECK_FALSE(queue.push(99));
    for (std::size_t i = 1; i <= kCapacity; ++i) {
        REQUIRE(queue.pop(value));
        CHECK(value == i);
    }
    CHECK_FALSE(queue.pop(value));
}

TEST_CASE("the queue works after the counters have passed Capacity many times") {
    SpscQueue<int, 4> queue;
    int pushed = 0;
    int popped = 0;
    // Three values per round, so that the rounds start at every slot.
    for (int round = 0; round < 1000; ++round) {
        for (int i = 0; i < 3; ++i) {
            REQUIRE(queue.push(pushed++));
        }
        for (int i = 0; i < 3; ++i) {
            int value = -1;
            REQUIRE(queue.pop(value));
            REQUIRE(value == popped++);
        }
    }
    int value = -1;
    CHECK_FALSE(queue.pop(value));
}
