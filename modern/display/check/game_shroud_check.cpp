// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture game_shroud_check with an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rect.h"
#include "alphashp.h"
#include "cell.h"
#include "tactical.h"
#include "blit.h"
#include "bsurface.h"
#include "dsurface.h"
#include "msanim.h"
#include "rlerle.h"
#include "blitblit.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include "simd/planes.h"
#include "terrain/dx11_tile.h"
#include "display/dx11_presenter.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
#include "game/gpu_world_frame.h"
#include "game/extensions/extension_host.h"
#include "game/extensions/extension_discovery.h"
#include "game/common_scenario.h"
#include "display/render_pass.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef YR_DX11_SHROUD_CHECK
namespace YR::Display {
extern thread_local std::size_t shroudUploadBytes;
}
#endif

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 81, Height = 27, Top = 3, MaskWidth = 67, MaskHeight = 19;
constexpr unsigned short Background = 0x39e7;
const Rect Scene(0, 0, Width, Height), View(0, Top, MaskWidth, MaskHeight);
using Pixels = std::array<unsigned, Width * Height>;
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #condition); return false; } } while (false)

struct Shape {
    SHPFile file{};
    std::array<unsigned char, MaskWidth * MaskHeight> pixels;

    explicit Shape(unsigned char value)
    {
        file.Count = 1;
        auto& frame = file.Frames[0];
        frame.Width = file.Width = MaskWidth;
        frame.Height = file.Height = MaskHeight;
        frame.Offset = static_cast<int>(reinterpret_cast<char*>(pixels.data()) - reinterpret_cast<char*>(&file));
        pixels.fill(value);
        pixels[1] = 0xfe;
        pixels[3] = 0;
        pixels[5] = 255;
    }
};

void Draw(ABuffer& alpha, Shape& cover, Shape& fog)
{
    Raster::DrawShroudFrame(alpha, cover.file, 0, View.Top_Left(), View, Top);
    Raster::DrawFogFrame(alpha, fog.file, 0, {-1, Top}, View, Top);
    Raster::ClearShroudRect(alpha, {31, 8, 5, 2});
    Raster::DrawFogFrame(alpha, fog.file, 0, {2, Top}, Rect(32, Top + 8, 6, 6), Top);
}

Pixels Expected_Plane(ABuffer& reference, const Rect& source = View, const Rect& mapped = View)
{
    Pixels expected;
    expected.fill(0xffff0000u | Background);
    for (int y = 0; y < source.Height; ++y) {
        for (int x = 0; x < source.Width; ++x) {
            const auto address = reference.Get_Buffer_Offset({x + source.X, y + source.Y - Top});
            expected[(y + mapped.Y) * Width + x + mapped.X] =
                0xffffab00u | *reinterpret_cast<const unsigned short*>(address);
        }
    }
    return expected;
}

bool Queue_Plane(const Rect& area = View)
{
    std::array<unsigned short, 256> shades{};
    static std::array<unsigned short, 65536> palette{};
    for (unsigned i = 0; i < shades.size(); ++i) {
        shades[i] = static_cast<unsigned short>(i << 8);
        palette[shades[i] | 7] = static_cast<unsigned short>(0xab00 | i);
    }
    std::array<unsigned char, MaskWidth * MaskHeight> indices;
    indices.fill(7);
    TerrainBatchScope terrain(CompositeSurface);
    TerrainCaptureGuard capture(*CompositeSurface, true);
    auto* pixels = static_cast<unsigned short*>(CompositeSurface->Lock(area.Top_Left()));
    CHECK(pixels && capture);
    const TerrainDraw draw{CompositeSurface, pixels, CompositeSurface->Stride(), indices.data(), nullptr,
        nullptr, 0, reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer,
            {area.X, area.Y - Top}, area.Width, area.Height, true)), MaskWidth, 0, shades.data(), palette.data(), 65536};
    CHECK(Try_Queue_Terrain_Extra(draw, area, MaskWidth));
    CompositeSurface->Unlock();
    return true;
}

bool Publish_Plane(const Rect& source, const Rect& mapped, bool gpu)
{
    CHECK(Queue_Plane(Intersect(source, View)));
    CHECK(Shroud_Deferred() == gpu);
    SpriteCopyScope copy(VisibleSurface, mapped, CompositeSurface, source);
    CHECK(Shroud_Deferred() == gpu);
    CHECK(VisibleSurface->Blit_From(mapped, *CompositeSurface, source));
    CHECK(Shroud_Deferred() == gpu);
    copy.Commit();
    CHECK(published.commands.size() == 1 && bool(published.shroud.Source()) == gpu);
    CHECK(!gpu || published.alpha.empty());
    return true;
}

bool Check_Shroud_Loan()
{
    PublishedShroud producer, consumer;
    std::array<unsigned short, Width * Height> expected{}, actual{};
    published.shroud.Replay(expected, Width);
    published.shroud.Lend_To(producer);
    CHECK(published.shroud.Source() && producer.Source());
    producer.Lend_To(consumer);
    CHECK(producer.Source() && consumer.Source());
    consumer.Replay(actual, Width);
    CHECK(actual == expected);
    producer.Restore_From(consumer);
    CHECK(producer.Source() && !consumer.Source());
    published.shroud.Restore_From(producer);
    CHECK(published.shroud.Source() && !producer.Source());

    // Rebinding the same image at a different position must retain the new
    // placement, rather than restoring the older consumer's binding.
    published.shroud.Lend_To(producer);
    producer.Lend_To(consumer);
    CHECK(producer.Capture(View, View + Point2D{1, 0}));
    std::array<unsigned short, Width * Height> shifted{};
    producer.Replay(shifted, Width);
    producer.Restore_From(consumer);
    actual.fill(0);
    producer.Replay(actual, Width);
    CHECK(actual == shifted && !consumer.Source());
    producer.Reset();

    // Device invalidation preserves the CPU picture while invalidating any
    // returning device cache. A reset cannot resurrect the old picture.
    published.shroud.Lend_To(producer);
    producer.Lend_To(consumer);
    producer.Release_Device();
    producer.Restore_From(consumer);
    CHECK(producer.Source() && !consumer.Source());
    producer.Replay(actual, Width);
    CHECK(actual == expected);
    producer.Lend_To(consumer);
    producer.Reset();
    consumer.Replay(actual, Width);
    CHECK(actual == expected);
    producer.Restore_From(consumer);
    CHECK(!producer.Source() && !consumer.Source() && published.shroud.Source());
    return true;
}

