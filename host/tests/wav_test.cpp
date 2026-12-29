// SPDX-License-Identifier: GPL-3.0-or-later
#include "wav.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "pattern.h"

using padsketch::host::decodeWav;
using padsketch::host::encodeWav;
using padsketch::host::Render;

namespace {
using Bytes = std::vector<std::uint8_t>;

// Offsets in the header.
constexpr std::size_t kRiffSize = 4;
constexpr std::size_t kFmtChunk = 12;
constexpr std::size_t kFmtSize = 16;
constexpr std::size_t kFormatTag = 20;
constexpr std::size_t kChannelCount = 22;
constexpr std::size_t kSampleRate = 24;
constexpr std::size_t kExtensionSize = 36;
constexpr std::size_t kFactChunk = 38;
constexpr std::size_t kFactSize = 42;
constexpr std::size_t kFrameCount = 46;
constexpr std::size_t kDataSize = 54;
constexpr std::size_t kHeaderSize = 58;

Render smallRender() {
    return Render{48000, 2, {0.0f, -0.0f, 1.0f, -1.0f, 0.1f, std::numeric_limits<float>::min()}};
}

// The copy has exactly the length of the input, so AddressSanitizer sees any read past the end.
bool isRejected(std::span<const std::uint8_t> input) {
    const Bytes bytes(input.begin(), input.end());
    try {
        static_cast<void>(decodeWav(bytes));
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

bool isRejectedWithByte(std::size_t offset, std::uint8_t value) {
    Bytes bytes = encodeWav(smallRender());
    REQUIRE(bytes.at(offset) != value);
    bytes[offset] = value;
    return isRejected(bytes);
}

std::vector<std::uint32_t> bits(const Render& render) {
    std::vector<std::uint32_t> result;
    for (const float sample : render.samples) {
        result.push_back(std::bit_cast<std::uint32_t>(sample));
    }
    return result;
}
}  // namespace

TEST_CASE("the writer produces the documented bytes") {
    const Bytes expected{
        'R', 'I', 'F', 'F', 58,   0,    0, 0,                // 50 + 8 bytes of samples
        'W', 'A', 'V', 'E',                                  //
        'f', 'm', 't', ' ', 18,   0,    0, 0,                //
        3,   0,   2,   0,                                    // IEEE float, 2 channels
        0x80, 0xBB, 0, 0,                                    // 48000 Hz
        0x00, 0xDC, 0x05, 0,                                 // 384000 bytes per second
        8,   0,   32,  0,   0,    0,                         // frame size, bits, extension size
        'f', 'a', 'c', 't', 4,    0,    0, 0,   1, 0, 0, 0,  // 1 frame
        'd', 'a', 't', 'a', 8,    0,    0, 0,                //
        0,   0,   0x80, 0x3F, 0,  0,    0, 0xBF,             // 1.0f, -0.5f
    };
    CHECK(encodeWav(Render{48000, 2, {1.0f, -0.5f}}) == expected);
}

TEST_CASE("a render that is written and read back is identical, bit for bit") {
    const std::string path = "round_trip_test.wav";  // in the build directory
    for (const Render& render : {smallRender(), padsketch::host::renderTonePattern()}) {
        padsketch::host::writeWavFile(path, render);
        const Render copy = padsketch::host::readWavFile(path);
        CHECK(copy.sampleRate == render.sampleRate);
        CHECK(copy.channels == render.channels);
        CHECK(bits(copy) == bits(render));
    }
    std::remove(path.c_str());
}

TEST_CASE("a file that cannot be opened is an error") {
    CHECK_THROWS_AS(static_cast<void>(padsketch::host::readWavFile("no/such/file.wav")),
                    std::runtime_error);
    CHECK_THROWS_AS(padsketch::host::writeWavFile("no/such/file.wav", smallRender()),
                    std::runtime_error);
}

TEST_CASE("the writer rejects what the layout cannot hold") {
    const Render wrongRate{44100, 2, {0.0f, 0.0f}};
    const Render wrongChannels{48000, 1, {0.0f, 0.0f}};
    const Render halfFrame{48000, 2, {0.0f}};
    for (const Render& render : {wrongRate, wrongChannels, halfFrame}) {
        CHECK_THROWS_AS(static_cast<void>(encodeWav(render)), std::runtime_error);
    }
}

TEST_CASE("the reader rejects an empty input") {
    CHECK(isRejected({}));
}

TEST_CASE("the reader rejects a file truncated at any length") {
    const Bytes bytes = encodeWav(smallRender());
    REQUIRE_FALSE(isRejected(bytes));
    for (std::size_t length = 0; length < bytes.size(); ++length) {
        CAPTURE(length);
        CHECK(isRejected(std::span(bytes).first(length)));
    }
}

TEST_CASE("the reader rejects bytes after the data") {
    Bytes bytes = encodeWav(smallRender());
    for (int i = 0; i < 8; ++i) {
        bytes.push_back(0);
        CHECK(isRejected(bytes));
    }
}

TEST_CASE("the reader rejects a wrong chunk order") {
    Bytes bytes = encodeWav(smallRender());
    // Swap the fmt chunk and the fact chunk, both complete and valid.
    const auto at = [&bytes](std::size_t offset) {
        return bytes.begin() + static_cast<std::ptrdiff_t>(offset);
    };
    std::rotate(at(kFmtChunk), at(kFactChunk), at(kFrameCount + 4));
    REQUIRE(bytes[kFmtChunk + 1] == 'a');
    CHECK(isRejected(bytes));
}

TEST_CASE("the reader rejects a wrong format") {
    CHECK(isRejectedWithByte(kFormatTag, 1));
    CHECK(isRejectedWithByte(kChannelCount, 1));
    CHECK(isRejectedWithByte(kSampleRate, 0x44));
}

TEST_CASE("the reader rejects size fields that do not match the length") {
    for (const std::size_t field : {kRiffSize, kFmtSize, kFactSize, kFrameCount, kDataSize}) {
        CAPTURE(field);
        CHECK(isRejectedWithByte(field, 0));         // too small
        CHECK(isRejectedWithByte(field, 0xFF));      // too large
        CHECK(isRejectedWithByte(field + 3, 0xFF));  // close to 4 GiB
    }
    CHECK(isRejectedWithByte(kExtensionSize, 22));
}

TEST_CASE("the reader rejects a change to any header byte") {
    const Bytes original = encodeWav(smallRender());
    for (std::size_t offset = 0; offset < kHeaderSize; ++offset) {
        CAPTURE(offset);
        Bytes bytes = original;
        bytes[offset] ^= 0x01;
        CHECK(isRejected(bytes));
    }
}
