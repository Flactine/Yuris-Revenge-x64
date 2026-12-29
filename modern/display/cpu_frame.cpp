// SPDX-License-Identifier: GPL-3.0-or-later
#include "cpu_presenter.h"

#include <algorithm>
#include <cstring>
#include <emmintrin.h>

namespace YR::Display {
namespace {
using Pixel = std::uint32_t;
using Frame = WindowPresentation::FrameView;
constexpr Pixel Black = 0xff000000;

constexpr Pixel Expand(std::uint16_t color)
{
    return BGRA8::Pack(RGB8::Display565(color)).word;
}

void Expand8(Pixel* dst, __m128i v)
{
    auto b = _mm_and_si128(_mm_slli_epi16(v, 3), _mm_set1_epi16(0xf8));
    auto g = _mm_and_si128(_mm_slli_epi16(v, 5), _mm_set1_epi16(short(0xfc00)));
    auto r = _mm_and_si128(_mm_srli_epi16(v, 8), _mm_set1_epi16(0xf8));
    b = _mm_or_si128(b, _mm_srli_epi16(b, 5));
    g = _mm_or_si128(g, _mm_and_si128(_mm_srli_epi16(g, 6), _mm_set1_epi16(0x300)));
    r = _mm_or_si128(r, _mm_srli_epi16(r, 5));
    const auto bg = _mm_or_si128(b, g);
    const auto ra = _mm_or_si128(r, _mm_set1_epi16(short(0xff00)));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpacklo_epi16(bg, ra));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 4), _mm_unpackhi_epi16(bg, ra));
}

// SSE2 is available on every x64 CPU. Unaligned loads and the scalar tail
// cover odd pitches and single-pixel damage without reading into the next row.
void ExpandRow(Pixel* dst, const std::uint16_t* src, int count)
{
    for (; count >= 8; count -= 8, dst += 8, src += 8) {
        const auto v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src));
        Expand8(dst, v);
    }
    for (int i = 0; i < count; ++i) dst[i] = Expand(src[i]);
}

// Four horizontal RGB565 pixel pairs per vector. The last column can be a
// single clamped sample, so only use this path with both neighbours in bounds.
__m128i Filter4(const std::uint16_t* top, const std::uint16_t* bottom,
    int x0, int x1, int x2, int x3, __m128i wx, __m128i wy)
{
    const auto average = [](__m128i v, __m128i w) {
        return _mm_srli_epi32(_mm_add_epi32(_mm_madd_epi16(v, w), _mm_set1_epi32(128)), 8);
    };
    struct Channels { __m128i r, g, b; };
    const auto horizontal = [&](const std::uint16_t* row) {
        auto pair = [&](int x) {
            int bits;
            std::memcpy(&bits, row + x, sizeof(bits));
            return bits;
        };
        const auto v = _mm_set_epi32(pair(x3), pair(x2), pair(x1), pair(x0));
        auto r = _mm_and_si128(_mm_srli_epi16(v, 8), _mm_set1_epi16(248));
        auto g = _mm_and_si128(_mm_srli_epi16(v, 3), _mm_set1_epi16(252));
        auto b = _mm_and_si128(_mm_slli_epi16(v, 3), _mm_set1_epi16(248));
        return Channels{average(_mm_or_si128(r, _mm_srli_epi16(r, 5)), wx),
            average(_mm_or_si128(g, _mm_srli_epi16(g, 6)), wx),
            average(_mm_or_si128(b, _mm_srli_epi16(b, 5)), wx)};
    };
    const auto vertical = [&](const __m128i a, const __m128i b) {
        const auto halves = _mm_packs_epi32(a, b);
        return average(_mm_unpacklo_epi16(halves, _mm_srli_si128(halves, 8)), wy);
    };
    const auto a = horizontal(top), b = horizontal(bottom);
    const auto rg = _mm_or_si128(_mm_slli_epi32(vertical(a.r, b.r), 16), _mm_slli_epi32(vertical(a.g, b.g), 8));
    return _mm_or_si128(_mm_or_si128(rg, vertical(a.b, b.b)), _mm_set1_epi32(int(Black)));
}

