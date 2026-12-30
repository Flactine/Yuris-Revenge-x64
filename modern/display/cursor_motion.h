// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_cursor_view.h"
#include <atomic>
#include <cstdint>
#include <limits>

namespace YR::Display {
// One window-thread lease between the locked cursor snapshot and its draw.
// Mouse polling may replace just the logical point. No object, palette,
// device or frame pointer crosses threads. A contender never spins.
class CursorMotion {
    static constexpr std::uint64_t Live = 1ull << 32;
    inline static std::atomic<std::uint64_t> latest{};
    static_assert(decltype(latest)::is_always_lock_free);
    inline static std::uint32_t sequence{}; // Single window owner.
    std::uint32_t origin{};
    bool held{};

    static bool Fits(int x, int y) noexcept
    {
        return x >= INT16_MIN && x <= INT16_MAX && y >= INT16_MIN && y <= INT16_MAX;
    }
    static std::uint32_t Point(int x, int y) noexcept
    {
        return std::uint16_t(x) | (std::uint32_t(std::uint16_t(y)) << 16);
    }
    static int Signed(std::uint32_t point) noexcept { return std::int16_t(point); }
public:
    CursorMotion() = default;
    CursorMotion(const CursorMotion&) = delete;
    CursorMotion& operator=(const CursorMotion&) = delete;
    ~CursorMotion() { if (held) latest.exchange(0, std::memory_order_relaxed); }

    bool Open(int x, int y) noexcept
    {
        if (held || !Fits(x, y)) return false;
        if (sequence == 0x7fffffff) sequence = 0;
        origin = Point(x, y);
        std::uint64_t idle{};
        return held = latest.compare_exchange_strong(idle,
            (std::uint64_t(++sequence) << 33) | Live | origin, std::memory_order_relaxed);
    }

    // Writers only change the packed value. An old update cannot reopen a
    // closed lease, bind to another cursor, or combine two different points.
    static bool Publish(int x, int y) noexcept
    {
        auto prior = latest.load(std::memory_order_relaxed);
        if (!(prior & Live)) return false;
        if (!Fits(x, y)) { Revoke(); return false; }
        const auto value = (prior & ~std::uint64_t(UINT32_MAX)) | Point(x, y);
        return latest.compare_exchange_strong(prior, value, std::memory_order_relaxed);
    }
    static void Revoke() noexcept
    {
        // Leave the sequence reserved until the old draw returns it.
        if (latest.load(std::memory_order_relaxed) & Live)
            latest.fetch_and(~Live, std::memory_order_relaxed);
    }
    bool Opened() const noexcept { return held; }
    // Preserve the same sequence while ownership moves from the paint stack
    // to the pending battle. Polling must see no gap or new origin.
    void TransferTo(CursorMotion& dest) noexcept
    {
        if (!held || dest.held) return;
        dest.origin = origin;
        dest.held = true;
        held = false;
    }
    void Cancel() noexcept
    {
        if (held) latest.exchange(0, std::memory_order_relaxed);
        held = false;
    }
    bool Take(CursorView& image) noexcept
    {
        if (!held) return false;
        held = false;
        const auto value = latest.exchange(0, std::memory_order_relaxed);
        const auto point = std::uint32_t(value);
        if (!(value & Live) || point == origin) return false;
        // Apply the movement to the captured top-left, retaining SHP bounds
        // and hotspot offsets even when the original point was off-screen.
        const auto x = std::int64_t(image.x) + Signed(point) - Signed(origin);
        const auto y = std::int64_t(image.y) + Signed(point >> 16) - Signed(origin >> 16);
        if (x < INT32_MIN || x > INT32_MAX || y < INT32_MIN || y > INT32_MAX) return false;
        image.x = int(x);
        image.y = int(y);
        return true;
    }
};
}