bool Check_Replay(const Pixels& expected, bool fail)
{
    std::array<unsigned short, Width * Height> replay;
    replay.fill(Background);
    if (fail) {
        Dx11Presenter unavailable;
        Rgb565FrameView frame{replay.data(), Width, Height, Width * sizeof(unsigned short)};
        long result = S_OK;
        CHECK(!Try_Present_Sprites(unavailable, frame, true, result));
        CHECK(FAILED(result) && frame.pixels == published.fallback.data() && published.commands.empty());
        std::memcpy(replay.data(), frame.pixels, sizeof(replay));
    } else {
        Replay_Published(replay.data(), Width);
    }
    for (std::size_t i = 0; i < expected.size(); ++i) CHECK(replay[i] == (expected[i] & 0xffff));
    return true;
}

bool Check_Unlit_Copies()
{
    // A HUD window can extend beyond the tactical ring. These SHP formats never consume alpha.
    std::array<unsigned short, 256> palette{};
    palette[2] = 0x5151;
    std::array<unsigned char, 2> raw{2, 2};
    alignas(unsigned short) std::array<unsigned char, 4> rle{4, 0, 2, 2};
    BSurface indexed(2, 1, 1, raw.data()), encoded(2, 1, 1, rle.data());
    BSurface target(Width, Height, 2);
    const Rect rect(MaskWidth + 1, 0, 2, 1);
    CHECK(Bit_Blit(target, rect, indexed, indexed.Get_Rect(), BlitTransXlat<unsigned short>(palette.data())));
    CHECK(Shroud_Deferred());
    CHECK(Bit_Blit(target, rect, indexed, indexed.Get_Rect(), BlitPlainXlat<unsigned short>(palette.data())));
    CHECK(Shroud_Deferred());
    palette[2] = 0x1234;
    CHECK(RLE_Blit(target, rect, encoded, encoded.Get_Rect(), RLEBlitTransXlat<unsigned short>(palette.data())));
    CHECK(Shroud_Deferred());
    auto* row = static_cast<unsigned short*>(target.Lock(rect.Top_Left()));
    CHECK(row[0] == palette[2] && row[1] == palette[2]);
    target.Unlock();
    return true;
}

bool Compare_GPU(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context,
    const Pixels& expected, unsigned revision, bool extension = false, Pixels* external = nullptr, bool seal = false)
{
    SpriteLockScope lock(VisibleSurface);
    const auto* pixels = VisibleSurface->Lock();
    CHECK(pixels);
    auto* mask = published.shroud.Source();
    // Deliberately empty alpha damage on a switch back to CPU. The texture must still be restored.
    const NativeSceneChanges changes{revision, revision - 1, {}, {}, {}};
    SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
        published.bytes, published.tables, {}, {pixels, static_cast<std::size_t>(VisibleSurface->Stride()),
        published.depth, mask ? std::span<const unsigned short>{} : published.alpha, changes, mask}};
    if (extension) {
        input.planes.world = published.World_Rect();
        input.render = &published.render;
    }
    ID3D11ShaderResourceView* scene = nullptr;
    if (seal) {
        // Both sides retain an immutable CPU image. Only the sealed source
        // owns the device cache being resolved for this frame.
        WorldFrameSlot slot;
        const auto saved = published.changes;
        published.changes = changes;
        HRESULT result = E_ABORT;
        const Rgb565FrameView frame{pixels, Width, Height, input.planes.pitch};
        const bool used = slot.TrySubmit(published, frame, false, WorldFrameTarget::Current(Width, Height), result,
            [&](const SpriteRasterInput& owned, const SceneColors888*) {
                if (published.shroud.Source() != mask || !owned.planes.alphaSource ||
                    owned.planes.alphaSource == mask || !owned.planes.alpha.empty())
                    return E_FAIL;
                scene = raster.Render(device, context, owned);
                return scene ? S_OK : E_FAIL;
            });
        published.changes = saved;
        if (!used || result != S_OK || published.shroud.Source() != mask) scene = nullptr;
    } else {
        scene = raster.Render(device, context, input);
    }
    VisibleSurface->Unlock();
    if (extension) {
        CHECK(scene);
        scene = raster.Extension_View();
    }
    CHECK(scene);
    // Only the off-screen regression reads GPU output. Check all RGB565 and depth words.
    ComPtr<ID3D11Resource> resource;
    scene->GetResource(&resource);
    ComPtr<ID3D11Buffer> buffer, staging;
    CHECK(SUCCEEDED(resource.As(&buffer)));
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    CHECK(SUCCEEDED(device.CreateBuffer(&desc, nullptr, &staging)));
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    CHECK(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    if (external) {
        std::memcpy(external->data(), actual, sizeof(*external));
        context.Unmap(staging.Get(), 0);
        return true;
    }
    const bool ok = !std::memcmp(expected.data(), actual, sizeof(expected));
    if (!ok) {
        const auto mismatch = std::mismatch(expected.begin(), expected.end(), actual);
        const auto index = static_cast<int>(mismatch.first - expected.begin());
        std::fprintf(stderr, "revision %u pixel (%d,%d) CPU=%08x GPU=%08x\n",
            revision, index % Width, index / Width, *mismatch.first, *mismatch.second);
    }
    context.Unmap(staging.Get(), 0);
    CHECK(ok);
    return true;
}

