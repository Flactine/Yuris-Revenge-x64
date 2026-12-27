// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture rgb888_palette_check -UseGameShaders.
// Links production converters and builds memory surfaces, never a game window.
#define INCLUDE_COM
#include "always.h"
#include "dsurface.h"
#include "blit.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "bsurface.h"
#include "lightcon.h"
#include "palette_bank.h"
#include "ccini.h"
#include "xstraw.h"
#include "../game_color_settings.h"
#include "simd/planes.h"
#include "game/rgb888_scheme_check.inc"
#include "game/ares_ui.h"
#include "game/rgb888_screenshot_check.h"
#include "game/gpu_sprite_test.h"
#include "rgb888_layout_probe.h"
#include "rgb888_scene_test.h"
#include "rgb888_hud_palette_test.h"
#include "../dx11_presenter.h"
#include "../screenshot_readback.h"

#include <d3d11.h>
#include <wrl/client.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <float.h>

static void Verify(bool passed, const char* name)
{
    if (!passed) {
        std::fprintf(stderr, "RGB888 picture: %s\n", name);
        std::exit(1);
    }
}
#include "game/pcx_colors_check.inc"

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
#define VERIFY_RGB(x)                                                                                                \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "palette line %d: %s\n", __LINE__, #x);                                             \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

struct ColorSetup : DSurface {
    static void Set565()
    {
        RedRight = 11;
        GreenRight = 5;
        BlueRight = 0;
        RedLeft = BlueLeft = 3;
        GreenLeft = 2;
        PrimaryColorMode = COLORMODE_565;
        HalfbrightMask = 0x7bef;
        QuarterbrightMask = 0x39e7;
        EighthbrightMask = 0x18e3;
    }
};

// Compare the original floating-point step and full-precision integer step
// independently. They can differ by a channel even at neutral light.
bool CompareRows(const unsigned short* legacy, PaletteBank888::View view, int levels, PaletteClass& art,
                 std::array<bool, 256>& mask, int r, int g, int b, int first = 0)
{
    VERIFY_RGB(view.revision && !view.pixels.empty() && !(view.pixels.size() % 256));
    const auto oldStep = [](int v) {
        const volatile double reciprocal = 65536.0 / 1000000.0;
        return int(double(v * 1000) * reciprocal);
    };
    std::array<unsigned short, 256> expected{};
    for (int i = 0; i < view.pixels.size() / 256; ++i) {
        const int level = first + i;
        const int cutoff = (std::min)((levels - 1) >> 1, (std::max)(30 * levels / 200 - 1, 0));
        const int scale = levels == 1 || level > cutoff ? 65536 : !level ? 0 : level * 65536 / cutoff;
        const auto row = [=](int step) { return levels == 1 ? step : (2 * level * step) / (levels - 1); };
        Adjust_Color_565(&art, expected.data(), row(oldStep(r)), row(oldStep(g)), row(oldStep(b)), scale,
                         mask.data());
        for (int j = 0; j < 256; ++j) {
            const auto channel = [&](int value, int tint) {
                const auto factor = mask[j] ? row(65536 * tint / 1000) : scale;
                return unsigned((std::min)(255, value * factor / 65536));
            };
            const auto& c = art[j];
            const unsigned rgb = !j ? 0u
                                    : 0xff000000u | channel(c.Get_Red(), r) << 16 | channel(c.Get_Green(), g) << 8 |
                                          channel(c.Get_Blue(), b);
            const auto k = i * 256 + j;
            if (view.pixels[k].word != rgb || expected[j] != legacy[k]) {
                std::fprintf(stderr, "tint level %d/%d, index %d: 888 %08X vs %08X, 565 %04X vs %04X\n", level,
                             levels, j, view.pixels[k].word, rgb, legacy[k], expected[j]);
                return false;
            }
        }
    }
    return true;
}

