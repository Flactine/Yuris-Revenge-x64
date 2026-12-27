// SPDX-License-Identifier: GPL-3.0-or-later
#if defined(YR_X64_DX11)
#define INCLUDE_COM
#include "always.h"
#endif
#include "../dx11_frame_renderer.h"
#include "../dx11_menu_layer.h"
#include "../trackbar_layout.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <type_traits>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

namespace {

void Check(bool condition, const char* stage)
{
    if (condition) return;
    std::fprintf(stderr, "%s failed\n", stage);
    std::exit(1);
}

constexpr SIZE Logical{9, 6};
constexpr RECT Decoration{-1, 1, 4, 3};
constexpr std::array<std::uint8_t, 13> Encoded{
    8, 0, 1, 2, 0, 1, 3, 4,
    5, 0, 3, 0, 2,
};
constexpr std::array<std::uint8_t, 10> Decoded{1, 2, 0, 3, 4, 3, 0, 0, 0, 0};
constexpr std::uint16_t BaseColor = 0x3aaf;
constexpr std::array<std::uint16_t, 8> Grip{0xffff, 0x0645, 0, 0xffe0, 0x00a0, 0xf800, 0x5cab, 0x07f8};
constexpr unsigned DisabledAlpha = 117;

std::uint16_t Dim(std::uint16_t color, int alpha = DisabledAlpha)
{
    if (alpha < 0) return color;
    const unsigned keep = 255 - alpha;
    return std::uint16_t((((color & 0xf800) * keep >> 8) & 0xf800)
        | (((color & 0x07e0) * keep >> 8) & 0x07e0) | ((color & 0x001f) * keep >> 8));
}

std::uint32_t Rgba(std::uint16_t color)
{
    const auto red = std::uint32_t(color >> 11);
    const auto green = std::uint32_t((color >> 5) & 63);
    const auto blue = std::uint32_t(color & 31);
    return 0xff000000 | ((blue << 3 | blue >> 2) << 16) | ((green << 2 | green >> 4) << 8)
        | (red << 3 | red >> 2);
}

bool Contains(RECT rect, POINT point)
{
    return PtInRect(&rect, point) != FALSE;
}

template<typename Pixel, typename Overlay = std::nullptr_t>
void ComparePixels(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& frame,
    const Dx11MenuLayer& layer, SIZE logical, SIZE client, HWND menu, const RECT (&occlusion)[2],
    unsigned mask, Pixel pixel, MenuPlane top = MenuPlane::Control, Overlay overlay = nullptr)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = client.cx;
    desc.Height = client.cy;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target;
    ComPtr<ID3D11RenderTargetView> view;
    Check(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, target.GetAddressOf()))
        && SUCCEEDED(device.CreateRenderTargetView(target.Get(), nullptr, view.GetAddressOf())), "create target");
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    Check(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, readback.GetAddressOf())), "create readback");
    Check(frame.Draw(context, *view.Get(), desc.Width, desc.Height), "draw base");
    const unsigned backdrop = layer.Draw_Backdrop(context, menu, client, logical, occlusion);
    if constexpr (!std::is_same_v<Overlay, std::nullptr_t>) overlay();
    Check((backdrop | layer.Draw(context, menu, client, logical, occlusion)) == mask, "draw layer");
    context.OMSetRenderTargets(0, nullptr, nullptr);
    context.CopyResource(readback.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Check(SUCCEEDED(context.Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "map readback");

    const RECT viewport = WindowPresentation::Fit_Viewport(client, logical);
    for (LONG y = 0; y < client.cy; ++y) {
        const auto* row = reinterpret_cast<const std::uint32_t*>(
            static_cast<const std::uint8_t*>(mapped.pData) + y * mapped.RowPitch);
        for (LONG x = 0; x < client.cx; ++x) {
            const auto mappedPoint = WindowPresentation::Map_Viewport_Point(viewport, logical, {x, y});
            unsigned expected = Rgba(mappedPoint.inside ? BaseColor : 0);
            const POINT p = mappedPoint.logical;
            if (mappedPoint.inside && (top != MenuPlane::Control || !Contains(occlusion[0], p))
                && (top == MenuPlane::Tooltip || !Contains(occlusion[1], p))) {
                const auto source = pixel(p);
                if constexpr (std::is_same_v<std::remove_cv_t<decltype(source)>, BGRA8>) {
                    const unsigned c = source.word;
                    expected = (c & 0xff00ff00u) | ((c & 255u) << 16) | ((c >> 16) & 255u);
                } else {
                    expected = Rgba(static_cast<std::uint16_t>(source));
                }
            }
            if (row[x] != expected) {
                std::fprintf(stderr, "%ld x %ld at (%ld,%ld), got %08x expected %08x\n",
                    client.cx, client.cy, x, y, row[x], expected);
                std::exit(2);
            }
        }
    }
    context.Unmap(readback.Get(), 0);
}

void Compare(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& frame,
    const Dx11MenuLayer& layer, SIZE client, HWND menu, const RECT (&occlusion)[2],
    const std::array<std::uint16_t, 256>& palette, bool decoration, RECT grip, bool disabled)
{
    const unsigned mask = (decoration ? 1u : 0u) | (IsRectEmpty(&grip) ? 0u : 1u << unsigned(MenuItem::Scroll));
    ComparePixels(device, context, frame, layer, Logical, client, menu, occlusion, mask, [&](POINT p) {
        if (Contains(grip, p)) {
            const auto color = Grip[(p.y - grip.top) * 4 + p.x - grip.left];
            return disabled ? Dim(color) : color;
        }
        if (decoration && Contains(Decoration, p)) {
            const auto index = Decoded[(p.y - Decoration.top) * 5 + p.x - Decoration.left];
            if (index) return palette[index];
        }
        return BaseColor;
    });
}

void TestMenuColors(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& frame, HWND dialog, HWND child)
{
    static std::array<BGRA8, 256> source{};
    static std::array<std::uint16_t, 256> table{};
    source.fill({0xff000000u});
    source[1] = {0xff102808u};
    source[2] = {0xff112909u};
    for (unsigned i = 0; i < table.size(); ++i) table[i] = source[i].Color().LegacyPixel<5, 6, 5>();
    const auto original = source;
    const auto providers = uiColors888;
    requestRgb888 = true;
    uiColors888.palette = [](const void* key, std::size_t count) -> std::span<const BGRA8> {
        if (key != table.data() || count != 256) return {};
        return source;
    };
    constexpr RECT clear[2]{};
    Dx11MenuLayer layer;
    const BGRA8 background = BGRA8::Pack(RGB8::Display565(BaseColor));
    Check(layer.Set_Decoration(context, dialog, child, Decoration, Decoded.data(), table.data()),
        "high decoration");
    MenuPaint list;
    const auto first = list.CapturePalette(table.data());
    Check(first == 1 && list.CapturePalette(table.data()) == first, "paint reuses same palette");
    std::swap(source[1], source[2]);
    const auto second = list.CapturePalette(table.data());
    Check(second == 257 && list.colors888.size() == 512, "paint captures low-only changes");
    const unsigned palette = list.Copy(table.data(), 512);
    const unsigned indices = list.Copy(Decoded.data(), 5);
    list.Append({{2, 3, 7, 4}, 8, indices, 5, indices - palette, first});
    list.Append({{2, 4, 7, 5}, 8, indices, 5, indices - palette, second});
    // A truncated reference must read from the original 565 palette.
    list.Append({{2, 5, 7, 6}, 8, indices, 5, indices - palette, second + 1});
    Check(layer.Set_Paint(context, dialog, child, list), "paint indexed menu colors");
    list.Reset();
    source.fill({0xffff00ffu});
    Check(list.colors888.empty(), "menu reset");
    ComparePixels(device, context, frame, layer, Logical, {27, 18}, dialog, clear, 1u | MenuPaintDrawn, [&](POINT p) {
        if (Contains(Decoration, p)) {
            const auto i = Decoded[(p.y - Decoration.top) * 5 + p.x - Decoration.left];
            if (i) return original[i];
        }
        if (p.y >= 3 && p.x >= 2 && p.x < 7) {
            const auto i = Decoded[p.x - 2];
            if (i && p.y == 5) return BGRA8::Pack(RGB8::Display565(table[i]));
            if (i) return original[p.y == 4 && i <= 2 ? 3 - i : i];
        }
        return background;
    });
    uiColors888 = providers;
    Check(layer.Set_Decoration(context, dialog, child, Decoration, Decoded.data(), table.data()),
        "missing palette resets decoration precision");
    Check(layer.Set_Paint(context, dialog, child, list), "remove high paint");
    Compare(device, context, frame, layer, Logical, dialog, clear, table, true, {}, false);
    requestRgb888 = false;
}

void TestMenuPaintLifecycle(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& frame,
    HWND dialog, HWND modal)
{
    constexpr RECT clear[2]{};
    constexpr RECT full{0, 0, 9, 6}, caption{-1, 1, 8, 4};
    const HWND first = reinterpret_cast<HWND>(101), second = reinterpret_cast<HWND>(102);
    Dx11MenuLayer layer;
    MenuPaint list;
    list.Fill(full, 0x641e);
    Check(layer.Set_Paint(context, dialog, dialog, list, MenuPlane::Backdrop), "retain background");
    list.Reset();
    list.Fill(full, 0xe06a);
    Check(layer.Set_Paint(context, dialog, first, list), "first overlapping control");
    list.Reset();
    constexpr unsigned char rows[]{0x08, 0x1c, 0x7b, 0xcf, 0x14, 0x85};
    list.Glyph(caption, rows, 2, 4, 0x3f09);
    Check(layer.Set_Paint(context, dialog, second, list), "second overlapping control");
    list.Reset();
    list.Glyph(caption, rows, 1, 4, 0);
    Check(list.failed && !layer.Set_Paint(context, modal, second, list) && layer.Owner() == dialog,
        "invalid glyph does not change owners");
    constexpr unsigned mask = MenuBackdropDrawn | MenuPaintDrawn;
    for (const SIZE client : {SIZE{4, 4}, SIZE{17, 13}, Logical}) {
        ComparePixels(device, context, frame, layer, Logical, client, dialog, clear, mask, [&](POINT p) {
            const int bit = p.x - caption.left + 4;
            return Contains(caption, p) && (rows[2 * (p.y - 1) + bit / 8] & (128 >> (bit % 8))) ? 0x3f09 : 0xe06a;
        });
    }
    list.Reset();
    list.Fill(full, 0);
    constexpr unsigned char coverage[] = {1, 0, 132, 255};
    list.Glyph({1, 2, 4, 3}, coverage, 4, 1, 0xf800, true);
    Check(layer.Set_Paint(context, dialog, second, list), "grayscale caption");
    ComparePixels(device, context, frame, layer, Logical, Logical, dialog, clear, mask, [](POINT p) {
        return p.y == 2 && p.x == 2 ? 0x8000 : p.y == 2 && p.x == 3 ? 0xf800 : 0;
    });
    list.Reset();
    list.Fill(full, 0xfc00);
    Check(layer.Set_Paint(context, dialog, first, list), "bring repainted control to front");
    ComparePixels(device, context, frame, layer, Logical, Logical, dialog, clear, mask, [](POINT) { return 0xfc00; });
    list.Reset();
    Check(layer.Set_Paint(context, dialog, first, list) && !layer.Remove(first) && layer.Remove(second),
        "empty title and hide");
    ComparePixels(device, context, frame, layer, Logical, Logical, dialog, clear, MenuBackdropDrawn,
        [](POINT) { return 0x641e; });
    list.Fill(full, 0x8342);
    Check(layer.Set_Paint(context, modal, second, list) && !layer.Has_Backdrop(dialog)
        && !layer.Remove(dialog), "switch owner");
    ComparePixels(device, context, frame, layer, Logical, Logical, dialog, clear, 0, [](POINT) { return BaseColor; });
    layer = {};
    Check(!layer.Owner() && !layer.Has_Items() && !layer.Remove(second), "device release");
    Check(layer.Set_Paint(context, dialog, second, list), "repaint after device layer release");
    ComparePixels(device, context, frame, layer, Logical, Logical, dialog, clear, MenuPaintDrawn,
        [](POINT) { return 0x8342; });
    for (std::uintptr_t i = 0; i < 127; ++i)
        Check(layer.Set_Paint(context, dialog, reinterpret_cast<HWND>(200 + i), list), "bounded menu slot");
    Check(!layer.Set_Paint(context, dialog, first, list), "reject over-capacity control");
    Check(layer.Remove(second) && layer.Set_Paint(context, dialog, first, list), "reuse freed slot");
    ComparePixels(device, context, frame, layer, Logical, Logical, dialog, clear, MenuPaintDrawn,
        [](POINT) { return 0x8342; });
    Check(layer.Remove(dialog) && !layer.Has_Items(), "remove entire dialog");
    std::puts("PASS paint order, clipping, invalid runs, dialog changes, layer recreation and capacity");
}

constexpr SIZE SettingsSize{800, 600};
constexpr int TrackPitch = 268;
using Patch = std::array<std::uint16_t, TrackPitch * 22>;

// Independent source images with row padding. Non-consecutive symbols,
// variable advances and nonzero padding bits exercise the GAME.FNT lookup.
struct NumberFixture {
    static constexpr int GlyphHeight = 19, Stride = 3, SymbolBytes = 1 + Stride * GlyphHeight + 2;
    std::array<std::uint16_t, 8 * 26> left{};
    std::array<std::uint16_t, 60 * 26> center{};
    std::array<std::uint16_t, 11 * 26> right{};
    std::array<std::uint16_t, L'9' + 1> symbols{};
    std::array<std::uint8_t, 10 * SymbolBytes> bitmaps{};

    NumberFixture()
    {
        auto fill = [](auto& image, int start) {
            for (unsigned i = 0; i < image.size(); ++i) image[i] = std::uint16_t(start + i * 13);
        };
        fill(left, 0x257a);
        fill(center, 0x5543);
        fill(right, 0xccc1);
        for (int digit = 0; digit < 10; ++digit) {
            const int index = (digit * 7 + 3) % 10;
            symbols[L'0' + digit] = index + 1;
            auto* glyph = bitmaps.data() + index * SymbolBytes;
            glyph[0] = std::uint8_t(9 + digit % 4);
            for (int i = 1; i < SymbolBytes; ++i) glyph[i] = std::uint8_t(i * 19 + 11 * digit);
        }
    }

    MenuNumberArt Art(int centerWidth = 7) const
    {
        return {{{6, 26}, left.data(), 16}, {{centerWidth, 24}, center.data(), 120},
            {{9, 21}, right.data(), 22}, symbols.data(), bitmaps.data(), 10, SymbolBytes, Stride, GlyphHeight};
    }
};

// CPU oracle follows the original line endpoints and overwrite order,
// including Draw_Line's reversed horizontal segment for the empty field.
void PaintTrack(std::vector<std::uint16_t>& frame, POINT origin, const MenuTrack& track,
    const Patch& patch, int disabledAlpha, const MenuNumberArt* art = nullptr)
{
    auto put = [&](int x, int y, unsigned color) {
        frame[(origin.y + y) * SettingsSize.cx + origin.x + x] = std::uint16_t(color);
    };
    for (int y = 0; y < track.size.cy; ++y) {
        for (int x = 0; x < track.size.cx; ++x) {
            put(x, y, Dim(patch[y * TrackPitch + x], track.backgroundAlpha));
        }
    }
    const int width = track.size.cx, height = track.size.cy;
    if (art) {
        auto draw = [&](const MenuTrackImage& image, int left, int w) {
            const int margin = (std::max)(0L, (image.size.cx - w) / 2);
            for (int y = 0; y < image.size.cy; ++y) {
                const auto* row = static_cast<const std::uint16_t*>(image.pixels) + y * image.pitch / 2;
                for (int x = 0; x < w; ++x) put(left + x, y - 1, row[(margin + x) % image.size.cx]);
            }
        };
        draw(art->center, width - 49, 50);
        draw(art->left, width - 49, art->left.size.cx);
        draw(art->right, width + 1 - art->right.size.cx, art->right.size.cx);
    }
    for (int y = 0; y < track.size.cy; ++y) {
        for (int x = 0; x < track.gripWidth; ++x) {
            const auto color = Grip[(y * 2 / track.size.cy) * 4 + x * 4 / track.gripWidth];
            put(track.gripLeft + x, y, Dim(color, disabledAlpha));
        }
    }
    auto bevel = [&](int left, int width) {
        for (int i = 0; i < 2; ++i) {
            const int l = left - 2 + i, r = left + width + 1 - i;
            const int t = i - 2, b = track.size.cy + 1 - i;
            const unsigned first = i ? track.shadow : track.light, last = i ? track.light : track.shadow;
            for (int x = (std::min)(l, r - 1); x <= (std::max)(l, r - 1); ++x) put(x, t, first);
            for (int y = t + 1; y <= b; ++y) put(l, y, first);
            for (int x = l; x <= r; ++x) put(x, b, last);
            for (int y = t; y < b; ++y) put(r, y, last);
            put(r, t, track.middle);
            put(l, b, track.middle);
        }
    };
    bevel(0, art ? width - 50 : width);
    bevel(art ? width - 48 : width + 1, art ? 48 : -1);
    if (!art) return;

    // DrawWideText and BitText::DrawText with style 5, then BitFont::Blit
    // with inclusive clip bounds. Render the decimal string independently.
    char text[16];
    std::snprintf(text, sizeof text, "%d", track.number);
    auto glyph = [&](char digit) { return art->bitmaps + (art->symbols[digit] - 1) * art->symbolBytes; };
    int advance = 0;
    for (const char* ch = text; *ch; ++ch) advance += *glyph(*ch) + track.spacing;
    int left = width - 49 + (49 - advance) / 2;
    const int top = (height - track.lineHeight) / 2;
    for (const char* ch = text; *ch; ++ch) {
        const auto* symbol = glyph(*ch);
        for (int y = 0; y < art->height; ++y) {
            if (y + top < 0 || y + top > height) continue;
            for (int x = 0; x < *symbol; ++x) {
                const unsigned bits = symbol[1 + y * art->stride + x / 8];
                if (bits & (0x80u >> (x % 8))) put(left + x, top + y, track.textColor);
            }
        }
        left += *symbol + track.spacing;
    }
}

void TestTracks(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& frame,
    HWND settings, HWND modal)
{
    Dx11MenuLayer layer;
    std::vector<std::uint16_t> expected(SettingsSize.cx * SettingsSize.cy, BaseColor);
    Check(SUCCEEDED(frame.Upload(device, context, {expected.data(), SettingsSize.cx, SettingsSize.cy,
        SettingsSize.cx * sizeof(std::uint16_t)})), "settings frame");
    Check(layer.Upload_Grip(context, settings, {4, 2}, Grip.data(), 8), "track artwork");
    constexpr RECT clear[2]{}, covered[2]{{130, 84, 151, 108}, {514, 329, 540, 354}};
    constexpr POINT detail{133, 86}, difficulty{138, 208}, scroll{357, 331};
    const HWND first = reinterpret_cast<HWND>(11);
    const HWND second = reinterpret_cast<HWND>(12);
    const HWND third = reinterpret_cast<HWND>(13);
    constexpr TrackBarLayout layout(180, false);
    MenuTrack track{{180, 22}, 1, 0, 0xa5f8, 0x6bd0, 0x84f4, layout.GripWidth};
    Patch patch;
    for (unsigned i = 0; i < patch.size(); ++i) patch[i] = std::uint16_t(i * 71u + 0x3b2u);
    auto compare = [&](SIZE client, const RECT (&occlusion)[2], unsigned mask) {
        ComparePixels(device, context, frame, layer, SettingsSize, client, settings, occlusion, mask,
            [&](POINT p) { return expected[p.y * SettingsSize.cx + p.x]; });
    };
    Check(!layer.Set_Track(context, settings, first, MenuItem::Detail, detail, track, -1), "empty track");
    Check(!layer.Set_Track(context, settings, first, MenuItem::Detail, detail, track, -1, patch.data(), 359),
        "short row");
    Check(!layer.Set_Track(context, settings, first, MenuItem::Count, detail, track, -1, patch.data(), TrackPitch * 2),
        "invalid slot excluded");
    auto upload = [&](HWND control, MenuItem item, POINT origin) {
        // Different backgrounds also catch accidentally sharing one texture.
        patch[12 * TrackPitch + 64] = std::uint16_t(unsigned(item) * 0x4188u);
        Check(layer.Set_Track(context, settings, control, item, origin, track, -1, patch.data(), TrackPitch * 2),
            "initialize track");
        PaintTrack(expected, origin, track, patch, -1);
    };
    upload(first, MenuItem::Detail, detail);
    track.gripLeft = 1 + layout.ThumbOffset(1, 2);
    track.backgroundAlpha = -1; // Existing software cache has already been tinted.
    upload(second, MenuItem::Difficulty, difficulty);
    track.gripLeft = 1 + layout.ThumbOffset(6, 6);
    track.backgroundAlpha = 192;
    upload(third, MenuItem::Scroll, scroll);
    constexpr unsigned tracks = MenuTrackDrawn | (1u << unsigned(MenuItem::Detail))
        | (1u << unsigned(MenuItem::Difficulty)) | (1u << unsigned(MenuItem::Scroll));
    compare(SettingsSize, clear, tracks);
    compare({1213, 770}, covered, tracks);
    ComparePixels(device, context, frame, layer, SettingsSize, {400, 300}, modal, clear, 0,
        [](POINT) { return BaseColor; });

    // Click / drag selection uses the same buckets as TrackBarHandler.
    for (int x : {7, 91, 174}) {
        const int value = layout.IndexAt(x, 6);
        track.gripLeft = 1 + layout.ThumbOffset(value, 6);
        const int alpha = x == 174 ? DisabledAlpha : -1;
        Check(layer.Set_Track(context, settings, third, MenuItem::Scroll, scroll, track, alpha), "move track");
        PaintTrack(expected, scroll, track, patch, alpha);
        compare(SettingsSize, clear, tracks);
    }
    Check(!layer.Set_Track(context, settings, first, MenuItem::Scroll, scroll, track, -1), "replaced child");
    Check(!layer.Set_Track(context, settings, third, MenuItem::Scroll, {358, 331}, track, -1), "moved child");
    ++track.gripLeft;
    Check(!layer.Set_Track(context, settings, third, MenuItem::Scroll, scroll, track, -1),
        "reject grip beyond end");
    --track.gripLeft;
    compare(SettingsSize, clear, tracks);
    Check(layer.Remove(third) && !layer.Set_Track(context, settings, third, MenuItem::Scroll, scroll, track, -1),
        "hidden control cannot reuse patch");
    Check(layer.Set_Grip(settings, second, MenuItem::Difficulty, {1, 1, 5, 3}, -1), "return to grip only");
    Check(layer.Remove(first), "remove first track");
    ComparePixels(device, context, frame, layer, SettingsSize, SettingsSize, settings, clear,
        1u << unsigned(MenuItem::Difficulty), [](POINT p) {
            return Contains({1, 1, 5, 3}, p) ? Grip[(p.y - 1) * 4 + p.x - 1] : BaseColor;
        });
    upload(third, MenuItem::Scroll, scroll);
    Check(layer.Remove(settings) && !layer.Has_Items(), "destroy settings");
    Check(layer.Upload_Grip(context, settings, {4, 2}, Grip.data(), 8)
        && !layer.Set_Track(context, settings, third, MenuItem::Scroll, scroll, track, -1),
        "reused dialog handle requires a new background");
}

void TestNumberedTracks(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& frame,
    HWND settings, HWND modal)
{
    Dx11MenuLayer layer;
    NumberFixture fixture;
    auto art = fixture.Art();
    constexpr RECT clear[2]{}, covered[2]{{188, 465, 231, 493}, {440, 470, 528, 500}};
    const HWND music = reinterpret_cast<HWND>(21), sound = reinterpret_cast<HWND>(22);
    const HWND voice = reinterpret_cast<HWND>(23), other = reinterpret_cast<HWND>(24);
    constexpr POINT musicAt{123, 469}, soundAt{269, 469}, voiceAt{416, 469};
    std::vector<std::uint16_t> expected(SettingsSize.cx * SettingsSize.cy, BaseColor);
    Check(SUCCEEDED(frame.Upload(device, context, {expected.data(), SettingsSize.cx, SettingsSize.cy,
        SettingsSize.cx * sizeof(std::uint16_t)})), "numeric settings frame");
    Patch patch;
    for (unsigned i = 0; i < patch.size(); ++i) patch[i] = std::uint16_t(i * 139u + 0x8532u);
    constexpr TrackBarLayout compact(128, true);
    MenuTrack track{{128, 22}, 1, 80, 0xa5f8, 0x6bd0, 0x84f4, compact.GripWidth, 0, 0xfee0, 17, 1};
    constexpr unsigned pitch = TrackPitch * sizeof(std::uint16_t);
    unsigned mask = 0;
    auto compare = [&](SIZE client, const RECT (&occlusion)[2]) {
        ComparePixels(device, context, frame, layer, SettingsSize, client, settings, occlusion, mask,
            [&](POINT p) { return expected[p.y * SettingsSize.cx + p.x]; });
    };
    auto paint = [&](HWND window, MenuItem item, POINT pos, int disabled, bool initial) {
        track.textColor = disabled >= 0 ? 0x7800 : 0xfee0;
        Check(layer.Set_Track(context, settings, window, item, pos, track, disabled,
            initial ? patch.data() : nullptr, initial ? pitch : 0), "paint settings track");
        mask |= MenuTrackDrawn | (1u << unsigned(item));
        PaintTrack(expected, pos, track, patch, disabled, track.number < 0 ? nullptr : &art);
    };
    Check(!layer.Upload_Number_Art(context, settings, art), "art before grip");
    Check(layer.Upload_Grip(context, settings, {4, 2}, Grip.data(), 8), "numbered grip");
    Check(!layer.Set_Track(context, settings, music, MenuItem::Music, musicAt, track, -1, patch.data(), pitch),
        "missing number art");
    auto invalid = art;
    invalid.center.pitch = 3;
    Check(!layer.Upload_Number_Art(context, settings, invalid), "short center row");
    invalid = art;
    invalid.symbolBytes = art.height * art.stride;
    Check(!layer.Upload_Number_Art(context, settings, invalid), "truncated font");
    invalid = art;
    invalid.count = 9;
    Check(!layer.Upload_Number_Art(context, settings, invalid)
        && !layer.Has_Number_Art(settings, art.bitmaps), "incomplete digit atlas");
    Check(layer.Upload_Number_Art(context, settings, art) && layer.Has_Number_Art(settings, art.bitmaps)
        && !layer.Has_Number_Art(modal, art.bitmaps) && !layer.Has_Number_Art(settings, art.bitmaps + 1),
        "number art recovery and ownership");
    paint(music, MenuItem::Music, musicAt, -1, true);
    track.number = 10;
    track.gripLeft = 1 + compact.ThumbOffset(10, 10);
    track.backgroundAlpha = -1;
    paint(sound, MenuItem::Sound, soundAt, DisabledAlpha, true);
    track.number = 6;
    track.gripLeft = 1 + compact.ThumbOffset(6, 10);
    track.backgroundAlpha = 128;
    paint(voice, MenuItem::Voice, voiceAt, -1, true);
    compare(SettingsSize, clear);
    compare({1213, 770}, covered);
    ComparePixels(device, context, frame, layer, SettingsSize, {400, 300}, modal, clear, 0,
        [](POINT) { return BaseColor; });
    compare({640, 480}, clear); // return from modal without repainting

    // Walk all volume levels and cross the one/two digit boundary twice.
    for (int level : {10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0}) {
        const int x = 7 + (level * compact.travel + 10) / 11;
        track.number = compact.IndexAt(x, 10);
        Check(track.number == level, "click selects volume");
        track.gripLeft = 1 + compact.ThumbOffset(track.number, 10);
        paint(voice, MenuItem::Voice, voiceAt, level == 9 ? DisabledAlpha : -1, false);
        compare(SettingsSize, clear);
    }
    track.number = 11;
    Check(!layer.Set_Track(context, settings, voice, MenuItem::Voice, voiceAt, track, -1), "unsupported number");
    track.number = 10;
    track.gripLeft = 2 + compact.travel;
    Check(!layer.Set_Track(context, settings, voice, MenuItem::Voice, voiceAt, track, -1), "grip over number");
    track.gripLeft = 1 + compact.travel;
    Check(!layer.Upload_Number_Art(context, settings, fixture.Art(57)), "protect live field textures");
    compare(SettingsSize, clear);
    Check(layer.Remove(voice) && !layer.Set_Track(context, settings, voice, MenuItem::Voice, voiceAt, track, -1),
        "hidden volume needs fresh background");
    Check(layer.Remove(settings) && !layer.Has_Number_Art(settings, art.bitmaps), "clear digit atlas");

    // Wider sound and pause controls, centered crop of oversized artwork,
    // clipped text and a no-number speed slider in the same layer.
    art = fixture.Art(57);
    Check(layer.Upload_Grip(context, settings, {4, 2}, Grip.data(), 8)
        && layer.Upload_Number_Art(context, settings, art), "reopen settings");
    expected.assign(expected.size(), BaseColor);
    mask = 0;
    track.size = {263, 22};
    track.gripLeft = 1 + TrackBarLayout(263, true).travel;
    track.lineHeight = 27;
    track.spacing = 2;
    paint(sound, MenuItem::Sound, {235, 98}, -1, true);
    track.size = {210, 18};
    track.gripLeft = 1;
    track.number = 3;
    track.lineHeight = 15;
    paint(other, MenuItem::Connection, {201, 221}, DisabledAlpha, true);
    track.number = -1;
    track.gripLeft = 1 + TrackBarLayout(210, false).travel;
    paint(voice, MenuItem::Speed, {201, 257}, -1, true);
    compare(SettingsSize, clear);
    compare({1365, 768}, clear);
    layer = {};
    Check(!layer.Has_Number_Art(settings, art.bitmaps) && !layer.Has_Items(), "device reset clears art");
    Check(layer.Upload_Grip(context, settings, {4, 2}, Grip.data(), 8)
        && layer.Upload_Number_Art(context, settings, art), "restore art after device reset");
}

} // namespace