// Optional end-to-end route through the actual game service publisher, DLL,
// world copy, CPU/deferred shroud, embedded raster, revoke and native replay.
bool Check_Render_Extension(ID3D11Device& device, ID3D11DeviceContext& context, bool warp)
{
    const auto* peer = _wgetenv(L"YR_TEST_RENDER_PEER");
    const bool external = peer && *peer;
    const auto* path = external ? peer : _wgetenv(L"YR_TEST_RENDER_DLL");
    if (!path || !*path) return true;
    auto& module = GameExtensions::GameModule();
    std::vector<std::wstring> group;
    // Opt in to the normal configured DLL loader only when all local
    // participants are explicitly selected. A primary-only retry must fail
    // the interoperability check, even if the renderer itself survived.
    const auto* configured = _wgetenv(L"YR_TEST_RENDER_GROUP");
    if (external && configured && !std::wcscmp(configured, L"auto")) {
        const auto* primary = _wgetenv(L"YR_X64_EXTENSION");
        const auto* others = _wgetenv(L"YR_X64_EXTENSIONS");
        CHECK((!primary || !*primary) && (!others || !*others));
        CHECK(!GameExtensions::Discovery::BesideExecutable(group));
        CHECK(std::ranges::find(group, path) != group.end());
    } else if (external && configured && !std::wcscmp(configured, L"1")) {
        const auto* primary = _wgetenv(L"YR_X64_EXTENSION");
        const auto* others = _wgetenv(L"YR_X64_EXTENSIONS");
        CHECK(primary && *primary && others && *others);
        group.emplace_back(primary);
        std::wstring list(others);
        for (std::size_t pos = 0; pos < list.size();) {
            const auto end = list.find(L';', pos);
            group.push_back(list.substr(pos, end - pos));
            if (end == std::wstring::npos) break;
            pos = end + 1;
        }
        CHECK(group.size() > 1 && std::ranges::find(group, path) != group.end());
    }
    if (!group.empty()) {
        for (const auto& file : group) CHECK(!file.empty() && !GetModuleHandleW(file.c_str()));
        module.Load_Configured();
        for (const auto& file : group) CHECK(GetModuleHandleW(file.c_str()));
    } else if (const auto* error = module.Load(path)) {
        std::fprintf(stderr, "Render sample: %s\n", error);
        return false;
    }
    CHECK(prepareWorldPasses);
    const auto oldState = YR::Common::Detail::current;
    const auto oldCamera = waterCamera;
    YR::Common::Detail::current = {51, YR::Common::Phase::Running, 0};
    waterCamera = {123, -67, 0, 0, 0, false, 37};
    waterCamera.screenWidth = 2*MaskWidth;
    waterCamera.screenHeight = 2*MaskHeight;
    waterCamera.theater = YR_RENDER_TEMPERATE;
    RenderDevicePublication live;
    live.Publish(true, warp);
    Dx11SpriteRaster raster;
    ABuffer reference(View);
    Shape cover(127);
    cover.pixels[7] = 45;
    Pixels prior{};
    for (bool gpu : {false, true}) {
        Clear_Batch();
        batch.frameActive = false;
        CHECK(CompositeSurface->Fill_Rect(Scene, Background) && VisibleSurface->Fill_Rect(Scene, Background));
        batch.frameActive = true;
        CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127) && reference.Fill(127));
        Raster::DrawShroudFrame(reference, cover.file, 0, View.Top_Left(), View, Top);
        {
            auto capture = Capture_Shroud(AlphaBuffer, View, gpu);
            CHECK(bool(capture) == gpu);
            Raster::DrawShroudFrame(*AlphaBuffer, cover.file, 0, View.Top_Left(), View, Top);
        }
        CHECK(Publish_Plane(Scene, Scene, gpu));
        if (gpu) CHECK(Check_Shroud_Loan());
        const auto& render = published.render;
        CHECK(render.count == 1 && render.worldEnd == 1 && render.frame.tick == 37 && render.frame.scenario == 51);
        CHECK((render.frame.native_effects & YR_RENDER_THEATER_MASK) == YR_RENDER_TEMPERATE << YR_RENDER_THEATER_SHIFT);
        CHECK(render.frame.origin_x == 123 && render.frame.origin_y == -67 && render.frame.top == Top &&
            render.frame.right == MaskWidth && render.frame.screen_width == 2*MaskWidth &&
            render.frame.screen_height == 2*MaskHeight);
        const auto native = Expected_Plane(reference);
        auto expected = native;
        if (!external) for (unsigned y=Top; y<Top+12; ++y) for (unsigned x=0; x<MaskWidth; ++x) {
            auto& pixel = expected[y*Width+x];
            if ((pixel & 255u) < 127u) continue;
            // The external SDK probe draws half-opacity cyan on visible terrain at tick 37.
            const auto blend = [pixel](unsigned shift, unsigned mask, unsigned over) {
                return (((pixel >> shift & mask) * 127 + over * 128 + 127) / 255) << shift;
            };
            pixel = 0xffff0000u | blend(11,31,0) | blend(5,63,63) | blend(0,31,31);
        }
        Pixels actual{};
        CHECK(Compare_GPU(raster,device,context,expected,gpu ? 2 : 1,true,external ? &actual : nullptr));
        if (external) {
            unsigned changed = 0;
            for (unsigned i = 0; i < actual.size(); ++i) {
                if (actual[i] == native[i]) continue;
                CHECK((actual[i] >> 16) == (native[i] >> 16));
                CHECK(i%Width < MaskWidth && i/Width >= Top && i/Width < Top + MaskHeight);
                CHECK((native[i] & 255u) >= 127u);
                ++changed;
            }
            CHECK(changed && (!gpu || actual == prior));
            if (!gpu) prior = actual;
            std::printf("External pass: %u changed pixels, shroud=%s, protected pixels and Z matched.\n",
                changed,gpu ? "deferred" : "CPU");
        }
        if (gpu) {
            module.Stop();
            CHECK(!prepareWorldPasses && !raster.Extension_View());
            for (const auto& file : group) CHECK(!GetModuleHandleW(file.c_str()));
            if (!group.empty()) std::printf("PASS configured group: all %zu DLLs loaded and released.\n", group.size());
        }
        CHECK(Check_Replay(native,false));
    }
    Shroud_Reset(*AlphaBuffer, false);
    Clear_Batch();
    batch.frameActive = false;
    waterCamera = oldCamera;
    YR::Common::Detail::current = oldState;
    std::puts("PASS external render DLL: game publication, CPU/GPU mask, composite, native replay and unload.");
    return true;
}

