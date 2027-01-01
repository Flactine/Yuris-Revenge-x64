// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "blit_view.h"
#include <array>
#include <cstdint>

namespace YR::ECS {
// Clipped vertical placement belongs to the draw, not to the reusable
// projected model. A bridge or factory can replace a prefix with its
// own ground band. The bottom band keeps its original phase across it.
struct VoxelRows {
    static constexpr int MaxHeight = 256;
    int height, groundRows, groundZ;
    BlitDepth depth;

    // CaptureGradient already accounts for the full bottom of a cached
    // pose, or the cropped bottom of a direct draw. Do not infer phase
    // again from the visible height. Only ordinary ratios use the table.
    enum class Profile { Flat, Ground, Vertical, Inclined, Custom };
    Profile Select() const noexcept
    {
        if (!depth.wrap || groundRows == height) return Profile::Flat;
        if (!depth.fraction && depth.wrap == -1 && depth.denominator == depth.numerator)
            return Profile::Ground;
        if (height <= MaxHeight && unsigned(depth.fraction) < 3 && depth.numerator == 3) {
            if (depth.denominator == 1 && depth.wrap == 1) return Profile::Vertical;
            if (depth.denominator == 2 && depth.wrap == -1) return Profile::Inclined;
        }
        return Profile::Custom;
    }

    template<class Put>
    void Emit(Put&& put) const
    {
        const auto profile = Select();
        if (profile == Profile::Custom) {
            auto live = depth;
            for (int y = 0; y < height; ++y) {
                put(y, y < groundRows ? groundZ - y : live.z);
                live.Advance();
            }
            return;
        }
        int y = 0;
        for (; y < groundRows; ++y) put(y, groundZ - y);
        if (profile == Profile::Ground) {
            for (; y < height; ++y) put(y, depth.z - y);
        } else if (profile == Profile::Flat) {
            for (; y < height; ++y) put(y, depth.z);
        } else {
            const auto& curve = offsets[(profile == Profile::Inclined ? 3 : 0) + depth.fraction];
            for (; y < height; ++y) put(y, depth.z + curve[y]);
        }
    }

private:
    // Immutable displacements for the three phases of each native ratio.
    // No per-model storage, preparation job or cache invalidation.
    static inline constexpr auto offsets = [] {
        std::array<std::array<std::int16_t, MaxHeight>, 6> table{};
        for (int f = 0; f < 3; ++f) {
            for (int y = 0; y < MaxHeight; ++y) {
                table[f][y] = std::int16_t((f + y) / 3);
                table[f + 3][y] = std::int16_t(-((f + y * 2) / 3));
            }
        }
        return table;
    }();
};
static_assert(std::is_trivially_copyable_v<VoxelRows>);
} // namespace YR::ECS
