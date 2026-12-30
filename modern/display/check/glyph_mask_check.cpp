// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture glyph_mask_check with an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "bitfont.h"
#include "dsurface.h"
#include "bsurface.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
#include "globals.h"
#include "game/extensions/yrpp_b_api.h"
#include "game/extension_raster.h"
#include "display/check/actor_replay.h"
#include "game/vector_font.h"
#include <d3d11.h>
#include "simd/planes.h"
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 32, Height = 24;
constexpr unsigned short Background = 0x39e7, Ink = 0xf81f, Z = 0x1234;
const Rect Area(0, 0, Width, Height);
using Pixels = std::array<unsigned short, Width * Height>;

struct ColorSetup : DSurface {
    static void Set_RGB565()
    {
        RedRight = 11;
        RedLeft = 3;
        GreenRight = 5;
        GreenLeft = 2;
        BlueRight = 0;
        BlueLeft = 3;
        PrimaryColorMode = COLORMODE_565;
    }
};

// Only 'X' and space exist. The third byte per row is padding, not part of the image.
struct Font : BitFont {
    unsigned short symbols[128]{};
    unsigned char masks[2][13]{
        {12, 0x81, 0x90, 0xee, 0x24, 0x60, 0xee, 0, 0, 0xee, 0xf1, 0xb0, 0xee},
        {6}
    };
    InternalData data{12, 3, 4, 5, 2, 13, symbols, reinterpret_cast<char*>(masks), 2};

    Font() : BitFont("fixture-no-font.fnt")
    {
        symbols['X'] = 1;
        symbols[' '] = 2;
        InternalPTR = &data;
        field_18 = data.Stride;
        field_1C = data.Lines;
        Make_Missing_Char();
        SetColor(Ink);
        SetShadowColor(0x001f);
    }
    ~Font() override { InternalPTR = nullptr; }
};

bool Check(bool ok, const char* message)
{
    if (!ok) std::fprintf(stderr, "%s\n", message);
    return ok;
}

bool Draw(Font& font, BitText& text, Surface* dest)
{
    font.Bounds = {10, 1, 29, 21};
    font.Lock(dest);
    font.Set_Tab_Origin(4);
    font.Set_Tab_Width(8);
    const bool advance = font.Blit('X', 1, 0, -1) == 14        // skip nine bits and one row
        && font.Blit('X', 2, 5, 0x07e0) == 15                  // skip exactly one byte
        && font.Blit('X', 7, 10, 0) == 20                      // black ink, span two bytes
        && font.Blit('X', 27, 20, -1) == 40                    // bottom/right clipping
        && font.Blit('X', 31, 2, -1) == 44                     // fully outside
        && font.Blit('\t', 7, 7, -1) == 12;
    font.UnLock(dest);
    if (!Check(advance, "clipping or tab changed the next character position")) return false;
    font.Bounds = {};
    const bool styles = text.Print(&font, dest, L"X ?", 0, 15, 0, 0) == 33
        && text.PrintBold(&font, dest, L"X", 15, 1, 0) == 30
        && text.DrawShadow(&font, dest, L"X", 14, 6, 0, 0, 0, 0, 0);
    font.SetClipMode(false);
    const int next = text.PrintChar(&font, dest, 'X', 0, 20);
    font.SetClipMode(true);
    return Check(styles && next == 13 && font.Color == Ink && font.State_2C == 1,
        "style pass changed spacing or font state");
}

bool Read(Surface& surface, Pixels& out)
{
    const auto* pixels = static_cast<const unsigned short*>(surface.Lock());
    if (!pixels) return false;
    for (int y = 0; y < Height; ++y) {
        std::memcpy(out.data() + Width * y, pixels + y * (surface.Stride() / 2), Width * 2);
    }
    surface.Unlock();
    return true;
}

