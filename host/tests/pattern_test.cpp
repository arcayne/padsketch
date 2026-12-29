// SPDX-License-Identifier: GPL-3.0-or-later
#include "pattern.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>

#include "compare.h"
#include "wav.h"

using padsketch::host::Render;
using padsketch::host::renderTonePattern;

namespace {
constexpr std::size_t kFrames = 6336;

bool isSilent(const Render& render, std::size_t firstFrame, std::size_t endFrame) {
    return std::all_of(render.samples.begin() + static_cast<std::ptrdiff_t>(firstFrame * 2),
                       render.samples.begin() + static_cast<std::ptrdiff_t>(endFrame * 2),
                       [](float sample) { return sample == 0.0f; });
}
}  // namespace

TEST_CASE("the pattern has 6336 stereo frames at 48000 Hz") {
    const Render render = renderTonePattern();
    CHECK(render.sampleRate == 48000);
    CHECK(render.channels == 2);
    CHECK(render.samples.size() == kFrames * 2);
}

TEST_CASE("both channels of the pattern are equal") {
    const Render render = renderTonePattern();
    bool equal = true;
    for (std::size_t i = 0; i < render.samples.size(); i += 2) {
        equal = equal && render.samples[i] == render.samples[i + 1];
    }
    CHECK(equal);
}

TEST_CASE("the pattern starts at zero and ends with silence") {
    const Render render = renderTonePattern();
    REQUIRE(render.samples.size() == kFrames * 2);
    CHECK(isSilent(render, 0, 1));

    // The last switch-off is before block 22, and a full fade takes 480 frames. The last frame
    // of the fade is already zero.
    constexpr std::size_t kLastFadeOut = 22 * 192;
    constexpr std::size_t kSilenceStart = kLastFadeOut + 480 - 1;
    CHECK_FALSE(isSilent(render, kSilenceStart - 2, kSilenceStart));
    CHECK(isSilent(render, kSilenceStart, kFrames));
}

TEST_CASE("the second switch-on falls inside a fade-out") {
    const Render render = renderTonePattern();
    REQUIRE(render.samples.size() == kFrames * 2);
    // After one block of fade-out and one block of fade-in the tone is back at full gain. A
    // fade-in from silence would still be at 40 percent.
    float peak = 0.0f;
    for (std::size_t frame = 12 * 192; frame < 13 * 192; ++frame) {
        peak = std::max(peak, render.samples[frame * 2]);
    }
    CHECK(peak > 0.249f);
}

TEST_CASE("a perturbed render does not match the golden file") {
    const Render golden = padsketch::host::readWavFile(PADSKETCH_TONE_GOLDEN_FILE);
    Render render = renderTonePattern();
    REQUIRE(padsketch::host::compare(render, golden, padsketch::host::kGoldenTolerance).matches);
    for (float& sample : render.samples) {
        sample *= 1.001f;
    }
    CHECK_FALSE(
        padsketch::host::compare(render, golden, padsketch::host::kGoldenTolerance).matches);
}
