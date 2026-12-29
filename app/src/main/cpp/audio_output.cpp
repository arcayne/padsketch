// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_output.h"

#include <android/log.h>

#include <algorithm>
#include <chrono>
#include <utility>

#include "oboe/AudioStreamBuilder.h"
#include "oboe/OboeExtensions.h"
#include "oboe/Utilities.h"
#include "oboe/Version.h"

namespace padsketch::app {

namespace {

constexpr std::int32_t kChannels = 2;

// The largest block passed to Engine::process. Oboe may ask for more frames in one callback.
constexpr std::int32_t kMaxBlockFrames = 1024;

void appendLine(std::string& text, const char* key, const std::string& value) {
    text.append(key).append(": ").append(value).append("\n");
}

}  // namespace

EngineDataCallback::EngineDataCallback(std::shared_ptr<padsketch::Engine> engine)
    : engine_(std::move(engine)) {}

oboe::DataCallbackResult EngineDataCallback::onAudioReady(oboe::AudioStream* /* stream */,
                                                          void* audioData,
                                                          std::int32_t numFrames) {
    // AudioOutput::start() checked that the stream is stereo and float.
    auto* out = static_cast<float*>(audioData);
    while (numFrames > 0) {
        const std::int32_t block = std::min(numFrames, kMaxBlockFrames);
        engine_->process(out, block);
        out += block * kChannels;
        numFrames -= block;
    }
    return oboe::DataCallbackResult::Continue;
}

ErrorCallback::ErrorCallback(std::shared_ptr<StreamErrorState> state) : state_(std::move(state)) {}

bool ErrorCallback::onError(oboe::AudioStream* /* stream */, oboe::Result error) {
    state_->lastError.store(static_cast<std::int32_t>(error), std::memory_order_relaxed);
    // Pairs with the acquire load in AudioOutput::needsRestart(), so that whoever sees the flag
    // also sees the error code.
    state_->errorReported.store(true, std::memory_order_release);
    // Returning true makes Oboe leave the stream open. AudioOutput::stop() stops and closes it.
    return true;
}

bool AudioOutput::start() {
    if (stream_ && !needsRestart()) {
        return true;
    }
    if (needsRestart()) {
        const auto error = static_cast<oboe::Result>(errorState_->lastError.load());
        __android_log_print(ANDROID_LOG_WARN, "padsketch",
                            "the output stream reported an error: %s", oboe::convertToText(error));
    }
    stop();

    // A late error from an old stream sets the flag in the old state, which nobody reads.
    errorState_ = std::make_shared<StreamErrorState>();

    // No sample rate: the device then uses its native one. No frames per callback either, so
    // that Oboe passes on the device's own block size.
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output)
        ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
        ->setSharingMode(oboe::SharingMode::Exclusive)
        ->setFormat(oboe::AudioFormat::Float)
        ->setChannelCount(oboe::ChannelCount::Stereo)
        ->setDataCallback(std::make_shared<EngineDataCallback>(engine_))
        ->setErrorCallback(std::make_shared<ErrorCallback>(errorState_));

    const oboe::Result openResult = builder.openStream(stream_);
    if (openResult != oboe::Result::OK) {
        return fail("openStream", oboe::convertToText(openResult));
    }
    // The data callback relies on both.
    if (stream_->getChannelCount() != kChannels ||
        stream_->getFormat() != oboe::AudioFormat::Float) {
        return fail("openStream", "the stream is not stereo float");
    }

    const oboe::ResultWithValue<std::int32_t> bufferSize =
        stream_->setBufferSizeInFrames(2 * stream_->getFramesPerBurst());
    if (!bufferSize) {
        // Not fatal: the stream still plays with the buffer size it already has.
        __android_log_print(ANDROID_LOG_WARN, "padsketch", "setBufferSizeInFrames failed: %s",
                            oboe::convertToText(bufferSize.error()));
    }

    // Safe here: stop() ended the callbacks of the old stream, and this one has not started.
    const auto prepareStart = std::chrono::steady_clock::now();
    engine_->prepare(stream_->getSampleRate(), kMaxBlockFrames);
    prepareMicros_ = std::chrono::duration_cast<std::chrono::microseconds>(
                         std::chrono::steady_clock::now() - prepareStart)
                         .count();

