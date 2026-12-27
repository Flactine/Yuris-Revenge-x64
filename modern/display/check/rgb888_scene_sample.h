// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../dx11_sprite_raster.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>

namespace YR::Display {

// Small native-command fixture. Tables are borrowed, not generated here:
// shadeOffset names 256 integer shade values (normally 0, optionally 256),
// and groundOffset/spriteOffset each name two complete 256-entry palette rows.
// Only palette indices 0..4 are read. Ground zero is visible; sprite/VXL zero
// is transparent. Alpha is a shade-table address, not BGRA coverage.
struct Rgb888SceneSample {
    static constexpr unsigned Width = 32, Height = 16, Count = Width * Height;
    static constexpr unsigned BaseColor = 0x31a6, BaseZ = 100;

    enum class Palette { Base, Ground, Sprite };
    struct Marker {
        unsigned x, y;
        Palette palette;
        unsigned index; // Ignored for Base; otherwise apply shade[alpha] too.
        unsigned depth;
    };

    std::array<unsigned, Count> pixels{}; // Native low RGB565 / high uint16 Z.
    std::array<unsigned, Count> alpha{};
    std::array<SpriteRasterCommand, 4> commands{};
    std::array<SpriteRasterRow, 7> rows{};
    std::array<unsigned, 16> bytes{}; // Byte-addressed, zero-padded to full words.

    // One ordinary normals-bearing VXL column: begin=0, end=4, then
    // {skip=0, count=1, color=4, normal=0, repeatedCount=1}.
    std::array<std::uint8_t, 13> voxelBytes{0, 0, 0, 0, 4, 0, 0, 0, 0, 1, 4, 0, 1};

    // These describe authored outcomes, independently of either color format.
    // There is no later command over the TMP/SHP markers to hide bad Z tests.
    static constexpr std::array markers{
        Marker{0, 0, Palette::Base, 0, BaseZ},
        Marker{2, 2, Palette::Ground, 0, 50},
        Marker{3, 2, Palette::Ground, 1, 51},
        Marker{4, 2, Palette::Ground, 2, 52},
        Marker{5, 2, Palette::Ground, 3, 53},
        Marker{2, 3, Palette::Base, 0, BaseZ}, // Outside TMP row span.
        Marker{3, 3, Palette::Ground, 1, 50},
        Marker{4, 3, Palette::Ground, 2, 51},
        Marker{5, 3, Palette::Ground, 3, 52},
        Marker{6, 3, Palette::Ground, 4, 53},
        Marker{2, 4, Palette::Base, 0, BaseZ}, // Empty TMP row.
        Marker{12, 2, Palette::Sprite, 1, 40},
        Marker{13, 2, Palette::Base, 0, BaseZ}, // 40 - signed(0x80) = 168: rejected.
        Marker{14, 2, Palette::Base, 0, BaseZ}, // SHP transparent run.
        Marker{16, 2, Palette::Sprite, 3, 41}, // 40 - signed(0xff).
        Marker{17, 2, Palette::Sprite, 4, 65449}, // 40 - 127 = -87, stored uint16.
        Marker{12, 5, Palette::Base, 0, BaseZ}, // Indexed zero does not write Z.
        Marker{13, 5, Palette::Sprite, 1, 25},
        Marker{14, 5, Palette::Sprite, 2, 25},
        Marker{15, 5, Palette::Sprite, 3, 25},
        Marker{16, 5, Palette::Sprite, 4, 25},
        Marker{22, 3, Palette::Base, 0, BaseZ}, // Empty projected texel.
        Marker{23, 3, Palette::Sprite, 4, BaseZ}, // VXL reads Z without writing.
        Marker{23, 4, Palette::Base, 0, BaseZ}
    };