bool Check_Updates(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Dx11SpriteRaster raster;
    auto& alpha = *AlphaBuffer;
    ABuffer reference(View);
    Shape first(90), second(110), fog(118);
    Clear_Batch();
    CHECK(CompositeSurface->Fill_Rect(Scene, Background) && VisibleSurface->Fill_Rect(Scene, Background));
    CHECK(DepthBuffer->Fill(0xffff));
    // Start on a nonuniform software image. The 0xfe under a transparent SHP pixel
    // must be copied verbatim, not interpreted as another transparent stamp.
    CHECK(alpha.Fill(23) && reference.Fill(23));
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({1, 0})) = 0xfe;
    *reinterpret_cast<unsigned short*>(reference.Get_Buffer_Offset({1, 0})) = 0xfe;

    const Rect inset(3, Top, MaskWidth - 5, MaskHeight);
    const Point2D moves[]{{0, 0}, {0, 0}, {9, 4}, {-10, -6}, {0, 0}, {2, -2}};
    Pixels skipped{};
    for (unsigned pass = 0; pass < std::size(moves); ++pass) {
        Clear_Batch();
        const auto delta = moves[pass];
        if (delta.X || delta.Y) {
            // Both negative deltas cross the physical origin. Pan precedes
            // Capture_Shroud, just as in the separate tactical pan pass.
            reference.Pan(delta.X, delta.Y, 127);
            alpha.Pan(delta.X, delta.Y, 127);
            CHECK(Shroud_Deferred());
        }
        const Rect viewport = (pass == 1 || pass == 4) ? inset : View;
        auto& cover = (pass & 1) ? second : first;
        cover.pixels.fill(static_cast<unsigned char>(90 + 13 * pass));
        cover.pixels[1] = 0xfe;
        cover.pixels[5] = 255;
        const auto update = [&](ABuffer& target) {
            if (!pass) {
                Draw(target, cover, fog);
                return;
            }
            const auto strip = [&](const Rect& clip) {
                Raster::DrawShroudFrame(target, cover.file, 0, clip.Top_Left(), clip, Top);
            };
            if (delta.X) strip({delta.X > 0 ? MaskWidth - delta.X : 0, Top,
                std::abs(delta.X), MaskHeight});
            if (delta.Y) strip({delta.X < 0 ? -delta.X : 0, delta.Y > 0 ? Top + MaskHeight - delta.Y : Top,
                MaskWidth - std::abs(delta.X), std::abs(delta.Y)});
            // Retain the rest of the preceding image. Clear only part of the
            // overlap and darken across the CPU tile boundary twice.
            const Rect dirty(30, Top + 4, 9, 5);
            Raster::ClearShroudRect(target, {32, 5, 5, 3});
            Raster::DrawShroudFrame(target, cover.file, 0, {31, Top + 4}, dirty, Top);
            Raster::DrawFogFrame(target, fog.file, 0, {29, Top + 3}, dirty, Top);
            Raster::DrawFogFrame(target, fog.file, 0, {28, Top + 3}, dirty, Top);
            strip(Intersect(viewport, Rect(1, Top, 6, 3)));
        };
        update(reference);
        {
            auto target = Capture_Shroud(&alpha, viewport);
            CHECK(target);
            update(alpha);
        }
        cover.pixels.fill(0); // Later publications must own this version of the SHP.
        CHECK(Shroud_Deferred());
        const auto expected = Expected_Plane(reference);
        const Rect read(31, Top + 5, 2, 1);
        Shroud_Read(read);
        Shroud_Read(read);
        for (int x = read.X; x < read.X + read.Width; ++x) {
            const auto word = Shroud_Offset(alpha, {x, read.Y - Top}, 1, 1, false);
            CHECK(*reinterpret_cast<const unsigned short*>(word) == (expected[read.Y * Width + x] & 255));
        }
        CHECK(Shroud_Deferred());
        if (pass == 5) CHECK(Check_Replay(skipped, false)); // New live writes cannot change the older scene.
        CHECK(Publish_Plane(Scene, Scene, true));
        if (pass == 4) {
            skipped = expected;
            continue; // A published frame need not reach the device.
        }
        CHECK(Compare_GPU(raster, device, context, expected, pass + 1));
        CHECK(Check_Replay(expected, false));
    }

    // Republish the same live image with a cropped source and a different destination.
    Clear_Batch();
    CHECK(VisibleSurface->Fill_Rect(Scene, Background));
    const Rect source(6, Top + 2, 57, 15), mapped(17, 8, 57, 15);
    const auto cropped = Expected_Plane(reference, source, mapped);
    CHECK(Publish_Plane(source, mapped, true));
    CHECK(Compare_GPU(raster, device, context, cropped, 7));
    ComPtr<ID3D11Device> replacement;
    ComPtr<ID3D11DeviceContext> replacementContext;
    CHECK(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr,
        0, D3D11_SDK_VERSION, &replacement, nullptr, &replacementContext)));
    CHECK(Compare_GPU(raster, *replacement.Get(), *replacementContext.Get(), cropped, 7));
    CHECK(Shroud_Deferred());
    Clear_Batch();
    // A raw read must finish the entire ring, including pixels outside the last publication.
    CHECK(Expected_Plane(alpha) == Expected_Plane(reference));
    CHECK(!Shroud_Deferred() && alpha.Fill(42));
    CHECK(Check_Replay(cropped, true));
    return true;
}

