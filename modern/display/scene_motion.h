// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>

struct ID3D11ShaderResourceView;

namespace YR::Display {
// Exact publication, including both draw boundaries and the authorized
// world rectangle. Equal dimensions alone never identify a scene.
struct MotionPublication {
    std::uint64_t owner{}, version{};
    unsigned worldEnd{}, hudBegin{};
    unsigned left{}, top{}, right{}, bottom{};
    explicit operator bool() const noexcept
    { return owner && version && worldEnd <= hudBegin && left < right && top < bottom; }
    bool operator==(const MotionPublication&) const noexcept = default;
};

struct MotionRun {
    unsigned first{}, end{};
    bool Append(unsigned index) noexcept {
        if (end && end != index) return false;
        if (!end) first = index;
        end = index + 1;
        return true;
    }
    bool Contains(unsigned i) const noexcept { return i >= first && i < end; }
};

// An owned value at the end of the simulation step. Depth phases encode
// the pre-rounding Z remainder of each source sprite in command order.
// Foreground indicators have no scene depth.
struct SceneMove {
    MotionRun world, foreground;
    int left, top, right, bottom;
    int x, y;
    unsigned phases;
    struct Offset {
        int x, y;
        bool operator==(const Offset&) const noexcept = default;
        static Offset Interpolate(int x, int y, float fraction) noexcept
        {
            const auto snap = [fraction](int d) {
                return int(float(d) * fraction + (d < 0 ? -.5f : .5f));
            };
            return {snap(x), snap(y)};
        }
    };
};

struct SceneMotion {
    MotionPublication source{};
    std::uint64_t ticket{};
    std::span<const SceneMove> moves{};
    explicit operator bool() const noexcept { return ticket && source && !moves.empty(); }
};

// Optional single-pass overlay. base and high are the native scene *before*
// the pass. Only the host compositor may bind them. The program sees the
// filtered receiver plane, never these textures or raw compact pages.
struct MotionWorld {
    ID3D11ShaderResourceView* base{};
    ID3D11ShaderResourceView* high{};
    ID3D11ShaderResourceView* receivers{};
    ID3D11ShaderResourceView* ink{};
    explicit operator bool() const noexcept { return base && receivers && ink; }
};

// Borrowed from one raster through the immediate composition only. These
// pages never replace the authoritative scene, even while drawing a sample.
struct MotionTiles {
    ID3D11ShaderResourceView* map{};
    ID3D11ShaderResourceView* normal{};
    ID3D11ShaderResourceView* high{};
    ID3D11ShaderResourceView* water{};
    ID3D11ShaderResourceView* emission{};
    ID3D11ShaderResourceView* mirrors{};
    ID3D11ShaderResourceView* visibility{};
    MotionWorld world{};
    explicit operator bool() const noexcept { return map && normal; }
};

struct MotionResult {
    unsigned actors{}, tiles{}, refs{}, bytes{};
    // Counts on first use only, including an entirely protected layout.
    unsigned held{}, projectionBytes{};
    bool changed{}, reused{}, skipped{}, refused{};
    // One program invocation per changed pose, not per present.
    unsigned worldPixels{};
    bool localWorld{}, regionalWorld{}, worldBlocked{};
};
} // namespace YR::Display
