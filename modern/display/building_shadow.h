// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace YR::Display {

// Offsets are relative to the SHP canvas centre, not its cropped frame.
struct BuildingSilhouette {
    static constexpr int limit = 512;
    int left{}, width{}, half{}, tip{};
    std::array<short,limit> tops{}, bottoms{};

    bool Read(int w, int h, int x, int y, int tilesX, int tilesY,
              std::span<const unsigned char> data, bool compressed)
    {
        if (w < 1 || h < 1 || w > limit || h > limit || x < -limit || x+w > limit ||
            y < -limit || y+h > limit || tilesX < 1 || tilesY < 1 || tilesX+tilesY > 16)
            return false;
        left = x;
        width = w;
        half = 15*(tilesX+tilesY);
        tip = 30*(tilesX-tilesY);
        std::fill_n(tops.begin(),w,short(limit));
        std::fill_n(bottoms.begin(),w,short(-limit));
        bool visible = false;
        for (int row=0; row<h; ++row) {
            if (compressed && data.size()<2) return false;
            const int length = compressed ? data[0]+256*data[1] : w;
            if (length < (compressed ? 2 : w) || size_t(length)>data.size()) return false;
            int col = 0;
            for (int i=compressed ? 2 : 0; i<length && col<w; ++i) {
                if (data[i]) {
                    if (tops[col]==limit) tops[col]=short(y+row);
                    bottoms[col]=short(y+row);
                    visible = true;
                } else if (compressed) {
                    if (++i>=length || !data[i]) return false;
                    // GGPOWR and similar originals include a transparent
                    // sentinel pixel beyond the right edge on many rows.
                    col += (std::min)(w-col,int(data[i]));
                    continue;
                }
                ++col;
            }
            data = data.subspan(length);
        }
        return visible;
    }
    int Front(int x) const { return half - std::abs(x-tip)/2; }
    int Back(int x) const { return -Front(-x); }
};

struct BuildingProjection {
    int x{}, y{}, width{}, height{};
    std::vector<unsigned char> mask;

    bool Project(const BuildingSilhouette& body, int minutes)
    {
        // Sweep columns from the footprint to the projected roof. Taper
        // the assumed depth of tall details such as chimneys.
        constexpr int range = 512;
        const float phase = (minutes-720)*(3.14159265f/720.f);
        const float dx = -1.15f*std::sin(phase);
        const float dy = 0.48f*std::cos(phase);
        std::array<int,2*range> lo, hi;
        lo.fill(range);
        hi.fill(-range);
        int right=-range, bottom=-range;
        x = y = range;
        for (int i=0; i<body.width; ++i) {
            if (body.tops[i]==BuildingSilhouette::limit) continue;
            const int col = body.left+i;
            const int ground = std::clamp(col,1-2*body.half,2*body.half-1);
            // The occupied art can be much smaller than the buildable
            // footprint. Seat each column on its visible lower edge.
            const int back=body.Back(ground);
            const int base=std::clamp(int(body.bottoms[i]),(body.Front(ground)+back)/2,body.Front(ground));
            const int rise = std::clamp((base-body.tops[i])*4/5,0,192);
            if (!rise) continue;
            const int steps = (std::max)(rise,int(std::ceil(std::abs(dx)*rise)));
            for (int j=0; j<=steps; ++j) {
                const float z = rise*float(j)/steps;
                const int u = col + int(std::round(dx*z));
                if (u < -range || u >= range) return false;
                const int v = base + int(std::round(dy*z));
                const int extent = (std::max)(1,int((base-back)*0.55f*(1.f-0.6f*j/steps)));
                lo[u+range]=(std::min)(lo[u+range],v-extent);
                hi[u+range]=(std::max)(hi[u+range],v);
                x=(std::min)(x,u);
                y=(std::min)(y,v-extent);
                right=(std::max)(right,u);
                bottom=(std::max)(bottom,v);
            }
        }
        width=right-x+1;
        height=bottom-y+1;
        if (width<=0 || height<=0 || width*height>256*1024) return false;
        mask.assign(width*height,0);
        for (int i=0; i<width; ++i) {
            const int u=x+i;
            const int c=u-body.left;
            for (int v=lo[u+range]; v<=hi[u+range]; ++v) {
                if (c>=0 && c<body.width && v>=body.tops[c] && v<=body.bottoms[c]) continue;
                mask[(v-y)*width+i]=255;
            }
        }
        return true;
    }
};

// Projected raw masks use the upper tint word. Original SHP and VXL
// shadows keep the low-word half-bright RGB565 mask.
inline thread_local unsigned buildingShadowOpacity{};
inline unsigned short Shadow565(unsigned short pixel, unsigned tint)
{
    if (!(tint >> 16)) return static_cast<unsigned short>((pixel>>1)&tint);
    const unsigned weight = 256-(tint>>16);
    const auto channel = [&](unsigned mask) { return (((pixel&mask)*weight)>>8)&mask; };
    return static_cast<unsigned short>(channel(0xf800)|channel(0x07e0)|channel(31));
}
} // namespace YR::Display
