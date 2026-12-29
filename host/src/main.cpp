// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <exception>
#include <string>
#include <string_view>

#include "compare.h"
#include "pattern.h"
#include "wav.h"

namespace {

constexpr int kExitOk = 0;
constexpr int kExitFailure = 1;
constexpr int kExitUsage = 2;

int check(const std::string& path) {
    using namespace padsketch::host;
    const Render golden = readWavFile(path);
    const Render render = renderTonePattern();
    const Comparison result = compare(render, golden, kGoldenTolerance);
    std::printf(
        "%s: largest difference %.9g at sample %zu, tolerance %g, %zu samples rendered, "
        "%zu in the golden file\n",
        result.matches ? "match" : "MISMATCH", result.largestDifference, result.largestIndex,
        kGoldenTolerance, render.samples.size(), golden.samples.size());
    return result.matches ? kExitOk : kExitFailure;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view command = argc == 3 ? argv[1] : "";
    try {
        if (command == "render") {
            padsketch::host::writeWavFile(argv[2], padsketch::host::renderTonePattern());
            return kExitOk;
        }
        if (command == "check") {
            return check(argv[2]);
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return kExitFailure;
    }
    std::fputs(
        "usage: padsketch_host render <out.wav>\n"
        "       padsketch_host check <golden.wav>\n",
        stderr);
    return kExitUsage;
}
