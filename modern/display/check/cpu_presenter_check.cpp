// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the real presenter without game assets or a visible window.
#include "../system_graphics.h"
namespace YR::Display {
static bool noDirectX{};
template<class Entry>
Entry CheckEntry(const wchar_t* name, const char* symbol)
{
    return noDirectX ? nullptr : System_Graphics_Entry<Entry>(name, symbol);
}
}
#define System_Graphics_Entry CheckEntry
#include "../cpu_presenter.cpp"
#undef System_Graphics_Entry
#include <array>
#include <cstdio>

namespace YR::Display {
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "CPU display check failed at %d: %s\n", __LINE__, #condition); return false; } } while (false)
using WindowPresentation::FrameView;
constexpr auto Full = FrameDamage::Full();
constexpr unsigned Red = 0xffff0000, Green = 0xff00ff00, Blue = 0xff0000ff, Black = 0xff000000;
constexpr std::uint16_t pixels[] = {0xf800, 0x07e0, 0x001f, 0xdead, 0xffff, 0, 0xf81f, 0xbeef};
constexpr FrameView pattern{pixels, 3, 2, 8};

unsigned At(const CpuFrame& f, int x, int y)
{
    const auto img = f.View();
    return static_cast<const unsigned*>(img.pixels)[x + y * img.width];
}

// Compare vector groups and their odd-width tails against independent
// per-channel interpolation, including the rightmost and bottom samples.
bool Scaling()
{
    CpuFrame out;
    constexpr int w = 67, h = 43, stride = 71;
    std::array<std::uint16_t, stride * h> data{};
    for (unsigned i = 0; i < data.size(); ++i)
        data[i] = std::uint16_t(i * 7919 + i / 7);
    const auto get = [&](int x, int y) {
        return BGRA8::Pack(RGB8::Display565(data[stride * (std::min)(h - 1, y) + (std::min)(w - 1, x)])).word;
    };
    const auto mix = [](unsigned a, unsigned b, int weight) {
        unsigned value = Black;
        for (int shift : {0,8,16}) {
            const auto lo = (a >> shift) & 255, hi = (b >> shift) & 255;
            value |= ((lo * (256 - weight) + hi * weight + 128) >> 8) << shift;
        }
        return value;
    };
    for (int cx = 1; cx <= 44; ++cx) for (bool smooth : {false,true}) {
        const int cy = cx + 2;
        BattlePresentation layout{{w,h},{cx,cy},{0,0,w,h},{0,0,cx,cy}};
        layout.smoothDownscale = smooth;
        CHECK(out.Compose({data.data(),w,h,2*stride}, {cx,cy}, layout, {}, Full, true) == S_OK);
        for (int y = 0; y < cy; ++y) for (int x = 0; x < cx; ++x) {
            const int sx = std::clamp((2*x+1)*w*128/cx - 128, 0, (w-1)*256);
            const int sy = std::clamp((2*y+1)*h*128/cy - 128, 0, (h-1)*256);
            const int u = sx / 256, v = sy / 256;
            const auto expected = smooth ?
                mix(mix(get(u,v), get(u+1,v), sx % 256),
                    mix(get(u,v+1), get(u+1,v+1), sx % 256), sy % 256) :
                get((sx+128)/256, (sy+128)/256);
            CHECK(At(out, x, y) == expected);
        }
    }
    std::puts("PASS point and smooth CPU scaling, vector groups and tails");
    return true;
}

bool Layout()
{
    CpuFrame out;
    std::array<std::uint16_t,65536> all{};
    for (unsigned i = 0; i < all.size(); ++i) all[i] = std::uint16_t(i);
    CHECK(out.Compose({all.data(),256,256,512}, {256,256}, {}, {}, Full, true) == S_OK);
    for (unsigned i = 0; i < all.size(); ++i)
        CHECK(At(out, i%256, i/256) == BGRA8::Pack(RGB8::Display565(all[i])).word);
    CHECK(out.Compose({all.data(),256,256,512}, {256,256}, {}, {}, FrameDamage::Region({1,2,222,4}), true) == S_OK);
    for (unsigned x = 1; x < 222; ++x)
        CHECK(At(out, x, 2) == BGRA8::Pack(RGB8::Display565(all[512 + x])).word);
    CHECK(FAILED(out.Compose({pixels, 3, 2, 4}, {3, 2}, {}, {}, Full, true)));
    CHECK(FAILED(out.Compose(pattern, {0, 2}, {}, {}, Full, true)));
    CHECK(out.Compose(pattern, {3, 2}, {}, {}, Full, true) == S_OK);
    CHECK(At(out, 0, 0) == Red && At(out, 1, 0) == Green && At(out, 2, 0) == Blue);
    CHECK(At(out, 0, 1) == 0xffffffff && At(out, 1, 1) == Black && At(out, 2, 1) == 0xffff00ff);
    std::uint16_t palette[256]{};
    palette[1] = 0x07e0;
    const unsigned char shape[] = {1, 0, 1, 1};
    out.Overlay_Cursor({-1, 0, 2, 2, shape, palette});
    CHECK(At(out, 0, 0) == Red && At(out, 0, 1) == Green);
    CHECK(out.Compose(pattern, {3, 2}, {}, {}, {}, true) == S_OK && At(out, 0, 1) == 0xffffffff);
    CHECK(out.Dirty().right == 1 && out.Dirty().bottom == 2);
    CHECK(out.Compose(pattern, {3, 2}, {}, {}, {}, true) == S_OK && out.Dirty().right == 0);
    for (int w = 1; w <= 16; ++w) for (int h = 1; h <= 13; ++h) {
        for (bool upscale : {false, true}) {
            const SIZE size{w,h};
            const auto fit = WindowPresentation::Fit_Viewport(size, {3,2}, upscale);
            CHECK(out.Compose(pattern, size, {}, {}, Full, upscale) == S_OK);
            out.Overlay_Cursor({-1, 0, 2, 2, shape, palette});
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                const auto m = WindowPresentation::Map_Viewport_Point(fit, {3,2}, {x,y});
                const auto p = m.logical;
                const unsigned value = !m.inside ? Black : p.x == 0 && p.y == 1 ? Green :
                    BGRA8::Pack(RGB8::Display565(pixels[p.x + 4 * p.y])).word;
                CHECK(At(out, x,y) == value);
            }
        }
    }

