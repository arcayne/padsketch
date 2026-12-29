// SPDX-License-Identifier: GPL-3.0-or-later
#include "padsketch/engine.h"

#include <algorithm>
#include <cstddef>

namespace padsketch {

namespace {
constexpr std::size_t kChannels = 2;
}  // namespace

const char* version() noexcept {
    return PADSKETCH_ENGINE_VERSION;
}

void Engine::prepare(double sampleRate, int maxFrames) {
    sampleRate_ = sampleRate;
    maxFrames_ = maxFrames;
}

void Engine::process(float* interleavedStereoOut, int frames) noexcept {
    if (frames <= 0) {
        return;
    }
    std::fill_n(interleavedStereoOut, static_cast<std::size_t>(frames) * kChannels, 0.0f);
}

}  // namespace padsketch