bool Check_Lights(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Dx11SpriteRaster raster;
    Tactical tactical;
    TacticalRect = View;
    CellClass cell;
    cell.Set_CellID({0, 0});
    const auto center = tactical.Coord_To_Pixel_Absolute(cell.Cell_Coord());
    tactical.TacPixelX = center.X - 33;
    tactical.TacPixelY = center.Y - 10;
    const Point2D camera(tactical.TacPixelX, tactical.TacPixelY);
    const Rect empty(0, 0, 0, 0);
    Shape bright(200), dim(88), cover(179), fog(103);
    auto& frame = bright.file.Frames[0];
    frame.Left = 2;
    frame.Top = 1;
    frame.Width = 44;
    frame.Height = 15;
    AlphaShapeClass moving, fixed, shared, hidden;
    moving.ImageData = shared.ImageData = &bright.file;
    fixed.ImageData = hidden.ImageData = &dim.file;
    moving.LightFrame = fixed.LightFrame = shared.LightFrame = 0;
    moving.DrawRect = Rect(-1, 0, 48, 17) + camera;
    fixed.DrawRect = Rect(20, -2, MaskWidth, MaskHeight) + camera;
    shared.DrawRect = Rect(44, 5, 48, 17) + camera;
    hidden.DrawRect = fixed.DrawRect;
    ABuffer reference(View);
    auto& alpha = *AlphaBuffer;
    Clear_Batch();
    CHECK(CompositeSurface->Fill_Rect(Scene, Background) && VisibleSurface->Fill_Rect(Scene, Background));
    CHECK(DepthBuffer->Fill(0xffff) && alpha.Fill(127));
    // The software side runs the original AlphaShapeClass methods. No window
    // or game assets are needed: inject the same raw fog frames before each pass.
    Pixels prior{};
    for (unsigned pass = 0; pass < 7; ++pass) {
        Clear_Batch();
        Tactical::DirtyAreas.Clear();
        tactical.CellRedrawCount = 0;
        Rect clip = View, xStrip = empty, yStrip = empty;
        const auto dirty = [&](Rect world) {
            return Tactical::DirtyAreas.Add(DirtyAreaStruct(world -
                Point2D(tactical.TacPixelX, tactical.TacPixelY), true));
        };
        if (pass == 1) {
            CHECK(dirty(moving.DrawRect));
            moving.DrawRect += Point2D(13, 2);
            CHECK(dirty(moving.DrawRect));
            bright.pixels[1] = 0;
        } else if (pass == 2 || pass == 5) {
            tactical.CellRedraw[0] = &cell;
            tactical.CellRedrawCount = 1;
            clip = {7, Top + 2, 48, 16};
        } else if (pass == 3) {
            reference.Pan(-5, -3, 127);
            alpha.Pan(-5, -3, 127);
            tactical.TacPixelX -= 5;
            tactical.TacPixelY -= 3;
            xStrip = {0, Top, 5, MaskHeight};
            yStrip = {5, Top, MaskWidth - 5, 3};
            clip = {5, Top + 3, MaskWidth - 5, MaskHeight - 3};
        } else if (pass == 4) {
            moving.IsToDelete = true;
            shared.LightFrame = -1;
            CHECK(dirty(moving.DrawRect) && dirty(shared.DrawRect));
        } else if (pass == 6) {
            frame.Left = -3;
            frame.Top = -2;
            moving.IsToDelete = false;
            CHECK(dirty(moving.DrawRect));
            CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct({2, 1, 58, 17}, true)));
        }
        if (pass == 5) TacticalRect = {4, Top, MaskWidth - 5, MaskHeight};
        const auto draw = [&](ABuffer& target) {
            if (!pass) Draw(target, cover, fog);
            tactical.Render_Shroud(xStrip, yStrip, clip, !pass);
        };
        AlphaBuffer = &reference;
        draw(reference);
        AlphaBuffer = &alpha;
        const auto expected = Expected_Plane(reference);
        CHECK(expected != prior);
        prior = expected;
        {
            auto capture = Capture_Shroud(&alpha, TacticalRect);
            CHECK(capture);
            draw(alpha);
        }
        CHECK(Shroud_Deferred());
        Shroud_Read({30, Top + 5, 5, 2});
        const auto word = Shroud_Offset(alpha, {33, 6}, 1, 1, false);
        CHECK(*reinterpret_cast<const unsigned short*>(word) == (expected[(Top + 6) * Width + 33] & 255));
        CHECK(Publish_Plane(Scene, Scene, true));
        CHECK(Compare_GPU(raster, device, context, expected, pass + 1));
        CHECK(Check_Replay(expected, false));
    }
    Clear_Batch();
    Tactical::DirtyAreas.Clear();
    TacticalRect = View;
    bright.pixels.fill(0);
    dim.pixels.fill(0);
    CHECK(Expected_Plane(alpha) == prior);
    CHECK(alpha.Fill(23));
    CHECK(Check_Replay(prior, true));
    return true;
}

