// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace padsketch {

// Engine version as "major.minor.patch". The string is static and null-terminated.
[[nodiscard]] const char* version() noexcept;

class Engine {
public:
    // Call before the first process(), and again whenever the audio format changes.
    // Never call it on the audio thread or while process() is running: later versions
    // allocate here so that process() does not have to.
    void prepare(double sampleRate, int maxFrames);

    // Real-time safe: does not allocate, lock or throw.
    // Fills interleavedStereoOut with 2 * frames samples. For now they are all silence.
    // frames must not exceed the maxFrames given to prepare(). If frames is zero or
    // negative, nothing is written and the pointer may be null.
    void process(float* interleavedStereoOut, int frames) noexcept;

private:
    double sampleRate_ = 0.0;
    int maxFrames_ = 0;
};

}  // namespace padsketch