    // Two logical world columns, anchored sidebar and status bar.
    constexpr std::uint16_t wide[] = {0,0xf800,0,0x07e0,0x001f, 0xffff,0x001f,0xdead,0xbeef,0x07e0};
    BattlePresentation b{{5,2}, {3,2}, {0,0,4,1}, {0,0,2,1}};
    const FrameView world{wide,5,2,10};
    CHECK(out.Compose(world, {3,2}, b, {}, Full, true) == S_OK);
    CHECK(At(out, 0,0) == Red && At(out, 1,0) == Green && At(out, 2,0) == Blue);
    CHECK(At(out, 0,1) == 0xffffffff && At(out, 1,1) == Blue && At(out, 2,1) == Green);
    b.smoothDownscale = true;
    CHECK(out.Compose(world, {3,2}, b, {}, Full, true) == S_OK);
    CHECK(At(out, 0,0) == 0xff800000 && At(out, 1,0) == 0xff008000);
    b.smoothDownscale = false;
    b.shake = {1,0};
    CHECK(out.Compose(world, {3,2}, b, {}, {}, true) == S_OK);
    CHECK(At(out,0,0) == Black && At(out,1,0) == Red && At(out,2,0) == Blue);
    b.shake = {};
    b.outside = {2,0};
    CHECK(out.Compose(world, {3,2}, b, {}, {}, true) == S_OK && At(out,1,0) == Black);
    b.outside = {};
    b.crop = {1,0,3,1};
    CHECK(out.Compose(world, {3,2}, b, {}, {}, true) == S_OK && At(out,0,0) == Red && At(out,1,0) == Black);
    b.image = {1,0,2,1};
    b.crop = {3,0,4,1};
    CHECK(out.Compose(world, {3,2}, b, {}, {}, true) == S_OK && At(out,0,0) == Black && At(out,1,0) == Green);

    // The observer inventory updates independently of the tactical pixels.
    // Exercise the native (no zoom transform) path, including removal.
    battleHud.native = {3,2};
    std::uint16_t badge[] = {0x001f};
    Set_Battle_Hud(badge,2,{1,0,2,1},BattleHud::ObserverSlot);
    CHECK(battleHud.mask == 1u << BattleHud::ObserverSlot);
    CHECK(out.Compose(pattern,{3,2},{},BattleHudView::Current(),{},true) == S_OK && At(out,1,0)==Blue);
    badge[0] = 0xf800;
    Set_Battle_Hud(badge,2,{1,0,2,1},BattleHud::ObserverSlot);
    CHECK(out.Compose(pattern,{3,2},{},BattleHudView::Current(),{},true) == S_OK && At(out,1,0)==Red);
    Set_Battle_Hud(nullptr,0,{},BattleHud::ObserverSlot);
    CHECK(out.Compose(pattern,{3,2},{},BattleHudView::Current(),{},true) == S_OK && At(out,1,0)==Green);
    Clear_Battle_Hud();
    BattleHud hud{};
    const std::uint16_t text[] = {0xf81f, 0xf800, 0xf81f, 0xffff, 255, 0xffff};
    auto& tip = hud.layers[BattleHud::TooltipSlot];
    tip = {text,12,{0,0,3,1},1,100};
    tip.glyphCoverage = true;
    tip.border565 = 0xf800;
    tip.inkRGB = 0xff3333;
    tip.backdropRGB = 0x112233;
    hud.mask = 1u << BattleHud::TooltipSlot;
    CHECK(out.Compose(pattern, {3,2}, {}, {hud.layers,hud.mask,{3,2}}, {}, true) == S_OK);
    CHECK(At(out,0,0) == 0xff112233 && At(out,1,0) == 0xffff3333 && At(out,2,0) == 0xff112233);
    CHECK(out.Compose(pattern, {3,2}, {}, {}, {}, true) == S_OK && At(out,1,0) == Green);
    CHECK(out.Dirty().bottom == 1); // Only the disappearing tooltip changed.
    tip.bounds = {0, 1, 3, 2};
    CHECK(out.Compose(pattern, {3,2}, {}, {hud.layers,hud.mask,{3,2}}, {}, true) == S_OK);
    CHECK(out.Dirty().top == 1 && At(out,1,1) == 0xffff3333 && At(out,1,0) == Green);
    out.Overlay_Cursor({0,0,1,1,shape,palette});
    CHECK(out.Compose(pattern, {3,2}, {}, {}, {}, true) == S_OK && At(out,0,0) == Red && At(out,1,1) == Black);
    std::puts("PASS CPU RGB565, pitch, damage, cursor, viewport, anchored HUD, zoom, shake and tooltip coverage");
    return true;
}