bool Check_Clipped_Queues()
{
    CHECK(Shroud_Deferred() && batch.pending.empty());
    std::array<unsigned short, 512> palette{};
    palette.fill(0x6abc);
    std::array<unsigned short, 256> shades{};
    std::array<unsigned char, TerrainDiamondBytes> indices{};
    const auto diamond = Prepare_Terrain_Diamond(0, Top, {0, Top, 3, 2});
    {
        TerrainBatchScope terrain(CompositeSurface);
        TerrainCaptureGuard capture(*CompositeSurface, true);
        auto* pixels = static_cast<unsigned short*>(CompositeSurface->Lock({0, Top}));
        CHECK(pixels && capture);
        const TerrainDraw draw{CompositeSurface, pixels, CompositeSurface->Stride(), indices.data(), nullptr,
            nullptr, 0, reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer, {0, 0}, 3, 2, true)),
            MaskWidth, 0, shades.data(), palette.data(), 512};
        // Even an empty corner must validate the full deferred table.
        // Exercise every lane, a partial last bank and arbitrary low bits.
        auto partial = draw;
        partial.paletteSize = 511;
        shades.fill(255);
        for (auto& shade : shades) {
            shade = 256;
            CHECK(!Try_Queue_Terrain(partial, diamond));
            shade = 255;
        }
        CHECK(Try_Queue_Terrain(partial, diamond));
        shades.back() = 511;
        CHECK(Try_Queue_Terrain(draw, diamond));
        shades.fill(0);
        auto malformed = diamond;
        malformed.rows[0] = {2, 2, 0};
        CHECK(!Try_Queue_Terrain(draw, malformed));
        CompositeSurface->Unlock();
        CHECK(batch.pending.empty() && batch.rows.empty() && batch.bytes.empty());
    }
    // The alpha viewport begins at X=4. A clipped draw may still use ring X=0.
    indices.fill(7);
    BSurface source(3, 1, 1, indices.data());
    BlitTransXlatAlphaZRead<unsigned short> lit(palette.data(), 2);
    SpriteBatchScope sprites(CompositeSurface);
    CHECK(Bit_Blit(*CompositeSurface, Rect(-1, Top, 3, 1), source, source.Get_Rect(), lit, 0, ZGRAD_GROUND, 1000));
    CHECK(batch.pending.size() == 1 && batch.pending.front().command.x == 0 &&
        batch.pending.front().command.width == 2 && Shroud_Deferred());
    CHECK(CompositeSurface->Get_Pixel({0, Top}) == 0x6abc && batch.pending.empty());
    Clear_Batch();
    return true;
}

bool Check_Offset_Ring(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Clear_Batch();
    const Rect shifted(4, Top, MaskWidth, MaskHeight);
    const Rect plane(4, Top, MaskWidth - 4, MaskHeight);
    ABuffer reference(shifted), shiftedAlpha(shifted);
    auto* previous = AlphaBuffer;
    AlphaBuffer = &shiftedAlpha;
    Shape cover(110), fog(95);
    Dx11SpriteRaster raster;
    Tactical tactical;
    TacticalRect = shifted;
    AlphaShapeClass light;
    light.LightFrame = 0;
    light.DrawRect = {3, 2, MaskWidth, MaskHeight};
    light.ImageData = &cover.file;
    batch.frameActive = false;
    CHECK(CompositeSurface->Fill_Rect(Scene, Background) && VisibleSurface->Fill_Rect(Scene, Background));
    batch.frameActive = true;
    CHECK(DepthBuffer->Fill(0xffff) && shiftedAlpha.Fill(127));
    const auto draw = [&](ABuffer& target) {
        Raster::DrawFogFrame(target, fog.file, 0, shifted.Top_Left(), shifted, Top);
        const Rect empty(0, 0, 0, 0);
        tactical.Render_Shroud(empty, empty, shifted, true);
    };
    AlphaBuffer = &reference;
    draw(reference);
    AlphaBuffer = &shiftedAlpha;
    {
        auto capture = Capture_Shroud(AlphaBuffer, shifted);
        CHECK(capture);
        draw(shiftedAlpha);
    }
    CHECK(Check_Clipped_Queues());
    const auto expected = Expected_Plane(reference, plane, plane);
    CHECK(Publish_Plane(plane, plane, true));
    CHECK(Compare_GPU(raster, device, context, expected, 1));
    CHECK(Check_Replay(expected, false));
    Clear_Batch();
    // A legacy right-edge clear carries into the next row. Preserve that
    // behavior even though the linear plane cannot represent the command.
    const Rect edge(MaskWidth - 2, 3, 5, 4);
    reference.Update(edge);
    {
        auto capture = Capture_Shroud(AlphaBuffer, shifted);
        CHECK(capture);
        Raster::ClearShroudRect(shiftedAlpha, edge);
    }
    CHECK(!Shroud_Deferred());
    CHECK(Expected_Plane(shiftedAlpha) == Expected_Plane(reference));
    CHECK(Check_Replay(expected, true));
    TacticalRect = View;
    AlphaBuffer = previous;
    return true;
}

