// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "terrain/tile_water.h"
#include "isotileset.h"
#include <cstring>
#include <new>
#include <string_view>
#include <unordered_map>

namespace YR::Display {

// Render-only data. The file owner invalidates it before releasing a TMP.
// Tile variants share an ID but have different immutable images.
class TileWaterCache {
    enum Family : unsigned char { Ordinary, Shore, Cliff, Beach, Pier, IceCliff };

public:
    struct Masks {
        TileWaterMask base, extra;
        bool ready = false;
    };

    void Reset()
    {
        active = false;
        coastal.clear();
        images.clear();
    }

    void Register(int base, bool declared, std::string_view file, std::string_view name, bool snow = false)
    {
        // Urban WaterCliff A/B/C, Washington ponds and breakers are independent
        // sets, not necessarily in [General] WaterCliffs or even LAND_BEACH.
        const auto prefix = [file](std::string_view s) {
            return file.size() >= s.size() && !_strnicmp(file.data(), s.data(), s.size());
        };
        const bool cliff = prefix("wclif") || prefix("wclib") || prefix("wcav") || prefix("wcv");
        const bool beach = prefix("shore") || prefix("ushore") || prefix("wbrdge");
        const bool pier = prefix("ovrps") || prefix("tovrps") || prefix("cliffc") ||
            prefix("cliffg") || prefix("cliffq");
        if (declared || cliff || beach || pier || prefix("w-") || prefix("wash") ||
            prefix("ariz") || prefix("tanker") || prefix("breakr") || prefix("breakp") ||
            prefix("pshor") || prefix("sshor") ||
            name.find("Water") != name.npos || name.find("Shore") != name.npos) {
            if (base < 0) return;
            if (coastal.size() <= unsigned(base)) coastal.resize(std::size_t(base) + 1);
            // Urban WCLIFX is a rock face, not the snow theater's ice.
            coastal[base] = snow && prefix("wclifx") ? IceCliff :
                cliff ? Cliff : beach ? Beach : pier ? Pier : Shore;
        }
    }

    void Prepare(const unsigned char* rgb, const IsoTileSet* ocean)
    {
        TileWaterPalette::Histogram counts{};
        unsigned samples = 0;
        if (ocean) {
            // The first WaterSet image normally has four pure diamonds.
            for (int j = 0; j < ocean->Tile_Count() && samples < 4 * TerrainDiamondBytes; ++j) {
                const auto* r = ocean->Fetch_Record_Pointer_Unsafe(j);
                if (!r || r->TileType != 9) continue;
                const auto* source = reinterpret_cast<const unsigned char*>(r + 1);
                for (unsigned p = 0; p < TerrainDiamondBytes; ++p) ++counts[source[p]];
                samples += TerrainDiamondBytes;
            }
        }
        profile.Reset(rgb, counts, samples);
        active = true;
    }

    void Forget(const void* image)
    {
        if (image && !images.empty()) images.erase(static_cast<const IsoTileSet*>(image));
    }

    const Masks* Resolve(int base, const IsoTileSet* image, int subtile, const IsoTileRecord& r)
    {
        const auto family = unsigned(base) < coastal.size() ? coastal[base] : Ordinary;
        if (!active || (!family && (r.TileType < 7 || r.TileType > 10))) return nullptr;
        // A bridge deck shares its palette with the water underneath.
        // Only its low supporting diamonds contain painted water.
        if (family == Pier && (r.Height || r.TileType != 15)) return nullptr;
        try {
            return Lookup(family, image, subtile, r);
        } catch (const std::bad_alloc&) {
            // No mask is kept by a draw after capture. Revert to the
            // legacy heuristic for this theater if an optional mask fails.
            images.clear();
            active = false;
            return nullptr;
        }
    }

private:
    const Masks* Lookup(Family family, const IsoTileSet* image, int subtile, const IsoTileRecord& r)
    {
        // Fetch_Record_Pointer has already resolved this slot in a validated image.
        auto& entries = images[image];
        if (entries.empty()) entries.resize(image->Tile_Count());
        auto& masks = entries[subtile % image->Tile_Count()];
        if (masks.ready) return &masks;

        // Height is relative to the TMP, not the map cell's elevation.
        // WCLIFF's upper pavement, wood and ice also use ocean indices.
        // Do not apply this rule to waterfalls with a real upper pool.
        if ((family == Cliff || family == IceCliff) && r.Height && r.TileType == 15) {
            masks.base.kind = masks.extra.kind = TileWaterMask::Bank;
            masks.ready = true;
            return &masks;
        }
        const auto* source = reinterpret_cast<const unsigned char*>(&r);
        using Source = TileWaterPalette::Source;
        if (family == IceCliff && r.IsHasExtraData && r.ExtraWidth <= 1024 && r.ExtraHeight <= 1024) {
            // WCLIFX.SNO stores the vertical ice in the extra plane. Use
            // it as a dry reference for the ice that continues into the
            // diamond. Its deep blue shadows overlap the WaterSet palette.
            TileWaterPalette::Histogram ice{};
            const auto* wall = source + r.ExtraOffset;
            const auto area = r.ExtraWidth * r.ExtraHeight;
            for (int i = 0; i < area; ++i) ++ice[wall[i]];
            masks.base = profile.Classify(source + sizeof(r), TerrainDiamondWidth,
                TerrainDiamondRows, Source::Bank, nullptr, 0, &ice);
            masks.extra.kind = TileWaterMask::Bank;
            masks.ready = true;
            return &masks;
        }
        auto type = r.TileType != 9 ? Source::Bank : family ? Source::Sea : Source::OtherWater;
        if (family == Pier) type = Source::Pier;
        if (family == Beach) type = r.TileType == 9 ? Source::BeachSea : Source::Beach;
        masks.base = profile.Classify(source + sizeof(r), TerrainDiamondWidth, TerrainDiamondRows, type);
        // Ordinary dry subtiles in a shoreline set keep ground relief and soil.
        if (masks.base.kind == TileWaterMask::Bank && (r.TileType == 0 || r.TileType == 13 || r.TileType == 14))
            masks.base.kind = TileWaterMask::Automatic;
        if (family == Pier) {
            // OVRPS draws its vertical supports in the extra plane.
            if (r.IsHasExtraData && masks.base.kind != TileWaterMask::Automatic)
                masks.extra.kind = TileWaterMask::Bank;
        } else if (r.IsHasExtraData)
            masks.extra = profile.Classify(source + r.ExtraOffset, r.ExtraWidth, r.ExtraHeight, Source::Extra,
                r.IsHasZData ? source + r.ExtraZOffset : nullptr, std::int64_t(r.ExtraY) - r.Y);
        masks.ready = true;
        return &masks;
    }

    TileWaterPalette profile;
    bool active = false;
    std::vector<Family> coastal;
    std::unordered_map<const IsoTileSet*, std::vector<Masks>> images;
};

} // namespace YR::Display