bool Render(ID3D11Device& device, ID3D11DeviceContext& context, Surface& visible, const Pixels& expected)
{
    SpriteLockScope lock(&visible);
    const auto* pixels = visible.Lock();
    if (!pixels) return false;
    Dx11SpriteRaster raster;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, {},
        {pixels, static_cast<std::size_t>(visible.Stride()), published.depth, published.alpha}};
    ID3D11ShaderResourceView* scene{};
    if (published.actors.Empty()) {
        scene = raster.Render(device, context, input);
        visible.Unlock();
    } else {
        if (!ReplayActorFrame(visible, input, [] {}, [&](const SpriteRasterInput& owned) {
                scene = raster.Render(device, context, owned);
                return scene;
            })) return false;
    }
    if (!scene) return false;

    // Readback is confined to this off-screen comparison.
    ComPtr<ID3D11Resource> result;
    scene->GetResource(result.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer, staging;
    if (FAILED(result.As(&buffer))) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    if (FAILED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    bool ok = true;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto value = static_cast<const unsigned*>(mapped.pData)[i];
        if (value == (Z << 16 | expected[i]) && !published.alpha.empty() && published.alpha[i] == 0) continue;
        std::fprintf(stderr, "pixel %zu,%zu expected %04x/%04x, got %08x\n",
            i % Width, i / Width, Z, expected[i], value);
        ok = false;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return ok;
}

bool Verify_Frame(ID3D11Device& device, ID3D11DeviceContext& context, Surface& target,
    Surface& visible, const Pixels& expected)
{
    Pixels actual{}, blank;
    blank.fill(Background);
    const auto count = batch.pending.size();
    {
        SpriteLockScope inspect(&target);
        if (!Read(target, actual) || !Check(actual == blank, "GPU path also painted the CPU surface")) return false;
        SpriteCopyScope copy(&visible, Area, &target, Area);
        if (!visible.Blit_From(Area, target, Area)) return false;
        copy.Commit();
    }
    if (!Check(published.commands.size() == count, "copy dropped queued draws")
        || !Check(Render(device, context, visible, expected), "GPU raster mismatch")) return false;
    if (!Read(visible, actual) || !Check(expected == actual, "published CPU replay differs")) return false;
    Flush_Sprite_Batch();
    if (!Read(target, actual) || !Check(expected == actual, "pending CPU replay differs")) return false;
    batch.frameActive = false;
    Clear_Batch();
    return true;
}

bool Check_Extension_Raster(ID3D11Device& device, ID3D11DeviceContext& context, Surface& target, Surface& visible)
{
    using namespace YR::ECS;
    const Rect clip(3, 4, 13, 11), ink(5, 6, 5, 2);
    constexpr std::array<unsigned short, 10> correct{
        0x001f, 0x001f, 0xabf1, 0x7a90, 0x0bfc, 0x0000, 0xe5c5, 0x001f, 0x10ba, 0x1106};
    Pixels expected{}, actual{};
    expected.fill(Background);
    for (int i = 0; i < 10; ++i) expected[(6 + i / 5) * Width + 5 + i % 5] = correct[i];
    const ActorFrame source{{WorldLifetime(), 0}, 17, Frame, 0, 0, Width, Height};
    const auto draw = [&](bool capture) {
        batch.frameActive = false;
        Clear_Batch();
        target.Fill_Rect(Area, Background);
        batch.frameActive = capture;
        localLights.Begin(unsigned(Frame));
        {
            ActorPassScope body(&source, ActorPass::Body);
            if (capture ? !Try_Queue_Fill(target, ink, 0x001f) : !target.Fill_Rect(ink, 0x001f)) return false;
        }
        ActorPassScope marker(&source, ActorPass::Status);
        std::uint32_t rgba[] = {0x00ff8000u, 0x01abcdefu, 0x7fc431a8u, 0x80f5a312u, 0xfe0b7de0u,
            0xff000000u, 0xffe4b828u, 0x0095ddccu, 0x40445566u, 0xd310290fu};
        YR_BRasterV1 tile{sizeof(tile), 2, 2, 5, 2, 10, rgba};
        std::uint64_t budget = 11;
        const auto submit = [&] { return Submit_Extension_Raster(target, clip, &tile, budget); };
        tile.struct_size--;
        if (submit()) return false;
        tile.struct_size++;
        tile.count = 9;
        if (submit()) return false;
        tile.count = 10;
        tile.x = 9;
        if (submit()) return false;
        tile.x = 2;
        if (budget != 11 || !submit() || budget != 1 || submit() || budget != 1) return false;
        // A real provider can immediately reuse the same stack storage.
        std::memset(rgba, 0xff, sizeof rgba);
        rgba[0] = 0x80f7e14du;
        tile = {sizeof(tile), 4, 2, 1, 1, 1, rgba};
        if (!submit() || budget || submit()) return false;
        rgba[0] = 0;
        if (!capture) return batch.pending.empty();
        return batch.pending.size() == 3 && batch.pending[1].command.mode == SceneRasterMode::ExtensionArgb &&
            batch.pending[1].actorPass == ActorPass::Status && batch.pending[1].afterWorld &&
            !batch.pending[1].command.depthWrite && batch.pending[2].actorPass == ActorPass::Status;
    };
    if (!Check(draw(false) && Read(target, actual) && actual == expected, "immediate extension ARGB") ||
        !Check(draw(true) && !activeActorDraw, "borrowed extension tile order or budget") ||
        !Verify_Frame(device, context, target, visible, expected)) return false;

    // A later CPU consumer must get the merged colors, even if the next
    // tile loses its GPU path while a preceding one is still queued.
    target.Fill_Rect(Area, Background);
    batch.frameActive = true;
    std::uint32_t pixel = 0xff0000ffu;
    YR_BRasterV1 tile{sizeof(tile), 2, 2, 1, 1, 1, &pixel};
    std::uint64_t budget = 2;
    if (!Submit_Extension_Raster(target, clip, &tile, budget) || batch.pending.size() != 1) return false;
    pixel = 0x80f5a312u;
    auto* alpha = AlphaBuffer;
    AlphaBuffer = nullptr;
    const bool ok = Submit_Extension_Raster(target, clip, &tile, budget);
    AlphaBuffer = alpha;
    if (!Check(ok && !budget && batch.pending.empty() && Read(target, actual) &&
        actual[6 * Width + 5] == 0x7a90, "overlapping CPU fallback lost the earlier extension tile")) return false;
    // Tactical owns one outer lock. A reader inside it must first see the
    // queued tile, then observe all writes until its own pointer is released.
    {
        SpriteLockScope outer(&target);
        if (!target.Lock()) return false;
    }
    bool nested = false;
    budget = 3;
    const Point2D point(clip.X + tile.x, clip.Y + tile.y);
    {
        PrimitiveBatchScope primitives(&target);
        pixel = 0xff0000ffu;
        const bool queued = Submit_Extension_Raster(target, clip, &tile, budget) &&
            batch.pending.size() == 1 && batch.pending.front().command.mode == SceneRasterMode::ExtensionArgb;
        if (const auto* ptr = static_cast<const unsigned short*>(target.Lock(point))) {
            pixel = 0xff00ff00u;
            nested = queued && *ptr == 0x001f && batch.pending.empty() &&
                Submit_Extension_Raster(target, clip, &tile, budget) && *ptr == 0x07e0 && batch.pending.empty();
            target.Unlock();
        }
    }
    target.Unlock();
    if (!Check(nested, "tactical lock or nested pixel reader lost extension ordering")) return false;

    // A single lock outside the tactical scope belongs to a real consumer.
    const auto* borrowed = static_cast<const unsigned short*>(target.Lock(point));
    if (!borrowed) return false;
    pixel = 0xff000000u;
    const bool immediate = *borrowed == 0x07e0 && Submit_Extension_Raster(target, clip, &tile, budget) &&
        !*borrowed && !budget && batch.pending.empty();
    target.Unlock();
    if (!Check(immediate, "extension wrote behind borrowed pixels")) return false;
    batch.frameActive = false;
    Clear_Batch();
    std::puts("PASS: copied extension ARGB, marker order, budget, visibility, 565/Z, tactical lock and CPU reads.");
    return true;
}

bool Check_Fills(ID3D11Device& device, ID3D11DeviceContext& context, Font& font, BitText& text,
    Surface& target, Surface& visible, bool withGlyph)
{
    // First frame calls the queue directly, then use the public surface entry
    // inside a frame containing both glyphs and fills.
    const auto draw = [&](bool direct) {
        const auto fill = [&](const Rect& bounds, unsigned short color) {
            return direct ? Try_Queue_Fill(target, bounds, color) : target.Fill_Rect(bounds, color);
        };
        // CPU uses a relative rectangle in a nonzero clip window. The queue
        // accepts only its absolute, already clipped intersection.
        const bool clipped = direct ? Try_Queue_Fill(target, Rect(5, 4, 12, 4), 0x001f)
            : target.Fill_Rect(Rect(5, 4, 12, 6), Rect(-3, -1, 21, 5), 0x001f);
        if (!clipped) return false;
        if (withGlyph && text.PrintChar(&font, &target, 'X', 5, 4) != 18) return false;
        return fill(Rect(11, 4, 4, 2), 0x07e0) && fill(Rect(11, 4, 4, 2), 0)
            && fill(Rect(11, 4, 1, 1), 0xffe0) && fill(Rect(Width - 1, Height - 1, 1, 1), 0xffff);
    };

    Pixels expected{};
    target.Fill_Rect(Area, Background);
    if (!draw(false) || !Read(target, expected)
        || !Check(expected[4 * Width + 4] == Background && expected[4 * Width + 5] == (withGlyph ? Ink : 0x001f)
            && expected[4 * Width + 6] == 0x001f && expected[4 * Width + 11] == 0xffe0
            && expected[4 * Width + 12] == 0 && expected[8 * Width + 5] == Background
            && expected.back() == 0xffff, "invalid CPU reference for overlapping fills")) return false;
    target.Fill_Rect(Area, Background);
    batch.frameActive = true;
    for (const Rect& invalid : {Rect(0, 0, 0, 1), Rect(1, 1, 1, 0), Rect(1, 1, -1, 1),
            Rect(-1, 0, 2, 1), Rect(0, -1, 1, 2), Rect(Width - 1, 0, 2, 1), Rect(0, Height - 1, 1, 2)}) {
        if (!Check(!Try_Queue_Fill(target, invalid, Ink) && batch.pending.empty(),
            "empty or out-of-bounds fill entered the queue")) return false;
    }
    if (!draw(!withGlyph) || !Check(batch.pending.size() == (withGlyph ? 6u : 5u), "missing fill command")) return false;
    for (std::size_t i = 0; i < batch.pending.size(); ++i) {
        const auto& pending = batch.pending[i];
        const auto mode = withGlyph && i == 1 ? SceneRasterMode::GlyphMask : SceneRasterMode::Solid;
        if (!Check(pending.command.mode == mode && !pending.command.depthWrite && pending.target.surface == &target,
            "wrong fill order or depth mode")) return false;
    }
    return Verify_Frame(device, context, target, visible, expected);
}

bool Check_Changes(Surface& target, Surface& visible, ZBuffer& depth, ABuffer& alpha)
{
    auto publish = [&]() {
        batch.frameActive = true;
        if (!Try_Queue_Fill(target, Rect(0, 0, 1, 1), Ink)) return false;
        SpriteCopyScope copy(&visible, Area, &target, Area);
        if (!copy.Copy_Visible_Base()) return false;
        copy.Commit();
        Clear_Batch();
        batch.frameActive = false;
        return published.commands.size() == 1;
    };
    const auto same = [](ScenePlaneRect a, ScenePlaneRect b) {
        return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
    };
    auto& changes = published.changes;
    const ScenePlaneRect full{0, 0, Width, Height};
    target.Fill_Rect(Area, Background);
    if (!publish() || !Check(same(changes.color, full) && same(changes.depth, full) &&
        same(changes.alpha, full), "first scene missing full input")) return false;
    // Emulate one successful submission, then omit the next two presentations.
    changes = {0, 11};
    if (!publish() || !Check(same(changes.color, {}) && same(changes.depth, {}) &&
        same(changes.alpha, {}), "static scene requested new plane uploads")) return false;
    target.Fill_Rect(Rect(7, 9, 1, 1), Ink);
    *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({4, 3})) = 31;
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({12, 5})) = 17;
    if (!publish() || !Check(same(changes.color, {7, 9, 8, 10}) && same(changes.depth, {4, 3, 5, 4}) &&
        same(changes.alpha, {12, 5, 13, 6}), "isolated writes damaged another plane")) return false;
    target.Fill_Rect(Rect(Width - 1, Height - 1, 1, 1), 1);
    if (!publish() || !Check(changes.previousRevision == 11 && same(changes.color, {7, 9, Width, Height}) &&
        same(changes.depth, {4, 3, 5, 4}) && same(changes.alpha, {12, 5, 13, 6}),
        "skipped presentation lost an earlier update")) return false;
    changes = {0, 12};
    visible.Fill_Rect(Rect(8, 11, 1, 1), 123);
    if (!Check(same(changes.color, {8, 11, 9, 12}) && !published.commands.empty(),
        "visible write outside the scene was lost")) return false;
    {
        std::unique_ptr<DSurface> side(DSurface::Create_Memory_Surface(4, Height));
        if (!side) return false;
        SidebarSurface = side.get();
        const Rect left(1, 0, 4, Height), right(Width - 4, 0, 4, Height);
        const Rect src = side->Get_Rect();
        side->Fill_Rect(src, Background);
        batch.frameActive = true;
        const bool stable = visible.Blit_From(left, *side, src) && same(changes.color, {8, 11, 9, 12});
        side->Fill_Rect(Rect(2, 13, 1, 1), Ink);
        const bool updated = visible.Blit_From(left, *side, src) && same(changes.color, {3, 11, 9, 14});
        changes = {0, 13};
        const bool rightSide = visible.Blit_From(right, *side, src) &&
            same(changes.color, {Width - 2, 13, Width, Height});
        changes = {0, 14};
        const bool repeated = visible.Blit_From(right, *side, src) && same(changes.color, {});
        batch.frameActive = false;
        SidebarSurface = nullptr;
        if (!Check(stable && updated && rightSide && repeated && !published.commands.empty(),
            "side copy lost earlier damage or uploaded an unchanged sidebar")) return false;
    }
    Pixels actual{};
    if (!Read(visible, actual) || !Check(actual[0] == Ink && actual[9 * Width + 7] == Ink &&
        actual[11 * Width + 8] == 123 && actual[13 * Width + 3] == Ink &&
        actual[13 * Width + Width - 2] == Ink && actual.back() == Background && published.commands.empty(),
        "published replay used a stale base")) return false;
    depth.Fill(Z);
    alpha.Fill(0);
    if (!publish() || !Check(changes.previousRevision == 0 && same(changes.depth, full) &&
        same(changes.alpha, full), "replay retained invalid plane history")) return false;
    Forget_Sprite_Surface(&visible);
    return true;
}

