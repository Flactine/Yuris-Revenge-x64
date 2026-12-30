// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../vehicle_shape.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>

namespace GameExtensions::Heading::GhostPose {
constexpr bool UseChargeArt(bool observations,bool original,bool water) noexcept {
    return observations && original && !water;
}
constexpr bool UseUnloadArt(bool alternate,bool deployed,bool unloading) noexcept {
    return !alternate && deployed && unloading;
}
constexpr bool UseNoSpawnArt(bool alternate,bool original,bool enabled,bool manager) noexcept {
    return !alternate && original && enabled && manager;
}
constexpr int Frame(int start, int stride, int direction) noexcept
{
    if (start < 0 || stride < 0 || direction < 0) return -1;
    const auto value=std::int64_t(start)+std::int64_t(stride)*direction;
    return value<=(std::numeric_limits<int>::max)() ? int(value) : -1;
}
constexpr int StandingFrame(int direction,int standStart,int standCount,int walkStart,int walkCount) noexcept
{
    return standCount>0 ? Frame(standStart,standCount,direction) : Frame(walkStart,walkCount,direction);
}
constexpr int TurretFrame(int direction32,int walkCount,int facings) noexcept
{
    if (direction32<0 || direction32>=32) return -1;
    return Frame((direction32+4)%32,facings,walkCount);
}
// Use the same quarter-turn compression as the native invisible projectile pose.
constexpr int BarrelPitch256(int dir) noexcept
{
    return dir>64 && dir<=128 ? (dir-64)/3+64 : (64-dir)/3+64;
}
constexpr bool BarrelAhead(int quadrant) noexcept { return quadrant>0 && quadrant<3; }

struct ModelIdentity {
    const void* voxel{};
    const void* motion{};
    bool operator==(const ModelIdentity&) const = default;
};
struct CacheKey {
    int id{},type{},angle{},ramp{},owner{},pitch{},mode{},flhX{},flhZ{};
    const void* art{};
    const void* image{};
    const void* palette{};
    const void* translation{};
    ModelIdentity body{},top{},barrel{},auxiliary{};
    bool invisible{},flatDisguise{},swimming{},articulated{};
    bool operator==(const CacheKey&) const = default;
};
constexpr std::uint32_t CoveredPixel(std::uint16_t color) noexcept { return 0x10000u|color; }
// Each decoded SHP layer is visited once per rebuild, never per paint;
// consuming both backgrounds separates transparency from black and white.
inline void MergeShape(int w,int h,std::uint16_t* pixels,std::uint16_t* coverage,std::uint32_t* layers) noexcept
{
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
        const int i=y*w+x;
        if (pixels[i]==coverage[i]) layers[(128+y-h/2)*256+128+x-w/2]=CoveredPixel(pixels[i]);
        pixels[i]=0;
        coverage[i]=0xffff;
    }
}

template<class Flag, std::size_t N> class MaterialScope {
    Flag& lighting;
    Flag& depth;
    unsigned char (&normals)[N];
    Flag oldLighting,oldDepth;
    std::array<unsigned char,N> oldNormals;
public:
    MaterialScope(Flag& light,Flag& z,unsigned char (&table)[N]) noexcept
        : lighting(light),depth(z),normals(table),oldLighting(light),oldDepth(z)
    {
        // Copy the fixed normal table once per sprite rebuild, not per paint;
        // each model overwrites it and subsequent world draws may reuse it.
        std::copy_n(normals,N,oldNormals.begin());
        lighting=true; depth=true;
    }
    ~MaterialScope() noexcept
    {
        std::copy_n(oldNormals.begin(),N,normals);
        lighting=oldLighting; depth=oldDepth;
    }
    MaterialScope(const MaterialScope&)=delete;
    MaterialScope& operator=(const MaterialScope&)=delete;
};
}
