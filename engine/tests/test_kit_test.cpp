// SPDX-License-Identifier: GPL-3.0-or-later
#include "padsketch/test_kit.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#include "padsketch/engine.h"

using padsketch::makePadSample;

namespace {
constexpr int kPadCount = padsketch::Engine::kPadCount;
}

TEST_CASE("a pad sample lasts a quarter of a second") {
    for (int pad = 0; pad < kPadCount; ++pad) {
        CAPTURE(pad);
        CHECK(makePadSample(pad, 48000.0).size() == 12000);
        CHECK(makePadSample(pad, 44100.0).size() == 11025);
    }
}

TEST_CASE("a pad sample has at least two frames") {
    const std::vector<float> sample = makePadSample(0, 1.0);
    REQUIRE(sample.size() == 2);
    CHECK(sample[0] == 0.0f);
    CHECK(sample[1] == 0.0f);
}

TEST_CASE("a pad sample starts and ends at zero and stays within its peak") {
    for (const double sampleRate : {44100.0, 48000.0}) {
        for (int pad = 0; pad < kPadCount; ++pad) {
            CAPTURE(sampleRate);
            CAPTURE(pad);
            const std::vector<float> sample = makePadSample(pad, sampleRate);
            CHECK(sample.front() == 0.0f);
            CHECK(sample.back() == 0.0f);

            float peak = 0.0f;
            for (const float value : sample) {
                peak = std::max(peak, std::abs(value));
            }
            CHECK(peak <= padsketch::kPadPeak);
            CHECK(peak > 0.2f);
        }
    }
}

TEST_CASE("chosen frames of a pad sample match the formula") {
    // Written out here with plain numbers, so that a changed constant is noticed.
    struct Pad {
        int number;
        int semitones;
    };
    constexpr double kRate = 48000.0;
    constexpr int kLength = 12000;
    constexpr int kTail = 240;
    for (const Pad pad : {Pad{0, 0}, Pad{5, 12}, Pad{9, 22}, Pad{15, 36}}) {
        const std::vector<float> sample = makePadSample(pad.number, kRate);
        REQUIRE(sample.size() == kLength);
        const double frequency = 220.0 * std::pow(2.0, pad.semitones / 12.0);
        for (const int n : {1, 57, 1000, 6001, 11759, 11760, 11900, 11998}) {
            CAPTURE(pad.number);
            CAPTURE(n);
            const double t = n / kRate;
            const double window = std::min(1.0, static_cast<double>(kLength - 1 - n) / kTail);
            const double expected = 0.25 * std::exp(-t / 0.05) *
                                    std::sin(2.0 * std::numbers::pi * frequency * t) * window;
            CHECK(std::abs(sample[static_cast<std::size_t>(n)] - expected) < 1.0e-6);
        }
    }
}

TEST_CASE("two pads differ") {
    CHECK(makePadSample(0, 48000.0) != makePadSample(1, 48000.0));
}
