// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

#include "always.h"
#include "blit.h"
#include "bsurface.h"
#include "simd/planes.h"

namespace {

class PitchedSurface : public BSurface {
public:
    PitchedSurface(int width, int height, int bpp, int pitch, void* pixels)
        : BSurface(width, height, bpp, pixels), pitch(pitch) {}

    int Stride() const override { return pitch; }

private:
    int pitch;
};

struct CopyCase {
    const char* name;
    Rect destClip;
    Rect destRect;
    Rect sourceClip;
    Rect sourceRect;
    bool shared;
};

constexpr int width = 6;
constexpr int height = 5;
const Rect whole(0, 0, width, height);

bool CheckCopy(const CopyCase& test, int bpp, int pitch, bool transparent)
{
    std::array<unsigned char, 96> destPixels;
    std::array<unsigned char, 96> sourcePixels;
    destPixels.fill(0x7E);
    sourcePixels.fill(0xA5);
    const int first = pitch < 0 ? 1 - (height - 1) * pitch : 1;
    const auto offset = [&](Point2D p) { return first + p.Y * pitch + p.X * bpp; };
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int at = offset(Point2D(x, y));
            for (int byte = 0; byte < bpp; ++byte) {
                const bool clear = (x + y) % 4 == 1;
                destPixels[at + byte] = clear ? 0 : static_cast<unsigned char>(at + byte + 1);
                sourcePixels[at + byte] = clear ? 0 : static_cast<unsigned char>(at + byte + 100);
            }
        }
    }
    const auto initialDest = destPixels;
    const auto initialSource = sourcePixels;
    const auto& from = test.shared ? initialDest : initialSource;
    auto expected = initialDest;
    bool expectedSuccess = false;
    for (int y = 0; y < (std::min)(test.destRect.Height, test.sourceRect.Height); ++y) {
        for (int x = 0; x < (std::min)(test.destRect.Width, test.sourceRect.Width); ++x) {
            const auto src = test.sourceClip.Top_Left() + test.sourceRect.Top_Left() + Point2D(x, y);
            const auto dst = test.destClip.Top_Left() + test.destRect.Top_Left() + Point2D(x, y);
            if (!whole.Is_Point_Within(src) || !whole.Is_Point_Within(dst)
                || !test.sourceClip.Is_Point_Within(src) || !test.destClip.Is_Point_Within(dst)) {
                continue;
            }
            expectedSuccess = true;
            const auto* color = from.data() + offset(src);
            if (!transparent || (bpp == 1 ? color[0] != 0 : color[0] != 0 || color[1] != 0)) {
                std::copy_n(color, bpp, expected.data() + offset(dst));
            }
        }
    }

    PitchedSurface dest(width, height, bpp, pitch, destPixels.data() + first);
    PitchedSurface source(width, height, bpp, pitch, sourcePixels.data() + first);
    const bool copied = dest.Blit_From(test.destClip, test.destRect, test.shared ? dest : source,
        test.sourceClip, test.sourceRect, transparent);
    if (copied != expectedSuccess || destPixels != expected || sourcePixels != initialSource
        || dest.Is_Locked() || source.Is_Locked()) {
        std::fprintf(stderr, "%s failed (%d bytes per pixel, pitch %d, %s)\n", test.name,
            bpp, pitch, transparent ? "transparent" : "opaque");
        return false;
    }
    return true;
}

bool CheckWideCopy(int bpp, bool negative, bool shared, int shift)
{
    constexpr int w = 139, h = 4;
    const int bytes = w * bpp + 5;
    const int pitch = negative ? -bytes : bytes;
    const int start = 1 + (negative ? bytes * (h - 1) : 0);
    std::array<unsigned char, (2 * w + 5) * h + 2> a{}, b{};
    for (std::size_t i = 0; i < a.size(); ++i) {
        a[i] = static_cast<unsigned char>(i % 7 < 3 ? 0 : i * 19);
        b[i] = static_cast<unsigned char>(i % 9 < 4 ? 0 : i * 71);
    }
    auto expected = a;
    const auto& source = shared ? a : b;
    const int first = shift < 0 ? -shift : 0;
    const int count = w - (shift < 0 ? -shift : shift);
    for (int y = 0; y < h; ++y) {
        for (int x = first; x < first + count; ++x) {
            const int i = start + y * pitch + x * bpp;
            if (source[i] || (bpp == 2 && source[i + 1]))
                std::memcpy(expected.data() + i + shift * bpp, source.data() + i, bpp);
        }
    }
    PitchedSurface dst(w,h,bpp,pitch,a.data() + start), src(w,h,bpp,pitch,b.data() + start);
    return dst.Blit_From(Rect(first + shift,0,count,h), shared ? dst : src, Rect(first,0,count,h), true)
        && a == expected && !dst.Is_Locked() && !src.Is_Locked();
}