bool Check_Vector(ID3D11Device& device, ID3D11DeviceContext& context, Font& font,
    Surface& target, Surface& visible)
{
    using namespace YR::Text;
    if (!Check(!Open(nullptr, L"missing-vector-font.ttf", 0, 400), "invalid file accepted")) return false;
    wchar_t path[MAX_PATH];
    if (!GetWindowsDirectoryW(path, MAX_PATH) || wcscat_s(path, L"\\Fonts\\arial.ttf")) return false;
    if (!Check(Open(nullptr, path, 0, 400), "private TTF face")) return false;
    const auto* a = Lookup('A', 0, 16);
    if (!Check(a && a->alpha && a->width && Lookup('A', 0, 16) == a, "cache hit")) return false;
    for (unsigned c = 256; c < 2400; ++c) Lookup(static_cast<wchar_t>(c), 12, 16);
    if (!Check(Lookup('A', 0, 16) && !Lookup(0xffff, 0, 16) && !Lookup(0xd800, 0, 16),
        "eviction and missing characters")) return false;
    if (!Check(Open(L"Segoe UI", L"", 0, 400, true), "system face")) return false;
    auto* saved = BitFont::Instance;
    BitFont::Instance = &font;
    font.data.FontHeight = 16;
    font.Bounds = {2, 3, 26, 15};
    {
        // Draw an actual DirectWrite glyph through the same clipped BSurface
        // lock as a retained vector tooltip, including its second row plane.
        constexpr unsigned short ink = 0xf986, key = 0xf81f;
        std::array<unsigned short, Width*2*Height> pixels{};
        BSurface tip(Width*2, Height, 2, pixels.data());
        tip.Fill(key);
        TooltipGlyphScope capture(pixels.data());
        font.Lock(&tip);
        font.Blit('X', 0, 0, ink);
        font.UnLock(&tip);
        const auto* glyph = Lookup('X',12,16);
        if (!glyph || !glyph->alpha) return false;
        bool edge = false;
        for (int y=0; y<Height; ++y) for (int x=0; x<Width; ++x) {
            const auto at = y*Width*2+x;
            unsigned a = x>=2 && x<glyph->width && y>=3 && y<glyph->height ?
                glyph->alpha[y*glyph->width+x] : 0;
            if (pixels[at]!=(a ? ink : key) || pixels[at+Width]!=(a ? a : key))
                return Check(false,"tooltip glyph clip, color and coverage");
            edge |= a>0 && a<255;
        }
        if (!Check(edge,"tooltip has antialiased samples")) return false;
    }
    const auto paint = [&] {
        font.Lock(&target);
        const bool ok = font.Blit('X', 0, 0, Ink) == 13 && font.Blit('X', 15, 3, 0) == 28
            && font.Blit(' ', 0, 1, Ink) == 7 && font.Char_Pixel_Width('X') == 12
            && font.Char_Pixel_Width('W') > 0;
        font.UnLock(&target);
        return ok;
    };
    Pixels expected{};
    target.Fill_Rect(Area, Background);
    if (!paint() || !Read(target, expected)) return false;
    bool blended = false;
    for (int y = 0; y < Height; ++y) for (int x = 0; x < Width; ++x) {
        auto pixel = expected[y * Width + x];
        if ((x < 2 || x > 26 || y < 3 || y > 15) && pixel != Background) return false;
        if (pixel && pixel != Background && pixel != Ink) blended = true;
    }
    target.Fill_Rect(Area, Background);
    batch.frameActive = true;
    if (!Check(blended && paint() && batch.pending.size() == 2 &&
        batch.pending[0].command.mode == SceneRasterMode::GlyphAlpha, "clipped grayscale commands")) return false;
    Close(); // Every queued row must survive destruction of its face and cache.
    BitFont::Instance = saved;
    font.data.FontHeight = 4;
    font.Bounds = {};
    if (!Verify_Frame(device, context, target, visible, expected)) return false;
    std::puts("PASS DirectWrite TTF, system face, cache eviction, clipping and GPU/CPU grayscale");
    return true;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    ColorSetup::Set_RGB565();
    Font font;
    BitText text;
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!target || !visible) return false;
    ZBuffer depth(Area);
    ABuffer alpha(Area);
    depth.Fill(Z);
    alpha.Fill(0);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    LogicalSurface = CompositeSurface = target.get();
    VisibleSurface = visible.get();
    if (!Check_Changes(*target, *visible, depth, alpha)) return false;
    if (!Check_Vector(device, context, font, *target, *visible)) return false;
    if (!Check_Extension_Raster(device, context, *target, *visible)) return false;

    Pixels expected{}, actual{};
    target->Fill_Rect(Area, Background);
    if (!Draw(font, text, target.get()) || !Read(*target, expected)
        || !Check(expected[Width + 10] == Ink && expected[5 * Width + 10] == 0x07e0
            && expected[10 * Width + 14] == 0 && expected[15 * Width + 14] == Background
            && expected[15 * Width + 21] == (Ink ^ 0x5555), "invalid CPU glyph reference")) return false;

    target->Fill_Rect(Area, Background);
    batch.frameActive = true;
    if (!Draw(font, text, target.get()) || !Check(batch.pending.size() == 12, "missing glyph command")) return false;
    for (const auto& draw : batch.pending) {
        if (draw.command.mode != SceneRasterMode::GlyphMask || draw.command.depthWrite
            || draw.target.depth || draw.target.alpha || draw.target.surface != target.get()) return false;
    }
    font.masks[0][1] ^= 0xff; // queued data must outlive a mutable font
    if (!Verify_Frame(device, context, *target, *visible, expected)) return false;
    font.masks[0][1] ^= 0xff;
    if (!Check_Fills(device, context, font, text, *target, *visible, false)
        || !Check_Fills(device, context, font, text, *target, *visible, true)) return false;

    // A caller holding pixels must see an immediate fill through its existing lock.
    batch.frameActive = true;
    const auto* held = static_cast<const unsigned short*>(target->Lock());
    if (!held) return false;
    const bool immediate = target->Fill_Rect(Rect(0, 0, 1, 1), Ink) && held[0] == Ink && batch.pending.empty();
    target->Unlock();
    batch.frameActive = false;
    if (!Check(immediate, "a locked surface received a deferred fill")) return false;

    // Losing eligibility after borrowing the lock must materialize the earlier
    // overlapping command first. The later color must win at each set bit.
    target->Fill_Rect(Area, Background);
    batch.frameActive = true;
    font.Lock(target.get());
    font.Blit('X', 2, 1, 0x07e0);
    if (!Check(batch.pending.size() == 1, "first glyph was not deferred")) return false;
    AlphaBuffer = nullptr;
    font.Blit('X', 2, 1, Ink);
    font.UnLock(target.get());
    if (!Check(batch.pending.empty(), "fallback left an older overlapping glyph")
        || !Read(*target, actual) || actual[Width + 2] != Ink) return false;
    AlphaBuffer = &alpha;
    DepthBuffer = nullptr;
    if (text.PrintChar(&font, target.get(), 'X', 3, 1) != 16 || !batch.pending.empty()) return false;
    batch.frameActive = false;
    Clear_Batch();
    LogicalSurface = CompositeSurface = nullptr;
    VisibleSurface = nullptr;
    AlphaBuffer = nullptr;
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    YR::Simd::Initialize("Auto");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;
    if (!Run(*device.Get(), *context.Get())) return 1;
    std::printf("PASS %s: BitFont, solid fills, point coverage, RGB565/Z, publication, replay and fallback.\n", argv[1]);
    return 0;
}
