// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>

#include "render.h"

namespace padsketch::host {

// Largest allowed absolute difference per sample. It is not zero because the maths libraries of
// different platforms round std::sin differently.
inline constexpr double kGoldenTolerance = 1.0e-6;

struct Comparison {
    bool matches = false;
    double largestDifference = 0.0;
    std::size_t largestIndex = 0;  // index into Render::samples
};

// Two renders match when their sample rates, channel counts and lengths are equal and no sample
// differs by more than the tolerance. NaN never matches: the first difference that is NaN is
// reported as the largest. If the lengths differ, the difference covers the samples that both have.
[[nodiscard]] Comparison compare(const Render& a, const Render& b, double tolerance);

}  // namespace padsketch::host
