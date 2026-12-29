// SPDX-License-Identifier: GPL-3.0-or-later
#include "pattern.h"

#include <cstddef>

#include "nonblocking.h"
#include "padsketch/engine.h"

namespace padsketch::host {

namespace {

// The stand-in for the audio callback, which RealtimeSanitizer watches.
void renderBlock(Engine& engine, float* interleavedStereoOut) noexcept PADSKETCH_NONBLOCKING {
    engine.process(interleavedStereoOut, kPatternBlockFrames);
}

}  // namespace

Render renderTonePattern() {
    constexpr std::size_t kBlockSamples =
        static_cast<std::size_t>(kPatternBlockFrames) * kPatternChannels;
    Render render{kPatternSampleRate, kPatternChannels,
                  std::vector<float>(kBlockSamples * kPatternBlocks)};

    Engine engine;
    engine.prepare(kPatternSampleRate, kPatternBlockFrames);
    float* out = render.samples.data();
    for (int block = 0; block < kPatternBlocks; ++block) {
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

}  // namespace padsketch::host
