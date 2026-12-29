// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <type_traits>

namespace padsketch {

// A bounded first-in, first-out queue from one producer thread to one consumer thread.
//
// Threads: at any time only one thread may call push(), and only one may call pop(). The two may
// run at the same time. Both are wait-free: neither loops, locks, allocates or calls the system.
// If the role of producer or consumer moves to another thread, the caller must synchronize the
// two threads, so that the calls of the old one happen before the calls of the new one.
//
// Memory orders: tail_ counts the pushes and only the producer writes it. head_ counts the pops
// and only the consumer writes it.
// - Each side loads its own counter relaxed, because no other thread changes it.
// - push() stores tail_ with release after it wrote the slot, and pop() loads tail_ with acquire
//   before it reads the slot. So a consumer that sees the new count also sees the value.
// - pop() stores head_ with release after it read the slot, and push() loads head_ with acquire
//   before it writes the slot. So the producer reuses a slot only after the consumer is done
//   reading it.
// Each side may see an old count of the other side. The queue then looks fuller to the producer
// or emptier to the consumer than it is, which is safe.
//
// The counters only grow. If they ever wrap around, tail - head is still right, because the
// arithmetic is unsigned, and so is the slot index, because Capacity is a power of two.
template <typename T, std::size_t Capacity>
class SpscQueue {
    static_assert(std::has_single_bit(Capacity), "Capacity must be a power of two");
    static_assert(std::is_trivially_copyable_v<T>);
    static_assert(std::atomic<std::size_t>::is_always_lock_free);

public:
    // Producer only. Returns false, and changes nothing, if the queue is full.
    bool push(const T& value) noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t head = head_.load(std::memory_order_acquire);
        if (tail - head == Capacity) {
            return false;
        }
        slots_[tail & (Capacity - 1)] = value;
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    // Consumer only. Returns false, and leaves `value` alone, if the queue is empty.
    bool pop(T& value) noexcept {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        if (head == tail) {
            return false;
        }
        value = slots_[head & (Capacity - 1)];
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

private:
    std::array<T, Capacity> slots_{};
    std::atomic<std::size_t> head_{0};
    std::atomic<std::size_t> tail_{0};
};

}  // namespace padsketch
