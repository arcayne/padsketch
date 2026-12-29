// SPDX-License-Identifier: GPL-3.0-or-later
#include "compare.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <vector>

using padsketch::host::compare;
using padsketch::host::Comparison;
using padsketch::host::kGoldenTolerance;
using padsketch::host::Render;

namespace {
Render silence() {
    return Render{48000, 2, std::vector<float>(8, 0.0f)};
}
}  // namespace

TEST_CASE("the golden tolerance is 1.0e-6") {
    CHECK(kGoldenTolerance == 1.0e-6);
}

TEST_CASE("identical renders match") {
    const Comparison result = compare(silence(), silence(), kGoldenTolerance);
    CHECK(result.matches);
    CHECK(result.largestDifference == 0.0);
    CHECK(result.largestIndex == 0);
}

TEST_CASE("a difference just below the tolerance matches") {
    Render other = silence();
    other.samples[5] = -0.999e-6f;
    const Comparison result = compare(silence(), other, kGoldenTolerance);
    CHECK(result.matches);
    CHECK(result.largestDifference == doctest::Approx(0.999e-6));
    CHECK(result.largestIndex == 5);
}

TEST_CASE("a difference just above the tolerance does not match") {
    Render other = silence();
    other.samples[2] = 0.5e-6f;
    other.samples[5] = -1.001e-6f;
    other.samples[7] = 0.5e-6f;
    const Comparison result = compare(silence(), other, kGoldenTolerance);
    CHECK_FALSE(result.matches);
    CHECK(result.largestDifference == doctest::Approx(1.001e-6));
    CHECK(result.largestIndex == 5);
}

TEST_CASE("NaN does not match, not even NaN") {
    Render other = silence();
    other.samples[3] = std::numeric_limits<float>::quiet_NaN();
    other.samples[4] = 1.0f;
    for (const Render& reference : {silence(), other}) {
        const Comparison result = compare(reference, other, kGoldenTolerance);
        CHECK_FALSE(result.matches);
        CHECK(std::isnan(result.largestDifference));
        CHECK(result.largestIndex == 3);
    }
}

TEST_CASE("a different length does not match") {
    Render other = silence();
    other.samples.resize(6);
    CHECK_FALSE(compare(silence(), other, kGoldenTolerance).matches);
    CHECK_FALSE(compare(other, silence(), kGoldenTolerance).matches);
}

TEST_CASE("a different sample rate does not match") {
    Render other = silence();
    other.sampleRate = 44100;
    CHECK_FALSE(compare(silence(), other, kGoldenTolerance).matches);
}

TEST_CASE("a different channel count does not match") {
    Render other = silence();
    other.channels = 1;
    CHECK_FALSE(compare(silence(), other, kGoldenTolerance).matches);
}