bool Check_History(ID3D11Device& device, ID3D11DeviceContext& context)
{
    // Cross two history checkpoints with and without a live read index. The
    // first pan at each checkpoint changes both the row and the column.
    Dx11SpriteRaster raster;
    ABuffer reference(View);
    auto& alpha = *AlphaBuffer;
    Shape cover(113), fog(95);
    reference.Set_Scroll(alpha.Get_Scroll());
    Clear_Batch();
    CHECK(alpha.Fill(127) && DepthBuffer->Fill(0xffff));
    CHECK(CompositeSurface->Fill_Rect(Scene, Background) && VisibleSurface->Fill_Rect(Scene, Background));
    unsigned revision = 0;
    for (int i = 0; i <= 258; ++i) {
        Clear_Batch();
        if (i) {
            const int x = (i % 11) - 5;
            const int y = i % 2 ? 2 : -1;
            reference.Pan(x, y, 127);
            alpha.Pan(x, y, 127);
            CHECK(Shroud_Deferred() && alpha.Get_Scroll_Delta(reference.Get_Scroll()) == 0);
        }
        const Rect dirty((i * 17) % 49, Top + (i * 7) % 10, 18, 9);
        cover.pixels[0] = static_cast<unsigned char>(i);
        const auto draw = [&](ABuffer& target) {
            Raster::DrawShroudFrame(target, cover.file, 0, dirty.Top_Left(), dirty, Top);
            Raster::DrawFogFrame(target, fog.file, 0, View.Top_Left(), {2, Top + 1, 63, 17}, Top);
        };
        draw(reference);
        {
            auto capture = Capture_Shroud(&alpha, View);
            CHECK(capture);
            draw(alpha);
        }
        if (i >= 128) {
            const Point2D p((i * 11) % MaskWidth, (i * 3) % MaskHeight);
            auto* read = reinterpret_cast<unsigned short*>(Shroud_Offset(alpha, p, 1, 1, false));
            CHECK(*read == *reinterpret_cast<unsigned short*>(reference.Get_Buffer_Offset(p)));
        }
        if (i == 0 || i == 127 || i == 128 || i >= 255) {
            const auto expected = Expected_Plane(reference);
            CHECK(Publish_Plane(Scene, Scene, true));
#ifdef YR_DX11_SHROUD_CHECK
            shroudUploadBytes = 0;
#endif
            CHECK(Compare_GPU(raster, device, context, expected, ++revision));
#ifdef YR_DX11_SHROUD_CHECK
            if (i == 128 || i == 256) {
                // Cover and fog only. A replacement device must take the
                // immutable CPU seed as well, without a read from the old GPU.
                CHECK(shroudUploadBytes == 2 * MaskWidth * MaskHeight);
                ComPtr<ID3D11Device> replacement;
                ComPtr<ID3D11DeviceContext> replacementContext;
                CHECK(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr,
                    0, D3D11_SDK_VERSION, &replacement, nullptr, &replacementContext)));
                shroudUploadBytes = 0;
                CHECK(Compare_GPU(raster, *replacement.Get(), *replacementContext.Get(), expected, revision));
                CHECK(shroudUploadBytes == 3 * MaskWidth * MaskHeight);
                CHECK(Compare_GPU(raster, device, context, expected, revision));
            }
#endif
            CHECK(Check_Replay(expected, false));
        }
    }
    Clear_Batch();
    CHECK(Expected_Plane(alpha) == Expected_Plane(reference));
    return true;
}

