// SPDX-License-Identifier: GPL-3.0-or-later
#include "padsketch/engine.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

#include "padsketch/test_kit.h"

namespace padsketch {

namespace {
constexpr std::size_t kChannels = 2;

// Adds one to a counter that only the calling thread writes. A load and a store are then enough.
void increment(std::atomic<std::uint32_t>& counter) noexcept {
    counter.store(counter.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}
}  // namespace

const char* version() noexcept {
    return PADSKETCH_ENGINE_VERSION;
}

void Engine::prepare(double sampleRate, int maxFrames) {
    sampleRate_ = sampleRate;
    maxFrames_ = maxFrames;
    phase_ = 0.0;
    gainSteps_ = 0;
    voices_.fill(Voice{});
    activeVoices_.store(0, std::memory_order_relaxed);
    // Neither triggerPad() nor process() is running, so this thread may act as the consumer.
    PadEvent discarded;
    while (events_.pop(discarded)) {
    }
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0) {
        rampFrames_ = 0;  // Unprepared: process() writes silence.
        kit_.fill({});
        return;
    }
    for (int pad = 0; pad < kPadCount; ++pad) {
        kit_[static_cast<std::size_t>(pad)] = makePadSample(pad, sampleRate);
    }
    stealFadeFrames_ = std::max(1, static_cast<int>(std::lround(kStealFadeSeconds * sampleRate)));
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

    // Bounded, so that a producer that keeps pushing cannot hold up the audio thread.
    PadEvent event;
    for (int i = 0; i < kEventQueueCapacity && events_.pop(event); ++i) {
        handleEvent(event);
    }

    // Relaxed is enough: the flag does not publish any other data.
    const bool enabled = toneEnabled_.load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < sampleCount; i += kChannels) {
        if (enabled) {
            gainSteps_ = std::min(gainSteps_ + 1, rampFrames_);
        } else {
            gainSteps_ = std::max(gainSteps_ - 1, 0);
        }

        // Summed in double and converted to float once per frame.
        double sample = 0.0;
        if (gainSteps_ == 0) {
            phase_ = 0.0;
        } else {
            const double gain = kTonePeak * (gainSteps_ * rampStep_);
            sample = gain * std::sin(2.0 * std::numbers::pi * phase_);
            phase_ += phaseIncrement_;
            phase_ -= std::floor(phase_);
        }
        for (Voice& voice : voices_) {
            sample += renderVoice(voice);
        }

        const float out = static_cast<float>(std::clamp(sample, -1.0, 1.0));
        interleavedStereoOut[i] = out;
        interleavedStereoOut[i + 1] = out;
    }
    publishStats();
}

// Gives the note of one event to a voice, or drops it. Runs on the audio thread.
void Engine::handleEvent(const PadEvent& event) noexcept {
    Voice* oldestPlaying = nullptr;
    for (Voice& voice : voices_) {
        if (voice.state == VoiceState::kFree) {
            startNote(voice, event);
            return;
        }
        if (voice.state == VoiceState::kPlaying &&
            (oldestPlaying == nullptr || voice.startNumber < oldestPlaying->startNumber)) {
            oldestPlaying = &voice;
        }
    }
    if (oldestPlaying == nullptr) {  // Every voice is stealing.
        ++notesDroppedCount_;
        return;
    }
    oldestPlaying->state = VoiceState::kStealing;
    oldestPlaying->fadeFrames = stealFadeFrames_;
    oldestPlaying->pendingNote = event;
    ++voicesStolenCount_;
}

// Runs on the audio thread. `note` may be the pending note of the same voice.
void Engine::startNote(Voice& voice, const PadEvent& note) noexcept {
    voice.state = VoiceState::kPlaying;
    voice.note = note;
    voice.position = 0;
    voice.startNumber = nextStartNumber_++;
    ++notesStartedCount_;
}

// Returns the next frame of one voice and moves the voice on. Runs on the audio thread.
double Engine::renderVoice(Voice& voice) noexcept {
    if (voice.state == VoiceState::kFree) {
        return 0.0;
    }
    const std::vector<float>& sample = kit_[static_cast<std::size_t>(voice.note.pad)];
    double gain = voice.note.velocity;
    if (voice.state == VoiceState::kStealing) {
        // The fade moves before the frame is rendered, so its last frame is exactly zero.
        --voice.fadeFrames;
        gain *= static_cast<double>(voice.fadeFrames) / stealFadeFrames_;
    }
    const double value = gain * sample[voice.position];
    ++voice.position;

    const bool sampleEnded = voice.position == sample.size();
    if (voice.state == VoiceState::kPlaying) {
        if (sampleEnded) {
            voice.state = VoiceState::kFree;
        }
    } else if (sampleEnded || voice.fadeFrames == 0) {
        startNote(voice, voice.pendingNote);
    }
    return value;
}

// Runs on the audio thread. Relaxed is enough: the counters do not publish any other data.
void Engine::publishStats() noexcept {
    std::uint32_t activeVoices = 0;
    for (const Voice& voice : voices_) {
        if (voice.state != VoiceState::kFree) {
            ++activeVoices;
        }
    }
    notesStarted_.store(notesStartedCount_, std::memory_order_relaxed);
    voicesStolen_.store(voicesStolenCount_, std::memory_order_relaxed);
    notesDropped_.store(notesDroppedCount_, std::memory_order_relaxed);
    activeVoices_.store(activeVoices, std::memory_order_relaxed);
}

bool Engine::triggerPad(int pad, float velocity) noexcept {
    if (pad < 0 || pad >= kPadCount || !std::isfinite(velocity)) {
        return false;
    }
    const bool queued = events_.push({pad, std::clamp(velocity, 0.0f, 1.0f)});
    increment(queued ? eventsQueued_ : eventsDropped_);
    return queued;
}

Engine::Stats Engine::stats() const noexcept {
    // Relaxed is enough: each counter stands for itself.
    return {
        .eventsQueued = eventsQueued_.load(std::memory_order_relaxed),
        .eventsDropped = eventsDropped_.load(std::memory_order_relaxed),
        .notesStarted = notesStarted_.load(std::memory_order_relaxed),
        .voicesStolen = voicesStolen_.load(std::memory_order_relaxed),
        .notesDropped = notesDropped_.load(std::memory_order_relaxed),
        .activeVoices = activeVoices_.load(std::memory_order_relaxed),
    };
}

void Engine::setToneEnabled(bool enabled) noexcept {
    toneEnabled_.store(enabled, std::memory_order_relaxed);
}

bool Engine::toneEnabled() const noexcept {
    return toneEnabled_.load(std::memory_order_relaxed);
}

}  // namespace padsketch
