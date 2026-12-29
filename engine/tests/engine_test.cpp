// SPDX-License-Identifier: GPL-3.0-or-later
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

#include "padsketch/engine.h"

namespace {
constexpr int kMaxFrames = 512;
constexpr float kSentinel = 1.0f;

bool allEqual(std::vector<float>::const_iterator first,
              std::vector<float>::const_iterator last, float value) {
    return std::all_of(first, last, [value](float sample) { return sample == value; });
}

// Appends `frames` frames to `out`, rendered in blocks of at most `blockFrames`.
void render(padsketch::Engine& engine, std::vector<float>& out, int frames,
            int blockFrames = kMaxFrames) {
    while (frames > 0) {
        const int block = std::min(frames, blockFrames);
        const std::size_t offset = out.size();
        out.resize(offset + static_cast<std::size_t>(block) * 2);
        engine.process(out.data() + offset, block);
        frames -= block;
    }
}

// The tone at full gain, `n` frames after it started from phase zero.
double expectedTone(int n, double sampleRate) {
    return padsketch::Engine::kTonePeak *
           std::sin(2.0 * std::numbers::pi * padsketch::Engine::kToneFrequencyHz * n / sampleRate);
}

// The sample of the left channel at frame `n`.
float left(const std::vector<float>& samples, int n) {
    return samples[static_cast<std::size_t>(n) * 2];
}

float right(const std::vector<float>& samples, int n) {
    return samples[static_cast<std::size_t>(n) * 2 + 1];
}
}  // namespace

static_assert(noexcept(padsketch::version()));
static_assert(noexcept(std::declval<padsketch::Engine&>().process(nullptr, 0)));
static_assert(noexcept(std::declval<padsketch::Engine&>().setToneEnabled(true)));
static_assert(noexcept(std::declval<const padsketch::Engine&>().toneEnabled()));

TEST_CASE("version matches the CMake project version") {
    CHECK(std::string_view(padsketch::version()) == PADSKETCH_EXPECTED_ENGINE_VERSION);
}

TEST_CASE("process fills exactly the requested frames with silence") {
    padsketch::Engine engine;
    engine.prepare(48000.0, kMaxFrames);

    for (const int frames : {0, 1, 63, kMaxFrames}) {
        CAPTURE(frames);
        // One extra frame at the end catches writes past the requested range.
        std::vector<float> buffer(static_cast<std::size_t>(kMaxFrames + 1) * 2, kSentinel);
        engine.process(buffer.data(), frames);

        const auto end = buffer.cbegin() + frames * 2;
        CHECK(allEqual(buffer.cbegin(), end, 0.0f));
        CHECK(allEqual(end, buffer.cend(), kSentinel));
    }
}

TEST_CASE("a zero-frame call accepts a null buffer") {
    padsketch::Engine engine;
    engine.prepare(48000.0, kMaxFrames);
    engine.process(nullptr, 0);
}

TEST_CASE("the tone is off by default and the flag can be read back") {
    padsketch::Engine engine;
    CHECK_FALSE(engine.toneEnabled());
    engine.setToneEnabled(true);
    CHECK(engine.toneEnabled());
    engine.setToneEnabled(false);
    CHECK_FALSE(engine.toneEnabled());
}

TEST_CASE("the tone ramps up linearly and then matches the sine") {
    for (const double sampleRate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(sampleRate);
        const int rampFrames = static_cast<int>(std::lround(sampleRate / 100.0));
        const int frames = static_cast<int>(sampleRate);

        padsketch::Engine engine;
        engine.prepare(sampleRate, kMaxFrames);
        engine.setToneEnabled(true);
        std::vector<float> samples;
        render(engine, samples, frames);

        double largestError = 0.0;
        bool channelsMatch = true;
        for (int n = 0; n < frames; ++n) {
            const double gain = std::min(1.0, static_cast<double>(n + 1) / rampFrames);
            const double error = std::abs(left(samples, n) - gain * expectedTone(n, sampleRate));
            largestError = std::max(largestError, error);
            channelsMatch = channelsMatch && left(samples, n) == right(samples, n);
        }
        CHECK(largestError < 1e-5);
        CHECK(channelsMatch);
    }
}