Pixel Blend(Pixel a, Pixel b, unsigned weight)
{
    // Fixed-point interpolation, 0..256. Keep red and blue in separate lanes.
    const unsigned inverse = 256 - weight;
    constexpr unsigned rb = 0xff00ff, g = 0xff00;
    return Black | ((((a & rb) * inverse + (b & rb) * weight + 0x800080) >> 8) & rb)
        | ((((a & g) * inverse + (b & g) * weight + 0x8000) >> 8) & g);
}

int Sample(int p, int source, int extent)
{
    return int((2LL * p + 1) * source / (2LL * extent));
}

const std::uint16_t* Row(const Frame& frame, int y)
{
    return frame.pixels + std::size_t(y) * (frame.pitch / 2);
}

// Same pixel centers and crop limits as dx11_frame_program.inc. Map each
// column/row once for a scaled world, never divide per battlefield pixel.
int WorldSample(int p, int start, int length, int image, int source, int outside, bool smooth, unsigned& weight)
{
    weight = 0;
    const int lo = (std::max)(start, outside / 2);
    const int hi = (std::min)(start + length, source - outside + outside / 2);
    const int at = start + Sample(p, length, image);
    if (at < lo || at >= hi) return -1;
    if (!smooth) return at;
    const auto sub = std::clamp((2LL * p + 1) * length * 128 / image - 128 + start * 256LL,
        lo * 256LL, (hi - 1) * 256LL);
    weight = unsigned(sub & 255);
    return int(sub >> 8);
}
} // namespace

RECT CpuFrame::Clip(RECT r) const noexcept
{
    // Inverse of Sample(), including non-integer scaling and letterboxing.
    const auto edge = [](int p, int extent, int size) {
        return LONG((2LL * std::clamp(p, 0, size) * extent + size - 1) / (2LL * size));
    };
    const int w = viewport.right - viewport.left, h = viewport.bottom - viewport.top;
    return {viewport.left + edge(r.left, w, logical.cx), viewport.top + edge(r.top, h, logical.cy),
        viewport.left + edge(r.right, w, logical.cx), viewport.top + edge(r.bottom, h, logical.cy)};
}

HRESULT CpuFrame::Compose(const Frame& frame, SIZE size, const BattlePresentation& layout,
    const BattleHudView& hud, FrameDamage damage, bool allowUpscale)
{
    const auto valid = [](LONG n) { return n > 0 && n <= 16384; };
    if (!valid(size.cx) || !valid(size.cy) || !frame.pixels || !valid(frame.width) || !valid(frame.height)
        || (frame.pitch & 1) || frame.pitch < std::size_t(frame.width) * 2 ||
        frame.pitch > SIZE_MAX / frame.height) return E_INVALIDARG;
    const bool battle = layout.Matches(frame.width, frame.height);
    const SIZE next = battle ? layout.logical : SIZE{frame.width, frame.height};
    if (!valid(next.cx) || !valid(next.cy)) return E_INVALIDARG;
    const auto fit = WindowPresentation::Fit_Viewport(size, next, battle || allowUpscale);
    const bool resized = !pixels || size.cx != client.cx || size.cy != client.cy;
    if (resized) {
        std::unique_ptr<Column[]> x(new (std::nothrow) Column[size.cx]);
        std::unique_ptr<Pixel[]> output(new (std::nothrow) Pixel[std::size_t(size.cx) * size.cy]);
        if (!x || !output) return E_OUTOFMEMORY;
        pixels = std::move(output);
        columns = std::move(x);
        client = size;
    }
    const bool unscaled = !battle || (frame.width == next.cx && frame.height == next.cy &&
        EqualRect(&layout.logicalWorld, &layout.sourceWorld) && !layout.shift && !layout.shake.x && !layout.shake.y &&
        !layout.outside.cx && !layout.outside.cy && IsRectEmpty(&layout.crop) && IsRectEmpty(&layout.image));
    const bool native = unscaled && size.cx == next.cx && size.cy == next.cy;
    const bool reuse = !resized && retainedNative && native;
    retainedNative = native;
    logical = next;
    viewport = fit;
    const RECT bounds{0, 0, size.cx, size.cy};
    dirty = bounds;
    if (reuse && damage.edges != UINT64_MAX) {
        const RECT changed = damage.Area();
        IntersectRect(&dirty, &bounds, &changed);
        // Restore last paint's overlays from the underlying primary first.
        // The new HUD/cursor rectangles join the upload after composition.
        UnionRect(&dirty, &dirty, &overlayBounds);
    }
    overlayBounds = {};
    if (native) {
        for (int y = dirty.top; y < dirty.bottom; ++y) {
            const auto* src = Row(frame, y);
            auto* dst = pixels.get() + y * size.cx;
            ExpandRow(dst + dirty.left, src + dirty.left, dirty.right - dirty.left);
        }
    } else {
        // Repaint black bars only outside the part filled by the source.
        if (fit.top || fit.left || fit.right != size.cx || fit.bottom != size.cy) {
            std::fill_n(pixels.get(), size.cx * fit.top, Black);
            std::fill_n(pixels.get() + size.cx * fit.bottom, size.cx * (size.cy - fit.bottom), Black);
        }
        Draw_World(frame, battle ? layout : BattlePresentation{});
    }
    if (hud.mask && hud.layers && hud.logical.cx == logical.cx && hud.logical.cy == logical.cy)
        Draw_Hud(hud);
    return S_OK;
}

