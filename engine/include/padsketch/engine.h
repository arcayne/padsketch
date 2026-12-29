// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "padsketch/spsc_queue.h"

namespace padsketch {

// Engine version as "major.minor.patch". The string is static and null-terminated.
[[nodiscard]] const char* version() noexcept;

class Engine {
public:
    static constexpr double kToneFrequencyHz = 440.0;
    static constexpr float kTonePeak = 0.25f;  // about -12 dBFS
    static constexpr double kToneRampSeconds = 0.010;

    static constexpr int kPadCount = 16;
    static constexpr int kVoiceCount = 32;  // notes that can sound at the same time
    static constexpr int kEventQueueCapacity = 256;
    static constexpr double kStealFadeSeconds = 0.002;

    // Each counter runs from construction and wraps around. The one exception is that prepare()
    // sets activeVoices to zero.
    struct Stats {
        std::uint32_t eventsQueued = 0;   // calls of triggerPad() that were accepted
        std::uint32_t eventsDropped = 0;  // calls that were refused because the queue was full
        std::uint32_t notesStarted = 0;   // notes that began to sound
        std::uint32_t voicesStolen = 0;   // voices taken from a sounding note
        std::uint32_t notesDropped = 0;   // notes lost because no voice could be taken
        std::uint32_t activeVoices = 0;   // voices not free at the end of the last process()
    };

    // Call before the first process(), and again whenever the audio format changes.
    // Never call it on the audio thread, or while process() or triggerPad() is running: it
    // writes state that they use, and it allocates so that process() does not have to.
    // Resets the tone's phase and gain to zero, but keeps the enabled flag, so an enabled tone
    // fades in again. Builds the test kit for the new sample rate, cuts all notes and empties
    // the event queue. The events and pending notes that it discards are not counted.
    // If sampleRate is not a positive, finite number, the kit is empty and the engine is left
    // unprepared, even if an earlier prepare() was valid.
    void prepare(double sampleRate, int maxFrames);

    // Real-time safe: does not allocate, lock or throw.
    // Fills interleavedStereoOut with 2 * frames samples: the sum of the test tone and of all
    // sounding notes, clamped to the range -1 to 1, the same on both channels. While the engine
    // is unprepared, which it is until a valid prepare(), it always writes silence and leaves
    // the event queue alone.
    // frames must not exceed the maxFrames given to prepare(). If frames is zero or
    // negative, nothing is written and the pointer may be null.
    //
    // The tone is a sine at kToneFrequencyHz with peak kTonePeak.
    // Its gain is a whole number of steps out of rampFrames, where
    // rampFrames = max(1, round(kToneRampSeconds * sampleRate)). For each frame:
    //   1. The gain moves one step towards its target, which is rampFrames steps when the tone
    //      is enabled and zero when it is not. At the target it stays put.
    //   2. If the gain is zero, the frame is exactly 0.0f and the phase returns to zero.
    //      Otherwise the frame is kTonePeak * (steps / rampFrames) * sin(2 * pi * phase), and
    //      the phase then advances by kToneFrequencyHz / sampleRate cycles.
    // So a full fade takes rampFrames frames: the last frame of a fade-in has full gain, and
    // the last frame of a fade-out is exactly zero.
    //
    // Pad events take effect at the start of the next call, in the order they were queued. Each
    // one starts a note, which plays the sample of its pad once, to the end, times its velocity:
    //   1. The note takes the free voice with the lowest index.
    //   2. If no voice is free, it steals the playing voice whose note started first. That voice
    //      fades out over stealFadeFrames = max(1, round(kStealFadeSeconds * sampleRate))
    //      frames, the last of which is exactly zero, and the new note starts in the next frame.
    //      If the old sample ends before that, the new note starts right after its end.
    //   3. If every voice is already being stolen, the note is lost.
    void process(float* interleavedStereoOut, int frames) noexcept;

    // Wait-free. Safe from any thread, also while process() runs. process() reads the flag once
    // at the start of each call, so a change takes effect at the next call.
    void setToneEnabled(bool enabled) noexcept;
    [[nodiscard]] bool toneEnabled() const noexcept;

    // Wait-free, and makes no system call. Queues a note on a pad for the next process().
    // Only one thread at a time may call it. It may run at the same time as process(), but never
    // while prepare() runs.
    // The velocity is clamped to the range 0 to 1. Returns true if the event was queued, and
    // false if the queue was full. If `pad` is not in 0 to kPadCount - 1 or the velocity is not
    // finite, it returns false and counts nothing.
    bool triggerPad(int pad, float velocity) noexcept;

    // Safe from any thread at any time. The counters are read one by one, so while other threads
    // run, they may belong to slightly different moments.
    // When the queue is empty and no voice is being stolen, eventsQueued equals notesStarted plus
    // notesDropped, as long as no prepare() has discarded an event or a pending note.
    [[nodiscard]] Stats stats() const noexcept;

private:
    struct PadEvent {
        int pad = 0;
        float velocity = 0.0f;
    };

    enum class VoiceState { kFree, kPlaying, kStealing };

    struct Voice {
        VoiceState state = VoiceState::kFree;
        PadEvent note;                  // the note that sounds
        std::size_t position = 0;       // next frame of its sample
        std::uint64_t startNumber = 0;  // lower means that the note started earlier
        // Used only while the voice is stealing.
        int fadeFrames = 0;  // frames left in the fade, in [0, stealFadeFrames_]
        PadEvent pendingNote;
    };

    void handleEvent(const PadEvent& event) noexcept;
    void startNote(Voice& voice, const PadEvent& note) noexcept;
    double renderVoice(Voice& voice) noexcept;
    void publishStats() noexcept;

    static_assert(std::atomic<bool>::is_always_lock_free);
    std::atomic<bool> toneEnabled_{false};

    // Pushed by triggerPad(), popped by process(). prepare() empties it.
    SpscQueue<PadEvent, kEventQueueCapacity> events_;

    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
    // Written only by the thread that calls triggerPad().
    std::atomic<std::uint32_t> eventsQueued_{0};
    std::atomic<std::uint32_t> eventsDropped_{0};
    // Written only by process(), once per call. prepare() also sets activeVoices_ to zero.
    std::atomic<std::uint32_t> notesStarted_{0};
    std::atomic<std::uint32_t> voicesStolen_{0};
    std::atomic<std::uint32_t> notesDropped_{0};
    std::atomic<std::uint32_t> activeVoices_{0};

    // Written by prepare(), read by process().
    double sampleRate_ = 0.0;
    int maxFrames_ = 0;
    double phaseIncrement_ = 0.0;  // cycles per frame
    int rampFrames_ = 0;           // zero while unprepared
    double rampStep_ = 0.0;        // gain per step
    int stealFadeFrames_ = 0;
    std::array<std::vector<float>, kPadCount> kit_;  // one sample per pad, empty while unprepared

    // Reset by prepare(), then owned by process().
    double phase_ = 0.0;  // cycles in [0, 1)
    int gainSteps_ = 0;   // in [0, rampFrames_]
    std::array<Voice, kVoiceCount> voices_;

    // Owned by process(), which publishes the counts in the atomics above.
    std::uint64_t nextStartNumber_ = 0;
    std::uint32_t notesStartedCount_ = 0;
    std::uint32_t voicesStolenCount_ = 0;
    std::uint32_t notesDroppedCount_ = 0;
};

}  // namespace padsketch