bool VerifyUpload(ID3D11Device& device, ID3D11DeviceContext& context, PaletteBank888::View view)
{
    // Measure an immutable snapshot including allocation and a forced synchronous
    // readback. This is not a draw-time measurement or the future atlas policy.
    const auto start = Clock::now();
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = UINT(view.pixels.size_bytes());
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride = sizeof(BGRA8);
    D3D11_SUBRESOURCE_DATA initial{view.pixels.data()};
    ComPtr<ID3D11Buffer> table, staging;
    ComPtr<ID3D11ShaderResourceView> srv;
    VERIFY_RGB(SUCCEEDED(device.CreateBuffer(&desc, &initial, &table)));
    VERIFY_RGB(SUCCEEDED(device.CreateShaderResourceView(table.Get(), nullptr, &srv)));
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    VERIFY_RGB(SUCCEEDED(device.CreateBuffer(&desc, nullptr, &staging)));
    context.CopyResource(staging.Get(), table.Get());
    D3D11_MAPPED_SUBRESOURCE read{};
    VERIFY_RGB(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &read)));
    const bool same = std::memcmp(read.pData, view.pixels.data(), desc.ByteWidth) == 0;
    context.Unmap(staging.Get(), 0);
    VERIFY_RGB(same);
    std::printf("Upload %u bytes, allocation + SRV + sync readback %.3f ms\n", desc.ByteWidth,
                std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    return true;
}

bool CheckTint(DSurface& surface, PaletteBank888& bank, int levels, ID3D11Device& device,
               ID3D11DeviceContext& context)
{
    PaletteClass pal;
    std::array<bool, 256> mask;
    for (int i = 0; i < 256; ++i) {
        pal[i] = RGBClass(i, 255 - i, (i * 3) & 255);
        mask[i] = i % 3 != 0;
    }
    // Both stay in one 565 bucket even when the legacy step loses a unit.
    pal[1] = RGBClass(17, 41, 9);
    pal[2] = RGBClass(18, 42, 10);
    pal[3] = RGBClass(0, 0, 0);
    const auto before = bank.Counters();
    LightConvertClass drawer(pal, pal, surface, 1000, 1000, 1000, false, mask.data(), levels);
    const auto* first = drawer.Get_Bloom_Table() - levels * 256;
    const auto* middle = static_cast<const unsigned short*>(drawer.Get_Translate_Table());
    const auto bloom = bank.Lookup(drawer.Get_Bloom_Table(), 256);
    VERIFY_RGB(bloom.pixels.size() == 256 && bloom.pixels[1].word == 0xff112909u);
    VERIFY_RGB(bank.Counters().rowsBuilt == before.rowsBuilt + 1);
    VERIFY_RGB(bank.Lookup(first + 1, 256).pixels.empty());
    VERIFY_RGB(bank.Lookup(first, levels * 256 + 256).pixels.empty());
    VERIFY_RGB(bank.Lookup(first, 255).pixels.empty());
    const auto normal = bank.Lookup(middle, 256);
    VERIFY_RGB(CompareRows(middle, normal, levels, pal, mask, 1000, 1000, 1000, (levels - 1) / 2));
    VERIFY_RGB(normal.pixels[0].word == 0 && normal.pixels[3].word == 0xff000000u);
    VERIFY_RGB(bank.Counters().rowsBuilt == before.rowsBuilt + 2);
    if (levels % 2 == 1) {
        VERIFY_RGB(normal.pixels[1].word == 0xff112909u && normal.pixels[2].word == 0xff122a0au);
        VERIFY_RGB(middle[1] == middle[2]);
    }
    const auto whole = bank.Lookup(first, 256 * levels);
    VERIFY_RGB(CompareRows(first, whole, levels, pal, mask, 1000, 1000, 1000));
    VERIFY_RGB(bank.Counters().rowsBuilt == before.rowsBuilt + 1 + levels);
    VERIFY_RGB(bank.Lookup(first, 256 * levels).revision == whole.revision);
    VERIFY_RGB(bank.Counters().rowsBuilt == before.rowsBuilt + 1 + levels);
    const auto saved = normal.pixels[1].word;
    drawer.Apply_Tint(400, 700, 1800, true);
    const auto storm = bank.Lookup(middle, 256);
    VERIFY_RGB(storm.revision != normal.revision &&
               CompareRows(middle, storm, levels, pal, mask, 400, 700, 1800, (levels - 1) / 2));
    if (levels != 2) VERIFY_RGB(storm.pixels[1].word != saved);
    drawer.Apply_Tint(-1, -1, -1, false);
    const auto restored = bank.Lookup(middle, 256);
    VERIFY_RGB(restored.pixels[1].word == saved && restored.revision != storm.revision);
    pal[1] = RGBClass(37, 25, 19);
    mask[1] = false;
    auto savedArt = pal;
    auto savedMask = mask;
    drawer.Apply_Tint(2000, 800, 500, true);
    // Source and mask are borrowed by LightConvertClass, but a ready table
    // must keep the exact state from the last Apply_Tint event.
    pal[1] = RGBClass(0, 0, 0);
    mask[1] = true;
    const auto updated = bank.Lookup(first, 256 * levels);
    VERIFY_RGB(CompareRows(first, updated, levels, savedArt, savedMask, 2000, 800, 500));
    VERIFY_RGB(updated.pixels[(levels - 1) * 256 + 1].word == 0xff251913u);
    VERIFY_RGB(bank.Lookup(drawer.Get_Bloom_Table(), 256).pixels[1].word == 0xff112909u);
    ConvertClass::Reinitialize_Hicolor_Tables(3, 11, 2, 5, 3, 0);
    const auto rebuilt = bank.Lookup(first, 256 * levels);
    VERIFY_RGB(rebuilt.revision != updated.revision &&
               CompareRows(first, rebuilt, levels, savedArt, savedMask, 2000, 800, 500));
    if (levels == 63) {
        VERIFY_RGB(VerifyUpload(device, context, rebuilt));
        constexpr int cycles = 128;
        const auto rows = bank.Counters().rowsBuilt;
        const auto start = Clock::now();
        for (int i = 0; i < cycles; ++i) {
            drawer.Apply_Tint(700 + i, 1600, 1030, true);
            VERIFY_RGB(bank.Lookup(first, 256 * levels).pixels.size() == 256 * levels);
        }
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        VERIFY_RGB(bank.Counters().rowsBuilt == rows + cycles * levels);
        std::printf("%d tint updates of %d rows, legacy + RGB888: %.3f ms/update\n", cycles, levels, ms / cycles);
    }
    return true;
}