void CpuFrame::Draw_World(const Frame& frame, const BattlePresentation& b)
{
    const auto& world = b.logicalWorld;
    const int w = world.right - world.left, h = world.bottom - world.top;
    const int sw = b.sourceWorld.right - b.sourceWorld.left, sh = b.sourceWorld.bottom - b.sourceWorld.top;
    const bool active = w > 0 && h > 0 && sw > 0 && sh > 0 &&
        world.left >= 0 && world.top >= 0 && world.right <= logical.cx && world.bottom <= logical.cy &&
        b.sourceWorld.left >= 0 && b.sourceWorld.top >= 0 &&
        b.sourceWorld.right <= frame.width && b.sourceWorld.bottom <= frame.height;
    const auto bounded = [](RECT r, int width, int height) {
        return r.left >= 0 && r.top >= 0 && r.right > r.left && r.bottom > r.top &&
            r.right <= width && r.bottom <= height ? r : RECT{0,0,width,height};
    };
    const auto image = bounded(b.image, w, h);
    const auto crop = bounded(b.crop, sw, sh);
    const int iw = image.right - image.left, ih = image.bottom - image.top;
    const int cw = crop.right - crop.left, ch = crop.bottom - crop.top;
    const bool smooth = b.smoothDownscale && cw * 2 >= iw * 3;
    const int shift = active && b.shift <= b.panelWidth && b.panelWidth < UINT(w) ? int(b.shift) : 0;
    const int vw = viewport.right - viewport.left, vh = viewport.bottom - viewport.top;
    const auto area = active ? Clip(world) : RECT{viewport.left,0,viewport.left,0};
    const auto right = active ? Clip({world.left, world.top, world.right - shift, world.bottom}).right : area.right;
    int first = right, end = right;
    for (int x = viewport.left; x < viewport.right; ++x) {
        auto& col = columns[x];
        const int lx = Sample(x - viewport.left, logical.cx, vw);
        col = {lx, -1, 0};
        if (x < area.left || x >= right) continue;
        const int u = lx - world.left + shift - image.left;
        if (unsigned(u) >= unsigned(iw) || unsigned(u - b.shake.x) >= unsigned(iw)) continue;
        col.source = WorldSample(u - b.shake.x, crop.left, cw, iw, sw,
            std::clamp<int>(b.outside.cx, 0, sw), smooth, col.weight);
        if (col.source >= 0) {
            first = (std::min)(first, x);
            end = x + 1;
        }
    }
    // Sampling is monotone. Valid world pixels form one interval; clipping
    // black borders, the drawer and the sidebar once avoids per-pixel tests.
    for (int y = viewport.top; y < viewport.bottom; ++y) {
        auto* dst = pixels.get() + y * client.cx;
        std::fill_n(dst, viewport.left, Black);
        std::fill_n(dst + viewport.right, client.cx - viewport.right, Black);
        const int ly = Sample(y - viewport.top, logical.cy, vh);
        auto copy = [&](int x, int last, int row, int offset) {
            if (x >= last) return;
            if (unsigned(row) >= unsigned(frame.height)) {
                std::fill(dst + x, dst + last, Black);
                return;
            }
            auto* src = Row(frame, row);
            if (vw == logical.cx && columns[last - 1].logical + offset < frame.width)
                ExpandRow(dst + x, src + columns[x].logical + offset, last - x);
            else for (; x < last; ++x) {
                const int sx = columns[x].logical + offset;
                dst[x] = sx < frame.width ? Expand(src[sx]) : Black;
            }
        };
        if (!active) {
            copy(viewport.left, viewport.right, ly, 0);
            continue;
        }
        copy(viewport.left, area.left, ly, 0);
        copy(area.right, viewport.right, ly, (std::max)(sw - w, 0));
        if (ly < world.top || ly >= world.bottom) {
            copy(area.left, area.right, ly < world.top ? ly : ly + sh - h, 0);
            continue;
        }
        if (right < area.right) {
            dst[right] = 0xff9ea9bau;
            std::fill(dst + right + 1, dst + area.right, 0xff242832u);
        }
        const int v = ly - world.top - image.top;
        unsigned fy{};
        const int sy = unsigned(v) < unsigned(ih) && unsigned(v - b.shake.y) < unsigned(ih)
            ? WorldSample(v - b.shake.y, crop.top, ch, ih, sh, std::clamp<int>(b.outside.cy, 0, sh), smooth, fy) : -1;
        if (sy < 0 || first == end) {
            std::fill(dst + area.left, dst + right, Black);
            continue;
        }
        std::fill(dst + area.left, dst + first, Black);
        std::fill(dst + end, dst + right, Black);
        const auto* a = Row(frame, sy + b.sourceWorld.top) + b.sourceWorld.left;
        if (vw == logical.cx && cw == iw) {
            ExpandRow(dst + first, a + columns[first].source, end - first);
        } else if (!smooth) {
            int x = first;
            const auto sample = [&](int i) { return short(a[columns[i].source]); };
            for (; x + 8 <= end; x += 8)
                Expand8(dst + x, _mm_set_epi16(sample(x+7), sample(x+6), sample(x+5), sample(x+4),
                    sample(x+3), sample(x+2), sample(x+1), sample(x)));
            for (; x < end; ++x) dst[x] = Expand(a[columns[x].source]);
        } else {
            const auto* below = fy ? Row(frame, sy + b.sourceWorld.top + 1) + b.sourceWorld.left : a;
            const auto weights = [](unsigned w) { return int((w << 16) | (256 - w)); };
            const auto wy = _mm_set1_epi32(weights(fy));
            int x = first;
            for (; x + 4 <= end && columns[x + 3].source < sw - 1; x += 4) {
                const auto* c = columns.get() + x;
                const auto wx = _mm_set_epi32(weights(c[3].weight), weights(c[2].weight),
                    weights(c[1].weight), weights(c[0].weight));
                const auto rgba = Filter4(a, below, c[0].source, c[1].source, c[2].source, c[3].source, wx, wy);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + x), rgba);
            }
            for (; x < end; ++x) {
                const auto& col = columns[x];
                const int at = col.source;
                Pixel color = Expand(a[at]);
                if (col.weight) color = Blend(color, Expand(a[at + 1]), col.weight);
                if (fy) {
                    Pixel bottom = Expand(below[at]);
                    if (col.weight) bottom = Blend(bottom, Expand(below[at + 1]), col.weight);
                    color = Blend(color, bottom, fy);
                }
                dst[x] = color;
            }
        }
    }
}

