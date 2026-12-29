// SPDX-License-Identifier: GPL-3.0-or-later
#include "padsketch/engine.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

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
    phase_ = 0.0;
    gainSteps_ = 0;
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0) {
        rampFrames_ = 0;  // Unprepared: process() writes silence.
        return;
    }
    phaseIncrement_ = kToneFrequencyHz / sampleRate;
    rampFrames_ = std::max(1, static_cast<int>(std::lround(kToneRampSeconds * sampleRate)));
    rampStep_ = 1.0 / rampFrames_;
}

void Engine::process(float* interleavedStereoOut, int frames) noexcept {
    if (frames <= 0) {
        return;
    }
    const std::size_t sampleCount = static_cast<std::size_t>(frames) * kChannels;
    if (rampFrames_ == 0) {  // Unprepared.
        std::fill_n(interleavedStereoOut, sampleCount, 0.0f);
        return;
    }

    // Relaxed is enough: the flag does not publish any other data.
    const bool enabled = toneEnabled_.load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < sampleCount; i += kChannels) {
        if (enabled) {
            gainSteps_ = std::min(gainSteps_ + 1, rampFrames_);
        } else {
            gainSteps_ = std::max(gainSteps_ - 1, 0);
        }

        float sample = 0.0f;
        if (gainSteps_ == 0) {
            phase_ = 0.0;
        } else {
            const double gain = kTonePeak * (gainSteps_ * rampStep_);
            sample = static_cast<float>(gain * std::sin(2.0 * std::numbers::pi * phase_));
            phase_ += phaseIncrement_;
            phase_ -= std::floor(phase_);
        }
        interleavedStereoOut[i] = sample;
        interleavedStereoOut[i + 1] = sample;
    }
}

void Engine::setToneEnabled(bool enabled) noexcept {
    toneEnabled_.store(enabled, std::memory_order_relaxed);
}

bool Engine::toneEnabled() const noexcept {
    return toneEnabled_.load(std::memory_order_relaxed);
}

}  // namespace padsketch
