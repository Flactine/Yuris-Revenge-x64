// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "building_depth.h"
#include "../simd/raster.h"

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

// The projected XY stays on the ground or bridge. Compare shadow depth
// against the caster height instead. Relative to a ground row, upright
// sprite Z gains one extra depth unit per three pixels (ZGRAD_90DEG).
// This is a read-only test, so higher surfaces still occlude the cast.
constexpr int Air_Shadow_Adjust(int groundPixels, int risePixels) noexcept
{
    const int rise = (std::max)(0, risePixels);
    return -4 - groundPixels - rise - (rise + 1) / 3;
}

struct SunRay {
    float x, y;
    static SunRay At(int minutes) noexcept
    {
        const float phase = (minutes-720)*(3.14159265f/720.f);
        const float cosine = std::cos(phase);
        // Mirror morning and evening around the camera meridian. Only
        // the receding ground axis is foreshortened by sin(30 degrees).
        return {-1.06f*std::sin(phase), 0.5f*cosine};
    }
    // Small mobile sprites need a longer cast to clear their own footprint.
    static SunRay Mobile(int minutes) noexcept
    {
        const auto ray = At(minutes);
        return {ray.x*1.75f,ray.y*1.75f};
    }
    static SunRay Vehicle(int minutes) noexcept
    {
        // Keep a visible cast on low hulls, but let the noon shadow contract
        // under the tracks. Scale both axes together after foreshortening.
        const auto ray=At(minutes);
        const float length=std::sqrt(ray.x*ray.x+4*ray.y*ray.y);
        const float scale=1.08f+0.40f/length;
        return {ray.x*scale,ray.y*scale};
    }
};

// Immutable atlas texels have only 17 x 17 possible quantized gradients.
// Store the index once per type, shared by both lighting buffers. No atlas
// pointers are retained across a scenario change.
struct FacadeNormals {
    std::vector<unsigned short> index;
    static int Index(BuildingDepth d, int u, int v, int z) noexcept
    {
        const auto diff=[&](int du,int dv) {
            const int h=d.Height(u+du,v+dv);
            return h<0 || std::abs(h-z)>8 ? 0 : std::clamp(h-z,-4,4);
        };
        return (8+diff(0,2)-diff(0,-2))*17+8+diff(2,0)-diff(-2,0);
    }
    void Prepare(BuildingDepth d)
    {
        if (!d.pixels || d.width<1 || d.height<1 || d.width>512 || d.height>512) {
            index.clear();
            return;
        }
        index.resize(d.width*d.height);
        for (int j=0;j<d.height;++j) for (int i=0;i<d.width;++i) {
            const int at=j*d.width+i, z=int(d.pixels[at])-1;
            index[at]=z<0 ? 0 : static_cast<unsigned short>(Index(d,d.x+i,d.y+j,z));
        }
    }
};

// Single-channel directional gain. Height is world Z, indexed by projected
// SHP pixels (u = X, v = Y/2 - cos(30)*Z). Neutral outside the measured art.
struct FacadeLight {
    int minutes=-1, x{}, y{}, width{}, height{};
    float opacity{};
    std::vector<unsigned char> gain;

