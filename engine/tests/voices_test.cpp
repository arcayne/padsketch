// SPDX-License-Identifier: GPL-3.0-or-later
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include "padsketch/engine.h"
#include "padsketch/test_kit.h"

using padsketch::Engine;
using padsketch::makePadSample;

namespace {
constexpr double kSampleRate = 48000.0;
constexpr int kMaxFrames = 512;
constexpr int kSampleFrames = 12000;   // length of a pad sample at kSampleRate
constexpr int kStealFadeFrames = 96;  // kStealFadeSeconds at kSampleRate

// Renders `frames` frames in blocks of at most `blockFrames`. Returns the left channel, and checks
// that the right one is equal.
std::vector<float> render(Engine& engine, int frames, int blockFrames = kMaxFrames) {
    std::vector<float> left;
    bool channelsMatch = true;
    while (frames > 0) {
        const int block = std::min(frames, blockFrames);
        std::vector<float> stereo(static_cast<std::size_t>(block) * 2);
        engine.process(stereo.data(), block);
        for (std::size_t i = 0; i < stereo.size(); i += 2) {
            left.push_back(stereo[i]);
            channelsMatch = channelsMatch && stereo[i] == stereo[i + 1];
        }
        frames -= block;
    }
    CHECK(channelsMatch);
    return left;
}

bool isSilent(const std::vector<float>& samples) {
    return std::all_of(samples.begin(), samples.end(), [](float x) { return x == 0.0f; });
}

// The first `frames` frames of a note.
std::vector<float> expectedNote(int pad, float velocity, int frames,
                                double sampleRate = kSampleRate) {
    std::vector<float> samples = makePadSample(pad, sampleRate);
    samples.resize(static_cast<std::size_t>(frames));
    for (float& sample : samples) {
        sample *= velocity;
    }
    return samples;
}

double largestDifference(const std::vector<float>& a, const std::vector<float>& b) {
    REQUIRE(a.size() == b.size());
    double largest = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        largest = std::max(largest, std::abs(static_cast<double>(a[i]) - b[i]));
    }
    return largest;
}

void trigger(Engine& engine, int count, int pad, float velocity) {
    for (int i = 0; i < count; ++i) {
        REQUIRE(engine.triggerPad(pad, velocity));
    }
}

// Holds when the queue is empty, no voice is stealing and no prepare() has discarded a note.
void checkEveryEventIsAccountedFor(const Engine& engine) {
    const Engine::Stats stats = engine.stats();
    CHECK(stats.eventsQueued == stats.notesStarted + stats.notesDropped);
}
}  // namespace

static_assert(noexcept(std::declval<Engine&>().triggerPad(0, 1.0f)));
static_assert(noexcept(std::declval<const Engine&>().stats()));

TEST_CASE("a note plays its sample once, scaled by the velocity") {
    for (const int pad : {0, 7, 15}) {
        for (const float velocity : {1.0f, 0.3f}) {
            CAPTURE(pad);
            CAPTURE(velocity);
            Engine engine;
            engine.prepare(kSampleRate, kMaxFrames);
            CHECK(isSilent(render(engine, 100)));

            REQUIRE(engine.triggerPad(pad, velocity));
            CHECK(engine.stats().eventsQueued == 1);
            CHECK(engine.stats().notesStarted == 0);
            std::vector<float> samples = render(engine, 100);
            CHECK(engine.stats().notesStarted == 1);
            CHECK(engine.stats().activeVoices == 1);

            const std::vector<float> rest = render(engine, kSampleFrames - 100);
            samples.insert(samples.end(), rest.begin(), rest.end());
            CHECK(samples == expectedNote(pad, velocity, kSampleFrames));
            CHECK(engine.stats().activeVoices == 0);
            CHECK(isSilent(render(engine, 1000)));
            checkEveryEventIsAccountedFor(engine);
        }
    }
}

TEST_CASE("notes add up") {
    // Two pads, and the same pad twice.
    for (const int secondPad : {8, 3}) {
        CAPTURE(secondPad);
        Engine engine;
        engine.prepare(kSampleRate, kMaxFrames);
        REQUIRE(engine.triggerPad(3, 0.5f));
        REQUIRE(engine.triggerPad(secondPad, 0.75f));
        const std::vector<float> samples = render(engine, kSampleFrames);

        std::vector<float> expected = expectedNote(3, 0.5f, kSampleFrames);
        const std::vector<float> second = expectedNote(secondPad, 0.75f, kSampleFrames);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            expected[i] += second[i];
        }
        CHECK(largestDifference(samples, expected) < 1.0e-6);
        CHECK(engine.stats().notesStarted == 2);
        CHECK(engine.stats().activeVoices == 0);
        checkEveryEventIsAccountedFor(engine);
    }
}

