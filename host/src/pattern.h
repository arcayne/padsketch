// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "render.h"

namespace padsketch::host {

inline constexpr int kPatternSampleRate = 48000;
inline constexpr int kPatternChannels = 2;
inline constexpr int kPatternBlockFrames = 192;
inline constexpr int kPatternBlocks = 33;

// Renders the fixed pattern of tone switches that host/golden/tone-pattern.wav holds.
[[nodiscard]] Render renderTonePattern();

}  // namespace padsketch::host
