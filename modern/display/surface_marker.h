// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {
// Only the actual, opaque deck draw is tagged. The recorded level stays
// with the draw across clipping and replay, never with a CellClass pointer.
inline thread_local unsigned bridgeMarker{};
struct BridgeSurfaceScope {
    unsigned previous = bridgeMarker;
    explicit BridgeSurfaceScope(int level) noexcept
    {
        bridgeMarker = unsigned(level) < 64u ? 0x40000000u | (unsigned(level) << 24) : 0;
    }
    ~BridgeSurfaceScope() { bridgeMarker = previous; }
    BridgeSurfaceScope(const BridgeSurfaceScope&) = delete;
};
}