TEST_CASE("a note adds to the tone") {
    Engine toneOnly;
    toneOnly.prepare(kSampleRate, kMaxFrames);
    toneOnly.setToneEnabled(true);
    std::vector<float> expected = render(toneOnly, 2000);
    const std::vector<float> note = expectedNote(4, 0.5f, 2000);
    for (std::size_t i = 0; i < expected.size(); ++i) {
        expected[i] += note[i];
    }

    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    engine.setToneEnabled(true);
    REQUIRE(engine.triggerPad(4, 0.5f));
    CHECK(largestDifference(render(engine, 2000), expected) < 1.0e-6);
}

TEST_CASE("the block size does not change the notes") {
    std::vector<float> reference;
    for (const int blockFrames : {480, 1, 7, 64, 192}) {
        CAPTURE(blockFrames);
        Engine engine;
        engine.prepare(kSampleRate, kMaxFrames);
        std::vector<float> samples;
        // Enough notes to steal voices and to drop notes.
        for (int step = 0; step < 40; ++step) {
            for (int i = 0; i < step; ++i) {
                REQUIRE(engine.triggerPad((step + 3 * i) % Engine::kPadCount, 0.1f));
            }
            const std::vector<float> part = render(engine, 480, blockFrames);
            samples.insert(samples.end(), part.begin(), part.end());
        }
        CHECK(engine.stats().voicesStolen > 0);
        CHECK(engine.stats().notesDropped > 0);
        checkEveryEventIsAccountedFor(engine);

        if (reference.empty()) {
            reference = samples;
        }
        CHECK(samples == reference);
    }
}

TEST_CASE("triggerPad refuses invalid arguments and counts them nowhere") {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    CHECK_FALSE(engine.triggerPad(-1, 1.0f));
    CHECK_FALSE(engine.triggerPad(16, 1.0f));
    CHECK_FALSE(engine.triggerPad(0, kNan));
    CHECK_FALSE(engine.triggerPad(0, kInfinity));
    CHECK_FALSE(engine.triggerPad(0, -kInfinity));
    CHECK(isSilent(render(engine, 1000)));

    const Engine::Stats stats = engine.stats();
    CHECK(stats.eventsQueued == 0);
    CHECK(stats.eventsDropped == 0);
    CHECK(stats.notesStarted == 0);
    CHECK(stats.notesDropped == 0);
}

TEST_CASE("the velocity is clamped to the range 0 to 1") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    REQUIRE(engine.triggerPad(2, -1.0f));
    CHECK(isSilent(render(engine, kSampleFrames)));
    CHECK(engine.stats().notesStarted == 1);

    REQUIRE(engine.triggerPad(2, 2.0f));
    CHECK(render(engine, kSampleFrames) == expectedNote(2, 1.0f, kSampleFrames));
}

TEST_CASE("a full pool steals the note that started first") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    // Notes at velocity 0 take a voice without a sound. The first one takes voice 0 and ends
    // before the steal, so the oldest note is then the audible one in voice 1.
    trigger(engine, 1, 0, 0.0f);
    render(engine, 6000);
    trigger(engine, 1, 3, 1.0f);
    render(engine, 100);
    trigger(engine, 30, 0, 0.0f);
    render(engine, 5900);
    CHECK(engine.stats().activeVoices == 31);
    trigger(engine, 1, 0, 0.0f);
    render(engine, 100);
    CHECK(engine.stats().activeVoices == 32);
    CHECK(engine.stats().voicesStolen == 0);

    constexpr int kStolenAt = 6100;  // position of the audible note
    trigger(engine, 1, 9, 0.5f);
    const std::vector<float> fade = render(engine, kStealFadeFrames);
    const std::vector<float> oldSample = makePadSample(3, kSampleRate);
    std::vector<float> expectedFade;
    for (int n = 0; n < kStealFadeFrames; ++n) {
        const double gain = static_cast<double>(kStealFadeFrames - 1 - n) / kStealFadeFrames;
        expectedFade.push_back(
            static_cast<float>(gain * oldSample[static_cast<std::size_t>(kStolenAt + n)]));
    }
    CHECK(largestDifference(fade, expectedFade) < 1.0e-6);
    CHECK_FALSE(isSilent(fade));
    CHECK(fade.back() == 0.0f);

    CHECK(engine.stats().voicesStolen == 1);
    CHECK(engine.stats().activeVoices == 32);
    CHECK(render(engine, 2000) == expectedNote(9, 0.5f, 2000));
    CHECK(engine.stats().notesStarted == 34);
    checkEveryEventIsAccountedFor(engine);
}

