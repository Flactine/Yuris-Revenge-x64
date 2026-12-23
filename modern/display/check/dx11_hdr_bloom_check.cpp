// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_bloom.h"
#include "../dx11_frame_renderer.h"
#include "../dx11_sprite_raster.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

int main(int argc, char** argv)
{
    const bool hardware = argc > 1 && std::strcmp(argv[1], "hardware") == 0;
    const bool dry = argc > 2 && std::strcmp(argv[2], "surface-dry") == 0;
    const bool reflect = argc > 2 && std::strcmp(argv[2], "surface-reflections") == 0;
    const bool surface = dry || reflect || (argc > 2 && std::strcmp(argv[2], "surface") == 0);
    const bool composite = argc > 2 && std::strcmp(argv[2], "composite") == 0;
    const bool benchmark = surface || composite || (argc > 2 && std::strcmp(argv[2], "bench") == 0);
    const char* kind = argc > 5 ? argv[5] : argc > 2 ? argv[2] : "animation";
    const bool combat = std::strcmp(kind, "combat") == 0;
    const bool bright = std::strcmp(kind, "bright") == 0;
    const bool building = std::strcmp(kind, "building") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    // hardware bench|surface|composite [DXGI index] allows repeatable comparisons on hybrid laptops.
    ComPtr<IDXGIAdapter1> selected;
    if (hardware && benchmark && argc == 4) {
        char* end = nullptr;
        const auto index = std::strtoul(argv[3], &end, 10);
        if (end == argv[3] || *end || argv[3][0] == '-') return 1;
        ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) ||
            FAILED(factory->EnumAdapters1(index, &selected))) return 77;
    }
    const auto driver = selected ? D3D_DRIVER_TYPE_UNKNOWN :
        (hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP);
    if (FAILED(D3D11CreateDevice(selected.Get(), driver,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))) return hardware ? 77 : 1;
    const unsigned width = benchmark ? 1920 : 480, height = benchmark ? 1080 : 270, spriteSize = 32;
    const RECT world{0, 0, LONG(width - 24), LONG(height)};
    std::vector<unsigned short> background(width * height);
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x)
            background[y * width + x] = x >= unsigned(world.right) ? 0x4208 : x < width / 2 ? 0x1822 : 0xbdf7;
    std::vector<unsigned> bytes(spriteSize * spriteSize / 4), palette(512);
    auto* indices = reinterpret_cast<unsigned char*>(bytes.data());
    const auto pack = [](unsigned r, unsigned g, unsigned b) { return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; };
    for (unsigned i = 1; i < 64; ++i) {
        const float t = i / 63.0f;
        palette[256 + i] = pack(unsigned(100 + 155 * t), unsigned(20 + 235 * t * t), unsigned(180 * t * t * t * t));
    }
    for (unsigned y = 0; y < spriteSize; ++y) {
        for (unsigned x = 0; x < spriteSize; ++x) {
            const float dx = (float(x) - 15.5f) / 16, dy = (float(y) - 15.5f) / 16;
            const float t = 1 - std::sqrt(dx * dx + dy * dy);
            if (t > 0) indices[y * spriteSize + x] = static_cast<unsigned char>(1 + 62 * std::sqrt(t));
        }
    }
    std::vector<SpriteRasterRow> rows(spriteSize + 1);
    for (unsigned y = 0; y < spriteSize; ++y) rows[y] = {y * spriteSize, spriteSize, SpriteRasterRow::FlatDepth, 0};
    BloomSettings settings{true};
    if (argc > 4) {
        settings.threshold = std::strtof(argv[4], nullptr);
        settings.knee = settings.threshold * 0.5f;
    }
    Set_Bloom_Settings(settings);
    settings = Get_Bloom_Settings();
    std::vector<SpriteRasterCommand> commands;
    // Keep the TMP artwork identical across all three surface runs. Change only
    // the material on the left third and whether sprites have a mirror axis.
    if (surface) {
        const unsigned stride = width / 3;
        const unsigned offset = unsigned(bytes.size() * 4);
        bytes.resize(bytes.size() + stride / 4, 0xffffffff);
        palette.resize(768);
        palette[767] = 0x2210;
        commands.push_back({0, 0, int(stride), int(height), unsigned(rows.size()), 0, 512, 10,
            SpriteRasterCommand::Tile_Material(dry ? 0 : 9), SceneRasterMode::Terrain, 0});
        rows.insert(rows.end(), height, {offset, stride, SpriteRasterRow::FlatDepth, 10, 0, 0, stride});
        rows.insert(rows.end(), spriteSize, {offset, spriteSize, SpriteRasterRow::FlatDepth, 10, 0, 0, spriteSize});
    }
    const unsigned count = benchmark ? 1024 : 2;
    for (unsigned i = 0; i < count; ++i) {
        SpriteRasterCommand c{};
        c.x = benchmark ? int(i * 37 % (world.right - spriteSize)) : int((i * 2 + 1) * width / 4 - spriteSize / 2);
        c.y = benchmark ? int(i * 53 % (height - spriteSize)) : int(height / 2 - spriteSize / 2);
        // Keep the emitter band near the middle for the composite-only test.
        if (composite) c.y = int(height / 2 - 48 + i * 53 % 96);
        c.width = c.height = spriteSize;
        c.mode = SceneRasterMode::IndexedSprite;
        c.paletteOffset = 256;
        c.baseZ = 20;
        c.depthWrite = 0;
        c.emission = building ? Building_Bloom_Emission(true, true) : Animation_Bloom_Emission(-1, bright, true, combat || bright);
        if (building) c.emissionPaletteOffset = c.paletteOffset | SpriteRasterCommand::BuildingEmission;
        if (surface && i % 4 == 0) {
            auto shadow = c;
            shadow.mode = SceneRasterMode::ShadowSprite;
            shadow.tint = 128u << 16;
            shadow.emission = 0;
            shadow.x += (shadow.x >= 10 ? -10 : 10);
            shadow.firstRow = unsigned(rows.size()) - spriteSize;
            commands.push_back(shadow);
        }
        if (reflect && i % 5 == 0) c.Set_Water_Line(spriteSize - 1);
        commands.push_back(c);
    }
    SpriteRasterCommand hud{};
    hud.x = width / 4 + 20; hud.y = height / 2 - 6;
    hud.width = 24; hud.height = 12; hud.firstRow = spriteSize;
    hud.mode = SceneRasterMode::Solid; hud.tint = 31; hud.depthWrite = 0;
    commands.push_back(hud);
    SpriteRasterInput input{width, height, {}, {}, commands, rows, bytes, palette};
    if (surface) {
        input.water = {0, 0, 2.f, 1.f, 0.55f, true};
    }
    input.planes.color = background.data();
    input.planes.pitch = width * sizeof(unsigned short);
    input.planes.world = {0, 0, unsigned(world.right), height};
    Dx11SpriteRaster raster;
    Dx11Bloom bloom;
    Dx11FrameRenderer renderer;
    if (FAILED(renderer.Initialize(*device.Get()))) return 1;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = width; td.Height = height;
    td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target;
    ComPtr<ID3D11RenderTargetView> targetView;
    if (FAILED(device->CreateTexture2D(&td, nullptr, &target)) ||
        FAILED(device->CreateRenderTargetView(target.Get(), nullptr, &targetView))) return 1;
    bool bounded = false;
    BattlePresentation layout{};
    ID3D11ShaderResourceView *scene = nullptr, *emission = nullptr, *glow = nullptr;
    const auto compose = [&](unsigned debug) {
        const bool ok = renderer.Draw_Sprite_Scene(*context.Get(), *targetView.Get(), width, height,
            *scene, width, height, layout, glow, world, settings.intensity, emission, settings.exposure, debug,
            raster.Bloom_Visibility_View(), raster.Water_View(), input.water, raster.Reflection_View(),
            bounded ? bloom.Composite_Bounds() : ScenePlaneRect{});
        context->OMSetRenderTargets(0, nullptr, nullptr);
        return ok;
    };
    const auto draw = [&](bool enabled, unsigned debug) {
        settings.enabled = enabled && !surface;
        input.water.surface.smaa = enabled && surface;
        Set_Bloom_Settings(settings);
        RasterFailure failure{};
        scene = raster.Render_Checked(*device.Get(), *context.Get(), input, failure);
        if (!scene) { std::fprintf(stderr, "FAIL: HDR fixture raster %u\n", unsigned(failure)); return false; }
        emission = raster.Emission_View();
        glow = emission ? bloom.Build(*device.Get(), *context.Get(), *emission, width, height, world, settings,
            bounded ? raster.Emission_Bounds() : ScenePlaneRect{}) : nullptr;
        if (settings.enabled && !glow) { std::fputs("FAIL: HDR fixture bloom\n", stderr); return false; }
        return compose(debug);
    };
    bounded = composite;
    if (!draw(false, 0) || !draw(true, 0)) return 1;
    if (benchmark) {
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC info{};
        if (SUCCEEDED(device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&info)))
            std::printf("Adapter: %ls\n", info.Description);
        // Keep all three input views resident and unchanged for both
        // composite paths. Only the bounds sent to the pixel shader vary.
        if (composite) {
            const auto r = bloom.Composite_Bounds();
            std::printf("Halo bounds %u,%u to %u,%u\n", r.left, r.top, r.right, r.bottom);
            if (r.bottom <= r.top || r.bottom - r.top >= height) return 1;
        }
        for (unsigned pass = 0; pass < (composite ? 4u : 2u); ++pass) {
            const bool enabled = pass == 1 || pass == 2;
            bounded = composite && enabled;
            const auto submit = [&] { return composite ? compose(0) : draw(enabled, 0); };
            for (unsigned i = 0; i < 12; ++i) if (!submit()) return 1;
            D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP_DISJOINT};
            ComPtr<ID3D11Query> disjoint, start, finish;
            if (FAILED(device->CreateQuery(&desc, &disjoint))) return 1;
            desc.Query = D3D11_QUERY_TIMESTAMP;
            if (FAILED(device->CreateQuery(&desc, &start)) || FAILED(device->CreateQuery(&desc, &finish))) return 1;
            context->Begin(disjoint.Get()); context->End(start.Get());
            const auto begin = std::chrono::steady_clock::now();
            constexpr unsigned frames = 32;
            for (unsigned i = 0; i < frames; ++i) if (!submit()) return 1;
            const auto submitted = std::chrono::steady_clock::now();
            context->End(finish.Get()); context->End(disjoint.Get()); context->Flush();
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
            // A ready disjoint query does not guarantee both timestamps are available.
            const auto read = [&](ID3D11Query* query, auto& value) {
                for (unsigned wait = 0; wait < 10000; ++wait) {
                    const HRESULT ready = context->GetData(query, &value, sizeof value, 0);
                    if (ready != S_FALSE) return ready == S_OK;
                    Sleep(1);
                }
                return false;
            };
            UINT64 a = 0, b = 0;
            if (!read(disjoint.Get(), clock) || clock.Disjoint || !clock.Frequency ||
                !read(start.Get(), a) || !read(finish.Get(), b) || b <= a) {
                std::fputs("Invalid GPU timestamp interval\n", stderr);
                return 1;
            }
            const char* effect = composite ? "composite only, bounds" : dry ? "land + shadows, SMAA" : reflect ? "reflections + shadows, SMAA" :
                surface ? "water + shadows, SMAA" : "Bloom";
            std::printf("1920x1080, %u indexed 32x32 animation commands, %s %s: submission %.3f ms/frame, GPU timestamp span %.3f ms/frame\n",
                count, effect, enabled ? "on" : "off", std::chrono::duration<double, std::milli>(submitted - begin).count() / frames,
                double(b - a) * 1000 / double(clock.Frequency) / frames);
        }
        return 0;
    }
    td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    if (FAILED(device->CreateTexture2D(&td, nullptr, &staging))) return 1;
    const auto capture = [&](bool enabled, unsigned debug) {
        std::vector<unsigned> pixels;
        if (!draw(enabled, debug)) return pixels;
        context->CopyResource(staging.Get(), target.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return pixels;
        pixels.resize(width * height);
        for (unsigned y = 0; y < height; ++y)
            std::memcpy(pixels.data() + y * width, static_cast<const char*>(mapped.pData) + y * mapped.RowPitch, width * 4);
        context->Unmap(staging.Get(), 0);
        return pixels;
    };
    const std::vector<unsigned> panels[]{capture(false, 0), capture(true, 1), capture(true, 2), capture(true, 0)};
    for (const auto& panel : panels) if (panel.size() != width * height) return 1;
    // Compare the full filter and composite against the presenter's
    // localized path, including diagnostics and fractional source taps.
    bounded = true;
    for (unsigned debug : {0u, 1u, 2u}) {
        if (capture(true, debug) != panels[debug ? debug : 3]) return 1;
    }
    const auto halo = bloom.Composite_Bounds();
    if (halo.top == 0 || halo.bottom >= height || halo.top >= halo.bottom) return 1;
    layout.source = layout.logical = {LONG(width), LONG(height)};
    layout.sourceWorld = layout.logicalWorld = world;
    layout.image = {0, 0, world.right - 61, world.bottom - 37};
    layout.shake = {2, -1};
    layout.smoothDownscale = true;
    const auto saved = settings;
    for (float exposure : {1.f, 1.5f}) {
        settings.exposure = exposure;
        bounded = false;
        const auto reference = capture(true, 0);
        bounded = true;
        if (reference.empty() || reference != capture(true, 0)) return 1;
    }
    layout = {};
    settings = saved;
    std::vector<unsigned> ordinary;
    if (combat || bright || building) {
        commands[0].emission = commands[1].emission = Animation_Bloom_Emission(-1, false);
        commands[0].emissionPaletteOffset = commands[1].emissionPaletteOffset = SpriteRasterCommand::NoShade;
        ordinary = capture(true, 0);
        if (ordinary.size() != width * height) return 1;
    }
    unsigned haloOutside = 0, visibleOutside = 0, peakOutside = 0;
    unsigned long long selectedContrast = 0, ordinaryContrast = 0;
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < unsigned(world.right); ++x) {
            const bool inside = y >= unsigned(commands[0].y) && y < unsigned(commands[0].y) + spriteSize &&
                ((x >= unsigned(commands[0].x) && x < unsigned(commands[0].x) + spriteSize) ||
                 (x >= unsigned(commands[1].x) && x < unsigned(commands[1].x) + spriteSize));
            const bool ui = x >= unsigned(hud.x) && x < unsigned(hud.x + hud.width) && y >= unsigned(hud.y) && y < unsigned(hud.y + hud.height);
            const unsigned at = y * width + x;
            if (!inside && !ui && (panels[1][at] & 0xffffffu)) {
                std::fprintf(stderr, "FAIL: source outside animation at %u,%u\n", x, y); return 1;
            }
            if (!inside && !ui && (panels[2][at] & 255) > 2 && panels[3][at] != panels[0][at]) ++haloOutside;
            if (!inside && !ui) {
                const auto a = panels[0][at], b = panels[3][at];
                const auto delta = [](unsigned a, unsigned b) { return a > b ? a - b : b - a; };
                const unsigned contrast = (std::max)(delta(a & 255, b & 255), (std::max)(
                    delta((a >> 8) & 255, (b >> 8) & 255), delta((a >> 16) & 255, (b >> 16) & 255)));
                peakOutside = (std::max)(peakOutside, contrast);
                visibleOutside += contrast >= 4;
                selectedContrast += contrast;
                if (!ordinary.empty()) {
                    const auto c = ordinary[at];
                    ordinaryContrast += (std::max)(delta(a & 255, c & 255), (std::max)(
                        delta((a >> 8) & 255, (c >> 8) & 255), delta((a >> 16) & 255, (c >> 16) & 255)));
                }
            }
            if (ui && panels[0][at] != panels[3][at]) { std::fputs("FAIL: HUD changed\n", stderr); return 1; }
        }
    }
    if (haloOutside < 100) { std::fprintf(stderr, "FAIL: only %u outside halo pixels\n", haloOutside); return 1; }
    if (argc > 3 && std::strcmp(argv[2], "preview") == 0) {
        const std::filesystem::path path(argv[3]);
        if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        file << "P6\n" << width * 2 << ' ' << height * 2 << "\n255\n";
        for (unsigned y = 0; y < height * 2; ++y) {
            for (unsigned x = 0; x < width * 2; ++x) {
                const unsigned c = panels[(y / height) * 2 + x / width][(y % height) * width + x % width];
                const char rgb[]{char(c), char(c >> 8), char(c >> 16)};
                file.write(rgb, sizeof rgb);
            }
        }
        if (!file) return 1;
    }
    std::printf("HDR pipeline: non-Bright indexed animations, isolated source, %u halo pixels outside sprite rectangles, exact HUD (%s)\n",
        haloOutside, hardware ? "hardware" : "WARP");
    std::printf("Outside-source RGB8 contrast: %u pixels >= 4, peak %u, threshold %.3f, knee %.3f\n",
        visibleOutside, peakOutside, settings.threshold, settings.knee);
    if (!ordinary.empty()) {
        std::printf("Source RGB8 contrast sum: selected %llu, ordinary %llu\n", selectedContrast, ordinaryContrast);
        if (building ? selectedContrast >= ordinaryContrast : selectedContrast <= ordinaryContrast) {
            std::fputs("FAIL: building/combat source contrast ordering\n", stderr); return 1;
        }
    }
    if (argc <= 4 && (visibleOutside < 1000 || peakOutside < (building ? 8u : 12u))) {
        std::fputs("FAIL: default halo has insufficient RGB8 contrast\n", stderr); return 1;
    }
    return 0;
}
