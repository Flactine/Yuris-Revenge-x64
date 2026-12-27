// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display/dx11_page_panels.h"
#include "game/gpu_page_art.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <cstdio>
#include <vector>

namespace YR::Display::PageProbe888 {
using Microsoft::WRL::ComPtr;
inline const Surface* imageOwner{};
inline const void* paletteOwner{};
inline const BGRA8* paletteSource{};
inline constexpr std::array<BGRA8, 6> Picture{
    {{0xffff00ffu}, {0xff102808u}, {0xff112909u}, {0xff000000u}, {0xff010301u}, {0xffed237bu}}};
inline bool Check(bool ok, const char* stage)
{
    if (!ok) std::fprintf(stderr, "RGB888 page: %s\n", stage);
    return ok;
}
inline bool Read(ID3D11Device& device, ID3D11DeviceContext& ctx, ID3D11ShaderResourceView* view,
                 std::vector<unsigned>& out)
{
    if (!view) return false;
    ComPtr<ID3D11Resource> source;
    ComPtr<ID3D11Buffer> buffer, staging;
    view->GetResource(&source);
    if (FAILED(source.As(&buffer))) return false;
    D3D11_BUFFER_DESC d{};
    buffer->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = d.MiscFlags = d.StructureByteStride = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device.CreateBuffer(&d, nullptr, &staging))) return false;
    ctx.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(ctx.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map))) return false;
    out.resize(d.ByteWidth / 4);
    std::memcpy(out.data(), map.pData, d.ByteWidth);
    ctx.Unmap(staging.Get(), 0);
    return true;
}