bool CheckConverterOutput(DSurface& surface, PaletteBank888& bank, ID3D11Device& device, ID3D11DeviceContext& context)
{
    PaletteClass art;
    std::array<bool, 256> mask;
    mask.fill(true);
    for (unsigned i = 0; i < 256; ++i) {
        const auto c = i < ProbeColors.size() ? ProbeColors[i] : RGB8{};
        art[i] = RGBClass(c.r, c.g, c.b);
    }
    ConvertClass terrain(art, art, surface, 53, false);
    LightConvertClass sprites(art, art, surface, 1000, 1000, 1000, false, mask.data(), 63);
    const auto ground = bank.Lookup(terrain.Get_Translate_Table(), 512);
    const auto objects = bank.Lookup(sprites.Get_Translate_Table(), 512);
    VERIFY_RGB(ground.revision != objects.revision && bank.Counters().live == 2);
    VERIFY_RGB(terrain.Convert_Pixel(1) == terrain.Convert_Pixel(2));
    VERIFY_RGB(ground.pixels.size() == 512 && objects.pixels.size() == 512);
    VERIFY_RGB(CheckRgb888Layouts(&device, &context, ground.pixels.first(256), objects.pixels.first(256)));
    VERIFY_RGB(SceneProbe888::Check(
        device, context, {static_cast<const unsigned short*>(terrain.Get_Translate_Table()), 512}, ground.pixels,
        {static_cast<const unsigned short*>(sprites.Get_Translate_Table()), 512}, objects.pixels));
    return true;
}

