// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_sprite_raster.h"
#include "local_lights.h"

namespace YR::Display {

// Reuse the 16x8 sprite bins. Keep the endpoints intact when clipping the
// footprint. Slice long diagonal beams into disjoint strips so they never
// dispatch a whole screen of light for a thin line.
template<class Emit>
void Publish_Lights(const LocalLights& lights, int dx, int dy, int scroll,
    ScenePlaneRect world, ScenePlaneRect kept, Emit emit)
{
    const auto pack = [](int a, int b) { return (unsigned(a) & 65535u) | (unsigned(b) << 16); };
    for (unsigned i = 0; i < lights.count; ++i) {
        const auto& s = lights.sources[i];
        const auto valid = [](long long n) { return n >= -32768 && n <= 32767; };
        if (!valid(1LL*s.x+dx) || !valid(1LL*s.y+dy) || !valid(1LL*s.endX+dx) || !valid(1LL*s.endY+dy)) continue;
        const int x = s.x + dx, y = s.y + dy, u = s.endX + dx, v = s.endY + dy, r = s.radius;
        const int top = (std::max)(int(world.top), (std::min)(y,v) - r);
        const int bottom = (std::min)(int(world.bottom), (std::max)(y,v) + r + 1);
        const int left = (std::max)(int(world.left), (std::min)(x,u) - r);
        const int right = (std::min)(int(world.right), (std::max)(x,u) + r + 1);
        if (top >= bottom || left >= right) continue;
        const bool slice = bottom - top > 128 && right - left > 128 && y != v && x != u;
        for (int t = top; t < bottom; ) {
            const int b = slice ? (std::min)(bottom, t + 96) : bottom;
            int l = left, h = right;
            if (slice) {
                const auto at = [&](int row) {
                    return x + int((1LL * (u-x) * (std::clamp(row,(std::min)(y,v),(std::max)(y,v))-y))/(v-y));
                };
                const int a = at(t-r), c = at(b+r);
                l = (std::max)(l,(std::min)(a,c)-r-1);
                h = (std::min)(h,(std::max)(a,c)+r+2);
            }
            if (l < h && !(unsigned(t) < kept.bottom && unsigned(b) > kept.top &&
                    unsigned(l) < kept.right && unsigned(h) > kept.left)) {
                SpriteRasterCommand cmd{l,t,h-l,b-t,unsigned(r),pack(x,y),pack(u,v),
                    int(pack(scroll+dy-s.z,scroll+dy-s.endZ)),s.rgb,SceneRasterMode::LocalLight,0};
                cmd.emission = s.strength;
                // Local lights carry no sprite light plane (stride is zero).
                if (s.headlight) cmd.lightOffset = 0x20000000u;
                emit(cmd);
            }
            t = b;
        }
    }
}

} // namespace YR::Display
