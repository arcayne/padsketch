// SPDX-License-Identifier: GPL-3.0-or-later
#include "wav.h"

#include <bit>
#include <cstddef>
#include <fstream>
#include <ios>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace padsketch::host {

namespace {

constexpr std::uint32_t kSampleRate = 48000;
constexpr std::uint32_t kChannels = 2;
constexpr std::uint32_t kBytesPerSample = 4;
constexpr std::uint32_t kBytesPerFrame = kChannels * kBytesPerSample;
constexpr std::uint32_t kFormatIeeeFloat = 3;
constexpr std::size_t kHeaderBytes = 58;
constexpr std::size_t kRiffPreambleBytes = 8;  // not counted by the RIFF size field

static_assert(sizeof(float) == kBytesPerSample && std::numeric_limits<float>::is_iec559);

void putText(std::vector<std::uint8_t>& out, std::string_view text) {
    for (const char c : text) {
        out.push_back(static_cast<std::uint8_t>(c));
    }
}

void putLittleEndian(std::vector<std::uint8_t>& out, std::uint32_t value, int byteCount) {
    for (int i = 0; i < byteCount; ++i) {
        out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFFu));
    }
}

void put16(std::vector<std::uint8_t>& out, std::uint32_t value) {
    putLittleEndian(out, value, 2);
}

void put32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    putLittleEndian(out, value, 4);
}

std::uint32_t get32(std::span<const std::uint8_t, kBytesPerSample> bytes) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        value |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
    }
    return value;
}

// The only valid header for this many bytes of samples.
std::vector<std::uint8_t> makeHeader(std::size_t dataBytes) {
    if (dataBytes % kBytesPerFrame != 0) {
        throw std::runtime_error("WAV: the samples do not form whole frames");
    }
    if (dataBytes > std::numeric_limits<std::uint32_t>::max() - kHeaderBytes) {
        throw std::runtime_error("WAV: too many samples");
    }
    const auto dataSize = static_cast<std::uint32_t>(dataBytes);

    std::vector<std::uint8_t> out;
    putText(out, "RIFF");
    put32(out, static_cast<std::uint32_t>(kHeaderBytes - kRiffPreambleBytes) + dataSize);
    putText(out, "WAVE");

    putText(out, "fmt ");
    put32(out, 18);
    put16(out, kFormatIeeeFloat);
    put16(out, kChannels);
    put32(out, kSampleRate);
    put32(out, kSampleRate * kBytesPerFrame);
    put16(out, kBytesPerFrame);
    put16(out, kBytesPerSample * 8);
    put16(out, 0);  // extension size

    putText(out, "fact");
    put32(out, 4);
    put32(out, dataSize / kBytesPerFrame);

    putText(out, "data");
    put32(out, dataSize);
    return out;
}

}  // namespace

std::vector<std::uint8_t> encodeWav(const Render& render) {
    if (render.sampleRate != static_cast<int>(kSampleRate) ||
        render.channels != static_cast<int>(kChannels)) {
        throw std::runtime_error("WAV: only 2 channels at 48000 Hz are supported");
    }
    std::vector<std::uint8_t> out = makeHeader(render.samples.size() * kBytesPerSample);
    for (const float sample : render.samples) {
        put32(out, std::bit_cast<std::uint32_t>(sample));
    }
    return out;
}

Render decodeWav(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < kHeaderBytes) {
        throw std::runtime_error("WAV: shorter than the header");
    }
    const auto data = bytes.subspan(kHeaderBytes);

    // The real length allows exactly one header, so no size field of the input is ever used.
    const std::vector<std::uint8_t> expected = makeHeader(data.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (bytes[i] != expected[i]) {
            throw std::runtime_error("WAV: unexpected header byte at offset " + std::to_string(i));
        }
    }

    Render render{static_cast<int>(kSampleRate), static_cast<int>(kChannels), {}};
    render.samples.reserve(data.size() / kBytesPerSample);
    for (std::size_t i = 0; i < data.size(); i += kBytesPerSample) {
        render.samples.push_back(
            std::bit_cast<float>(get32(data.subspan(i).first<kBytesPerSample>())));
    }
    return render;
}

void writeWavFile(const std::string& path, const Render& render) {
    const std::vector<std::uint8_t> bytes = encodeWav(render);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    file.close();
    if (!file) {
        throw std::runtime_error("cannot write " + path);
    }
}

Render readWavFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("cannot open " + path);
    }
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file),
                                          std::istreambuf_iterator<char>()};
    return decodeWav(bytes);
}

}  // namespace padsketch::host