    void Bake(BuildingDepth d, int clock, float strength=0.45f, const FacadeNormals* normals=nullptr)
    {
        minutes=-1;
        opacity=strength;
        if (!d.pixels || d.width<1 || d.height<1 || d.width>512 || d.height>512) {
            gain.clear();
            minutes=clock;
            return;
        }
        x=d.x; y=d.y; width=d.width; height=d.height;
        gain.resize(width*height);
        const auto ray=SunRay::At(clock);
        const float lx=-ray.x, ly=-2*ray.y;
        const float inv=1/std::sqrt(1+lx*lx+ly*ly);
        const float daylight=std::clamp((450.f-std::abs(clock-720))/120.f,0.f,1.f);
        const float power=(0.32f+0.68f*daylight)*std::clamp(strength/0.45f,0.f,1.25f);
        struct Step { int du, dv, dz; float weight; };
        Step steps[5]{};
        int step=0;
        for (const int dz:{3,7,14,26,44}) {
            steps[step++]={int(std::round(lx*dz)),-int(std::round((0.8660254f+ray.y)*dz)),
                dz,1.f/(4.f+0.22f*dz)};
        }
        float lighting[17*17];
        for (int k=0;k<17*17;++k) {
            const float a=0.25f*(k%17-8), b=0.25f*(k/17-8);
            const float nx=-0.5f*a, ny=-b, nz=(std::max)(0.f,0.5f+0.8660254f*b);
            lighting[k]=(std::max)(0.f,(nx*lx+ny*ly+nz)*inv /
                std::sqrt(nx*nx+ny*ny+nz*nz));
        }
        const auto* indices=normals && normals->index.size()==gain.size() ? normals->index.data() : nullptr;
        for (int j=0;j<height;++j) for (int i=0;i<width;++i) {
            const int at=j*width+i, u=x+i,v=y+j,z=int(d.pixels[at])-1;
            auto& out=gain[at];
            out=128;
            if (z<0) continue;
            const float direct=lighting[indices ? indices[at] : FacadeNormals::Index(d,u,v,z)];
            // A higher sample in front of the light ray can shade this roof
            // or wall. Use a bias for quantization and a soft penumbra.
            float block=0;
            for (const auto& s:steps) {
                const int h=d.Height(u+s.du,v+s.dv);
                block=(std::max)(block,(h-z-s.dz-1)*s.weight);
            }
            const float exposure=direct*(1-0.63f*(std::min)(block,1.f));
            // SHP art already has painted shadows. Keep some fill light
            // in recesses even with the opacity slider at its maximum.
            const float gainFactor=1+power*(0.52f*exposure-0.22f);
            out=static_cast<unsigned char>(std::round(128*gainFactor));
        }
        if (Simd::raster.shadow) Simd::raster.shadow(gain.data(),width,height,d.pixels);
        else Soften(d.pixels);
        minutes=clock;
    }

private:
    void Soften(const unsigned char* coverage)
    {
        // One streaming 3x3 tent per cached lighting change. Two rows
        // retain horizontal sums until the lower neighbour is ready.
        // Filtering the gain (never the SHP or height field) costs one
        // bounded pass instead of repeating five ray probes per tap.
        unsigned short rows[2][512];
        for (int j=0;j<=height;++j) {
            auto* older=rows[j&1];
            auto* last=rows[(j+1)&1];
            const auto* row=gain.data()+j*width;
            for (int i=0;i<width;++i) {
                const int sum=j==height ? 512 : (i ? row[i-1] : 128) +
                    2*row[i] + (i+1<width ? row[i+1] : 128);
                if (j && coverage[(j-1)*width+i]) {
                    const int top=j>1 ? older[i] : 512;
                    gain[(j-1)*width+i]=static_cast<unsigned char>((top+2*last[i]+sum+8)/16);
                }
                older[i]=static_cast<unsigned short>(sum);
            }
        }
    }
};

// Optional interleaved stream for the fixed-width sprite command. The second
// byte keeps YRD1's sentinel (0 = missing, 1 = true foundation height).
// Each entry lives with one building type and its immutable scenario atlas.
struct FacadeSamples {
    int minutes = -2, width{}, height{}, x{}, y{};
    float opacity{};
    std::vector<unsigned char> pairs;
    unsigned material{}; // 15-bit content hint, never an object or type ID.

    // Tall or wide landmarks can exceed the native relighting limit.
    // Cap the optional stream at 1 MiB per type, including extra borders.
    static constexpr bool Fits(int w, int h) noexcept
    {
        return w > 0 && h > 0 && w <= 2048 && h <= 2048 && w * h <= 512 * 1024;
    }

    bool Matches(const FacadeLight* map) const noexcept
    {
        return minutes == (map ? map->minutes : -1) && opacity == (map ? map->opacity : 0.f);
    }

    void Bake(BuildingDepth depth, const FacadeLight* map)
    {
        minutes = -2;
        pairs.clear();
        if (depth.pixels && Fits(depth.width, depth.height) &&
            (!map || (map->x == depth.x && map->y == depth.y && map->width == depth.width &&
            map->height == depth.height && map->gain.size() == size_t(depth.width * depth.height)))) {
            x = depth.x;
            y = depth.y;
            width = depth.width;
            height = depth.height;
            const int base = depth.FoundationOffset();
            pairs.resize(width * height * 2);
            unsigned hash = (2166136261u ^ unsigned(width)) * 16777619u ^ unsigned(height);
            for (int i = 0; i < width * height; ++i) {
                const int encoded = depth.pixels[i];
                hash = (hash ^ unsigned(encoded)) * 16777619u;
                pairs[i * 2] = map ? map->gain[i] : 128;
                pairs[i * 2 + 1] = encoded ? static_cast<unsigned char>((std::max)(1, encoded - base)) : 0;
            }
            material = 1u + hash % 32767u;
        }
        opacity = map ? map->opacity : 0.f;
        minutes = map ? map->minutes : -1;
    }
};

