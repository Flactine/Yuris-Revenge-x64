// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "building_depth.h"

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
    struct Run { short x, y, end; };
    std::vector<Run> runs;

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
        runs.clear();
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
                    if (runs.empty() || runs.back().y!=y+row || runs.back().end!=x+col) {
                        if (runs.size()>=8192) return false;
                        runs.push_back({short(x+col),short(y+row),short(x+col)});
                    }
                    ++runs.back().end;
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

struct BuildingPart {
    const BuildingSilhouette* shape;
    int x, y;
};

struct SunRay {
    float x, y;
    static SunRay At(int minutes) noexcept
    {
        const float phase = (minutes-720)*(3.14159265f/720.f);
        const float cosine = std::cos(phase);
        return {-1.06f*std::sin(phase) + 0.55f*cosine, 0.5f*0.75f*cosine};
    }
    // Small mobile sprites need a longer cast to clear their own footprint.
    static SunRay Mobile(int minutes) noexcept
    {
        const auto ray = At(minutes);
        return {ray.x*1.75f,ray.y*1.75f};
    }
};

struct BuildingProjection {
    int x{}, y{}, width{}, height{};
    std::vector<unsigned char> mask;

    void Feather()
    {
        // A separable tent filter on the union, once per cached pose.
        for (int j=0; j<height; ++j) {
            auto* row=mask.data()+j*width;
            int prev=0;
            for (int i=0; i<width-1; ++i) {
                const int value=row[i];
                row[i]=static_cast<unsigned char>((prev+2*value+row[i+1]+2)/4);
                prev=value;
            }
        }
        for (int i=0; i<width; ++i) {
            int prev=0;
            for (int j=i; j<int(mask.size())-width; j+=width) {
                const int value=mask[j];
                mask[j]=static_cast<unsigned char>((prev+2*value+mask[j+width]+2)/4);
                prev=value;
            }
        }
    }

    bool ProjectMobile(const BuildingSilhouette& body, const BuildingSilhouette* turret,
                       int minutes, bool infantry)
    {
        if (body.runs.empty()) return false;
        const auto ray=SunRay::Mobile(minutes);
        const int floor=body.runs.back().y;
        const int thickness=infantry ? 0 : (floor-body.runs.front().y)/3;
        // Project each occupied pixel once on a pose miss. The lower edge
        // follows the tracks, but a soldier pivots around the lowest boot.
        struct Point { short u,v; };
        static thread_local std::vector<Point> points;
        points.clear();
        int right=-2048, bottom=-2048;
        x=y=2048;
        auto stamp=[&](const BuildingSilhouette& shape) {
            for (const auto& run:shape.runs) {
                for (int col=run.x;col<run.end;++col) {
                    if (points.size()>=65536) return false;
                    const int i=col-body.left;
                    const int foot=i>=0 && i<body.width ? body.bottoms[i] : floor-thickness/2;
                    const int ground=(std::max)(floor-thickness,foot);
                    const float rise=float((std::max)(0,ground-run.y))*(infantry ? 1.f : 0.84f);
                    const float height=rise/0.8660254f;
                    const int u=col+int(std::round(height*ray.x));
                    const int v=run.y+int(std::round(rise+height*ray.y));
                    points.push_back({short(u),short(v)});
                    x=(std::min)(x,u);
                    y=(std::min)(y,v);
                    right=(std::max)(right,u);
                    bottom=(std::max)(bottom,v);
                }
            }
            return true;
        };
        if (!stamp(body) || (turret && !stamp(*turret))) return false;
        x-=2;
        y-=2;
        width=right-x+4;
        height=bottom-y+4;
        if (width*height>65536) return false;
        mask.assign(width*height,0);
        for (auto p:points) {
            const int at=(p.v-y)*width+p.u-x;
            mask[at]=mask[at+1]=mask[at+width]=mask[at+width+1]=255;
        }
        Feather();
        return true;
    }