bool CheckQueue(PaletteBank888& bank)
{
    using namespace YR::Display::SpriteDetail;
    using Role = SceneColors888::Role;
    Clear_Batch();
    PaletteClass art(RGBClass(16, 40, 8));
    std::array<unsigned short, 512> source{};
    std::array<unsigned short, 256> shades{}, unknown{};
    std::fill_n(source.begin(), 256, RGB8{16, 40, 8}.LegacyPixel<5, 6, 5>());
    bank.Register(source.data(), 1, art, false);
    const auto shade = Store_Table(shades.data(), 256, Role::Shades);
    const auto first = Store_Table(source.data(), 256);
    VERIFY_RGB(!shade && first == 256 && first == Store_Table(source.data(), 256));
    VERIFY_RGB(batch.indexed.Matches(batch.tables) && batch.indexed.Covers(shade, first));
    VERIFY_RGB(batch.indexed.Colors()[first + 1].word == 0xff102808u);
    const auto revision = batch.indexed.Revision();
    {
        BatchAppend failed;
        Store_Table(unknown.data(), 256);
        VERIFY_RGB(!batch.indexed.Matches(batch.tables));
    }
    VERIFY_RGB(batch.indexed.Matches(batch.tables) && revision == batch.indexed.Revision());
    // Hold the published copy while the producer retints in place, using
    // two RGB888 colors with identical 565 encodings and translator address.
    SceneColors888 publishedColors;
    auto snapshot = batch.tables;
    publishedColors.Publish(snapshot, batch.indexed, 0);
    VERIFY_RGB(publishedColors.Matches(snapshot) && !publishedColors.Matches(batch.tables));
    const std::array replacement{RGBClass(17, 41, 9)};
    bank.PatchFlat(source.data(), 1, replacement);
    const auto second = Store_Table(source.data(), 256);
    VERIFY_RGB(second == 512 && second == Store_Table(source.data(), 256));
    VERIFY_RGB(batch.tables[first + 1] == batch.tables[second + 1]);
    VERIFY_RGB(batch.indexed.Colors()[first + 1].word == 0xff102808u &&
               batch.indexed.Colors()[second + 1].word == 0xff112909u);
    const auto prior = snapshot.size();
    snapshot = batch.tables;
    publishedColors.Publish(snapshot, batch.indexed, prior);
    VERIFY_RGB(publishedColors.Matches(snapshot) && publishedColors.Colors()[second + 1].word == 0xff112909u);
    {
        BatchAppend rollback;
        const auto other = Store_Table(source.data(), 256, Role::Emission);
        VERIFY_RGB(other != second && batch.indexed.Matches(batch.tables));
    }
    VERIFY_RGB(batch.indexed.Matches(batch.tables) && batch.tables.size() == 768);
    {
        BatchAppend rollback;
        const auto hud = Store_Table(source.data(), 256, Role::Hud);
        VERIFY_RGB(hud != second && batch.indexed.Matches(batch.tables));
        VERIFY_RGB(batch.indexed.Covers(SpriteRasterCommand::NoShade, hud));
    }
    const auto paletteCount = snapshot.size();
    snapshot.resize(paletteCount + 256);
    publishedColors.AppendHud(snapshot, paletteCount);
    VERIFY_RGB(publishedColors.Matches(snapshot) && publishedColors.Colors().size() == snapshot.size());
    VERIFY_RGB(publishedColors.Covers(SpriteRasterCommand::NoShade, unsigned(paletteCount)));
    // Compact using the terrain queue's forward moves. The metadata attached
    // to the second row and the old independently published view must survive.
    batch.indexed.Relocate(first, second, 256);
    std::memmove(batch.tables.data() + first, batch.tables.data() + second, 256 * sizeof(unsigned));
    batch.tables.resize(512);
    batch.indexed.Trim(batch.tables);
    VERIFY_RGB(batch.indexed.Matches(batch.tables) && batch.indexed.Covers(shade, first));
    VERIFY_RGB(batch.indexed.Colors()[first + 1].word == 0xff112909u);
    Clear_Batch();
    bank.Forget(source.data());
    VERIFY_RGB(batch.indexed.Colors().empty() && !batch.indexed.Revision());
    VERIFY_RGB(publishedColors.Colors()[first + 1].word == 0xff102808u &&
               publishedColors.Colors()[second + 1].word == 0xff112909u);
    std::puts("PASS queue: low-bit retint, distinct table roles, rollback, packing and immutable publication");
    return true;
}

