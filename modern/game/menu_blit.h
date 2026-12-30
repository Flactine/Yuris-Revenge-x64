// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display/frame_damage.h"
#include "display/game_display.h"
#include "display/gpu_surface_trace.h"
#include "dsurface.h"
#include "game/gpu_sprite_batch.h"

#include <bit>
#include <cstring>
#include <emmintrin.h>
#include <typeinfo>

namespace YR::Display {

// Independent packed RGB565 surfaces, copying complete rows from (0,0).
// Fold damage into the required copy, with no comparison pass or shadow.
// The caller publishes after releasing any outer locks, including on error.
inline FrameDamage Copy_Menu_Base(DSurface& target, const Surface& source, Rect dest, Rect src)
{
    bool overlap{};
    void *output{}, *input{};
    if (!XSurface::Prep_For_Blit(target, dest, source, src, overlap, output, input)) return FrameDamage::Full();
    auto* out = static_cast<std::uint16_t*>(output);
    const auto* in = static_cast<const std::uint16_t*>(input);
    FrameDamage damage{};
    RECT band{};
    auto bits = _mm_setzero_si128();
    unsigned nonzero = 0;
    for (int y = 0; y < dest.Height; ++y) {
        int left = dest.Width, right = 0, x = 0;
        // Both extremes changed: no comparison can narrow this row.
        nonzero |= in[0] | in[dest.Width - 1];
        if (nonzero && out[0] != in[0] && out[dest.Width - 1] != in[dest.Width - 1]) {
            std::memcpy(out, in, dest.Width * sizeof(*out));
            left = 0;
            right = x = dest.Width;
        }
        for (; x <= dest.Width - 16; x += 16) {
            const auto* from = reinterpret_cast<const __m128i*>(in + x);
            auto* to = reinterpret_cast<__m128i*>(out + x);
            const auto a = _mm_loadu_si128(from), b = _mm_loadu_si128(from + 1);
            bits = _mm_or_si128(bits, _mm_or_si128(a, b));
            const auto equal = _mm_packs_epi16(_mm_cmpeq_epi16(a, _mm_loadu_si128(to)),
                _mm_cmpeq_epi16(b, _mm_loadu_si128(to + 1)));
            const unsigned changed = unsigned(_mm_movemask_epi8(equal)) ^ 0xffffu;
            if (!changed) continue;
            _mm_storeu_si128(to, a);
            _mm_storeu_si128(to + 1, b);
            if (!right) left = x + std::countr_zero(changed);
            right = x + int(std::bit_width(changed));
        }
        for (; x < dest.Width; ++x) {
            const auto pixel = in[x];
            nonzero |= pixel;
            if (out[x] == pixel) continue;
            out[x] = pixel;
            if (!right) left = x;
            right = x + 1;
        }
        if (right) {
            if (band.bottom == y && band.left == left && band.right == right) {
                ++band.bottom;
            } else {
                if (band.right) damage = damage.With(FrameDamage::Region(band));
                band = {left, y, right, y + 1};
            }
        }
        out += dest.Width;
        in += dest.Width;
    }
    if (surfaceWork) surfaceWork->blit.Add(dest.Width, dest.Height);
    const Rect unchanged(0, 0, 0, 0);
    const bool released = target.Unlock_Region(&unchanged);
    if (!source.Unlock() || !released) return FrameDamage::Full();
    if (band.right) damage = damage.With(FrameDamage::Region(band));
    // Reuse only the loads made by the copy. The bulk path is taken only
    // after a nonzero input word. Keep sparse erasures local instead of
    // touching the entire GPU texture for less than half a frame.
    if (!nonzero && damage.edges && damage.edges != UINT64_MAX && dest.Height == target.Get_Height()
        && _mm_movemask_epi8(_mm_cmpeq_epi8(bits, _mm_setzero_si128())) == 0xffff
        && damage.Region_Pixels() * 2 >= std::uint64_t(dest.Width) * dest.Height)
        return FrameDamage::Black(dest.Width, dest.Height);
    return damage;
}

bool Try_Replace_Menu_Backdrop(Surface& target, const Surface& source, const Rect& area,
    FrameDamage* pauseDamage = nullptr);

// Only these one or two opaque copies write the visible surface between the
// outer locks. Nested Bit_Blit unlocks cannot report their individual damage.
// Keep the ordinary locks (including sprite replay) and any prior invalidation.
inline FrameDamage Copy_Menu_Frame(Surface& target, const Surface& source, bool frontEnd,
    const Rect& to, const Rect& from, const Rect* panelTo = nullptr, const Rect* panelFrom = nullptr)
{
    // The pause dialog publishes its entire alternate page on the first
    // paint. Only that opaque replacement can skip reading the old scene.
    // Partial controls and two-piece animations still need the other pixels.
    if (!frontEnd && !panelTo && !panelFrom && to == from) {
        auto damage = FrameDamage::Full();
        if (Try_Replace_Menu_Backdrop(target, source, to, &damage)) return damage;
    }
    auto* visible = frontEnd ? dynamic_cast<DSurface*>(&target) : nullptr;
    const bool bounded = visible && &target != &source && !target.Is_Locked()
        && !target.Is_Direct_Draw() && !source.Is_Direct_Draw()
        && target.Bytes_Per_Pixel() == 2 && source.Bytes_Per_Pixel() == 2;
    const bool whole = bounded && !panelTo && !panelFrom && !source.Is_Locked()
        && to == from && to == target.Get_Rect() && from == source.Get_Rect()
        && typeid(target) == typeid(DSurface) && typeid(source) == typeid(DSurface);
    const bool output = Lock_Frame_Copy(target, Point2D(0, 0)) != nullptr;
    const bool input = Lock_Frame_Copy(source, Point2D(0, 0)) != nullptr;
    const auto copy = [&](Rect dest, Rect src) {
        if (!target.Blit_From(dest, source, src, false, true) || !bounded || !output || !input
            || dest.Width != src.Width || dest.Height != src.Height) return FrameDamage::Full();
        // Match Prep_For_Blit: a clipped source can also shift the destination.
        const auto d = target.Get_Rect(), s = source.Get_Rect();
        if (!XSurface::Clip_Software_Copy(dest, d, d, src, s, s)) return FrameDamage::Full();
        return FrameDamage::Region({dest.X, dest.Y, dest.X + dest.Width, dest.Y + dest.Height});
    };
    auto damage = whole && output && input ? Copy_Menu_Base(*visible, source, to, from) : copy(to, from);
    if (panelTo && panelFrom) damage = damage.With(copy(*panelTo, *panelFrom));
    if (input && !source.Unlock()) damage = FrameDamage::Full();
    if (output && damage.edges != FrameDamage::Full().edges) {
        // The window can consume only one RECT from Unlock_Region. Publish
        // the pair atomically after the outer lock has actually retired.
        const Rect unchanged(0, 0, 0, 0);
        if (visible->Unlock_Region(&unchanged)) {
            if (visible->Uses_Window_Presentation()) Request_Menu_Present(damage);
            return damage;
        }
    } else if (output && target.Unlock()) {
        return damage;
    }
    if (visible && visible->Uses_Window_Presentation()) Request_Game_Present();
    return FrameDamage::Full();
}

} // namespace YR::Display