struct BuildingProjection {
    int x{}, y{}, width{}, height{};
    std::vector<unsigned char> mask;

    void Feather()
    {
        if (Simd::raster.shadow && width>0 && width<=2048 && height>0) {
            Simd::raster.shadow(mask.data(),width,height,nullptr);
            return;
        }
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

    // During projection each nonzero byte holds 1 + caster separation.
    // A lower blocker wins at a shared contact. Mix the sharp tent with a
    // wider, foreshortened penumbra only on a pose miss. The sliding sums
    // use two 16-bit lanes (coverage count and total separation).
    static constexpr int Pad=5;
    static void Stamp(unsigned char& sample, int separation) noexcept
    {
        const int distance=1+(std::min)(254,separation);
        if (!sample || distance<sample) sample=static_cast<unsigned char>(distance);
    }

    void Penumbra()
    {
        static thread_local std::vector<unsigned> sums;
        sums.resize(mask.size());
        for (int j=0; j<height; ++j) {
            const auto* p=mask.data()+j*width;
            const auto pair=[&](int i) { return p[i] ? 65536u+p[i]-1 : 0u; };
            unsigned sum=0;
            for (int i=0; i<width; ++i) {
                if (i+4<width) sum+=pair(i+4);
                if (i>=5) sum-=pair(i-5);
                sums[j*width+i]=sum;
            }
        }
        for (auto& a:mask) if (a) a=255;
        Feather();
        for (int i=0; i<width; ++i) {
            unsigned sum=0;
            for (int j=0; j<height; ++j) {
                const int at=j*width+i;
                if (j+2<height) sum+=sums[at+2*width];
                if (j>=3) sum-=sums[at-3*width];
                const unsigned count=sum>>16;
                if (!count) continue;
                const unsigned mix=(std::min)(256u,((sum&65535u)*4)/count);
                const unsigned wide=(count*255+22)/45;
                mask[at]=static_cast<unsigned char>((mask[at]*(256-mix)+wide*mix+128)>>8);
            }
        }
    }

    bool ProjectMobile(const BuildingSilhouette& body, const BuildingSilhouette* turret,
                       int minutes, bool infantry, bool terrain = false, int elevation = 0)
    {
        if (body.runs.empty()) return false;
        const auto ray=terrain ? SunRay::At(minutes) : SunRay::Mobile(minutes);
        const int floor=body.runs.back().y;
        const int thickness=infantry || terrain ? 0 : (floor-body.runs.front().y)/3;
        // The crown has depth even when sunlight is parallel to the screen.
        // Bound its half-depth in screen pixels at the 30 degree camera pitch.
        const int crown=terrain ? (std::min)(6,body.width/9) : 0;
        // The outer columns of a crown have less depth than the
        // centre. A constant extrusion here produced flat-ended slabs.
        std::array<int,BuildingSilhouette::limit> radiusAt{};
        if (crown) for (int i=0;i<body.width;++i) {
            const float t=(2.f*i+1)/body.width-1;
            radiusAt[i]=int(std::round(crown*std::sqrt(1-t*t)));
        }
        // Project each occupied pixel once on a pose miss. The lower edge
        // follows the tracks, but a soldier pivots around the lowest boot.
        struct Point { short u,v,radius,z; };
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
                    const float rise=float((std::max)(0,ground-run.y))*(infantry || terrain ? 1.f : 0.84f);
                    const float height=rise/0.8660254f;
                    const int u=col+int(std::round(height*ray.x));
                    const int v=run.y+int(std::round(rise+height*ray.y));
                    const int radius=terrain && i>=0 && i<body.width ? (std::min)(radiusAt[i],int(rise)/5) : 0;
                    points.push_back({short(u),short(v),short(radius),short(height+std::clamp(elevation,0,64))});
                    x=(std::min)(x,u);
                    y=(std::min)(y,v-radius);
                    right=(std::max)(right,u);
                    bottom=(std::max)(bottom,v+radius);
                }
            }
            return true;
        };
        if (!stamp(body) || (turret && !stamp(*turret))) return false;
        x-=Pad;
        y-=Pad;
        width=right-x+Pad+2;
        height=bottom-y+Pad+2;
        if (width*height>65536) return false;
        mask.assign(width*height,0);
        for (auto p:points) {
            // Only on a pose miss, at most 14 rows including the 2px footprint.
            int at=(p.v-p.radius-y)*width+p.u-x;
            for (int n=2+2*p.radius;n;--n,at+=width) {
                Stamp(mask[at],p.z);
                Stamp(mask[at+1],p.z);
            }
        }
        Penumbra();
        return true;
    }

    // Shape_Number already runs backwards when selling. Use the displayed
    // frame, not a timer or the mission, so pauses and reverse playback agree.
    bool ProjectBuildup(const BuildingSilhouette& body, int minutes, BuildingDepth depth, int frame, int count)
    {
        if (count<=0 || unsigned(frame)>=unsigned(count)) return false;
        const int weight=count==1 ? 256 : (frame*256)/(count-1);
        return Project(body,minutes,{},depth,weight);
    }

    bool Project(const BuildingSilhouette& body, int minutes, std::span<const BuildingPart> parts = {},
                 BuildingDepth depth = {}, int depthWeight = 256)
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
        const int foundation=depth.FoundationOffset();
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
                    if (z<foundation+3) ++flat;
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
                    if (z>=0) z=(std::max)(0,z-foundation);
                    if (z<0 || weakRoof || depthWeight<256) {
                        // Reserve a third of apparent height for ground depth.
                        // Apply the same lower bound across an unreliable roof
                        // instead of extruding isolated holes to the front edge.
                        const int rise=ground[u+range]-row;
                        const int contour=std::clamp(int(rise*(0.67f/cos30)),0,192);
                        // Only the current MK silhouette casts. Align each
                        // visible pixel with its completed height gradually,
                        // without a second shadow mask or a second blur.
                        if (z<0) z=contour;
                        else {
                            if (weakRoof) z=(std::max)(z,contour);
                            z=(contour*(256-depthWeight)+z*depthWeight+128)>>8;
                        }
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
        x-=Pad;
        y-=Pad;
        width=last-x+Pad+2;
        height=bottom-y+Pad+2;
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
                Stamp(mask[at],z);
                Stamp(mask[at+1],z);
                Stamp(mask[at+width],z);
                Stamp(mask[at+width+1],z);
            }
        }
        Penumbra();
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
// Projected masks encode opacity in tint bits 16..24 and the VXL tent
// radius in bits 25..26. Original SHP and VXL
// shadows keep the low-word half-bright RGB565 mask.
inline thread_local unsigned dynamicShadowOpacity{};
inline unsigned short Shadow565(unsigned short pixel, unsigned tint, unsigned coverage = 255)
{
    if (!(tint >> 16)) return static_cast<unsigned short>((pixel>>1)&tint);
    const unsigned weight = 256-((((tint>>16)&511u)*coverage+127)/255);
    const auto channel = [&](unsigned mask) { return (((pixel&mask)*weight)>>8)&mask; };
    return static_cast<unsigned short>(channel(0xf800)|channel(0x07e0)|channel(31));
}
// Reuse the original receiver, never darken a previously rounded RGB565
// result a second time. A different current pixel starts a new receiver.
inline unsigned short MergeSun565(unsigned short pixel, unsigned tint, unsigned coverage, unsigned* state)
{
    if (!state) return Shadow565(pixel,tint,coverage);
    unsigned alpha=(((tint>>16)&511u)*coverage+127)/255;
    if (!alpha) return pixel;
    const unsigned previous=*state>>16;
    if (previous && Shadow565(static_cast<unsigned short>(*state),previous<<16)==pixel) {
        if (previous>=alpha) return pixel;
        pixel=static_cast<unsigned short>(*state);
    }
    *state=pixel|(alpha<<16);
    return Shadow565(pixel,alpha<<16);
}
} // namespace YR::Display