// Drive a real surface blit through queueing, publication, hardware draw,
// display, materialization and CPU fallback. Neither source pixels nor the
// converter survive until the actual Render_Checked call.
bool CheckSurface(PaletteBank888& bank, ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display::SpriteDetail;
    using namespace YR::Display::SceneProbe888;
    constexpr int width = Sample::Width, height = Sample::Height;
    const Rect area(0, 0, width, height);
    const Rect planes(0, 3, width, 6);
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(width, height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(width, height));
    VERIFY_RGB(target && visible);
    ZBuffer depth(planes);
    ABuffer alpha(planes);
    depth.Fill(0xffff);
    depth.Set_Scroll(100);
    alpha.Fill(127);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    LogicalSurface = CompositeSurface = target.get();
    VisibleSurface = visible.get();
    struct Restore {
        ~Restore()
        {
            LogicalSurface = CompositeSurface = nullptr;
            VisibleSurface = nullptr;
            DepthBuffer = nullptr;
            AlphaBuffer = nullptr;
        }
    } restore;
    target->Fill_Rect(area, Sample::BaseColor);
    OffscreenSpriteFrame frame;
    struct ColorMode {
        bool old = requestRgb888;
        ~ColorMode() { requestRgb888 = old; }
    } mode;
    requestRgb888 = true;
    {
        PaletteClass art(RGBClass(16, 40, 8));
        art[2] = RGBClass(17, 41, 9);
        ConvertClass drawer(art, art, *target, 1, false);
        const auto* translated = static_cast<const unsigned short*>(drawer.Get_Translate_Table());
        VERIFY_RGB(translated && translated[1] == translated[2]);
        BlitTransXlatAlphaZRead<unsigned short> blitter(translated, 1);
        std::array<unsigned char, 4> indices{1, 0, 2, 1};
        BSurface source(4, 1, 1, indices.data());
        SpriteBatchScope scope(target.get());
        VERIFY_RGB(Bit_Blit(*target, Rect(3, 4, 4, 1), source, Rect(0, 0, 4, 1), blitter, -50, ZGRAD_GROUND, 2000));
        const std::array patch{RGBClass(17, 41, 9)};
        bank.PatchFlat(translated, 1, patch);
        VERIFY_RGB(Bit_Blit(*target, Rect(7, 4, 4, 1), source, Rect(0, 0, 4, 1), blitter, -50, ZGRAD_GROUND, 2000));
        // The native key stays transparent. The two visible 565 words
        // collide yet must remain distinct after the image owner dies.
        AresUI::PcxDetail::Snapshot* original = nullptr;
        auto icon = AresUI::PcxDetail::Create(4, 2, original);
        VERIFY_RGB(original && icon);
        original->native = {0xffff, 0, translated[1], translated[2], 0xffff, 0, translated[2], translated[1]};
        original->colors = {{0xffffffffu}, {0xffff00ffu}, {0xff102808u}, {0xff112909u},
                            {0xffffffffu}, {0xffff00ffu}, {0xff112909u}, {0xff102808u}};
        original->sealed = true;
        auto* bits = static_cast<unsigned char*>(icon->Lock());
        VERIFY_RGB(bits);
        for (int y = 0; y < 2; ++y)
            std::memcpy(bits + y * icon->Stride(), original->native.data() + y * 4, 8);
        icon->Unlock();
        // The borrowed high rows are four pixels apart, although the clip
        // samples only three. The second row swaps the two visible colors.
        const Rect samples(1, 0, 3, 2);
        VERIFY_RGB(Try_Queue_Surface_Copy(*target, area, {12, 4, 3, 2}, *icon, icon->Get_Rect(), samples, true));
        VERIFY_RGB(Try_Queue_Scaled_Copy(*target, {16, 4, 6, 4}, *icon, samples, {16, 4, 6, 4},
            samples, {0, 0}, true));
    }
    VERIFY_RGB(!bank.Counters().live && frame.Pending_Count() == 4);
    {
        SpriteLockScope inspect(target.get());
        SpriteCopyScope copy(visible.get(), area, target.get(), area);
        VERIFY_RGB(visible->Blit_From(area, *target, area));
        copy.Commit();
    }
    Image precise{}, expected{};
    expected.fill(BGRA8::Pack(RGB8::Display565(Sample::BaseColor)).word);
    expected[4 * width + 13] = 0xff102808u;
    expected[4 * width + 14] = 0xff112909u;
    expected[5 * width + 13] = 0xff112909u;
    expected[5 * width + 14] = 0xff102808u;
    for (int y : {4, 5, 6, 7}) {
        expected[y * width + 18] = expected[y * width + 19] = y < 6 ? 0xff102808u : 0xff112909u;
        expected[y * width + 20] = expected[y * width + 21] = y < 6 ? 0xff112909u : 0xff102808u;
    }
    expected[4 * width + 3] = expected[4 * width + 6] = 0xff102808u;
    expected[4 * width + 5] = expected[4 * width + 7] = expected[4 * width + 9] = expected[4 * width + 10] =
        0xff112909u;
    {
        SpriteLockScope inspect(visible.get());
        const auto* base = visible->Lock();
        VERIFY_RGB(base);
        const auto input = frame.Borrow_Scene(base, visible->Stride());
        ColorOutput888 output{published.indexed, 1024 * 1024};
        Dx11SpriteRaster raster;
        RasterFailure failure{};
        auto* old = raster.Render_Checked(device, context, input, failure, &output);
        visible->Unlock();
        if (!old || output.status != ColorStatus888::Ready)
            std::fprintf(stderr, "Published surface: error=%u status=%u mode=%u commands=%zu words=%zu paired=%zu\n",
                         unsigned(failure), unsigned(output.status), output.rejectedMode, input.commands.size(),
                         input.tables.size(), published.indexed.Colors().size());
        VERIFY_RGB(old && output.status == ColorStatus888::Ready);
        VERIFY_RGB(Read(device, context, output.view, precise) && Equal(precise, expected, "surface RGB888"));
        std::array<BGRA8, Sample::Count> reference;
        std::memcpy(reference.data(), expected.data(), sizeof(expected));
        VERIFY_RGB(FrameProbe888::CheckScene(device, context, *output.view, width, height, reference));
    }
    // This lock forces the existing replay. Source precision is reduced only
    // when the legacy caller requests its own 16-bit surface.
    const auto* live = static_cast<const unsigned short*>(visible->Lock());
    VERIFY_RGB(live);
    bool identical = true;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            if (live[y * (visible->Stride() / 2) + x] !=
                BGRA8{expected[y * width + x]}.Color().LegacyPixel<5, 6, 5>())
                identical = false;
        }
    visible->Unlock();
    Flush_Sprite_Batch();
    VERIFY_RGB(identical);
    std::puts("PASS Bit_Blit + keyed PCX/scaling -> queue -> native BGRA8, converter reuse, owner release and 565 replay");
    return true;
}

