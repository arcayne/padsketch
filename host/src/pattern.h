// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "padsketch/engine.h"
#include "render.h"

namespace padsketch::host {

inline constexpr int kPatternSampleRate = 48000;
inline constexpr int kPatternChannels = 2;
inline constexpr int kPatternBlockFrames = 192;
inline constexpr int kTonePatternBlocks = 33;
inline constexpr int kPadPatternBlocks = 110;

// Renders the fixed pattern of tone switches that host/golden/tone-pattern.wav holds.
[[nodiscard]] Render renderTonePattern();

struct PadPatternResult {
    Render render;
    Engine::Stats stats;  // the counters of the engine after the last block
};

// Renders the fixed pattern of pad events that host/golden/pad-pattern.wav holds. It covers notes
// that overlap, the tone below a note, stolen voices and dropped notes.
[[nodiscard]] PadPatternResult renderPadPattern();

}  // namespace padsketch::host
