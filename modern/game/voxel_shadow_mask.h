// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bsurface.h"
#include "voxdrsys.h"
#include <cstring>
#include <span>
#include <typeinfo>

extern Surface *EightBitSurface;

namespace YR::Display {

// The CPU fallback and DX11 replay use the same 8.8 steps and linear pixel pairs.
inline void Draw_Shadow_Mask(VoxelFuncArgumentStruct& state, Surface* mask, int left, int top,
    std::span<unsigned char, VOXEL_BITMAP_WIDTH * VOXEL_BITMAP_HEIGHT> output)
{
    const auto raster = [&](auto clear) {
        unsigned short rowX = state.TransformMatrix[0].I;
        unsigned short rowY = state.TransformMatrix[0].J;
        for (unsigned row = 0; row < state.YSize; ++row) {
            unsigned short x = rowX, y = rowY;
            int column = state.StartIndex;
            for (unsigned i = 0; i < state.XSize; ++i) {
                unsigned end;
                std::memcpy(&end, state.EndOffset + column * sizeof(end), sizeof(end));
                if (end != 0xffffffffu) {
                    const unsigned at = (x >> 8) | (y & 0xff00u);
                    const auto u = static_cast<unsigned short>(unsigned(left) + (x >> 8));
                    const auto v = static_cast<unsigned short>(unsigned(top) + (y >> 8));
                    output[at] = clear(u, v);
                    if (at + 1 < output.size()) output[at + 1] = clear(u + 1u, v);
                }
                x += state.TransformMatrix[1].I;
                y += state.TransformMatrix[1].J;
                column += state.StrideX;
            }
            rowX += state.TransformMatrix[2].I;
            rowY += state.TransformMatrix[2].J;
            state.StartIndex += state.StrideY;
        }
    };
    if (!mask) {
        raster([](unsigned, unsigned) { return true; });
        return;
    }

    const int width = mask->Get_Width(), height = mask->Get_Height();
    // Only the dedicated, tightly packed CPU contour is safe to read without
    // materializing pending DX11 draws. Subclasses retain their pixel semantics.
    if (mask == EightBitSurface && typeid(*mask) == typeid(BSurface) && width > 0 && height > 0) {
        const int bytes = mask->Bytes_Per_Pixel();
        if (bytes == 1 || bytes == 2) {
            const auto* pixels = static_cast<const unsigned char*>(mask->Lock());
            const size_t count = size_t(width) * height;
            if (pixels) {
                raster([&](unsigned x, unsigned y) {
                    const size_t index = size_t(y) * width + x;
                    if (index >= count) return true;
                    const auto* p = pixels + index * bytes;
                    return !p[0] && (bytes == 1 || !p[1]);
                });
            } else {
                raster([](unsigned, unsigned) { return true; });
            }
            // BSurface::Lock increments the lock count even with an empty buffer.
            mask->Unlock();
            return;
        }
    }
    raster([&](unsigned x, unsigned y) {
        return int(x) >= width || int(y) >= height || !mask->Get_Pixel(Point2D(x, y));
    });
}

} // namespace YR::Display