    bool Project(const BuildingSilhouette& body, int minutes, std::span<const BuildingPart> parts = {},
                 BuildingDepth depth = {})
    {
        // Project the actual opaque pixels. Never extend a base column
        // backwards or fill a gap between two unrelated pieces of art.
        constexpr float cos30 = 0.8660254f;
        const auto [dx,dy] = SunRay::At(minutes);
        constexpr int range = BuildingSilhouette::limit;
        std::array<int,2*range> ground;
        int left=body.left, right=left+body.width;
        for (const auto& part:parts) {
            left=(std::min)(left,part.x+part.shape->left);
            right=(std::max)(right,part.x+part.shape->left+part.shape->width);
        }
        if (left < -range || right>range) return false;
        // Sample the roof line while computing the footprint. Coverage alone
        // does not imply usable depth: a broad roof may decode as floor.
        int tall=0, flat=0;
        for (int u=left; u<right; ++u) {
            const int g=std::clamp(u,1-2*body.half,2*body.half-1);
            const int front=body.Front(g);
            const int middle=(front+body.Back(g))/2;
            const int c=u-body.left;
            const int foot=c>=0 && c<body.width ? body.bottoms[c] : middle;
            ground[u+range]=std::clamp(foot,middle,front);
            if (depth.pixels && c>=0 && c<body.width && foot-body.tops[c]>=30) {
                const int z=depth.Height(u,body.tops[c]);
                if (z>=0) {
                    ++tall;
                    if (z<3) ++flat;
                }
            }
        }
        const bool weakRoof=tall>=8 && 2*flat>=tall;
        std::array<int,255> sx, sy, drop;
        for (int z=0; z<=254; ++z) {
            sx[z]=int(std::round(z*dx));
            sy[z]=int(std::round(z*dy));
            drop[z]=int(std::round(z*cos30));
        }
        int bottom=-2048, last=-2048;
        x=y=2048;
        // Retain only the current pose's projected samples while sizing a
        // tightly cropped mask. A later frame never refers to this scratch.
        struct Sample { short u,v,z; };
        static thread_local std::vector<Sample> samples;
        samples.clear();
        auto stamp=[&](const BuildingSilhouette& shape,int ox,int oy) {
            for (const auto& run:shape.runs) {
                const int row=run.y+oy;
                for (int u=run.x+ox; u<run.end+ox; ++u) {
                    int z=depth.Height(u,row);
                    if (z<0 && depth.pixels && !weakRoof) {
                        // Use the same local surface across a one-pixel hole.
                        // Zero height is a valid sample, not a missing value.
                        int sum=0, count=0;
                        auto add=[&](int h) { if (h>=0) { sum+=h; ++count; } };
                        add(depth.Height(u-1,row));
                        add(depth.Height(u+1,row));
                        add(depth.Height(u,row-1));
                        add(depth.Height(u,row+1));
                        if (count) z=(sum+count/2)/count;
                    }
                    if (z<0 || weakRoof) {
                        // Reserve a third of apparent height for ground depth.
                        // Apply the same lower bound across an unreliable roof
                        // instead of extruding isolated holes to the front edge.
                        const int rise=ground[u+range]-row;
                        z=(std::max)(z,std::clamp(int(rise*(0.67f/cos30)),0,192));
                    }
                    const int base=row+drop[z];
                    if (z<3) continue; // Ignore floor quantization and flat concrete.
                    const int px=u+sx[z], py=base+sy[z];
                    if (samples.size()>=512*1024) return false;
                    samples.push_back({short(u),short(base),short(z)});
                    x=(std::min)(x,(std::min)(u,px));
                    last=(std::max)(last,(std::max)(u,px));
                    y=(std::min)(y,(std::min)(base,py));
                    bottom=(std::max)(bottom,(std::max)(base,py));
                }
            }
            return true;
        };
        if (!stamp(body,0,0)) return false;
        for (const auto& part:parts) if (!stamp(*part.shape,part.x,part.y)) return false;
        if (samples.empty()) return false;
        x-=2;
        y-=2;
        width=last-x+4;
        height=bottom-y+4;
        if (width<=0 || height<=0 || width*height>256*1024) return false;
        // Many pixels (especially the contour fallback) share a foot.
        // Keep only the tallest ray there and sweep each contact once.
        static thread_local std::vector<unsigned char> peaks;
        peaks.assign(width*height,0);
        for (const auto& p:samples) {
            auto& peak=peaks[(p.v-y)*width+p.u-x];
            if (p.z>peak) peak=static_cast<unsigned char>(p.z);
        }
        mask.assign(width*height,0);
        for (const auto& p:samples) {
            const int origin=(p.v-y)*width+p.u-x;
            const int peak=peaks[origin];
            if (!peak) continue;
            peaks[origin]=0;
            for (int z=peak; z>=0; z-=2) {
                const int at=origin+sy[z]*width+sx[z];
                mask[at]=mask[at+1]=mask[at+width]=mask[at+width+1]=255;
            }
        }
        Feather();
        // Exclude the visible silhouettes after the filter, including
        // opaque moving pieces. Otherwise the near side grows a stationary
        // dark fringe at the base of the building.
        auto cut=[&](const BuildingSilhouette& shape,int ox,int oy) {
            for (const auto& run:shape.runs) {
                const int row=run.y+oy-y;
                if (row<0 || row>=height) continue;
                const int first=(std::max)(x,run.x+ox);
                const int end=(std::min)(x+width,run.end+ox);
                if (end>first) std::fill_n(mask.data()+row*width+first-x,end-first,0);
            }
        };
        cut(body,0,0);
        for (const auto& part:parts) cut(*part.shape,part.x,part.y);
        return true;
    }
};
// Projected raw masks use the upper tint word. Original SHP and VXL
// shadows keep the low-word half-bright RGB565 mask.
inline thread_local unsigned dynamicShadowOpacity{};
inline unsigned short Shadow565(unsigned short pixel, unsigned tint, unsigned coverage = 255)
{
    if (!(tint >> 16)) return static_cast<unsigned short>((pixel>>1)&tint);
    const unsigned weight = 256-(((tint>>16)*coverage+127)/255);
    const auto channel = [&](unsigned mask) { return (((pixel&mask)*weight)>>8)&mask; };
    return static_cast<unsigned short>(channel(0xf800)|channel(0x07e0)|channel(31));
}
} // namespace YR::Display