bool CheckColorSettings(DSurface& surface)
{
    constexpr auto supported = ColorLimit::None;
    CCINIClass rules, player;
    GameColorSettings colors;
    VERIFY_RGB(!Rules_Color_Default(rules) && !Video_Color_Override(player).has_value());
    colors.Prepare(Video_Color_Override(player));
    VERIFY_RGB(PaletteBank888::Active());
    VERIFY_RGB(!colors.Resolve(Rules_Color_Default(rules), supported));
    VERIFY_RGB(!PaletteBank888::Active() && !player.Is_Present("Video", "UseRGB888"));
    colors.Reset();

    char defaults[] = "[AudioVisual]\r\nUseRGB888=yes\r\n[Video]\r\nUseRGB888=no\r\n";
    BufferStraw input(defaults, sizeof(defaults) - 1);
    VERIFY_RGB(rules.Load(input, false) && Rules_Color_Default(rules));
    colors.Prepare(Video_Color_Override(player));
    {
        // The bootstrap converter must still have both colors after resolving the mod.
        PaletteClass art(RGBClass(16, 40, 8));
        art[2] = RGBClass(17, 41, 9);
        ConvertClass drawer(art, art, surface, 1, false);
        const auto* table = static_cast<const unsigned short*>(drawer.Get_Translate_Table());
        VERIFY_RGB(table && table[1] == table[2]);
        VERIFY_RGB(colors.Resolve(Rules_Color_Default(rules), supported));
        VERIFY_RGB(colors.requested && colors.palettes && !player.Is_Present("Video", "UseRGB888"));
        VERIFY_RGB(!colors.Refresh(ColorLimit::Software) && !colors.Refresh(ColorLimit::Display));
        VERIFY_RGB(colors.Refresh(supported));
        const auto saved = colors.palettes->Lookup(table, 256).pixels;
        VERIFY_RGB(saved.size() == 256 && saved[1].word == 0xff102808u && saved[2].word == 0xff112909u);
    }
    colors.Reset();
    VERIFY_RGB(!PaletteBank888::Active() && !colors.requested && !colors.Refresh(supported));

    char overrideText[] = "[Video]\r\nUseRGB888=No\r\n[AudioVisual]\r\nUseRGB888=yes\r\n";
    BufferStraw overrideInput(overrideText, sizeof(overrideText) - 1);
    VERIFY_RGB(player.Load(overrideInput, false) && Video_Color_Override(player) == false);
    colors.Prepare(Video_Color_Override(player));
    VERIFY_RGB(!PaletteBank888::Active() && !colors.Resolve(Rules_Color_Default(rules), supported));
    colors.Reset();
    player.Put_String("Video", "UseRGB888", "inherit");
    VERIFY_RGB(!Video_Color_Override(player).has_value());
    colors.Prepare(Video_Color_Override(player));
    VERIFY_RGB(colors.Resolve(Rules_Color_Default(rules), supported));
    colors.Reset();
    rules.Put_Bool("AudioVisual", "UseRGB888", false);
    player.Put_Bool("Video", "UseRGB888", true);
    VERIFY_RGB(!Rules_Color_Default(rules) && Video_Color_Override(player) == true);
    VERIFY_RGB(Color_Capability(false, true, true, 24) == supported);
    VERIFY_RGB(Color_Capability(false, true, true, 32) == supported);
    VERIFY_RGB(Color_Capability(true, true, true, 32) == ColorLimit::Software);
    VERIFY_RGB(Color_Capability(false, false, true, 32) == ColorLimit::FeatureLevel);
    VERIFY_RGB(Color_Capability(false, true, false, 32) == ColorLimit::Format);
    VERIFY_RGB(Color_Capability(false, true, true, 16) == ColorLimit::Display);
    VERIFY_RGB(Color_Capability(false, true, true, 0) == ColorLimit::UnknownDisplay);
    colors.Prepare(Video_Color_Override(player));
    VERIFY_RGB(!colors.Resolve(Rules_Color_Default(rules), ColorLimit::Display));
    VERIFY_RGB(colors.requested && colors.limit == ColorLimit::Display && !PaletteBank888::Active());
    colors.Reset();
    colors.Prepare(Video_Color_Override(player));
    VERIFY_RGB(colors.Resolve(Rules_Color_Default(rules), supported));
    colors.Reset();
    VERIFY_RGB(!colors.Resolve(true, supported) && colors.limit == ColorLimit::Palette);
    std::puts("PASS RGB888 INI precedence, bootstrap colors, fallback and device recovery");
    return true;
}