bool Check(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Dx11SpriteRaster raster;
    Shape cover(90), fog(108);
    ABuffer reference(View);
    auto& alpha = *AlphaBuffer;
    alpha.Pan(-6, 0, 127);
    CHECK(alpha.Fill(127));
    CHECK(!Capture_Shroud(&alpha, View, true)); // No live hardware frame.
    batch.frameActive = true;
    CHECK(!Capture_Shroud(&alpha, View, false)); // Explicit software path.
    CHECK(!Capture_Shroud(&alpha, Rect(1, Top, MaskWidth, MaskHeight), true));
    // Alpha is already rotated six pixels across the physical ring end.
    // A one-pixel reveal must invalidate a cached, fully covered tile.
    {
        Shape black(0);
        black.pixels.fill(0);
        auto target = Capture_Shroud(&alpha, View);
        CHECK(target);
        Raster::DrawShroudFrame(alpha, black.file, 0, View.Top_Left(), View, Top);
        CHECK(!Fully_Shrouded(View));
        ShroudCullScope cull(ShroudCullScope::world, true);
        CHECK(Fully_Shrouded(View) && Fully_Shrouded(View));
        CHECK(!Fully_Shrouded({0, Top - 1, 4, 4}));
        CHECK(!Fully_Shrouded({MaskWidth - 1, Top, 2, 1}));
        Raster::ClearShroudRect(alpha, {31, 8, 1, 1});
        CHECK(!Fully_Shrouded({31, Top + 8, 1, 1}));
        CHECK(!Fully_Shrouded({0, Top, 1, 1})); // Same mixed tile.
        CHECK(Fully_Shrouded({32, Top + 8, 1, 1}));
        CHECK(!Fully_Shrouded(View));
        Raster::DrawShroudFrame(alpha, black.file, 0, View.Top_Left(), View, Top);
        CHECK(Fully_Shrouded(View));
    }
    alpha.Pan(1, 0, 127);
    {
        ShroudCullScope cull(ShroudCullScope::world, true);
        CHECK(!Fully_Shrouded(View));
        CHECK(Fully_Shrouded({35, Top, 2, 3}));
        CHECK(!Fully_Shrouded({MaskWidth - 1, Top, 1, 1}));
    }
    alpha.Pan(-1, 0, 127);
    CHECK(alpha.Fill(256));
    {
        auto target = Capture_Shroud(&alpha, View);
        CHECK(target);
        Raster::DrawFogFrame(alpha, fog.file, 0, View.Top_Left(), {0, Top, 1, 1}, Top);
    }
    CHECK(!Shroud_Deferred());
    CHECK(*reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({0, 0})) == 237);
    CHECK(*reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({1, 0})) == 256);

    for (unsigned revision = 1; revision <= 4; ++revision) {
        const bool gpu = revision == 2 || revision == 3;
        Clear_Batch();
        cover.pixels[0] = static_cast<unsigned char>(90 + revision);
        cover.pixels[MaskWidth - 1] = static_cast<unsigned char>(86 + revision);
        reference.Fill(127);
        Draw(reference, cover, fog);
        const auto expected = Expected_Plane(reference);
        batch.frameActive = false;
        CHECK(CompositeSurface->Fill_Rect(Scene, Background));
        CHECK(VisibleSurface->Fill_Rect(Scene, Background));
        batch.frameActive = true;
        CHECK(DepthBuffer->Fill(0xffff) && alpha.Fill(127));
        {
            auto capture = Capture_Shroud(&alpha, View, gpu);
            CHECK(bool(capture) == gpu);
            Draw(alpha, cover, fog);
        }
        cover.pixels[0] = cover.pixels[MaskWidth - 1] = 0; // SHP source is no longer valid.
        auto* first = reinterpret_cast<unsigned short*>(Shroud_Offset(alpha, {0, 0}, 1, 1, true));
        auto* last = reinterpret_cast<unsigned short*>(Shroud_Offset(alpha, {MaskWidth - 1, 0}, 1, 1, true));
        if (gpu) {
            CHECK(*first == 127 && *last == 127);
            CHECK(Check_Unlit_Copies());
            Shroud_Read({0, Top, 1, 1});
            CHECK(*first == (expected[Top * Width] & 255) && *last == 127);
            CHECK(*reinterpret_cast<unsigned short*>(Shroud_Offset(alpha, {0, 0}, 1, 1, false)) == *first);
            CHECK(*first == (expected[Top * Width] & 255));
        }
        CHECK(Publish_Plane(Scene, Scene, gpu));
        if (gpu) CHECK(*last == 127 && Shroud_Deferred());
        CHECK(Compare_GPU(raster, device, context, expected, revision, false, nullptr, gpu));
        if (gpu) {
            CHECK(*last == 127);
            if (revision == 2) {
                // The same immutable scene must recreate its mask after a device change.
                published.uploaded = true;
                published.changes.previousRevision = 23;
                batch.capture.device = 23; // Isolated raster fixture; no Game_Display owner.
                Release_Sprite_Device();
                CHECK(!batch.capture.device && !published.uploaded && !published.changes.previousRevision &&
                    published.shroud.Source() && published.commands.size() == 1);
                ComPtr<ID3D11Device> replacement;
                ComPtr<ID3D11DeviceContext> replacementContext;
                CHECK(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr,
                    0, D3D11_SDK_VERSION, &replacement, nullptr, &replacementContext)));
                CHECK(Compare_GPU(raster, *replacement.Get(), *replacementContext.Get(), expected, revision));
            }
            CHECK(Compare_GPU(raster, device, context, expected, revision));
            CHECK(*reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({MaskWidth - 1, 0})) ==
                (expected[Top * Width + MaskWidth - 1] & 255));
            CHECK(!Shroud_Deferred());
        }
        // Replace the live ring before simulating a failed GPU presentation.
        Clear_Batch();
        CHECK(alpha.Fill(42));
        CHECK(Check_Replay(expected, revision == 3));
    }
    // An unsupported atlas collision aborts capture in order, including subsequent fog stamps.
    Shape alternate(20);
    CHECK(alpha.Fill(127));
    {
        auto target = Capture_Shroud(&alpha, View, true);
        CHECK(target);
        Raster::DrawShroudFrame(alpha, cover.file, 0, View.Top_Left(), View, Top);
        Draw(alpha, alternate, fog);
    }
    CHECK(!Shroud_Deferred());
    CHECK(*reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({8, 1})) == 1);
    CHECK(alpha.Fill(127));
    {
        auto target = Capture_Shroud(&alpha, View, true);
        CHECK(target);
        Draw(alpha, alternate, fog);
    }
    CHECK(Shroud_Deferred());
    alpha.Pan(1, 0, 127);
    CHECK(Shroud_Deferred());
    CHECK(*reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({7, 1})) == 1);
    CHECK(!Shroud_Deferred());
    return Check_Updates(device, context) && Check_Lights(device, context) &&
        Check_Offset_Ring(device, context) && Check_History(device, context);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    YR::Simd::Initialize("Auto");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SHROUD", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr,
            0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;
    std::unique_ptr<DSurface> composite(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!composite || !visible) return 1;
    CompositeSurface = composite.get();
    VisibleSurface = visible.get();
    ZBuffer depth(View);
    ABuffer alpha(View);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    const bool ok = Check_Render_Extension(*device.Get(), *context.Get(), warp) && Check(*device.Get(), *context.Get());
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    published.shroud.Reset();
    Shroud_Reset(alpha, false);
    VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) return 1;
    std::printf("PASS: GPU shroud, moving lights, dirty reads, pan, offset viewports, checkpoints and replay on %s.\n", argv[1]);
    return 0;
}
