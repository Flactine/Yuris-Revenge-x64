// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

namespace YR::Display {
// A non-owning, draw-scoped companion to indexed Bit_Blit. The queue takes
// an owned, clipped copy before the next model can reuse the cache entry.
struct SpriteRGB {
    const unsigned char* indices;
    const unsigned* pixels;
    int width, height;
    unsigned neutral, level, words;
    const SpriteRGB* prior;
    inline static thread_local const SpriteRGB* current{};

    SpriteRGB(const unsigned char* src, const unsigned* rgb, int w, int h,
              unsigned index, unsigned value, bool emission=false)
        : indices(src),pixels(rgb),width(w),height(h),neutral(index),level(value),words(emission ? 2u : 1u),prior(current)
    {
        current=this;
    }
    ~SpriteRGB() { current=prior; }
    SpriteRGB(const SpriteRGB&)=delete;

    const unsigned* Match(const unsigned char* start,int stride,int w,int h) const
    {
        if (!pixels || !neutral || !level || stride!=width || w<1 || h<1 ||
            w>width || h>height || width>256 || height>256) return nullptr;
        const auto i=reinterpret_cast<std::uintptr_t>(start)-reinterpret_cast<std::uintptr_t>(indices);
        if (i>=std::size_t(width)*height || i%width+w>unsigned(width) ||
            i/width+h>unsigned(height)) return nullptr;
        return pixels+i*words;
    }
};
}