void CpuFrame::Draw_Hud(const BattleHudView& hud)
{
    const int vw = viewport.right - viewport.left, vh = viewport.bottom - viewport.top;
    for (BattleHudOrder order(hud.mask); order;) {
        const auto index = order.Next();
        if (index >= BattleHud::Capacity) continue;
        const auto& layer = hud.layers[index];
        const auto& r = layer.bounds;
        if (!layer.data || r.left < 0 || r.top < 0 || r.right > logical.cx || r.bottom > logical.cy ||
            IsRectEmpty(&r) || layer.pitch % 2 || layer.pitch / 2 < layer.RowWidth()) continue;
        const int width = r.right - r.left, height = r.bottom - r.top;
        const bool tooltip = index == BattleHud::TooltipSlot;
        const int dx = index == BattleHud::DrawerSlot ? width - int((std::min)(UINT(width), hud.drawerWidth)) : 0;
        const int dy = index == BattleHud::RadarSlot ? int((std::min)(UINT(height), hud.radarLift)) : 0;
        const auto rect = Clip({r.left + dx, r.top, r.right, r.bottom - dy});
        if (IsRectEmpty(&rect)) continue;
        UnionRect(&overlayBounds, &overlayBounds, &rect);
        UnionRect(&dirty, &dirty, &rect);
        const int radius = tooltip ? int((std::min)(layer.cornerRadius, UINT((std::min)(width, height) / 2))) : 0;
        const unsigned alpha = ((std::min)(layer.opacity, 1000u) * 256 + 500) / 1000;
        const unsigned back = ((std::min)(layer.backdropOpacity, 100u) * 256 + 50) / 100;
        for (int y = rect.top; y < rect.bottom; ++y) {
            const int v = Sample(y - viewport.top, logical.cy, vh) - r.top + dy;
            auto* dst = pixels.get() + y * client.cx;
            const auto* row = layer.data + v * (layer.pitch / 2);
            for (int x = rect.left; x < rect.right; ++x) {
                const int u = Sample(x - viewport.left, logical.cx, vw) - r.left - dx;
                unsigned color = row[u];
                if (!tooltip) {
                    if (back && !color) dst[x] = Blend(dst[x], Black, back);
                    else if (back || color != 0xf81f) dst[x] = Blend(dst[x], Expand(color), alpha);
                    continue;
                }
                bool edge = false;
                if (radius) {
                    const int a = (std::max)(0, 2 * (radius - (std::min)(u, width - u - 1)) - 1);
                    const int b = (std::max)(0, 2 * (radius - (std::min)(v, height - v - 1)) - 1);
                    const int distance = a * a + b * b;
                    if (distance > 4 * radius * radius) continue;
                    edge = distance > 4 * (radius - 1) * (radius - 1);
                    if (edge) color = layer.border565;
                }
                const auto bg = Blend(dst[x], Black | layer.backdropRGB, back);
                const unsigned coverage = edge ? 255 : layer.glyphCoverage ? row[u + width] : 256;
                if (coverage > 255 && color == 0xf81f) {
                    dst[x] = bg;
                    continue;
                }
                const Pixel ink = layer.glyphCoverage && color == layer.border565
                    ? Black | layer.inkRGB : Expand(color);
                const Pixel fg = Blend(dst[x], ink, alpha);
                dst[x] = coverage >= 255 ? fg : Blend(bg, fg, (coverage * 256 + 127) / 255);
            }
        }
    }
}

