// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

namespace padsketch::host {

struct Render {
    int sampleRate = 0;
    int channels = 0;
    std::vector<float> samples;  // interleaved
};

}  // namespace padsketch::host