bool CheckLifetime(DSurface& surface)
{
    PaletteClass art(RGBClass(17, 41, 9));
    std::array<unsigned short, 512> storage{};
    std::uint64_t oldRevision;
    {
        PaletteBank888 bank(2048);
        bank.Register(storage.data(), 1, art, false);
        const auto first = bank.Lookup(storage.data(), 256);
        VERIFY_RGB(first.pixels.size() == 256 && first.pixels[5].word == 0xff112909u);
        oldRevision = first.revision;
        art[5] = RGBClass(80, 40, 20);
        bank.Register(storage.data(), 1, art, false);
        const auto next = bank.Lookup(storage.data(), 256);
        VERIFY_RGB(next.revision != oldRevision && next.pixels[5].word == 0xff502814u);
        VERIFY_RGB(bank.Counters().live == 1 && bank.Counters().tableBytes == 2048);
        std::array<RGBClass, 8> saved{}, patch{};
        VERIFY_RGB(bank.ReadFlat(storage.data(), 16, saved));
        VERIFY_RGB(!bank.ReadFlat(storage.data(), 249, saved));
        patch = saved;
        patch[0] = RGBClass(16, 40, 8);
        bank.PatchFlat(storage.data(), 16, patch);
        const auto patched = bank.Lookup(storage.data(), 256);
        VERIFY_RGB(patched.revision != next.revision && patched.pixels[16].word == 0xff102808u);
        bank.PatchFlat(storage.data(), 16, patch);
        VERIFY_RGB(bank.Lookup(storage.data(), 256).revision == patched.revision);
        bank.Invalidate(storage.data());
        VERIFY_RGB(bank.Lookup(storage.data(), 256).pixels[16].word == 0xff102808u);
        VERIFY_RGB(bank.Lookup(storage.data() + 256, 256).pixels[16].word == 0xff112909u);
        bank.PatchFlat(storage.data(), 16, saved);
        VERIFY_RGB(bank.Lookup(storage.data(), 256).pixels[16].word == 0xff112909u);
        bank.Register(storage.data(), 1, art, true);
        VERIFY_RGB(!bank.ReadFlat(storage.data(), 16, saved));
        VERIFY_RGB(bank.Lookup(storage.data(), 256).pixels.empty());
        VERIFY_RGB(bank.Lookup(storage.data() + 256, 256).pixels.size() == 256);
        bank.Forget(storage.data());
        VERIFY_RGB(bank.Lookup(storage.data(), 256).pixels.empty());
        VERIFY_RGB(bank.Counters().live == 0 && bank.Counters().tableBytes == 0);
    }
    VERIFY_RGB(!PaletteBank888::Active());
    {
        PaletteBank888 bank(1024);
        ConvertClass drawer(art, art, surface, 53, false);
        VERIFY_RGB(bank.Lookup(drawer.Get_Translate_Table(), 256).pixels.empty());
        VERIFY_RGB(bank.Counters().failures == 1 && drawer.Convert_Pixel(5) != 0);
    }
    return true;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    ColorSetup::Set565();
    std::unique_ptr<DSurface> surface(DSurface::Create_Memory_Surface(64, 64));
    VERIFY_RGB(surface && CheckColorSettings(*surface) && CheckLifetime(*surface));
    Dx11Presenter inactive;
    VERIFY_RGB(!inactive.Capture_Screenshot([](const ScreenshotFrame&) { return true; }));
    VERIFY_RGB(ScreenshotComplete(S_OK, true) && ScreenshotComplete(DXGI_STATUS_OCCLUDED, true));
    VERIFY_RGB(!ScreenshotComplete(S_OK, false) && !ScreenshotComplete(DXGI_STATUS_OCCLUDED, false));
    VERIFY_RGB(!ScreenshotComplete(S_FALSE, true) && !ScreenshotComplete(DXGI_ERROR_DEVICE_REMOVED, true));
    CheckScreenshotColors(Verify);
    CheckPcxColors();
    std::puts("PASS Ares indexed/planar PCX, text scaling, owner teardown, budget and screenshot fallback");
    VERIFY_RGB(SceneProbe888::CheckHudPalettes(device, context));
    PaletteBank888 bank(1u << 20);
    VERIFY_RGB(CheckQueue(bank));
    VERIFY_RGB(CheckSurface(bank, device, context));
    VERIFY_RGB(CheckRgb888Schemes(*surface));
    VERIFY_RGB(!bank.Counters().live && !bank.Counters().tableBytes);
    for (const int levels : {1, 2, 3, 7, 13, 14, 32, 53, 63, 256}) {
        VERIFY_RGB(CheckTint(*surface, bank, levels, device, context));
        VERIFY_RGB(!bank.Counters().live && !bank.Counters().tableBytes);
    }
    VERIFY_RGB(CheckConverterOutput(*surface, bank, device, context));
    VERIFY_RGB(!bank.Counters().live && !bank.Counters().tableBytes && !bank.Counters().failures);
    std::printf("PASS palette events: %zu built rows, %zu peak table bytes, no live entries\n",
                bank.Counters().rowsBuilt, bank.Counters().peakTableBytes);
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    const bool warp = argc == 2 && !std::strcmp(argv[1], "warp");
    if (!warp && (argc != 2 || std::strcmp(argv[1], "hardware"))) return 2;
    unsigned rounding;
    if (_controlfp_s(&rounding, _RC_CHOP, _MCW_RC)) return 1;
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    YR::Simd::Initialize("Auto");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                 D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                 D3D11_SDK_VERSION, &device, nullptr, &context)))
        return warp ? 1 : 77;
    return Run(*device.Get(), *context.Get()) ? 0 : 1;
}
