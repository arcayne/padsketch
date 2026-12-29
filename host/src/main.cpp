// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <exception>
#include <optional>
#include <string>
#include <string_view>

#include "compare.h"
#include "pattern.h"
#include "wav.h"

namespace {

constexpr int kExitOk = 0;
constexpr int kExitFailure = 1;
constexpr int kExitUsage = 2;

// Returns nothing if there is no pattern with this name.
std::optional<padsketch::host::Render> renderPattern(std::string_view pattern) {
    if (pattern == "tone") {
        return padsketch::host::renderTonePattern();
    }
    if (pattern == "pads") {
        return padsketch::host::renderPadPattern().render;
    }
    return std::nullopt;
}

int check(const char* pattern, const padsketch::host::Render& render, const std::string& path) {
    using namespace padsketch::host;
    const Render golden = readWavFile(path);
    const Comparison result = compare(render, golden, kGoldenTolerance);
    std::printf(
        "%s: %s: largest difference %.9g at sample %zu, tolerance %g, %zu samples rendered, "
        "%zu in the golden file\n",
        pattern, result.matches ? "match" : "MISMATCH", result.largestDifference,
        result.largestIndex, kGoldenTolerance, render.samples.size(), golden.samples.size());
    return result.matches ? kExitOk : kExitFailure;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view command = argc == 4 ? argv[1] : "";
    const std::string_view pattern = argc == 4 ? argv[2] : "";
    try {
        const std::optional<padsketch::host::Render> render = renderPattern(pattern);
        if (render && command == "render") {
            padsketch::host::writeWavFile(argv[3], *render);
            return kExitOk;
        }
        if (render && command == "check") {
            return check(argv[2], *render, argv[3]);
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return kExitFailure;
    }
    std::fputs(
        "usage: padsketch_host render <tone|pads> <out.wav>\n"
        "       padsketch_host check <tone|pads> <golden.wav>\n",
        stderr);
    return kExitUsage;
}
