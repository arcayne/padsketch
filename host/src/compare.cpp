// SPDX-License-Identifier: GPL-3.0-or-later
#include "compare.h"

#include <algorithm>
#include <cmath>

namespace padsketch::host {

Comparison compare(const Render& a, const Render& b, double tolerance) {
    Comparison result;
    const std::size_t common = std::min(a.samples.size(), b.samples.size());
    for (std::size_t i = 0; i < common; ++i) {
        const double difference =
            std::abs(static_cast<double>(a.samples[i]) - static_cast<double>(b.samples[i]));
        if (std::isnan(difference) || difference > result.largestDifference) {
            result.largestDifference = difference;
            result.largestIndex = i;
        }
        if (std::isnan(difference)) {
            break;
        }
    }
    // The last condition is false for NaN.
    result.matches = a.sampleRate == b.sampleRate && a.channels == b.channels &&
                     a.samples.size() == b.samples.size() &&
                     result.largestDifference <= tolerance;
    return result;
}

}  // namespace padsketch::host
