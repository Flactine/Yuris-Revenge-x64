// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// Frame selection also feeds simulation change detection and fog snapshots.
// Do not clamp the logical frame to a particular sprite until body submission.
struct BuildingFrame {
    int stage;
    int offset = 0;
    bool reversed = false;

    int Number() const noexcept { return offset + (reversed ? -stage : stage); }

    static int Body(int logical, int imageCount) noexcept {
        const int half = imageCount / 2;
        return logical < half ? logical : half;
    }

    static BuildingFrame Construction(int stage, int first, int count, bool gate, bool selling) noexcept {
        // Gate buildup runs backwards. Selling reverses it a second time.
        return gate != selling ? BuildingFrame{stage, first + count - 1, true} : BuildingFrame{stage};
    }

    static BuildingFrame Garrison(bool occupied, int level, double ratio, double red, double yellow) noexcept {
        const bool damaged = ratio <= red || (level > 0 && ratio <= yellow);
        return {int(damaged), occupied && !(damaged && level == -1) ? 2 : 0};
    }

    template<class Sequence>
    static int DamageOffset(const Sequence& idle, const Sequence& active,
        const Sequence& aux1, const Sequence& aux2) noexcept {
        const auto end = [](const Sequence& s) { return s.Start + s.Count; };
        const int a = end(idle) > end(active) ? end(idle) : end(active);
        const int b = end(aux1) > end(aux2) ? end(aux1) : end(aux2);
        return a > b ? a : b;
    }
};

// Gate art has a separator frame before the damaged strip. Factory doors
// have adjacent strips. The raw stage retains the native timer's precision.
struct BuildingDoorFrame {
    int stages, raw;
    bool closing, closed;

    int Number(bool gateOpen, int damageOffset) const noexcept {
        int frame = closing ? stages - raw : raw;
        if (closed) frame = 0;
        if (gateOpen || frame >= stages) frame = stages - 1;
        return (frame < 0 ? 0 : frame) + damageOffset;
    }
};
}