TEST_CASE("a stolen note that ends during its fade makes room at once") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, Engine::kVoiceCount, 0, 0.0f);
    render(engine, kSampleFrames - 10);
    trigger(engine, 1, 5, 1.0f);
    CHECK(isSilent(render(engine, 10)));
    CHECK(render(engine, 1000) == expectedNote(5, 1.0f, 1000));
    CHECK(engine.stats().voicesStolen == 1);
    checkEveryEventIsAccountedFor(engine);
}

TEST_CASE("a pending note counts as started only when it starts") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, Engine::kVoiceCount, 0, 0.1f);
    render(engine, 100);
    trigger(engine, 1, 5, 1.0f);
    render(engine, kStealFadeFrames - 1);
    CHECK(engine.stats().voicesStolen == 1);
    CHECK(engine.stats().notesStarted == 32);
    render(engine, 1);
    CHECK(engine.stats().notesStarted == 33);
}

TEST_CASE("notes are dropped when every voice is stealing") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, 32, 0, 0.1f);
    render(engine, 100);
    trigger(engine, 40, 1, 0.1f);
    render(engine, 200);

    const Engine::Stats stats = engine.stats();
    CHECK(stats.eventsQueued == 72);
    CHECK(stats.eventsDropped == 0);
    CHECK(stats.notesStarted == 64);
    CHECK(stats.voicesStolen == 32);
    CHECK(stats.notesDropped == 8);
    CHECK(stats.activeVoices == 32);
    checkEveryEventIsAccountedFor(engine);

    render(engine, kSampleFrames);
    CHECK(engine.stats().activeVoices == 0);
    checkEveryEventIsAccountedFor(engine);
}

TEST_CASE("a full queue refuses events") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, 256, 0, 0.1f);
    CHECK_FALSE(engine.triggerPad(0, 0.1f));
    CHECK(engine.stats().eventsQueued == 256);
    CHECK(engine.stats().eventsDropped == 1);

    // One call takes all events, and there is room again.
    render(engine, 1);
    CHECK(engine.stats().notesDropped == 256 - 2 * Engine::kVoiceCount);
    CHECK(engine.triggerPad(0, 0.1f));
    render(engine, 200);
    checkEveryEventIsAccountedFor(engine);
}

TEST_CASE("the output is clamped") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, 8, 0, 1.0f);
    const std::vector<float> samples = render(engine, kSampleFrames);
    const auto [lowest, highest] = std::minmax_element(samples.begin(), samples.end());
    CHECK(*lowest >= -1.0f);
    CHECK(*highest == 1.0f);
}

TEST_CASE("prepare cuts notes, discards events and keeps the counters") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, 33, 0, 1.0f);  // The last one is a pending note when prepare() runs.
    render(engine, 50);
    trigger(engine, 5, 1, 1.0f);
    CHECK(engine.stats().activeVoices == 32);

    engine.prepare(44100.0, kMaxFrames);
    CHECK(engine.stats().activeVoices == 0);
    CHECK(isSilent(render(engine, 1000)));
    const Engine::Stats stats = engine.stats();
    CHECK(stats.eventsQueued == 38);
    CHECK(stats.eventsDropped == 0);
    CHECK(stats.notesStarted == 32);
    CHECK(stats.voicesStolen == 1);
    CHECK(stats.notesDropped == 0);
    CHECK(stats.activeVoices == 0);

    // The kit has the new sample rate.
    trigger(engine, 1, 6, 1.0f);
    CHECK(render(engine, 11025) == expectedNote(6, 1.0f, 11025, 44100.0));
    CHECK(engine.stats().notesStarted == 33);
    CHECK(engine.stats().activeVoices == 0);
}

TEST_CASE("an unprepared engine stays silent and leaves the queue alone") {
    Engine engine;
    engine.prepare(kSampleRate, kMaxFrames);
    trigger(engine, 3, 0, 1.0f);
    render(engine, 100);

    engine.prepare(0.0, kMaxFrames);
    CHECK(engine.stats().activeVoices == 0);
    trigger(engine, 256, 0, 1.0f);
    CHECK(isSilent(render(engine, 1000)));
    CHECK(engine.stats().notesStarted == 3);
    CHECK_FALSE(engine.triggerPad(0, 1.0f));  // Still full.

    // The next valid prepare() discards what was queued.
    engine.prepare(kSampleRate, kMaxFrames);
    CHECK(isSilent(render(engine, 1000)));
    trigger(engine, 1, 0, 1.0f);
    CHECK(render(engine, 1000) == expectedNote(0, 1.0f, 1000));
}