TEST_CASE("the tone reaches its peak and never exceeds it") {
    padsketch::Engine engine;
    engine.prepare(48000.0, kMaxFrames);
    engine.setToneEnabled(true);
    std::vector<float> samples;
    render(engine, samples, 48000);

    float peak = 0.0f;
    for (const float sample : samples) {
        peak = std::max(peak, std::abs(sample));
    }
    CHECK(peak <= padsketch::Engine::kTonePeak + 1e-6f);
    CHECK(peak >= 0.249f);
}

TEST_CASE("the block size does not change the output") {
    constexpr int kFrames = 10000;
    std::vector<float> reference;
    for (const int blockFrames : {kMaxFrames, 1, 7, 64, 480}) {
        CAPTURE(blockFrames);
        padsketch::Engine engine;
        engine.prepare(48000.0, kMaxFrames);
        engine.setToneEnabled(true);
        std::vector<float> samples;
        render(engine, samples, kFrames, blockFrames);

        if (reference.empty()) {
            reference = samples;
        }
        // operator== on vectors compares every sample exactly.
        CHECK(samples == reference);
    }
}

TEST_CASE("switching the tone on and off does not click") {
    constexpr double kSampleRate = 48000.0;
    constexpr int kRampFrames = 480;
    padsketch::Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);

    std::vector<float> samples;
    render(engine, samples, 100);
    engine.setToneEnabled(true);
    render(engine, samples, 5000);
    engine.setToneEnabled(false);
    render(engine, samples, 1000);
    engine.setToneEnabled(true);
    render(engine, samples, 2000);
    engine.setToneEnabled(false);
    render(engine, samples, 200);  // Shorter than the ramp, so the tone is still fading out.
    engine.setToneEnabled(true);
    render(engine, samples, 1000);

    float largestStep = 0.0f;
    float previous = 0.0f;
    for (std::size_t i = 0; i < samples.size(); i += 2) {
        largestStep = std::max(largestStep, std::abs(samples[i] - previous));
        previous = samples[i];
    }
    const double peak = padsketch::Engine::kTonePeak;
    const double limit =
        2.0 * std::numbers::pi * padsketch::Engine::kToneFrequencyHz / kSampleRate * peak +
        peak / kRampFrames;
    CHECK(largestStep <= limit + 1e-6);
}

TEST_CASE("the tone fades out to exact silence and restarts from phase zero") {
    constexpr int kRampFrames = 480;
    padsketch::Engine engine;
    engine.prepare(48000.0, kMaxFrames);

    engine.setToneEnabled(true);
    std::vector<float> firstStart;
    render(engine, firstStart, 5000);

    engine.setToneEnabled(false);
    std::vector<float> fadeOut;
    render(engine, fadeOut, kRampFrames * 3);
    // The last frame of the ramp is the first silent one.
    CHECK_FALSE(allEqual(fadeOut.cbegin(), fadeOut.cbegin() + (kRampFrames - 1) * 2, 0.0f));
    CHECK(allEqual(fadeOut.cbegin() + (kRampFrames - 1) * 2, fadeOut.cend(), 0.0f));

    engine.setToneEnabled(true);
    std::vector<float> secondStart;
    render(engine, secondStart, 5000);
    CHECK(secondStart == firstStart);
}

TEST_CASE("enabling the tone during a fade-out ramps up from the current gain") {
    constexpr double kSampleRate = 48000.0;
    constexpr int kRampFrames = 480;
    constexpr int kFadeFrames = 120;
    padsketch::Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);

    std::vector<float> samples;
    engine.setToneEnabled(true);
    render(engine, samples, 1000);
    engine.setToneEnabled(false);
    render(engine, samples, kFadeFrames);
    engine.setToneEnabled(true);
    render(engine, samples, 1000);

    // The phase keeps running, and the gain climbs from where the fade-out stopped.
    double largestError = 0.0;
    for (int n = 0; n < 1000; ++n) {
        const double gain =
            std::min(1.0, static_cast<double>(kRampFrames - kFadeFrames + n + 1) / kRampFrames);
        const int frame = 1000 + kFadeFrames + n;
        const double error =
            std::abs(left(samples, frame) - gain * expectedTone(frame, kSampleRate));
        largestError = std::max(largestError, error);
    }
    CHECK(largestError < 1e-5);
}

