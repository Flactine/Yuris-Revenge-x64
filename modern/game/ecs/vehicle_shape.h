// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {

// Only the selected sequence crosses this boundary. Art, locomotion,
// visibility and the native facing calculation stay with the live draw.
struct VehicleShapeFrame {
    int first, stride, row, stage;

    template<class Art>
    static constexpr bool Firing(const Art& art, int delay) noexcept
    {
        return delay >= 0 && art.FiringFrames > 0;
    }

    template<class Art>
    static constexpr VehicleShapeFrame Read(const Art& art, int facing, int firingDelay,
        bool cycling, int death, int walked) noexcept
    {
        if (Firing(art, firingDelay)) {
            const int step = firingDelay / 2;
            const int last = art.FiringFrames - 1;
            return {art.StartFiringFrame, art.FiringFrames, facing, step < last ? step : last};
        }

        if (!cycling) {
            if (death >= 0) {
                // Same lower bound as UnitTypeClass::Read_INI.
                const int step = death / (art.DeathFrameRate > 0 ? art.DeathFrameRate : 1);
                const int last = art.DeathFrames - 1;
                return {art.StartDeathFrame, 0, 0, step < last ? step : last};
            }
            // The x64 draw also selects standing art while off the cell.
            if (!art.StandingFrames) return {art.StartWalkFrame, art.WalkFrames, facing, 0};
        } else if (art.WalkFrames > 0) {
            return {art.StartWalkFrame, art.WalkFrames, facing, walked % art.WalkFrames};
        }
        return {art.StartStandFrame, art.StandingFrames, facing, 0};
    }

    constexpr int Number() const noexcept { return first + row * stride + stage; }

    // Only borrowed art clamps here. The native image can be overridden
    // independently and still passes the original index to Draw_Object.
    constexpr int ForReplacement(int frames) const noexcept
    {
        const int n = Number();
        return n >= 0 && n < frames ? n : 0;
    }
};

} // namespace YR::ECS
