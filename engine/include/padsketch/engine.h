// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <atomic>

namespace padsketch {

// Engine version as "major.minor.patch". The string is static and null-terminated.
[[nodiscard]] const char* version() noexcept;

class Engine {
public:
    static constexpr double kToneFrequencyHz = 440.0;
    static constexpr float kTonePeak = 0.25f;  // about -12 dBFS
    static constexpr double kToneRampSeconds = 0.010;

    static constexpr int kPadCount = 16;

    // Call before the first process(), and again whenever the audio format changes.
    // Never call it on the audio thread or while process() is running: it writes state that
    // process() uses, and later versions allocate here so that process() does not have to.
    // Resets the tone's phase and gain to zero, but keeps the enabled flag, so an enabled tone
    // fades in again. If sampleRate is not a positive, finite number, the engine is left
    // unprepared, even if an earlier prepare() was valid.
    void prepare(double sampleRate, int maxFrames);

    // Real-time safe: does not allocate, lock or throw.
    // Fills interleavedStereoOut with 2 * frames samples: the test tone while it is enabled,
    // otherwise silence. While the engine is unprepared, which it is until a valid prepare(),
    // it always writes silence.
    // frames must not exceed the maxFrames given to prepare(). If frames is zero or
    // negative, nothing is written and the pointer may be null.
    //
    // The tone is a sine at kToneFrequencyHz with peak kTonePeak, the same on both channels.
    // Its gain is a whole number of steps out of rampFrames, where
    // rampFrames = max(1, round(kToneRampSeconds * sampleRate)). For each frame:
    //   1. The gain moves one step towards its target, which is rampFrames steps when the tone
    //      is enabled and zero when it is not. At the target it stays put.
    //   2. If the gain is zero, the frame is exactly 0.0f and the phase returns to zero.
    //      Otherwise the frame is kTonePeak * (steps / rampFrames) * sin(2 * pi * phase), and
    //      the phase then advances by kToneFrequencyHz / sampleRate cycles.
    // So a full fade takes rampFrames frames: the last frame of a fade-in has full gain, and
    // the last frame of a fade-out is exactly zero.
    void process(float* interleavedStereoOut, int frames) noexcept;

    // Wait-free. Safe from any thread, also while process() runs. process() reads the flag once
    // at the start of each call, so a change takes effect at the next call.
    void setToneEnabled(bool enabled) noexcept;
    [[nodiscard]] bool toneEnabled() const noexcept;

private:
    static_assert(std::atomic<bool>::is_always_lock_free);
    std::atomic<bool> toneEnabled_{false};

    // Written by prepare(), read by process().
    double sampleRate_ = 0.0;
    int maxFrames_ = 0;
    double phaseIncrement_ = 0.0;  // cycles per frame
    int rampFrames_ = 0;           // zero while unprepared
    double rampStep_ = 0.0;        // gain per step

    // Reset by prepare(), then owned by process().
    double phase_ = 0.0;  // cycles in [0, 1)
    int gainSteps_ = 0;   // in [0, rampFrames_]
};

}  // namespace padsketch
