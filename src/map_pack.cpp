// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/map_pack.h"
#include "lcw_codec.h"
#include <cmath>
#include <algorithm>
#include "persistence/lzo_decode.h"
namespace MapPack {
// Validate bounded compression blocks and complete records before map mutation.
// Terrain streams use at most 8192 output bytes per compression block.
static bool Blocks(std::span<const std::uint8_t> packed, bool lcw, std::size_t limit, std::vector<std::uint8_t>& raw) {
    std::size_t at = 0;
    while (at < packed.size()) {
        if (packed.size() - at < 4) return false;
        const auto compressed = Word(packed, at), expanded = Word(packed, at + 2);
        at += 4;
        if (!compressed || !expanded || expanded > 8192 ||
            compressed > (lcw ? LCW::EncodedCapacity(8192) : 16384) ||
            compressed > packed.size() - at || expanded > limit - raw.size()) return false;
        const auto old = raw.size();
        raw.resize(old + expanded);
        const auto input = packed.subspan(at, compressed);
        const std::span<std::uint8_t> output(raw.data() + old, expanded);
        const auto decoded = lcw ? LCW::Decode(input, output) : SaveLZO::Decode(input, output);
        if (decoded != int(expanded)) return false;
        at += compressed;
    }
    return true;
}

int DecodeOverlay(std::span<const std::uint8_t> packed, std::vector<std::uint8_t>& raw) {
    raw.clear();
    // Accept square planes from editors using other padded pitches too.
    if (packed.empty() || packed.size() > PackedLimit || !Blocks(packed, true, 1024 * 1024, raw)) return 0;
    const int side = int(std::sqrt(double(raw.size())));
    return side >= MapLimits::LegacyPitch && side * side == raw.size() ? side : 0;
}

bool EncodeOverlay(std::span<const std::uint8_t> raw, Buffer& packed) {
    std::uint8_t block[4 + LCW::EncodedCapacity(8192)];
    while (!raw.empty()) {
        const auto chunk = raw.first((std::min)(raw.size(), std::size_t(8192)));
        const int size = LCW::Encode(chunk, std::span(block).subspan(4));
        if (size <= 0) return false;
        block[0] = std::uint8_t(size);
        block[1] = std::uint8_t(size >> 8);
        block[2] = std::uint8_t(chunk.size());
        block[3] = std::uint8_t(chunk.size() >> 8);
        if (packed.Append(block, size + 4) != size + 4) return false;
        raw = raw.subspan(chunk.size());
    }
    return true;
}

bool Decode(std::span<const std::uint8_t> packed, int format, std::vector<std::uint8_t>& raw) {
    if (format < 1 || format > 5 || packed.empty() || packed.size() > PackedLimit) return false;
    raw.clear();
    if (format == 3) {
        if (packed.size() > RawLimit) return false;
        raw.assign(packed.begin(), packed.end());
    } else {
        if (!Blocks(packed, format < 3, RawLimit, raw)) return false;
    }
    if (format == 1) return raw.size() == 128 * 128 * 4;
    const std::size_t record = format == 5 ? 11 : 10;
    std::size_t at = 0, count = 0;
    while (at < raw.size()) {
        if (raw.size() - at < 4) return false;
        // CELL_NONE is {0,0}. Write_Binary_2 appends 100 extra terminators.
        if (Word(raw, at) == 0 && Word(raw, at + 2) == 0) {
            for (; at < raw.size(); ++at) if (raw[at] != 0) return false;
            return true;
        }
        if (raw.size() - at < record || ++count > CellCount) return false;
        at += record;
    }
    // Retail/editor maps may end after their last full record without a marker.
    return count != 0;
}
}

namespace MapPack {
bool Validate(std::span<const std::uint8_t> packed, int format) {
    std::vector<std::uint8_t> raw;
    return Decode(packed, format, raw);
}
}

#endif