inline bool CheckPages(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
    struct Restore {
        bool request = requestRgb888;
        UiColorSources888 sources = uiColors888;
        ~Restore()
        {
            requestRgb888 = request;
            uiColors888 = sources;
            imageOwner = nullptr;
            paletteOwner = nullptr;
            paletteSource = nullptr;
        }
    } restore;
    requestRgb888 = true;
    constexpr unsigned W = 12, H = 8;
    std::array<BGRA8, 256> palette{};
    palette[1] = {0xff102808u};
    palette[2] = {0xff112909u};
    palette[3] = {0xff000000u};
    std::array<unsigned short, 256> packed{};
    for (unsigned i = 0; i < 256; ++i) packed[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
    std::array<unsigned char, 8> indices{0, 1, 2, 3, 3, 2, 1, 0};
    std::array<unsigned char, 14> rle{7, 0, 0, 1, 1, 2, 3, 7, 0, 3, 2, 1, 0, 1};
    PageCommands commands;
    if (!Check(commands.Shape(1, 1, 4, 2, 5, 3, indices.data(), false, packed.data(), 0, 0, palette),
               "raw source palette") ||
        !Check(commands.Shape(6, 1, 4, 2, 9, 3, rle.data(), true, packed.data(), 0, 0, palette),
               "clipped RLE source palette"))
        return false;
    commands.Box(10, 1, 1, 1, 0); // Opaque black must never collide with the transparent sentinel.
    const unsigned char bit = 0x80;
    commands.Letter(10, 2, 1, 1, &bit, 1, 0, 0xffff);
    {
        // Inject an immutable image provider: exercises the real Page_Bitmap
        // owner/current/pitch handoff without a PCX file or AresUI dependency.
        BSurface picture(3, 2, 2);
        imageOwner = &picture;
        auto* pixels = static_cast<unsigned short*>(picture.Lock());
        if (!pixels) return false;
        for (unsigned y = 0; y < 2; ++y)
            for (unsigned x = 0; x < 3; ++x)
                pixels[y * (picture.Stride() / 2) + x] = Picture[y * 3 + x].Color().LegacyPixel<5, 6, 5>();
        picture.Unlock();
        uiColors888.image = [](const void* owner, std::size_t pitch,
                                       const void* current) -> std::span<const BGRA8> {
            if (owner != imageOwner || pitch < 6) return {};
            for (unsigned y = 0; y < 2; ++y) {
                const auto* row =
                    reinterpret_cast<const unsigned short*>(static_cast<const unsigned char*>(current) + y * pitch);
                for (unsigned x = 0; x < 3; ++x)
                    if (row[x] != Picture[y * 3 + x].Color().LegacyPixel<5, 6, 5>()) return {};
            }
            return Picture;
        };
        if (!Check(Page_Bitmap(commands, {2, 4, 6, 2}, picture, 0xf81f), "owned PCX image handoff")) return false;
        // A second copy after an untracked edit must use the old displayed
        // values, never stale original PCX colors from an owner-only proof.
        pixels = static_cast<unsigned short*>(picture.Lock());
        if (!pixels) return false;
        pixels[1] = 0xffff;
        picture.Unlock();
        if (!Check(Page_Bitmap(commands, {8, 4, 3, 2}, picture, 0xf81f), "edited picture fallback")) return false;
    }
    const unsigned short black = 0;
    commands.Bitmap(10, 6, 1, 1, &black, 2, 1, 1); // No key: visible black image.
    const unsigned char coverage = 127;
    commands.Letter(4, 4, 1, 1, &coverage, 1, 0, 0xffff, true);
    commands.Box(6, 4, 1, 1, 128, PageCommands::Shade);
    // Snapshot ownership: none of these later source writes may leak in.
    indices.fill(0);
    rle.fill(0);
    palette.fill({0xffffffffu});
    packed.fill(0xffff);

    std::vector<unsigned> expected(W * H, 0), legacy;
    const std::array<unsigned char, 8> authored{0, 1, 2, 3, 3, 2, 1, 0};
    constexpr std::array<unsigned, 4> inks{0, 0xff102808u, 0xff112909u, 0xff000000u};
    for (unsigned y = 0; y < 2; ++y) {
        for (unsigned x = 0; x < 4; ++x) {
            const auto index = authored[y * 4 + x];
            if (!index) continue;
            expected[(y + 1) * W + x + 1] = inks[index];
            if (x < 3) expected[(y + 1) * W + x + 6] = inks[index];
        }
    }
    expected[1 * W + 10] = 0xff000000u;
    expected[2 * W + 10] = 0xffffffffu;
    for (unsigned y = 0; y < 2; ++y) {
        for (unsigned x = 0; x < 6; ++x) {
            const unsigned src = y * 3 + x / 2;
            if (src != 0) expected[(y + 4) * W + x + 2] = Picture[src].word;
        }
        for (unsigned x = 0; x < 3; ++x) {
            const unsigned src = y * 3 + x;
            if (src == 0) continue;
            const auto pixel = src == 1 ? 0xffff : Picture[src].Color().LegacyPixel<5, 6, 5>();
            expected[(y + 4) * W + x + 8] = BGRA8::Pack(RGB8::Display565(static_cast<unsigned short>(pixel))).word;
        }
    }
    expected[6 * W + 10] = 0xff000000u;
    unsigned blended = 0xff000000u, shaded = 0xff000000u;
    for (unsigned shift : {0u, 8u, 16u}) {
        blended |= ((255 * 127 + ((0xff102808u >> shift) & 255u) * 128 + 127) / 255) << shift;
        shaded |= ((((0xff112909u >> shift) & 255u) * 127 + 128) / 256) << shift;
    }
    expected[4 * W + 4] = blended;
    expected[4 * W + 6] = shaded;
    Dx11Page page, shared;
    if (!Check(page.Panel(device, ctx, {W, H}, commands, shared), "panel GPU record") ||
        !Check(Read(device, ctx, page.View(), legacy), "legacy page read"))
        return false;
    std::vector<unsigned> high;
    if (!Check(Read(device, ctx, page.ColorView(), high), "high page read")) return false;
    std::vector<unsigned short> replay(W * H, 0x55aa);
    commands.Replay(replay.data(), W * 2, W, H);
    for (unsigned i = 0; i < W * H; ++i) {
        if (!Check(legacy[i] == 65536 ? expected[i] == 0 && replay[i] == 0x55aa
                                      : expected[i] != 0 && replay[i] == legacy[i],
                   "legacy sentinel and CPU replay"))
            return false;
        if (legacy[i] <= 65535 && !Check(high[i] == expected[i], "owned high precision pixel")) return false;
    }
    if (!Check(high[1 * W + 2] != high[1 * W + 3] && legacy[1 * W + 2] == legacy[1 * W + 3],
               "low-bit source separation"))
        return false;

    // Production PanelPS with its actual b0/t0/t1 contract, displayed at 2x.
    Programs::Code code;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    if (FAILED(code.Load(Programs::FrameVS)) ||
        FAILED(device.CreateVertexShader(code.data(), code.size(), nullptr, &vs)) ||
        FAILED(code.Load(Programs::PanelPS)) ||
        FAILED(device.CreatePixelShader(code.data(), code.size(), nullptr, &ps)))
        return false;
    struct Geometry {
        SIZE logical;
        POINT origin;
        SIZE extent;
        POINT position;
        RECT cover[2];
        UINT width, high, pad[2];
    };
    static_assert(sizeof(Geometry) == 80);
    const Geometry geometry{{W, H}, {0, 0}, {W * 2, H * 2}, {0, 0}, {{1, 1, 2, 2}, {}}, W, 1};
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(Geometry);
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA values{&geometry};
    ComPtr<ID3D11Buffer> buffer;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = W * 2;
    td.Height = H * 2;
    td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, read;
    ComPtr<ID3D11RenderTargetView> rtv;
    if (FAILED(device.CreateBuffer(&cb, &values, &buffer)) || FAILED(device.CreateTexture2D(&td, nullptr, &target)) ||
        FAILED(device.CreateRenderTargetView(target.Get(), nullptr, &rtv)))
        return false;
    constexpr float blue[]{0, 0, 1, 1};
    ctx.ClearRenderTargetView(rtv.Get(), blue);
    ctx.OMSetRenderTargets(1, rtv.GetAddressOf(), nullptr);
    ctx.OMSetBlendState(nullptr, nullptr, ~0u);
    ctx.RSSetState(nullptr);
    const D3D11_VIEWPORT viewport{0, 0, float(W * 2), float(H * 2), 0, 1};
    ctx.RSSetViewports(1, &viewport);
    ctx.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx.VSSetShader(vs.Get(), nullptr, 0);
    ctx.GSSetShader(nullptr, nullptr, 0);
    ctx.PSSetShader(ps.Get(), nullptr, 0);
    ctx.PSSetConstantBuffers(0, 1, buffer.GetAddressOf());
    ID3D11ShaderResourceView* inputs[]{page.View(), page.ColorView()};
    ctx.PSSetShaderResources(0, 2, inputs);
    ctx.Draw(3, 0);
    ID3D11ShaderResourceView* empty[2]{};
    ctx.PSSetShaderResources(0, 2, empty);
    ctx.OMSetRenderTargets(0, nullptr, nullptr);
    td.BindFlags = 0;
    td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device.CreateTexture2D(&td, nullptr, &read))) return false;
    ctx.CopyResource(read.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(ctx.Map(read.Get(), 0, D3D11_MAP_READ, 0, &map))) return false;
    bool ok = true;
    for (unsigned y = 0; y < H * 2 && ok; ++y) {
        const auto* row =
            reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(map.pData) + y * map.RowPitch);
        for (unsigned x = 0; x < W * 2; ++x) {
            const unsigned sx = x / 2, sy = y / 2;
            const bool covered = sx == 1 && sy == 1;
            const auto wanted = covered || legacy[sy * W + sx] > 65535 ? 0xff0000ffu : expected[sy * W + sx];
            if (row[x] != wanted) {
                std::fprintf(stderr, "page panel %u,%u got %08x expected %08x\n", x, y, row[x], wanted);
                ok = false;
                break;
            }
        }
    }
    ctx.Unmap(read.Get(), 0);
    if (!ok) return false;
    requestRgb888 = false;
    if (!Check(page.Panel(device, ctx, {W, H}, commands, shared) && !page.ColorView(), "explicit legacy mode"))
        return false;
    std::vector<unsigned> compatible;
    if (!Check(Read(device, ctx, page.View(), compatible) && compatible == legacy, "unchanged legacy GPU result"))
        return false;
    requestRgb888 = true;
    page.Reset_Page();
    if (!Check(page.Panel(device, ctx, {W, H}, commands, shared) && Read(device, ctx, page.ColorView(), high),
               "resource recreation"))
        return false;
    for (unsigned i = 0; i < W * H; ++i)
        if (legacy[i] <= 65535 && !Check(high[i] == expected[i], "recreated source pixel")) return false;
    GamePage complete;
    complete.type = PageType::Startup;
    complete.size = {4, 2};
    complete.background.Box(0, 0, 4, 2, 0);
    std::array<BGRA8, 256> original{};
    original[1] = {0xff102808u};
    original[2] = {0xff112909u};
    original[3] = {0xff000000u};
    std::array<unsigned short, 256> old{};
    for (unsigned i = 0; i < 256; ++i) old[i] = original[i].Color().LegacyPixel<5, 6, 5>();
    if (!Check(complete.background.Shape(0, 0, 4, 2, 4, 2, authored.data(), false, old.data(), 0, 0, original),
               "full-page source"))
        return false;
    const std::array<BGRA8, 1> overlayColor{{{0xff010301u}}};
    complete.overlay.Bitmap(1, 1, 1, 1, &black, 2, 1, 1, 65536, overlayColor);
    Dx11Page full;
    if (!Check(full.Begin(device, complete.size) && full.Render(device, ctx, complete) &&
                   Read(device, ctx, full.ColorView(), high),
               "full-page high background and overlay"))
        return false;
    for (unsigned i = 0; i < 8; ++i) {
        const unsigned wanted = i == 5 ? 0xff010301u : authored[i] ? inks[authored[i]] : 0xff000000u;
        if (!Check(high[i] == wanted, "full-page precise result")) return false;
    }
    {
        // Dropping an optional upload cannot resurrect a previous page or
        // make a legacy input packet grow. A short palette also falls back.
        auto partial = complete.background;
        partial.storage888.resize(255);
        if (!Check(partial.storage.size() * 4 == 8 + 512 && partial.ops.back().skip == 1,
                   "disjoint legacy storage and source palette"))
            return false;
        for (int pass = 0; pass < 2; ++pass) {
            if (!Check(page.Panel(device, ctx, {4, 2}, partial, shared) && Read(device, ctx, page.ColorView(), high),
                       "truncated optional upload"))
                return false;
            for (unsigned i = 0; i < 8; ++i)
                if (!Check(high[i] == BGRA8::Pack(RGB8::Display565(old[authored[i]])).word,
                           "fallback ignores stale source low bits"))
                    return false;
            partial.storage888.clear();
        }
        auto image = complete.overlay;
        image.storage888.clear();
        if (!Check(page.Panel(device, ctx, {4, 2}, image, shared) && Read(device, ctx, page.ColorView(), high) &&
                       high[5] == 0xff000000u,
                   "missing image stream preserves opaque black"))
            return false;
    }
    // Also enter through the real game Page_Shape wrapper and a converter,
    // not just the generic command API. A provider is deliberately injected
    // here: the isolated fixture does not load or bind the production owners.
    struct Format : DSurface {
        static void Set(int mode, int rl, int rr, int gl, int gr, int bl, int br)
        {
            PrimaryColorMode = mode;
            RedLeft = rl;
            RedRight = rr;
            GreenLeft = gl;
            GreenRight = gr;
            BlueLeft = bl;
            BlueRight = br;
        }
    };
    struct RestoreFormat {
        int mode = DSurface::Get_Primary_Color_Mode(), rl = DSurface::RedLeft, rr = DSurface::RedRight,
            gl = DSurface::GreenLeft, gr = DSurface::GreenRight, bl = DSurface::BlueLeft, br = DSurface::BlueRight;
        ~RestoreFormat() { Format::Set(mode, rl, rr, gl, gr, bl, br); }
    } restoreFormat;
    Format::Set(COLORMODE_565, 3, 11, 2, 5, 3, 0);
    {
        auto surface = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(4, 2));
        if (!surface) return false;
        PaletteClass source(RGBClass(0, 0, 0));
        source[1] = RGBClass(16, 40, 8);
        source[2] = RGBClass(17, 41, 9);
        ConvertClass drawer(source, source, *surface, 1, false);
        struct Shape {
            SHPFile file{};
            std::array<unsigned char, 8> data;
        } shape;
        shape.data = authored;
        shape.file.Width = 4;
        shape.file.Height = 2;
        shape.file.Count = 1;
        auto& frame = shape.file.Frames[0];
        frame.Width = 4;
        frame.Height = 2;
        frame.Flags = 1;
        frame.Offset = int(reinterpret_cast<const char*>(shape.data.data()) - reinterpret_cast<const char*>(&shape));
        paletteOwner = drawer.Get_Translate_Table();
        paletteSource = original.data();
        uiColors888.palette = [](const void* owner, std::size_t count) {
            return owner == paletteOwner && count == 256 ? std::span<const BGRA8>{paletteSource, 256}
                                                         : std::span<const BGRA8>{};
        };
        PageCommands hooked;
        hooked.Box(0, 0, 4, 2, 0);
        if (!Check(Page_Shape(hooked, drawer, reinterpret_cast<SHPStruct*>(&shape.file), {0, 0}, {0, 0, 4, 2}),
                   "real converter page shape") ||
            !Check(page.Panel(device, ctx, {4, 2}, hooked, shared) && Read(device, ctx, page.ColorView(), high),
                   "converter page render"))
            return false;
        for (unsigned i = 0; i < 8; ++i)
            if (!Check(high[i] == (authored[i] ? inks[authored[i]] : 0xff000000u), "converter captured source row"))
                return false;
        paletteOwner = nullptr;
        paletteSource = nullptr;
    }
    PageCommands field;
    field.origin = {1, 0};
    if (!Check(field.Pause_Patch_From(complete.background, {1, 0, 3, 2}), "pause field high palette copy") ||
        !Check(page.Panel(device, ctx, {2, 2}, field, shared) && Read(device, ctx, page.ColorView(), high),
               "pause field render"))
        return false;
    constexpr std::array<unsigned, 4> patch{0xff102808u, 0xff112909u, 0xff112909u, 0xff102808u};
    if (!Check(high.size() == patch.size() && std::equal(high.begin(), high.end(), patch.begin()),
               "pause field source low bits"))
        return false;

    GamePage credits;
    credits.type = PageType::Credits;
    credits.size = {2, 70};
    credits.background.Box(0, 0, 2, 70, 0);
    std::array<unsigned char, 140> rows{};
    for (unsigned i = 0; i < rows.size(); ++i) rows[i] = (i / 2) & 1u ? 2 : 1;
    if (!Check(credits.background.Shape(0, 0, 2, 70, 2, 70, rows.data(), false, old.data(), 0, 0, original),
               "credits source") ||
        !Check(full.Begin(device, credits.size) && full.Render(device, ctx, credits), "credits background"))
        return false;
    credits.background.Clear();
    credits.background.Box(0, 0, 2, 70, 0);
    credits.scroll = true;
    if (!Check(full.Render(device, ctx, credits) && Read(device, ctx, full.ColorView(), high),
               "credits high row copy"))
        return false;
    for (unsigned i = 0; i < high.size(); ++i) {
        const unsigned row = i / 2;
        const unsigned wanted = row >= 32 && row < 36 ? inks[((row + 2) & 1u) ? 2 : 1] : 0xff000000u;
        if (!Check(high[i] == wanted, "credits retained low bits")) return false;
    }
    std::puts("PASS RGB888 page raw/RLE/image source, odd stride, key/mask/black, CPU565, PanelPS 2x, ownership, "
              "pause copy, full-page overlay/credits and resource recreation");
    return true;
}
} // namespace YR::Display::PageProbe888