void CpuFrame::Overlay_Cursor(const CursorView& cursor)
{
    const bool color = cursor.colors.size() >= 256;
    if (!pixels || !cursor.indices || (!color && !cursor.palette) || !cursor.width || !cursor.height ||
        cursor.width > 16384 || cursor.height > 16384 || cursor.x >= logical.cx || cursor.y >= logical.cy ||
        cursor.x <= -int(cursor.width) || cursor.y <= -int(cursor.height)) return;
    const auto cursorRect = Clip({cursor.x, cursor.y, cursor.x + int(cursor.width), cursor.y + int(cursor.height)});
    UnionRect(&overlayBounds, &overlayBounds, &cursorRect);
    UnionRect(&dirty, &dirty, &cursorRect);
    const int vw = viewport.right - viewport.left, vh = viewport.bottom - viewport.top;
    for (int y = cursorRect.top; y < cursorRect.bottom; ++y) {
        const int v = Sample(y - viewport.top, logical.cy, vh) - cursor.y;
        const auto* row = cursor.indices + v * cursor.width;
        auto* dst = pixels.get() + y * client.cx;
        for (int x = cursorRect.left; x < cursorRect.right; ++x) {
            const auto i = row[Sample(x - viewport.left, logical.cx, vw) - cursor.x];
            if (i) dst[x] = color ? Black | cursor.colors[i].word : Expand(cursor.palette[i]);
        }
    }
}

} // namespace YR::Display
