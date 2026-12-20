// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../display/water_settings.h"
#include <array>

namespace YR::Display {

// Game thread only. Keep absolute isometric pixels, never game object pointers.
class WaterImpacts {
public:
    static constexpr unsigned Capacity = 64, Lifetime = 48;

    void Clear() noexcept { head = count = 0; }

    void Add(int x, int y, int damage, unsigned tick) noexcept
    {
        if (damage <= 0) return;
        // Area grows with impact energy. Saturate even for scripted kills.
        const int radius = (std::min)(WaterImpactMaxRadius, 12 + int(4.f * std::sqrt(float(damage))));
        entries[(head + count) % Capacity] = {x, y, radius, tick};
        if (count == Capacity) head = (head + 1) % Capacity;
        else ++count;
    }

    template<class Emit>
    void Publish(const WaterView& view, Emit emit)
    {
        if (!view.enabled || view.waves <= 0) {
            Clear();
            return;
        }
        // Equal lifetimes make expiration FIFO, including across tick wrap.
        while (count) {
            const unsigned age = view.tick - entries[head].tick;
            // A frozen cut can publish the previous camera after a hit.
            if (age > 0x7fffffffu) return;
            if (age < Lifetime) break;
            head = (head + 1) % Capacity;
            --count;
        }
        for (unsigned i = 0; i < count; ++i) {
            const auto& e = entries[(head + i) % Capacity];
            const unsigned age = view.tick - e.tick;
            if (age >= Lifetime) break;
            emit(e.x - view.x, e.y - view.y, e.radius, age * 255 / Lifetime);
        }
    }

private:
    struct Impact { int x, y, radius; unsigned tick; };
    std::array<Impact, Capacity> entries{};
    unsigned head{}, count{};
};

inline thread_local WaterImpacts waterImpacts;

} // namespace YR::Display
