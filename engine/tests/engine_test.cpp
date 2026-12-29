// SPDX-License-Identifier: GPL-3.0-or-later
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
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
}  // namespace

static_assert(noexcept(padsketch::version()));
static_assert(noexcept(std::declval<padsketch::Engine&>().process(nullptr, 0)));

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
