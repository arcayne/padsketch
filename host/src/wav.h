// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "render.h"

namespace padsketch::host {

// Reads and writes one WAV layout only: 32-bit float, 2 channels, 48000 Hz, little-endian, with
// the chunks RIFF, fmt (18 bytes), fact and data in that order and nothing after the data.
// All functions throw std::runtime_error for anything else and for I/O errors.
[[nodiscard]] std::vector<std::uint8_t> encodeWav(const Render& render);
[[nodiscard]] Render decodeWav(std::span<const std::uint8_t> bytes);

void writeWavFile(const std::string& path, const Render& render);
[[nodiscard]] Render readWavFile(const std::string& path);

}  // namespace padsketch::host
