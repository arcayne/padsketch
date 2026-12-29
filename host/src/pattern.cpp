// SPDX-License-Identifier: GPL-3.0-or-later
#include "pattern.h"

#include <cstddef>
#include <utility>
#include <vector>

#include "nonblocking.h"

namespace padsketch::host {

namespace {

constexpr std::size_t kBlockSamples =
    static_cast<std::size_t>(kPatternBlockFrames) * kPatternChannels;

// The stand-in for the audio callback, which RealtimeSanitizer watches.
void renderBlock(Engine& engine, float* interleavedStereoOut) noexcept PADSKETCH_NONBLOCKING {
    engine.process(interleavedStereoOut, kPatternBlockFrames);
}

// The stand-in for the app's call on the main thread, which must not block either.
void triggerPad(Engine& engine, int pad, float velocity) noexcept PADSKETCH_NONBLOCKING {
    engine.triggerPad(pad, velocity);
}

void triggerAllPads(Engine& engine, float velocity) {
    for (int pad = 0; pad < Engine::kPadCount; ++pad) {
        triggerPad(engine, pad, velocity);
    }
}

Render emptyRender(int blocks) {
    return {kPatternSampleRate, kPatternChannels,
            std::vector<float>(kBlockSamples * static_cast<std::size_t>(blocks))};
}

}  // namespace

Render renderTonePattern() {
    Render render = emptyRender(kTonePatternBlocks);

    Engine engine;
    engine.prepare(kPatternSampleRate, kPatternBlockFrames);
    float* out = render.samples.data();
    for (int block = 0; block < kTonePatternBlocks; ++block) {
        switch (block) {
            case 0:
            case 11:  // Falls inside the fade-out that starts at block 10.
                engine.setToneEnabled(true);
                break;
            case 10:
            case 22:
                engine.setToneEnabled(false);
                break;
            default:
                break;
        }
        renderBlock(engine, out);
        out += kBlockSamples;
    }
    return render;
}

PadPatternResult renderPadPattern() {
    Render render = emptyRender(kPadPatternBlocks);

    Engine engine;
    engine.prepare(kPatternSampleRate, kPatternBlockFrames);
    float* out = render.samples.data();
    for (int block = 0; block < kPadPatternBlocks; ++block) {
        switch (block) {
            case 0:
                triggerPad(engine, 0, 1.0f);
                break;
            case 4:
                triggerPad(engine, 5, 0.5f);
                break;
            case 6:
                triggerPad(engine, 0, 0.75f);
                break;
            case 10:
                for (const int pad : {0, 4, 8, 12}) {
                    triggerPad(engine, pad, 0.5f);
                }
                break;
            case 20:
                engine.setToneEnabled(true);
                break;
            case 22:
                triggerPad(engine, 9, 1.0f);
                break;
            case 26:
                engine.setToneEnabled(false);
                break;
            case 30:
            case 31:  // The pool fills up here. The notes after that steal voices.
            case 32:
                triggerAllPads(engine, 0.1f);
                break;
            case 40:  // 48 notes for 32 voices: all voices are stolen and 16 notes are dropped.
                for (int i = 0; i < 3; ++i) {
                    triggerAllPads(engine, 0.05f);
                }
                break;
            default:
                break;
        }
        renderBlock(engine, out);
        out += kBlockSamples;
    }
    return {std::move(render), engine.stats()};
}

}  // namespace padsketch::host