struct CpuPresenterCheck {
    static bool Readback(CpuPresenter& p)
    {
        auto& device = *p.device;
        auto* gpu = device.gpu.Get();
        Microsoft::WRL::ComPtr<IDirect3DSurface9> back, copy;
        CHECK(SUCCEEDED(gpu->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)));
        CHECK(SUCCEEDED(gpu->CreateOffscreenPlainSurface(device.width, device.height,
            D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr)));
        CHECK(SUCCEEDED(gpu->GetRenderTargetData(back.Get(), copy.Get())));
        D3DLOCKED_RECT lock{};
        CHECK(SUCCEEDED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY)));
        bool equal = true;
        for (UINT y = 0; y < device.height; ++y) {
            const auto* row = reinterpret_cast<const unsigned*>(static_cast<const std::byte*>(lock.pBits) + y * lock.Pitch);
            for (UINT x = 0; x < device.width; ++x)
                equal &= ((row[x] ^ At(p.frame, x, y)) & 0xffffff) == 0;
        }
        CHECK(SUCCEEDED(copy->UnlockRect()) && equal);
        return true;
    }

    static bool Output(HWND window, bool dx9, bool& skipped)
    {
        CpuPresenter p;
        noDirectX = !dx9;
        const auto hr = p.Initialize(window);
        CHECK(p.Active());
        if (dx9) {
            if (!p.Uses_DX9()) {
                std::printf("No DX9 device, status %08lx\n", hr);
                skipped = true;
                return true;
            }
        } else {
            CHECK(FAILED(hr) && !p.Uses_DX9());
        }
        for (SIZE size : {SIZE{37,17}, SIZE{3,2}, SIZE{91,61}}) {
            CHECK(SetWindowPos(window, nullptr, 0, 0, size.cx, size.cy, SWP_NOACTIVATE | SWP_NOZORDER));
            CHECK(p.frame.Compose(pattern, size, {}, {}, Full, true) == S_OK);
            CHECK(p.Present() == S_OK && p.Uses_DX9() == dx9);
            if (dx9) CHECK(Readback(p));
            std::uint16_t palette[256]{};
            palette[1] = 0x001f;
            const unsigned char cursor[]{1};
            for (int x : {0, 1, 3}) {
                CHECK(p.frame.Compose(pattern, size, {}, {}, {}, true) == S_OK);
                p.frame.Overlay_Cursor({x,0,1,1,cursor,palette});
                CHECK(p.Present() == S_OK && p.Uses_DX9() == dx9);
                if (dx9) CHECK(Readback(p));
            }
        }
        if (dx9) {
            // Device was released after loss. Force a retry with no new damage.
            CHECK(p.frame.Compose(pattern, {3,2}, {}, {}, Full, true) == S_OK);
            CHECK(p.Present() == S_OK && p.Uses_DX9());
            p.device.reset();
            p.retryAt = 1;
            CHECK(p.frame.Compose(pattern, {3,2}, {}, {}, {}, true) == S_OK);
            const auto clean = p.frame.Dirty();
            CHECK(IsRectEmpty(&clean));
            CHECK(p.Present() == S_OK && p.Uses_DX9() && Readback(p));
        }
        p.Reset();
        CHECK(!p.Active() && !p.Uses_DX9() && !p.frame.View().pixels && FAILED(p.Present()));
        std::puts(dx9 ? "PASS DX9 resize, pitch, backbuffer pixels and cursor updates" : "PASS GDI without DirectX");
        return true;
    }
};
} // namespace YR::Display

int main(int argc, char** argv)
{
    using namespace YR::Display;
    if (argc != 2) return 2;
    if (!std::strcmp(argv[1], "layout")) return Layout() && Scaling() ? 0 : 1;
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0,0,37,17,nullptr,nullptr,nullptr,nullptr);
    if (!window) return 1;
    bool skipped = false;
    const bool success = CpuPresenterCheck::Output(window, !std::strcmp(argv[1], "dx9"), skipped);
    DestroyWindow(window);
    return skipped ? 77 : success ? 0 : 1;
}
