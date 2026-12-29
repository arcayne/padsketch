// SPDX-License-Identifier: GPL-3.0-or-later
#include "padsketch/test_kit.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

#include "padsketch/engine.h"

namespace padsketch {

namespace {
constexpr double kLowestFrequencyHz = 220.0;
constexpr std::array kSemitoneOffsets{0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24, 27, 29, 31, 34, 36};
static_assert(kSemitoneOffsets.size() == Engine::kPadCount);
}  // namespace

std::vector<float> makePadSample(int pad, double sampleRate) {
    const int semitones = kSemitoneOffsets[static_cast<std::size_t>(pad)];
    const double frequency = kLowestFrequencyHz * std::exp2(semitones / 12.0);
    const long length = std::max(2L, std::lround(kPadLengthSeconds * sampleRate));
    const long tail = std::min(length - 1, std::max(1L, std::lround(kPadTailSeconds * sampleRate)));

    std::vector<float> sample;
    sample.reserve(static_cast<std::size_t>(length));
    for (long n = 0; n < length; ++n) {
        const double t = static_cast<double>(n) / sampleRate;
        const double window = std::min(1.0, static_cast<double>(length - 1 - n) / tail);
        sample.push_back(static_cast<float>(kPadPeak * std::exp(-t / kPadDecaySeconds) *
                                            std::sin(2.0 * std::numbers::pi * frequency * t) *
                                            window));
    }
    return sample;
}

}  // namespace padsketch
