// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <climits>
#include <type_traits>

namespace YR::ECS {
// Passed only from the current layer candidate to the initial projection.
// The world coordinate already includes the host, local offset and terrain.
struct AnimationCenter {
    int x, y, z;
    template<class Coord> static AnimationCenter Capture(const Coord& p) noexcept
    { return {p.X, p.Y, p.Z}; }
};

struct AnimationOffset {
    int x{}, y{};

    bool CanReach(int px, int py, int drawY, int width, int height,
        int left, int top, int viewWidth, int viewHeight) const noexcept
    {
        const auto u = std::int64_t(px) + x, v = std::int64_t(py) + y + drawY;
        return u + width >= left && u - width <= std::int64_t(left) + viewWidth &&
            v + height >= top && v - height <= std::int64_t(top) + viewHeight;
    }
    bool Apply(int& px, int& py) const noexcept
    {
        const auto u = std::int64_t(px) + x, v = std::int64_t(py) + y;
        if (u < INT_MIN / 2 || u > INT_MAX / 2 || v < INT_MIN / 2 || v > INT_MAX / 2) return false;
        px = int(u);
        py = int(v);
        return true;
    }
};

struct AnimationAxis {
    bool enabled{}, invert{};
    int adjust{}, building{};
};
struct AnimationBrackets { AnimationAxis x, y; };

// Sampled after the sprite callback. A bracket is relative to the host's
// raw position, not its foundation center or the offset animation image.
struct AnimationBracketView {
    AnimationBrackets rules;
    bool building{}, infantry{};
    int width{}, height{}, zHeight{}, delta{};
    int fixX{}, fixY{};
    std::int64_t x{}, y{};

    bool ValidHeight() const noexcept { return height > 0 && height <= 256; }
    bool MoveX() const noexcept
    { return rules.x.enabled && (!building || (width > 0 && width <= 256 && ValidHeight())); }
    bool MoveY() const noexcept
    { return rules.y.enabled && (building ? (zHeight < 0) : (delta > 0)) == rules.y.invert; }
    bool ReadShield() const noexcept
    { return rules.y.enabled && (!building || !MoveY() || ValidHeight()); }

    AnimationOffset Resolve(AnimationOffset origin, AnimationOffset fallback,
        bool hasShield, int shieldOffset) const noexcept
    {
        auto result = fallback;
        if (MoveX()) {
            auto target = x;
            if (building) {
                target += std::int64_t(fixX) + 3 + 4 * (height * 7 + height / 2) +
                    (rules.x.invert ? -30 : 30) * width + rules.x.building;
            } else {
                const int half = infantry ? 8 : 17;
                target += std::int64_t(rules.x.adjust) + 1 + int(infantry) + (rules.x.invert ? -half : half);
            }
            const auto dx = target - origin.x;
            if (target >= INT32_MIN && target <= INT32_MAX && dx >= -4096 && dx <= 4096)
                result.x = int(dx);
        }
        if (ReadShield()) {
            std::int64_t dy = fallback.y;
            if (MoveY()) {
                dy = y - origin.y;
                if (building) dy += std::int64_t(fixY) + 4 - 2 * (height * 7 + height / 2) + rules.y.building;
                else dy += std::int64_t(-28) + int(infantry) + delta + rules.y.adjust;
            }
            // A shield can also shift the fallback when the host does not move Y.
            if (hasShield && (shieldOffset > 0) == rules.y.invert)
                dy += std::int64_t(shieldOffset) - 3;
            if (dy >= -4096 && dy <= 4096) result.y = int(dy);
        }
        return result;
    }
};
static_assert(std::is_trivially_copyable_v<AnimationBracketView>);
}
