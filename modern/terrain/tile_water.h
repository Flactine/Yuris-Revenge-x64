// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_tile.h"
#include <array>
#include <cstdint>
#include <vector>

namespace YR::Display {

class TileWaterPalette {
    // A rare highlight / green shallows can continue a water patch but cannot
    // seed a patch on concrete or snow. Learn the seeds from this theater's
    // own WaterSet, not a fixed range of indices or a lit RGB565 pixel.
    enum Strength : unsigned char { Dry, Fringe, Shared, Water };
    std::array<unsigned char, 256> strength{}, beach{}, pier{};
    bool calibrated = false;

public:
    enum class Source { Bank, Sea, OtherWater, Extra, Beach, BeachSea, Pier };
    using Histogram = std::array<unsigned, 256>;

    void Reset(const unsigned char* rgb, const Histogram& counts, unsigned samples)
    {
        calibrated = samples >= TerrainDiamondBytes;
        for (unsigned i = 0; i < strength.size(); ++i) {
            const int r = rgb[3*i], g = rgb[3*i+1], b = rgb[3*i+2];
            const bool blue = b >= r + 12 && b + 4 >= g;
            const bool common = calibrated && counts[i] * 128u >= samples;
            const bool anchor = common && (b > r || counts[i] * 12u >= samples);
            const bool shallows = g >= r && b + 20 >= r && b + 36 >= g && r <= 144;
            if (!i) strength[i] = Dry;
            else if (anchor || (!calibrated && blue)) strength[i] = Water;
            else strength[i] = counts[i] || blue || shallows ? Fringe : Dry;
            // Water turns green over sand and dark blue in the shadow of
            // a bridge. These colors also occur on dry cliffs, ice and
            // asphalt, so only let them seed the relevant art.
            const bool teal = r >= 44 && r <= 120 && g >= r + 8 && g <= 148 &&
                b >= r && b + 32 >= g && b <= g + 24 && b <= 144;
            const bool shadow = r >= 16 && b >= r + 12 && b <= r + 52 && b >= g && b <= 120;
            beach[i] = i && teal ? Water : strength[i];
            pier[i] = i && shadow ? Water : strength[i];
        }
    }

    // Diamond bytes are ragged rows (4,8,...,60,...,4). Extra art is a
    // separate rectangular plane, where index zero is transparent. Filter
    // before clipping so a cut or a camera pan cannot move the waterline.
    TileWaterMask Classify(const unsigned char* indices, unsigned width, unsigned height,
        Source source, const unsigned char* z = nullptr, std::int64_t top = 0,
        const Histogram* ice = nullptr) const
    {
        const bool diamond = source != Source::Extra;
        const bool open = source == Source::Sea || source == Source::BeachSea || source == Source::OtherWater;
        if (!indices || !width || !height || width > 1024 || height > 1024) return {};
        if (diamond && (width != TerrainDiamondWidth || height != TerrainDiamondRows)) return {};
        const unsigned pixels = diamond ? TerrainDiamondBytes : width * height;
        const unsigned pitch = width + 2;
        // One fixed neighborhood for the common 60x29 case. Oversized
        // overhangs are uncommon and bounded independently of TMP file size.
        std::array<unsigned char, (TerrainDiamondWidth + 2) * (TerrainDiamondRows + 2)> local{};
        std::vector<unsigned char> large;
        if (pitch * (height + 2) > local.size()) large.resize(pitch * (height + 2));
        auto* cells = large.empty() ? local.data() : large.data();
        const auto half = [diamond, width](unsigned y) {
            return diamond ? 2u * (std::min)(y + 1, unsigned(TerrainDiamondRows) - y) : width / 2;
        };
        const auto& lookup = source == Source::Beach || source == Source::BeachSea ?
            beach : source == Source::Pier ? pier : strength;
        unsigned seeds = 0, anchors = 0, at = 0;
        for (unsigned y = 0; y < height; ++y) {
            const unsigned left = width / 2 - half(y);
            auto* row = cells + (y + 1) * pitch + 1;
            for (unsigned x = left; x < width - left; ++x, ++at) {
                // A raised overhang can use the same indices as the sea.
                // TMP Z is for sorting, not a height map: WCLIFF clamps
                // one half-diamond (including water at the foot of a wall).
                // Reject only extra pixels *above* that contact band.
                constexpr int contact = TerrainDiamondRows / 2;
                if (!diamond && z && z[at] && top + y + z[at] < contact) continue;
                row[x] = lookup[indices[at]];
                if (ice && row[x] == Water && (*ice)[indices[at]] >= 3) row[x] = Shared;
                if (source == Source::Pier) anchors += strength[indices[at]] == Water;
                seeds += row[x] == Water;
            }
        }
        // A non-ocean water cell (for example, an urban swimming pool)
        // can have a completely different palette. Never use that exception
        // on coast sets: a type 9 SHORE diamond may be almost entirely sand.
        if (open && (!calibrated || (source == Source::OtherWater && seeds < pixels / 4) ||
                seeds * 100 >= pixels * 98)) return {};
        // Land abutments share the same set and land type as wet piers.
        // A small cluster in an otherwise dry concrete base is not a pool.
        if (source == Source::Pier && anchors < pixels / 6) return {};
        if (seeds == pixels) return { TileWaterMask::Littoral };
        if (seeds < 3) return { TileWaterMask::Bank };

        TileWaterMask result{ TileWaterMask::Mixed };
        result.words.resize((pixels + 31) / 32);
        unsigned wet = 0;
        at = 0;
        for (unsigned y = 0; y < height; ++y) {
            const unsigned left = width / 2 - half(y);
            const auto* row = cells + (y + 1) * pitch + 1;
            for (unsigned x = left; x < width - left; ++x, ++at) {
                if (row[x] == Dry) continue;
                const auto* p = row + x;
                const auto nearby = [p, pitch](Strength minimum) {
                    const auto count = [minimum](const unsigned char* q) {
                        return int(q[-1] >= minimum) + int(q[0] >= minimum) + int(q[1] >= minimum);
                    };
                    return count(p - pitch) + count(p) + count(p + pitch);
                };
                // Shared ice colors count towards density only when there
                // is a water-specific neighbor in the same footprint.
                if (ice && !nearby(Water)) continue;
                // The two extreme points of a diamond have only one
                // neighbor inside this subtile. Do not punch holes there.
                const bool tip = diamond && (x == 0 || x + 1 == width);
                if (nearby(Shared) >= (*p >= Shared ? (tip ? 2 : 3) : 4)) {
                    result.words[at / 32] |= 1u << (at & 31);
                    ++wet;
                }
            }
        }
        // A few dithered highlights in open sea must not form foam rings.
        if (open && pixels - wet <= 10) return {};
        if (source == Source::Pier && wet < pixels / 8) return {};
        if (!wet) return { TileWaterMask::Bank };
        if (wet == pixels) return { TileWaterMask::Littoral };
        return result;
    }
};

} // namespace YR::Display
