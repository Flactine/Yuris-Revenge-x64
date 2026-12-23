// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "map_limits.h"

#include <algorithm>
#include <vector>

class LightSourceClass;

namespace LocalLighting {

// Clip the original offset range only if adding it to the signed cell
// coordinate cannot wrap. Preserve the legacy path for oversized INI radii.
struct Offsets { int first, last; };
constexpr Offsets AffectedOffsets(int center, int radius, int size) noexcept
{
    if (radius < 0 || center - radius < -32768 || center + radius > 32767)
        return {-radius, radius};
    return {(std::max)(-radius, -center), (std::min)(radius, size - 1 - center)};
}

// Palette entries are immutable between rebuilds. Cache only an index and
// verify it against the live list, including after a load or a theater change.
// Index zero is the special unclamped normal-light drawer.
class DrawerIndex {
    int slots[1024]{};

    static unsigned Slot(int r, int g, int b)
    {
        // Detail settings quantize to multiples of 32, 64 or 128.
        unsigned key = (unsigned(r) << 20) | (unsigned(g) << 10) | unsigned(b);
        return (key * 2654435769u) >> 22;
    }

public:
    void Remember(int r, int g, int b, int index)
    {
        slots[Slot(r, g, b)] = index;
    }

    template<class List>
    int Find(List const& list, int r, int g, int b)
    {
        int& slot = slots[Slot(r, g, b)];
        auto matches = [&](int i) {
            auto *entry = list[i];
            return entry && entry->NormalRedTint == r && entry->NormalGreenTint == g &&
                   entry->NormalBlueTint == b;
        };
        if (slot > 0 && slot < list.Count() && matches(slot)) return slot;
        for (int i = 1; i < list.Count(); ++i) {
            if (i != slot && matches(i)) {
                slot = i;
                return i;
            }
        }
        return 0;
    }
};

template<class Light>
bool Changed(Light const& source, int intensity, int red, int green, int blue)
{
    return source.Intensity != intensity || source.RedTint != red ||
           source.GreenTint != green || source.BlueTint != blue;
}

// A light's position and radius are fixed from construction until Load.
// Only enabled lights participate. Brightness, tint and detail stay live.
template<class Light>
class Grid {
    using Bucket = std::vector<Light*>;
    static constexpr int Pitch = 16 * 256;
    static constexpr int Side = MapLimits::Pitch / 16;
    Bucket buckets[Side][Side];
    Bucket wide;

    static int Block(long long pos)
    {
        // Saturation also handles positions outside the map near its edges.
        return pos <= 0 ? 0 : pos >= Pitch * Side ? Side - 1 : int(pos / Pitch);
    }

    template<class Edit>
    void EditCoverage(Light* light, Edit edit)
    {
        long long radius = light->Visibility;
        // Bound registration cost for unusually large sources. Preserve the
        // original unsigned visibility calculation for negative INI values.
        if (radius < 0 || radius > 2 * Pitch) {
            edit(wide);
            return;
        }
        const int x0 = Block(light->Position.X - radius);
        const int x1 = Block(light->Position.X + radius);
        const int y0 = Block(light->Position.Y - radius);
        const int y1 = Block(light->Position.Y + radius);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) edit(buckets[y][x]);
        }
    }

public:
    void Add(Light* light)
    {
        EditCoverage(light, [light](Bucket& bucket) { bucket.push_back(light); });
    }

    void Remove(Light* light)
    {
        EditCoverage(light, [light](Bucket& bucket) {
            auto it = std::find(bucket.begin(), bucket.end(), light);
            if (it != bucket.end()) {
                *it = bucket.back();
                bucket.pop_back();
            }
        });
    }

    template<class Visit>
    void ForEach(int x, int y, Visit visit) const
    {
        // Only independent integer contributions are added. Clamping still
        // happens once, after all local and wide lights have been summed.
        for (Light* light : buckets[Block(y)][Block(x)]) visit(light);
        for (Light* light : wide) visit(light);
    }
};

extern Grid<LightSourceClass> Active;

} // namespace LocalLighting
