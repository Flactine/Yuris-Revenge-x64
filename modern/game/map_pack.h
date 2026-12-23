// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "map_limits.h"
#include <cstdint>
#include <span>
#include <vector>
#include <cstring>

namespace MapPack {
inline constexpr std::size_t CellCount = MapLimits::Pitch * MapLimits::Pitch;
// Covers a complete grid plus block headers and incompressible encoder overhead.
inline constexpr std::size_t PackedLimit = CellCount * 20;
inline constexpr std::size_t RawLimit = CellCount * 11 + 404;

class Buffer {
public:
    std::vector<std::uint8_t> Bytes;
    bool Failed = false;
    int Append(void const *source, int length) {
        if (length <= 0) return 0;
        if (Failed || !source || std::size_t(length) > PackedLimit - Bytes.size()) {
            Failed = true;
            return 0;
        }
        auto first = static_cast<std::uint8_t const *>(source);
        Bytes.insert(Bytes.end(), first, first + length);
        return length;
    }
};

inline unsigned Word(std::span<const std::uint8_t> data, std::size_t offset) {
    return unsigned(data[offset]) | (unsigned(data[offset + 1]) << 8);
}

bool Decode(std::span<const std::uint8_t> packed, int format, std::vector<std::uint8_t>& raw);
// Overlay packs are dense byte planes. Their file stride is independent
// of the padded engine grid. Keep the retail layout whenever it fits.
constexpr int OverlaySide(int width, int height) {
    return width + height <= MapLimits::LegacyPitch ? MapLimits::LegacyPitch : MapLimits::MaxSum;
}
int DecodeOverlay(std::span<const std::uint8_t> packed, std::vector<std::uint8_t>& raw);
bool EncodeOverlay(std::span<const std::uint8_t> raw, Buffer& packed);
bool Validate(std::span<const std::uint8_t> packed, int format);
}