#if defined(YR_X64_DX11)
#include "menu_track_resources.inc"
#endif

int main(int argc, char** argv)
{
    const bool hardware = argc > 1 && std::strcmp(argv[1], "hardware") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const HRESULT result = D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf());
    if (hardware && FAILED(result)) return 77;
    Check(SUCCEEDED(result), "create device");

    std::array<std::uint8_t, Decoded.size()> indices{};
    Check(Decode_Menu_Shp_Rows(Encoded.data(), 5, 2, indices.data()) && indices == Decoded, "decode SHP rows");
    constexpr std::uint8_t invalid[]{4, 0, 0, 6};
    Check(!Decode_Menu_Shp_Rows(invalid, 5, 1, indices.data()), "reject oversized SHP run");
    std::array<std::uint16_t, 256> palette{};
    palette[0] = 0xf81f; // The transparent index still skips this color.
    palette[2] = 0x1fbf;
    palette[3] = 0xfffe;
    palette[4] = 0x1234;

    Dx11FrameRenderer frame;
    std::array<std::uint16_t, Logical.cx * Logical.cy> base;
    base.fill(BaseColor);
    Check(SUCCEEDED(frame.Initialize(*device.Get())), "initialize frame");
    Check(SUCCEEDED(frame.Upload(*device.Get(), *context.Get(), {base.data(), Logical.cx, Logical.cy,
        Logical.cx * sizeof(std::uint16_t)})), "upload base");

    // The layer treats handles as identities. No window or desktop is needed.
    const HWND mainMenu = reinterpret_cast<HWND>(1);
    const HWND settings = reinterpret_cast<HWND>(2);
    const HWND decoration = reinterpret_cast<HWND>(3);
    const HWND grip = reinterpret_cast<HWND>(4);
    Dx11MenuLayer layer;
    constexpr RECT overlap[2]{{0, 1, 1, 2}, {3, 2, 4, 4}};
    constexpr RECT clear[2]{};
    constexpr RECT start{2, 2, 6, 4};
    constexpr RECT moved{6, 4, 10, 6};
    Check(layer.Set_Decoration(*context.Get(), mainMenu, decoration, Decoration, Decoded.data(), palette.data()),
        "upload uncompressed decoration");
    Compare(*device.Get(), *context.Get(), frame, layer, {23, 13}, mainMenu, overlap, palette, true, {}, false);
    Check(layer.Set_Decoration(*context.Get(), mainMenu, decoration, Decoration, indices.data(), palette.data()),
        "upload decoded decoration");
    // A presentation without any new control paints preserves the last
    // appearance, as when owner draw stops painting after focus leaves.
    Compare(*device.Get(), *context.Get(), frame, layer, {9, 10}, mainMenu, clear, palette, true, {}, false);
    Compare(*device.Get(), *context.Get(), frame, layer, {5, 3}, settings, clear, palette, false, {}, false);

    Check(layer.Upload_Grip(*context.Get(), settings, {4, 2}, Grip.data(), 8), "upload grip");
    Check(layer.Has_Grip(settings) && !layer.Has_Grip(mainMenu), "replace menu ownership");
    Check(layer.Set_Grip(settings, grip, MenuItem::Scroll, start, -1), "show grip");
    Compare(*device.Get(), *context.Get(), frame, layer, {16, 17}, settings, overlap, palette, false, start, false);
    constexpr TrackBarLayout slider(180, false);
    constexpr LONG sliderLeft = 133;
    constexpr LONG actualGripLeft = sliderLeft + slider.ThumbOffset(1, 1) + 1;
    constexpr RECT fullGrip{actualGripLeft, 86, actualGripLeft + slider.GripWidth, 108};
    constexpr RECT clippedGrip = Clip_Menu_Grip_To_Track(fullGrip, sliderLeft + 180, false);
    static_assert(fullGrip.right == 313 && clippedGrip.right == 312 && clippedGrip.left == 301);
    static_assert(Clip_Menu_Grip_To_Track(fullGrip, sliderLeft + 180, true).right == 313);
    static_assert(Clip_Menu_Grip_To_Track({134, 86, 146, 108}, sliderLeft + 180, false).right == 146);
    Check(layer.Set_Grip(settings, grip, MenuItem::Scroll, Clip_Menu_Grip_To_Track(start, start.right, false), -1),
        "show maximum grip under bevel");
    constexpr RECT beforeBevel{2, 2, 5, 4};
    Compare(*device.Get(), *context.Get(), frame, layer, {16, 17}, settings, clear, palette, false, beforeBevel, false);
    Check(layer.Set_Grip(settings, grip, MenuItem::Scroll, moved, DisabledAlpha), "move and disable grip");
    Compare(*device.Get(), *context.Get(), frame, layer, {21, 17}, settings, clear, palette, false, moved, true);
    Compare(*device.Get(), *context.Get(), frame, layer, {9, 6}, mainMenu, clear, palette, false, {}, false);
    Check(layer.Remove(grip), "remove control");
    Compare(*device.Get(), *context.Get(), frame, layer, {14, 8}, settings, clear, palette, false, {}, false);
    layer.Remove(settings);
    Check(!layer.Owner() && !layer.Has_Grip(settings), "remove dialog");
    TestMenuColors(*device.Get(), *context.Get(), frame, mainMenu, decoration);
    TestMenuPaintLifecycle(*device.Get(), *context.Get(), frame, settings, mainMenu);
    TestTracks(*device.Get(), *context.Get(), frame, settings, mainMenu);
    TestNumberedTracks(*device.Get(), *context.Get(), frame, settings, mainMenu);
#if defined(YR_X64_DX11)
    Check(argc == 3, "MIX directory");
    TestOriginalTracks(*device.Get(), *context.Get(), frame, settings, grip, argv[2]);
#endif
    std::puts("DX11 menu composition passed");
}