TEST_CASE("the tone has the right frequency at common sample rates") {
    for (const int sampleRate : {44100, 48000, 96000}) {
        CAPTURE(sampleRate);
        padsketch::Engine engine;
        engine.prepare(sampleRate, kMaxFrames);
        engine.setToneEnabled(true);
        std::vector<float> samples;
        render(engine, samples, sampleRate);

        int upwardCrossings = 0;
        for (int n = 1; n < sampleRate; ++n) {
            if (left(samples, n - 1) <= 0.0f && left(samples, n) > 0.0f) {
                ++upwardCrossings;
            }
        }
        CHECK(upwardCrossings >= 439);
        CHECK(upwardCrossings <= 441);
    }
}

TEST_CASE("prepare resets phase and gain and keeps the flag") {
    padsketch::Engine engine;
    engine.prepare(48000.0, kMaxFrames);
    engine.setToneEnabled(true);
    std::vector<float> firstStart;
    render(engine, firstStart, 5000);

    engine.prepare(48000.0, kMaxFrames);
    CHECK(engine.toneEnabled());
    std::vector<float> secondStart;
    render(engine, secondStart, 5000);
    CHECK(secondStart == firstStart);

    engine.setToneEnabled(false);
    engine.prepare(48000.0, kMaxFrames);
    CHECK_FALSE(engine.toneEnabled());
    std::vector<float> silence;
    render(engine, silence, kMaxFrames);
    CHECK(allEqual(silence.cbegin(), silence.cend(), 0.0f));
}

TEST_CASE("process before prepare writes silence even with the tone enabled") {
    padsketch::Engine engine;
    engine.setToneEnabled(true);
    std::vector<float> buffer(static_cast<std::size_t>(kMaxFrames) * 2, kSentinel);
    engine.process(buffer.data(), kMaxFrames);
    CHECK(allEqual(buffer.cbegin(), buffer.cend(), 0.0f));
}

TEST_CASE("prepare with an invalid sample rate silences the engine until a valid one") {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
    for (const double invalidRate : {0.0, -48000.0, kNan, kInfinity, -kInfinity}) {
        CAPTURE(invalidRate);
        padsketch::Engine engine;
        engine.setToneEnabled(true);
        std::vector<float> beforeValid(static_cast<std::size_t>(kMaxFrames) * 2, kSentinel);
        engine.prepare(invalidRate, kMaxFrames);
        engine.process(beforeValid.data(), kMaxFrames);
        CHECK(allEqual(beforeValid.cbegin(), beforeValid.cend(), 0.0f));

        engine.prepare(48000.0, kMaxFrames);
        std::vector<float> firstStart;
        render(engine, firstStart, 5000);
        CHECK_FALSE(allEqual(firstStart.cbegin(), firstStart.cend(), 0.0f));

        engine.prepare(invalidRate, kMaxFrames);
        CHECK(engine.toneEnabled());
        std::vector<float> afterValid(static_cast<std::size_t>(kMaxFrames) * 2, kSentinel);
        engine.process(afterValid.data(), kMaxFrames);
        CHECK(allEqual(afterValid.cbegin(), afterValid.cend(), 0.0f));

        engine.prepare(48000.0, kMaxFrames);
        std::vector<float> secondStart;
        render(engine, secondStart, 5000);
        CHECK(secondStart == firstStart);
    }
}

TEST_CASE("the tone writes only the requested frames") {
    padsketch::Engine engine;
    engine.prepare(48000.0, kMaxFrames);
    engine.setToneEnabled(true);
    std::vector<float> buffer(static_cast<std::size_t>(kMaxFrames + 1) * 2, kSentinel);
    engine.process(buffer.data(), 63);
    CHECK_FALSE(allEqual(buffer.cbegin(), buffer.cbegin() + 63 * 2, kSentinel));
    CHECK(allEqual(buffer.cbegin() + 63 * 2, buffer.cend(), kSentinel));
}
