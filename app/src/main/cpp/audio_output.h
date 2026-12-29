// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "oboe/AudioStream.h"
#include "oboe/AudioStreamCallback.h"
#include "oboe/Definitions.h"
#include "padsketch/engine.h"

namespace padsketch::app {

// Renders the engine into the stream. The stream owns this object through a shared_ptr, and
// this object shares ownership of the engine, so both outlive the last callback.
class EngineDataCallback final : public oboe::AudioStreamDataCallback {
public:
    explicit EngineDataCallback(std::shared_ptr<padsketch::Engine> engine);

    // Runs on the audio thread. The real-time rules in AGENTS.md apply.
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* stream, void* audioData,
                                          std::int32_t numFrames) override;

private:
    const std::shared_ptr<padsketch::Engine> engine_;
};

// Written by the Oboe error thread, read by the main thread. Each stream has its own.
struct StreamErrorState {
    std::atomic<bool> closedByError{false};
    std::atomic<std::int32_t> lastError{0};  // An oboe::Result. Valid once closedByError is true.
};

// Records that Oboe closed the stream after an error. It never touches a stream.
class ErrorCallback final : public oboe::AudioStreamErrorCallback {
public:
    explicit ErrorCallback(std::shared_ptr<StreamErrorState> state);

    // Runs on a thread that Oboe creates, after Oboe has stopped and closed the stream.
    void onErrorAfterClose(oboe::AudioStream* stream, oboe::Result error) override;

private:
    const std::shared_ptr<StreamErrorState> state_;
};

// Owns the engine and the output stream. Not thread-safe: call it on the main thread only.
class AudioOutput {
public:
    AudioOutput() = default;
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Opens and starts a stream. Returns true if audio is running afterwards. Does nothing if a
    // stream is already open and was not closed by an error.
    bool start();

    // Stops and closes the stream, if there is one. When it returns, no audio callback is
    // running and none will run.
    void stop();

    // True when Oboe closed the current stream after an error, for example because the
    // headphones were unplugged. Call stop() and start() to recover.
    [[nodiscard]] bool needsRestart() const;

    void setToneEnabled(bool enabled);

    // The state of the stream as plain ASCII text, with one "key: value" per line.
    [[nodiscard]] std::string describe() const;

private:
    // What the device granted. Read once, after opening and before starting the stream, because
    // the error thread can close the stream at any time after that. Only deviceId can change
    // later.
    struct StreamProperties {
        oboe::AudioApi audioApi;
        std::int32_t sampleRate;
        std::int32_t channelCount;
        oboe::AudioFormat format;
        oboe::SharingMode sharingMode;
        oboe::PerformanceMode performanceMode;
        std::int32_t framesPerBurst;
        std::int32_t bufferSizeInFrames;
        std::int32_t bufferCapacityInFrames;
        bool usesMmap;
        std::int32_t deviceId;
    };

    static std::string describeProperties(const StreamProperties& properties);

    // Closes the stream, keeps the reason for describe() and returns false.
    bool fail(const char* step, const char* reason);

    const std::shared_ptr<padsketch::Engine> engine_ = std::make_shared<padsketch::Engine>();

    // Set by a successful start() and cleared by stop(), so they are either all set or all empty.
    std::shared_ptr<oboe::AudioStream> stream_;
    std::shared_ptr<StreamErrorState> errorState_;
    std::optional<StreamProperties> properties_;

    std::string failure_;  // Why the last start() failed. Empty if it did not.
    bool restartPending_ = false;  // An error closed a stream that has not been replaced yet.
    int restarts_ = 0;             // Streams started to replace one that an error closed.
};

}  // namespace padsketch::app