    Rgb888SceneSample(unsigned shadeOffset, unsigned groundOffset, unsigned spriteOffset)
    {
        pixels.fill((BaseZ << 16) | BaseColor);
        // Every shade address 0..255 occurs twice, including the boundaries.
        for (unsigned i = 0; i < Count; ++i) alpha[i] = i & 255u;

        // Cropped TMP: the first source span lost its first two samples.
        // A second, inset span and an empty row prevent rectangular coverage
        // from accidentally satisfying the fixture. Samples are unsigned Z.
        const auto tile0 = Append({4, 4, 0, 1, 2, 3, 4, 4});
        const auto depth0 = Append({9, 9, 0, 1, 2, 3, 9, 9});
        const auto tile1 = Append({0, 1, 2, 3, 4, 0});
        const auto depth1 = Append({0, 1, 2, 3});
        rows[0] = {tile0 + 2, 4, depth0 + 2, 50, 0, 0, 4};
        rows[1] = {tile1 + 1, 4, depth1, 50, 0, 1, 4};
        rows[2] = {0, 0, SpriteRasterRow::FlatDepth, 50, 0, 0, 0};
        commands[0] = {2, 2, 8, 3, 0, shadeOffset, groundOffset, 50, 0,
                       SceneRasterMode::TerrainDepth, 1};

        // Clip two source pixels inside a run of three transparent pixels.
        // The remaining run overshoots by one; firstColumn=1 is the extra
        // Z-aligned pan cut. Native decoding starts the kept opaque sample at
        // destination x=0 and keeps signed Z aligned across the later run.
        const auto shp = Append({0, 3, 1, 2, 0, 2, 3, 4});
        const auto shape = Append({0, 0x80, 0, 0, 0xff, 0x7f, 0});
        rows[3] = {shp, 8, shape, 40, 2, 1, 0};
        commands[1] = {12, 2, 6, 1, 3, shadeOffset, spriteOffset, 40, 0,
                       SceneRasterMode::LitSprite, 1};

        const auto indexed = Append({0, 1, 2, 3, 4, 0});
        rows[4] = {indexed, 6, SpriteRasterRow::FlatDepth, 25};
        commands[2] = {12, 5, 6, 1, 4, shadeOffset, spriteOffset, 25, 0,
                       SceneRasterMode::IndexedSprite, 1};

        rows[5] = {0, 0, SpriteRasterRow::FlatDepth, 20};
        rows[6] = {0, 0, SpriteRasterRow::FlatDepth, 21};
        commands[3] = {22, 3, 3, 2, 5, shadeOffset, spriteOffset, 20, 0,
                       SceneRasterMode::Voxel, 0};
        commands[3].Bind_Voxel(0, 7, 9);
    }

    // Return a fresh view, suitable for Replay_Voxel_Projection(view, output)
    // or GPU Project. One voxel projects to slot (8,9), palette index 4.
    VoxelProjectionInput Voxel_Input() const
    {
        VoxelProjectionInput view{};
        view.bytes = voxelBytes;
        view.startTable = 0;
        view.endTable = 4;
        view.columnData = 8;
        view.xCount = view.yCount = view.zCount = 1;
        view.strideX = view.strideY = 1;
        view.origin = (0x0900u << 16) | 0x0800u;
        return view;
    }

    // The sample owns all backing memory except tables. Input() rebinds the
    // projection after default copy/move, so a copied sample never borrows the
    // original's voxel bytes. Keep this object and tables alive and stationary
    // through Render. Do not call Input concurrently on the same instance.
    SpriteRasterInput Input(std::span<const unsigned> tables) const
    {
        projections_[0] = Voxel_Input();
        return {Width, Height, pixels, alpha, commands, rows, bytes, tables, projections_};
    }

private:
    unsigned usedBytes_{};
    mutable std::array<VoxelProjectionInput, 1> projections_{};

    unsigned Append(std::initializer_list<unsigned> values)
    {
        const unsigned first = usedBytes_;
        // Construction-only writes: one bounded pass over the fixture's 47
        // authored source bytes; packing preserves ByteAddressBuffer semantics.
        for (const unsigned value : values) {
            bytes[usedBytes_ / 4] |= (value & 255u) << ((usedBytes_ % 4) * 8);
            ++usedBytes_;
        }
        return first;
    }
};

} // namespace YR::Display
