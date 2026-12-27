// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>

namespace YR::Display {
// Stored in seven previously unused bytes of the x64 object image. Trivial
// default construction is essential: the NoInit loader must retain the stamp.
// A map building or an untagged old save always uses native art.
struct CompletionStamp {
    unsigned char bytes[7];

    static CompletionStamp Pending() noexcept {
        return {{'B', 'L', 'D', 0xff, 0xff, 0xff, 0xff}};
    }
    bool Tagged() const noexcept {
        return bytes[0] == 'B' && bytes[1] == 'L' && bytes[2] == 'D';
    }
    std::uint32_t Tick() const noexcept {
        std::uint32_t tick;
        std::memcpy(&tick, bytes + 3, sizeof(tick));
        return tick;
    }
    void Open(std::uint32_t tick) noexcept {
        if (Tagged() && Tick() == UINT32_MAX)
            std::memcpy(bytes + 3, &tick, sizeof(tick));
    }
};
static_assert(sizeof(CompletionStamp) == 7 && alignof(CompletionStamp) == 1);
}
