// SPDX-License-Identifier: GPL-3.0-or-later
#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>

#include "compare.h"
#include "pattern.h"
#include "wav.h"

using padsketch::host::PadPatternResult;
using padsketch::host::Render;
using padsketch::host::renderPadPattern;

namespace {
constexpr std::size_t kFrames = 21120;
constexpr std::size_t kSilenceStart = 19775;
}  // namespace

TEST_CASE("the pad pattern has 21120 equal stereo frames that stay below the clamp") {
    const Render render = renderPadPattern().render;
    CHECK(render.sampleRate == 48000);
    CHECK(render.channels == 2);
    REQUIRE(render.samples.size() == kFrames * 2);

    bool channelsMatch = true;
    bool belowClamp = true;
    for (std::size_t i = 0; i < render.samples.size(); i += 2) {
        channelsMatch = channelsMatch && render.samples[i] == render.samples[i + 1];
        belowClamp = belowClamp && std::abs(render.samples[i]) < 1.0f;
    }
    CHECK(channelsMatch);
    CHECK(belowClamp);
}

TEST_CASE("the pad pattern ends with exact silence") {
    const Render render = renderPadPattern().render;
    REQUIRE(render.samples.size() == kFrames * 2);
    CHECK(render.samples[(kSilenceStart - 1) * 2] != 0.0f);
    bool silent = true;
    for (std::size_t i = kSilenceStart * 2; i < render.samples.size(); ++i) {
        silent = silent && render.samples[i] == 0.0f;
    }
    CHECK(silent);
}

TEST_CASE("the pad pattern steals voices and drops notes") {
    const PadPatternResult result = renderPadPattern();
    CHECK(result.stats.eventsQueued == 104);
    CHECK(result.stats.eventsDropped == 0);
    CHECK(result.stats.notesStarted == 88);
    CHECK(result.stats.voicesStolen == 56);
    CHECK(result.stats.notesDropped == 16);
    CHECK(result.stats.activeVoices == 0);
}

TEST_CASE("a perturbed pad pattern does not match the golden file") {
    const Render golden = padsketch::host::readWavFile(PADSKETCH_PAD_GOLDEN_FILE);
    Render render = renderPadPattern().render;
    REQUIRE(padsketch::host::compare(render, golden, padsketch::host::kGoldenTolerance).matches);
    for (float& sample : render.samples) {
        sample *= 1.001f;
    }
    CHECK_FALSE(
        padsketch::host::compare(render, golden, padsketch::host::kGoldenTolerance).matches);
}
