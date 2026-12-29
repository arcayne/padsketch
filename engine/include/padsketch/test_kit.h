// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

namespace padsketch {

inline constexpr double kPadPeak = 0.25;  // about -12 dBFS
inline constexpr double kPadLengthSeconds = 0.25;
inline constexpr double kPadDecaySeconds = 0.05;
inline constexpr double kPadTailSeconds = 0.005;

// Returns the built-in test sound of one pad as mono samples: a decaying sine, pitched higher
// with each pad. It allocates, so never call it on the audio thread. `pad` must be in
// 0 to Engine::kPadCount - 1, and `sampleRate` must be positive and finite.
//
// The sound has max(2, round(kPadLengthSeconds * sampleRate)) frames. It never exceeds kPadPeak.
// Its first frame is zero, and a linear tail of kPadTailSeconds makes its last frame zero too.
[[nodiscard]] std::vector<float> makePadSample(int pad, double sampleRate);

}  // namespace padsketch