    properties_ = StreamProperties{
        .audioApi = stream_->getAudioApi(),
        .sampleRate = stream_->getSampleRate(),
        .channelCount = stream_->getChannelCount(),
        .format = stream_->getFormat(),
        .sharingMode = stream_->getSharingMode(),
        .performanceMode = stream_->getPerformanceMode(),
        .framesPerBurst = stream_->getFramesPerBurst(),
        .bufferSizeInFrames = stream_->getBufferSizeInFrames(),
        .bufferCapacityInFrames = stream_->getBufferCapacityInFrames(),
        .usesMmap = oboe::OboeExtensions::isMMapUsed(stream_.get()),
        .deviceId = stream_->getDeviceId(),
    };
    __android_log_print(ANDROID_LOG_INFO, "padsketch", "opened an output stream\n%s",
                        describeProperties(*properties_).c_str());

    const oboe::Result startResult = stream_->requestStart();
    if (startResult != oboe::Result::OK) {
        return fail("requestStart", oboe::convertToText(startResult));
    }
    if (restartPending_) {
        restartPending_ = false;
        ++restarts_;
    }
    return true;
}

void AudioOutput::stop() {
    restartPending_ = restartPending_ || needsRestart();
    if (stream_) {
        // This is the only code that stops and closes a stream, also after an error. stop() may
        // then fail, which does not matter here, because close() still closes the stream.
        stream_->stop();
        stream_->close();
        stream_.reset();
    }
    errorState_.reset();
    properties_.reset();
    failure_.clear();
}

bool AudioOutput::needsRestart() const {
    return errorState_ && errorState_->errorReported.load(std::memory_order_acquire);
}

void AudioOutput::setToneEnabled(bool enabled) {
    engine_->setToneEnabled(enabled);
}

bool AudioOutput::triggerPad(int pad, float velocity) {
    if (!stream_ || needsRestart()) {
        return false;
    }
    return engine_->triggerPad(pad, velocity);
}

std::string AudioOutput::describe() const {
    std::string state = "stopped";
    if (needsRestart()) {
        const auto error = static_cast<oboe::Result>(errorState_->lastError.load());
        state = std::string("error (") + oboe::convertToText(error) + ")";
    } else if (stream_) {
        state = "running";
    } else if (!failure_.empty()) {
        state = "failed to open (" + failure_ + ")";
    }

    std::string text;
    appendLine(text, "state", state);
    if (stream_) {
        // Oboe returns an error if the stream cannot report a count.
        const oboe::ResultWithValue<std::int32_t> xruns = stream_->getXRunCount();
        appendLine(text, "xruns", xruns ? std::to_string(xruns.value()) : "n/a");
    }
    appendLine(text, "restarts", std::to_string(restarts_));

    const padsketch::Engine::Stats stats = engine_->stats();
    appendLine(text, "events queued", std::to_string(stats.eventsQueued));
    appendLine(text, "events dropped", std::to_string(stats.eventsDropped));
    appendLine(text, "notes started", std::to_string(stats.notesStarted));
    appendLine(text, "voices stolen", std::to_string(stats.voicesStolen));
    appendLine(text, "notes dropped", std::to_string(stats.notesDropped));
    appendLine(text, "active voices", std::to_string(stats.activeVoices));
    appendLine(text, "prepare us", std::to_string(prepareMicros_));

    if (stream_) {
        StreamProperties properties = *properties_;
        // From Android 17 on, a stream can move to another device without being closed. Oboe
        // keeps the current ID in an atomic, so reading it is safe at any time.
        properties.deviceId = stream_->getDeviceId();
        text += describeProperties(properties);
    }
    appendLine(text, "oboe", oboe::Version::Text);
    return text;
}

std::string AudioOutput::describeProperties(const StreamProperties& properties) {
    std::string text;
    appendLine(text, "audio api", oboe::convertToText(properties.audioApi));
    appendLine(text, "sample rate", std::to_string(properties.sampleRate));
    appendLine(text, "channels", std::to_string(properties.channelCount));
    appendLine(text, "format", oboe::convertToText(properties.format));
    appendLine(text, "sharing mode", oboe::convertToText(properties.sharingMode));
    appendLine(text, "performance mode", oboe::convertToText(properties.performanceMode));
    appendLine(text, "frames per burst", std::to_string(properties.framesPerBurst));
    appendLine(text, "buffer size", std::to_string(properties.bufferSizeInFrames));
    appendLine(text, "buffer capacity", std::to_string(properties.bufferCapacityInFrames));
    appendLine(text, "mmap", properties.usesMmap ? "yes" : "no");
    appendLine(text, "device id", std::to_string(properties.deviceId));
    return text;
}

bool AudioOutput::fail(const char* step, const char* reason) {
    std::string failure = std::string(step) + ": " + reason;
    stop();
    failure_ = std::move(failure);
    return false;
}

}  // namespace padsketch::app