bool CheckIndexedRows()
{
    std::array<unsigned char, 8> input{1, 2, 90, 91, 3, 4, 92, 93};
    std::array<unsigned short, 4> output{};
    std::array<unsigned short, 256> palette{};
    for (unsigned i = 0; i < palette.size(); ++i) {
        palette[i] = static_cast<unsigned short>(0x1000 + i);
    }
    BSurface dest(2, 2, 2, output.data());
    BSurface source(4, 2, 1, input.data());
    const bool copied = Bit_Blit(dest, dest.Get_Rect(), source, Rect(0, 0, 2, 2),
        BlitPlainXlat<unsigned short>(palette.data()));
    if (!copied || output != std::array<unsigned short, 4>{0x1001, 0x1002, 0x1003, 0x1004}) {
        std::fprintf(stderr, "Indexed conversion with equal byte pitches read source row padding\n");
        return false;
    }
    return true;
}

} // namespace

int main()
{
    YR::Simd::Initialize("Auto");
    for (int bpp : {1, 2}) {
        for (bool negative : {false, true}) {
            for (bool shared : {false, true}) {
                for (int shift : {-67, -3, 0, 1, 71}) {
                    if (!CheckWideCopy(bpp, negative, shared, shift)) {
                        std::fprintf(stderr, "wide transparent copy bpp=%d negative=%d shared=%d shift=%d\n",
                            bpp, negative, shared, shift);
                        return 1;
                    }
                }
            }
        }
    }
    const CopyCase cases[] = {
        {"right overlap", {1, 0, 5, 5}, {0, 1, 5, 3}, whole, {0, 1, 5, 3}, true},
        {"left overlap", whole, {0, 1, 5, 3}, {1, 0, 5, 5}, {0, 1, 5, 3}, true},
        {"down overlap", {0, 1, 6, 4}, {0, 0, 6, 4}, whole, {0, 0, 6, 4}, true},
        {"up overlap", whole, {0, 0, 6, 4}, {0, 1, 6, 4}, {0, 0, 6, 4}, true},
        {"diagonal overlap", whole, {1, 1, 5, 4}, whole, {0, 0, 5, 4}, true},
        {"same region", whole, {1, 1, 3, 2}, whole, {1, 1, 3, 2}, true},
        {"different window offsets", {2, 1, 4, 3}, {-1, 1, 4, 3}, {1, 1, 4, 3}, {1, 0, 4, 3}, false},
        {"source partly outside surface", whole, {0, 0, 6, 5}, {-2, -1, 8, 5}, {0, 0, 6, 5}, false},
        {"destination partly outside surface", {3, 2, 7, 5}, {0, -1, 6, 5}, whole, {0, 0, 6, 5}, false},
        {"different rectangle sizes", whole, {2, 1, 2, 3}, whole, {0, 0, 5, 4}, false},
        {"last pixel", whole, {5, 4, 1, 1}, whole, {2, 1, 1, 1}, false},
        {"touching clip edge", {1, 1, 5, 4}, {-2, 0, 2, 2}, whole, {0, 0, 2, 2}, false},
        {"empty rectangle", whole, {0, 0, 0, 1}, whole, {0, 0, 2, 2}, false},
        {"empty window", whole, {0, 0, 2, 2}, {1, 1, 0, 4}, {0, 0, 2, 2}, false},
    };
    for (const auto& test : cases) {
        for (int bpp : {1, 2}) {
            for (int pitch : {width * bpp, width * bpp + 3, -(width * bpp + 3)}) {
                for (bool transparent : {false, true}) {
                    if (!CheckCopy(test, bpp, pitch, transparent)) return 1;
                }
            }
        }
    }
    return CheckIndexedRows() ? 0 : 1;
}
