// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

namespace YR::Display {

struct VoxelIncidentLight {
    float x{}, y{}, z{}; // View space, positive Y down, scaled in palette steps.
    bool Active() const noexcept { return x != 0 || y != 0 || z != 0; }
};

// Produced only by visible draws on the tactical thread. No pointers to
// objects, no simulation state, no retained light history on camera cuts.
struct LocalLights {
    struct Source {
        int x, y, z, endX, endY, endZ, radius;
        unsigned rgb;
        float strength;
        bool headlight{};
    };
    static constexpr unsigned Capacity = 160;
    static constexpr int MaxRadius = 144;
    std::array<Source, Capacity> sources{};
    unsigned count = 0;
    float intensity = 0;
    unsigned tick = 0;
    bool foreground = false;

    // Intersect the two axis masks at lookup. Only the first light in a
    // frame clears the 6 KiB index. Wrapped bins may add false positives,
    // never false negatives. The exact distance test discards aliases.
    using Mask = std::array<std::uint64_t, (Capacity + 63) / 64>;
    using Axis = std::array<Mask, 128>;
    Axis columns{}, rows{};

    void Configure(bool enabled, float scale) noexcept
    {
        intensity = enabled ? (std::isfinite(scale) ? std::clamp(scale, 0.f, 3.f) : 1.f) : 0.f;
        count = 0;
    }
    void Begin(unsigned frame) noexcept { count = 0; tick = frame; foreground = false; }

    void Add(Source s) noexcept
    {
        if (count == Capacity || !intensity || !s.rgb || !(s.strength > 0.f) ||
            !std::isfinite(s.strength) || s.radius <= 0 || s.radius > MaxRadius) return;
        s.strength = (std::min)(4.f, s.strength * intensity);
        if (!count) { columns = {}; rows = {}; }
        const auto mark = [&](Axis& axis, int a, int b) {
            const auto lo = ((std::min)(std::int64_t(a), std::int64_t(b)) - s.radius) >> 7;
            const auto hi = ((std::max)(std::int64_t(a), std::int64_t(b)) + s.radius) >> 7;
            for (auto k = lo; k <= hi && k < lo + 128; ++k)
                axis[unsigned(k) & 127][count / 64] |= std::uint64_t(1) << (count % 64);
        };
        // Cones apply to the ground pass only. Don't light voxels as if
        // the entire axis were a glowing cylinder. Reserve combat capacity.
        if (s.headlight) {
            if (count < Capacity-48) sources[count++] = s;
            return;
        }
        mark(columns, s.x, s.endX);
        mark(rows, s.y, s.endY);
        sources[count++] = s;
    }

    VoxelIncidentLight Incident(int x, int y, int z) const noexcept
    {
        VoxelIncidentLight result{};
        const auto& column = columns[(unsigned(x) >> 7) & 127];
        const auto& row = rows[(unsigned(y) >> 7) & 127];
        for (unsigned word = 0; word * 64 < count; ++word) {
            auto bits = column[word] & row[word];
            while (bits) {
                const auto& s = sources[word * 64 + std::countr_zero(bits)];
                bits &= bits - 1;
                const float ax = float(s.x) - x, ay = float(s.y) - y;
                const float bx = float(s.endX) - s.x, by = float(s.endY) - s.y;
                const float t = std::clamp(-(ax*bx + ay*by) / (std::max)(1.f, bx*bx + by*by), 0.f, 1.f);
                const float dx = ax + t*bx, dy = ay + t*by;
                const float dz = float(s.z) - z + t*(float(s.endZ) - s.z);
                const float along = dy + dz * 0.55f;
                const float radius2 = float(s.radius*s.radius);
                const float d2 = dx*dx + 3.4f*along*along + 0.85f*dz*dz;
                if (d2 >= radius2 || dx*dx + dy*dy >= radius2) continue;
                // In the 2:1 view an on-ground displacement toward the camera
                // contributes sqrt(3) times its vertical screen displacement.
                const float toward = 1.73205f*dy + 2.3094f*dz;
                const float falloff = 1.f - d2/radius2;
                const float gain = 7.f * s.strength * falloff * falloff /
                    std::sqrt(dx*dx + dy*dy + toward*toward + 16.f);
                result.x += gain*dx;
                result.y += gain*dy;
                result.z += gain*toward;
            }
        }
        return result;
    }

    void Animation(int x, int y, int z, int extent, bool fire, bool bright, int stage, int stages) noexcept
    {
        if (fire) {
            // Correlate the light with the displayed flame, including when paused.
            const float flicker = 0.74f + 0.04f * float((unsigned(stage)*13u + tick/5u) % 7u);
            Add({x,y,z,x,y,z,std::clamp(extent, 36, 78),0xff6c20u,flicker});
        } else {
            const float age = std::clamp(float(stage) / (std::max)(1, stages), 0.f, 1.f);
            const float fade = (std::max)(0.f, 1.f - age * 1.6f);
            const int radius = std::clamp(extent + (bright ? 36 : 12), 34, MaxRadius);
            Add({x,y,z,x,y,z,radius,bright ? 0xffd18au : 0xff912fu,(bright ? 1.65f : 1.1f)*fade*fade});
        }
    }
};

inline thread_local LocalLights localLights;

} // namespace YR::Display
