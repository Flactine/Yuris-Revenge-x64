// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_sprite_raster.h"
#include "../render_pass.h"
#include "../scene_color.h"
#include "../surface_marker.h"
#include "../building_shadow.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #x); return 1; } } while (0)

// An intentionally indiscriminate writer. Even this program may not repaint
// the HUD, recover hidden input through neighbors, or disturb native Z.
constexpr char Probe[] = R"(
cbuffer Frame : register(b0) { uint4 header; uint4 device; uint2 size; uint2 start; };
cbuffer Params : register(b1) { uint4 options; };
cbuffer Layout : register(b2) { uint inputBase, layerBase, shadowBase, flags; };
StructuredBuffer<uint> scene : register(t0);
StructuredBuffer<uint> layers : register(t1);
StructuredBuffer<uint> fullColor : register(t2);
RWStructuredBuffer<uint> output : register(u0);
[numthreads(8,8,1)]
void Main(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    uint i = id.y * size.x + id.x;
    uint count, stride;
    scene.GetDimensions(count, stride);
    uint hidden = 0;
    uint pixels = size.x * size.y;
    if (options.x != 6) {
        hidden = scene[0] | scene[size.x * 8 + 18] | scene[size.x * 9 + 21] |
            scene[size.x * 10 + 32] | scene[size.x * 10 + 36];
        if (options.x == 7 || options.x == 10) {
            hidden |= scene[pixels] | scene[pixels + size.x * 8 + 18] | scene[pixels + size.x * 9 + 21] |
                scene[pixels + size.x * 10 + 32] | scene[pixels + size.x * 10 + 36];
        }
    }
    if (options.x >= 8u) {
        uint words, pitch;
        layers.GetDimensions(words,pitch);
        if (!layerBase || words != pixels*(options.x == 10u ? 4u : 2u) || pitch != 4) hidden = 1;
        for (uint j = 0; j < words; j += pixels)
            hidden |= layers[j] | layers[j+size.x*8+18] | layers[j+size.x*9+21] |
                layers[j+size.x*10+32] | layers[j+size.x*10+36];
        if (inputBase) hidden |= fullColor[0] | fullColor[size.x*8+18] | fullColor[size.x*9+21] |
            fullColor[size.x*10+32] | fullColor[size.x*10+36];
    }
    if (header.x != 96 || header.y != 37 || count != pixels * (options.x == 7 || options.x == 10 ? 2 : 1) || stride != 4 || hidden) {
        output[i] = 0xffff00ff;
        return;
    }
    if (options.x == 1) {
        uint kind = (scene[i] >> 16) & 15u;
        output[i] = kind == 1 ? 0xffffffff : kind == 2 ? 0xffff0000 :
            kind == 4 ? 0xff00ff00 : kind == 6 ? 0xff0000ff : kind == 7 ? 0xff00ffff : 0xffffff00;
    } else if (options.x == 2) {
        // A second provider must see the first provider's resolved output.
        output[i] = (scene[i] & 65535u) == 0xf800 ? 0xff00ffff : 0u;
    } else if (options.x == 3) {
        if (id.x == 12u) output[i] = 0x80ff0000;
    } else if (options.x == 4) {
        uint data = scene[i] >> 16;
        output[i] = data == (0x8000 | (13 << 9) | (18 << 4) | 2) ? 0xff0000ff :
            data == 0x8004 ? 0xff00ff00 : data == 1 ? 0xffffff00 : 0xffff0000;
    } else if (options.x == 5) {
        uint data = scene[i] >> 16;
        output[i] = data == (8 | (1 << 4)) ? 0xff00ff00 :
            data == (8 | (255 << 4)) ? 0xff0000ff : data == 6 ? 0xffff0000 : 0xffffff00;
    } else if (options.x == 6) {
        // Re-encode the full YRD1 byte losslessly across R5/B5.
        uint value = (scene[i] >> 20) & 255;
        output[i] = 0xff000000 | (((value >> 3) * 255 + 15) / 31 << 16) |
            (((value & 7) * 255 + 3) / 7);
    } else if (options.x == 7) {
        uint light = scene[pixels + i];
        output[i] = light == 0 ? 0xff000000 : light == (256u << 20) ? 0xffff0000 :
            light == ((256u << 20) | 256u) ? 0xff00ff00 : 0xff0000ff;
    } else if (options.x == 8) {
        uint tag = scene[i] >> 16;
        uint g = layers[i], d = layers[i+pixels];
        if (inputBase && id.x < 15u && fullColor[i] == 0xff234283u) output[i] = 0x8029e283;
        else if ((tag & 15u) == 9u && g == (0x51000000u | 0x8000u | (13<<9) | (18<<4) | 2u) && !d)
            output[i] = 0xff00ffff;
        else if ((tag & 15u) == 8u && d && d == options.y && ((g>>9)&63u) == 13u)
            output[i] = 0xff0000ff;
        else if (g == (0x8004u | (9<<16))) output[i] = 0xff00ff00;
        else output[i] = 0xffff0000;
    } else if (options.x == 11) {
        uint d = layers[i+pixels];
        output[i] = ((scene[i]>>16)&15) == 8u && d == (options.y | (options.z<<15)) ?
            0xff00ffff : 0xffff0000;
    } else if (options.x == 9) {
        uint normal = layers[i+pixels];
        output[i] = normal == 0x818080ffu ? 0xffff0000 :
            normal == 0x8180ff80u ? 0xff00ff00 : !normal ? 0xff000000 : 0xffffffff;
    } else if (options.x == 10) {
        uint rgb = layers[i+2*pixels];
        uint loss = layers[i+3*pixels];
        output[i] = !shadowBase ? 0xffff00ff :
            (rgb == scene[i+pixels] && !loss) ? 0xff00ff00 :
            ((rgb>>20) < 60u && (rgb&1023u)==256u && loss>80 && loss<140) ? 0xff0000ff : 0xffff0000;
    } else output[i] = 0xffff0000;
}
)";

static std::vector<unsigned> Read(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11ShaderResourceView* view, unsigned pixels)
{
    if (!view) return {};
    ComPtr<ID3D11Resource> resource;
    ComPtr<ID3D11Buffer> buffer, staging;
    view->GetResource(&resource);
    if (FAILED(resource.As(&buffer))) return {};
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.ByteWidth < pixels * 4) return {};
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.StructureByteStride = desc.BindFlags = desc.MiscFlags = 0;
    if (FAILED(device.CreateBuffer(&desc, nullptr, &staging))) return {};
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return {};
    D3D11_SHADER_RESOURCE_VIEW_DESC range{};
    view->GetDesc(&range);
    auto* begin = static_cast<const unsigned*>(mapped.pData) + range.Buffer.FirstElement;
    std::vector<unsigned> result(begin, begin + pixels);
    context.Unmap(staging.Get(), 0);
    return result;
}

static int CheckEntry(ID3D11Device& device, ID3D11DeviceContext& context, const RenderDevicePublication& live,
    const std::shared_ptr<RenderProgram>& program, Dx11SpriteRaster& raster,
    std::span<const unsigned char> atlas, const char* id)
{
    const auto depth = BuildingDepth::Find(atlas, id);
    CHECK(depth.pixels && FacadeSamples::Fits(depth.width, depth.height));
    FacadeSamples samples;
    samples.Bake(depth, nullptr);
    const auto w = unsigned(depth.width), h = unsigned(depth.height);
    CHECK(samples.pairs.size() == w*h*2 && samples.x == depth.x && samples.y == depth.y);
    std::vector<unsigned short> base(w*h, 0x3456), alpha(w*h, 127);
    std::vector<unsigned> bytes((w+3)/4, 0x01010101), tables(512);
    tables[257] = 0xabcd;
    std::vector<SpriteRasterRow> rows(h, {0, w, SpriteRasterRow::FlatDepth, 10, 0, 0, w});
    SpriteRasterCommand draw{0, 0, int(w), int(h), 0, 0, 256, 10, 0, SceneRasterMode::IndexedSprite, 0};
    draw.lightOffset = unsigned(bytes.size()*4);
    draw.lightStride = SpriteRasterCommand::PairedLight | (w*2);
    bytes.resize(bytes.size() + (samples.pairs.size()+3)/4);
    std::memcpy(reinterpret_cast<unsigned char*>(bytes.data()) + draw.lightOffset, samples.pairs.data(), samples.pairs.size());
    RenderSubmission render{};
    render.world = YR::ECS::WorldLifetime();
    render.frame = {sizeof(YR_RenderFrameV1), 37, renderScenario.load(), live.Read(), w, h, 0, 0, w, h};
    render.count = render.worldEnd = 1;
    render.passes[0].program = program;
    program->inputs = YR_RENDER_BUILDING_HEIGHT;
    render.passes[0].parameters.words[0] = 6;
    SpriteRasterInput input{w, h, {}, {}, {&draw, 1}, rows, bytes, tables};
    input.planes.color = base.data();
    input.planes.pitch = w*2;
    input.planes.alpha = alpha;
    input.planes.world = {0, 0, w, h};
    input.render = &render;
    RasterFailure failure{};
    auto* source = raster.Render_Checked(device, context, input, failure);
    const auto native = Read(device, context, source, w*h);
    const auto out = Read(device, context, raster.Extension_View(), w*h);
    CHECK(native.size() == w*h && out.size() == w*h);
    const auto pedestal = depth.FoundationOffset();
    unsigned covered = 0;
    for (unsigned i = 0; i < w*h; ++i) {
        const int sample = int(depth.pixels[i]);
        const unsigned encoded = sample ? (std::max)(1, sample - pedestal) : 0;
        const unsigned packed = ((encoded >> 3) << 11) | (((encoded & 7)*31+3)/7);
        CHECK((native[i] & 65535u) == 0xabcdu && out[i] == ((native[i] & 0xffff0000u) | packed));
        covered += sample != 0;
    }
    std::printf("YRD1 %s %ux%u (%d,%d), %u covered, %u pixels matched.\n", id, w,h,depth.x,depth.y,covered,w*h);
    return 0;
}

// Optional private data smoke test. No game assets or mod-specific names
// are required for the ordinary fixture or the SDK archive.
static int CheckAtlas(ID3D11Device& device, ID3D11DeviceContext& context, const RenderDevicePublication& live,
    const std::shared_ptr<RenderProgram>& program)
{
    const auto path = _wgetenv(L"YR_TEST_BUILDING_DEPTH");
    const auto id = std::getenv("YR_TEST_RENDER_BUILDING");
    if (!path || !id) return 0;
    FILE* file = nullptr;
    CHECK(!_wfopen_s(&file, path, L"rb") && file);
    std::fseek(file, 0, SEEK_END);
    const auto size = std::ftell(file);
    std::rewind(file);
    std::vector<unsigned char> atlas(size > 8 && size <= 64*1024*1024 ? size : 0);
    const auto read = std::fread(atlas.data(), 1, atlas.size(), file);
    std::fclose(file);
    CHECK(read == atlas.size() && atlas.size() >= 8 && !std::memcmp(atlas.data(), "YRD1", 4));
    Dx11SpriteRaster raster;
    if (std::strcmp(id, "*")) return CheckEntry(device,context,live,program,raster,atlas,id);
    // Reuse one real device/raster across all shapes and sizes. This also
    // exercises growing, shrinking and identical-sized consecutive inputs.
    uint32_t count = 0;
    std::memcpy(&count, atlas.data()+4, 4);
    CHECK(count && count <= 65536 && 8u + 28u*count <= atlas.size());
    for (uint32_t i=0; i<count; ++i) {
        char key[17]{};
        std::memcpy(key, atlas.data()+8+28*i, 16);
        if (CheckEntry(device,context,live,program,raster,atlas,key)) {
            std::fprintf(stderr,"Failure at YRD1 record %u (%s)\n",i,key);
            return 1;
        }
    }
    std::printf("PASS all %u YRD1 records.\n",count);
    return 0;
}

int main(int argc, char** argv)
{
    const bool hardware = argc > 1 && !std::strcmp(argv[1], "hardware");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))) return hardware ? 77 : 1;
    RenderDevicePublication live;
    live.Publish(true, !hardware);
    ComPtr<ID3DBlob> code, log;
    const auto compiled = D3DCompile(Probe, sizeof(Probe)-1, nullptr, nullptr, nullptr, "Main", "cs_5_0",
        D3DCOMPILE_ENABLE_STRICTNESS, 0, &code, &log);
    if (log) std::fputs(static_cast<const char*>(log->GetBufferPointer()), stderr);
    CHECK(SUCCEEDED(compiled));
    const auto program = [&] {
        auto p = std::make_shared<RenderProgram>();
        auto* bytes = static_cast<const unsigned char*>(code->GetBufferPointer());
        p->dxbc.assign(bytes, bytes+code->GetBufferSize());
        return p;
    };
    Dx11SpriteRaster raster;
    constexpr unsigned w = 99, h = 69;
    std::vector<unsigned short> base(w*h, 0x3456), alpha(w*h, 127);
    std::vector<unsigned> bytes(32, 0x01010101), tables(1024);
    tables[257] = 0x2210;
    tables[513] = 0xaabb;
    // The entire table is immutable once the terrain stream is published.
    tables[512 + 255] = 0x07e0;
    std::vector<SpriteRasterCommand> draws;
    std::vector<SpriteRasterRow> rows;
    const auto rect = [&](int x, int y, unsigned width, int height, SceneRasterMode mode, unsigned tint, unsigned palette) {
        draws.push_back({x, y, int(width), height, unsigned(rows.size()), 0, palette, 10, tint, mode, 0});
        rows.insert(rows.end(), height, {0, width, SpriteRasterRow::FlatDepth, 10, 0, 0, width});
        if (mode == SceneRasterMode::Solid) rows[draws.back().firstRow] = {};
    };
    using Mode = SceneRasterMode;
    rect(0, 0, w-10, h, Mode::Terrain, 0, 256);
    draws.back().lightOffset = SpriteRasterCommand::Tile_Geometry(13, 18);
    rect(40, 0, 8, h, Mode::Terrain, SpriteRasterCommand::Tile_Material(9), 256);
    draws.back().lightOffset = SpriteRasterCommand::Tile_Geometry(0, 0);
    static_assert(!SpriteRasterCommand::Tile_Geometry(-1, 0) && !SpriteRasterCommand::Tile_Geometry(64, 0) &&
        !SpriteRasterCommand::Tile_Geometry(0, 21));
    rect(50, 0, 8, h, Mode::Terrain, SpriteRasterCommand::Tile_Material(11), 256);
    const auto terrainRows = unsigned(rows.size());
    rect(24, 6, 6, 9, Mode::IndexedSprite, 0, 512);
    // A cropped facade, with a row stride larger than the rendered width.
    // The first three pixels are at foundation height, maximum, and missing.
    std::vector<unsigned char> measurements(9*7, 0);
    for (int y=0; y<9; ++y) {
        measurements[7*y + 1] = 1;
        measurements[7*y + 2] = 255;
    }
    FacadeSamples facade;
    CHECK(!facade.Matches(nullptr));
    facade.Bake({-1, 0, 7, 9, measurements.data()}, nullptr);
    CHECK(facade.Matches(nullptr) && facade.pairs.size() == 126);
    auto& building = draws.back();
    building.lightOffset = unsigned(bytes.size()*4) + 2;
    building.lightStride = SpriteRasterCommand::PairedLight | (facade.material<<16) | 14u;
    CHECK(building.Light_Bytes() == 124 && building.Light_Byte(5,8) == building.lightOffset + 122);
    const auto at = bytes.size();
    bytes.resize(at + (facade.pairs.size()+3)/4);
    std::memcpy(bytes.data() + at, facade.pairs.data(), facade.pairs.size());
    RenderSubmission render{};
    render.world = YR::ECS::WorldLifetime();
    render.worldEnd = unsigned(draws.size());
    rect(32, 6, 3, 9, Mode::IndexedSprite, 0, 512); // Same art in foreground.
    rect(36, 6, 3, 9, Mode::Solid, 0x0123, 0);
    alpha[8*w+18] = 0;
    alpha[9*w+21] = 50;
    SpriteRasterInput input{w, h, {}, {}, draws, rows, bytes, tables};
    input.planes.color = base.data();
    input.planes.pitch = w * 2;
    input.planes.alpha = alpha;
    input.planes.world = {3, 4, w-6, h-1};
    renderScenario = 1;
    render.frame = {sizeof(YR_RenderFrameV1), 37, 1, live.Read(), w, h, 3, 4, w-6, h-1};
    render.count = 1;
    render.passes[0].program = program();
    auto submit = [&](bool reject = false, ColorOutput888* color = nullptr) {
        RasterFailure error{};
        auto* native = raster.Render_Checked(*device.Get(), *context.Get(), input, error, color);
        if (reject && (native || error != RasterFailure::InvalidInput)) {
            std::fprintf(stderr, "invalid command accepted or wrong failure %u\n", unsigned(error));
            return std::vector<unsigned>{1};
        }
        if (!native && !reject) std::fprintf(stderr,"raster failure %u\n", unsigned(error));
        return Read(*device.Get(), *context.Get(), native, input.width*input.height);
    };
    auto visible = [&] { return Read(*device.Get(), *context.Get(), raster.Extension_View(), input.width*input.height); };
    const auto native = submit();
    CHECK(native.size() == w*h && !raster.Extension_View());
    input.render = &render;
    CHECK(submit() == native && !raster.Water_View());
    const auto red = visible();
    CHECK(red.size() == native.size());
    for (unsigned i = 0; i < w*h; ++i) {
        const unsigned x = i%w, y = i/w;
        const bool eligible = x>=3 && x<w-10 && y>=4 && y<h-1 && alpha[i]>=127 &&
            !(y>=6 && y<15 && ((x>=32 && x<35) || (x>=36 && x<39)));
        const unsigned expected = eligible ? ((native[i] & 0xffff0000u) | 0xf800u) : native[i];
        if (red[i] != expected) std::fprintf(stderr,"pixel %u,%u: %x vs %x\n", x,y,red[i],expected);
        CHECK(red[i] == expected);
    }
    CHECK(render.passes[0].program->status == YR_RENDER_SUBMITTED);
    // Legacy passes and RGB888 use u7 for different data. Only an admitted
    // pass can claim it. The next ordinary scene must recover its exact RGB.
    SceneColors888 bank;
    using Role = SceneColors888::Role;
    const std::span<const unsigned> packed(tables);
    std::vector<BGRA8> palette(512);
    palette[1] = BGRA8::Pack({35, 66, 131});
    bank.Capture(packed.first(256), 0, Role::Shades);
    bank.Capture(packed.first(512), 256, Role::Palette, std::span(palette).first(256));
    palette[1] = BGRA8::Pack({171, 86, 219});
    bank.Capture(packed, 512, Role::Palette, palette);
    ColorOutput888 color{bank, ColorOutput888::DefaultBudget};
    CHECK(submit(false, &color) == native && visible() == red);
    CHECK(color.status == ColorStatus888::Composite && !color.view);
    --render.frame.left; // A stale submission must not force compatibility mode.
    CHECK(submit(false, &color) == native && !raster.Extension_View());
    CHECK(color.status == ColorStatus888::Ready && color.view);
    const auto detailed = Read(*device.Get(), *context.Get(), color.view, w*h);
    CHECK(detailed.size() == native.size() && detailed[8*w+10] == 0xff234283u);
    ++render.frame.left;
    CHECK(submit(false, &color) == native && visible() == red);
    CHECK(color.status == ColorStatus888::Composite && !color.view);
    input.render = nullptr;
    CHECK(submit(false, &color) == native && !raster.Extension_View());
    CHECK(color.status == ColorStatus888::Ready && color.view);
    CHECK(Read(*device.Get(), *context.Get(), color.view, w*h) == detailed);
    input.render = &render;
    // Test compressed terrain replay and switching from a dry to a wet frame.
    input.planes.terrain = {5, terrainRows, unsigned(bytes.size()), unsigned(tables.size()), 3, 1};
    render.passes[0].parameters.words[0] = 1;
    CHECK(submit() == native);
    const auto material = visible();
    CHECK(material.size() == native.size() && submit() == native && visible() == material);
    CHECK((material[8*w+10] & 65535) == 0xf800 && (material[8*w+42] & 65535) == 0x07e0);
    CHECK((material[8*w+26] & 65535) == 0x001f && (material[8*w+53] & 65535) == 0xffff);
    // Values survive warmup, creation and replay. A level-zero flat tile
    // must not be mistaken for an unsupported tile. No hidden geometry.
    render.passes[0].parameters.words[0] = 4;
    CHECK(submit() == native && (visible()[8*w+10] & 65535) == 0xf800);
    render.passes[0].program->inputs = YR_RENDER_TILE_GEOMETRY;
    for (int i = 0; i < 4; ++i) {
        CHECK(submit() == native);
        const auto g = visible();
        CHECK(g.size() == native.size() && (g[8*w+10] & 65535) == 0x001f);
        CHECK((g[8*w+42] & 65535) == 0x07e0 && (g[8*w+53] & 65535) == 0xffe0);
    }
    render.passes[0].program->inputs = 0;
    CHECK(submit() == native && (visible()[8*w+10] & 65535) == 0xf800);
    render.passes[0].program->inputs = YR_RENDER_BUILDING_HEIGHT;
    render.passes[0].parameters.words[0] = 5;
    CHECK(submit() == native);
    const auto measured = visible();
    CHECK(measured.size() == native.size() && (measured[8*w+24] & 65535) == 0x07e0);
    CHECK((measured[14*w+25] & 65535) == 0x001f && (measured[8*w+26] & 65535) == 0xf800);
    render.passes[0].program->inputs = 0;
    CHECK(submit() == native && (visible()[8*w+24] & 65535) == 0xf800);
    render.passes[0].parameters.words[0] = 1;
    render.passes[0].program->inputs = YR_RENDER_SURFACES | YR_RENDER_BUILDING_HEIGHT;
    render.passes[0].parameters.words[0] = 8;
    render.passes[0].parameters.words[1] = facade.material;
    for (int i=0; i<4; ++i) {
        CHECK(submit(false, &color) == native);
        CHECK(color.status == ColorStatus888::Ready && color.view && raster.Extension_High_View());
        CHECK(Read(*device.Get(), *context.Get(), color.view, w*h) == detailed);
        const auto full = Read(*device.Get(), *context.Get(), raster.Extension_High_View(), w*h);
        const auto main = visible();
        CHECK(full.size() == w*h && main.size() == w*h);
        CHECK(full[8*w+10] == 0xff269283u && full[8*w+18] == detailed[8*w+18]);
        CHECK(full[10*w+32] == detailed[10*w+32] && full[0] == detailed[0]);
        CHECK((main[8*w+24] & 65535) == 0x1f && (main[8*w+25] & 65535) == 0x1f);
        CHECK((main[8*w+26] & 65535) == 0xf800 && (main[8*w+42] & 65535) == 0x07e0);
        for (unsigned j=0; j<w*h; ++j) CHECK((main[j]>>16) == (native[j]>>16));
    }
    {
        const auto sprite = draws[3];
        BridgeSurfaceScope deck(17);
        { BridgeSurfaceScope unmarked(-1); CHECK(!bridgeMarker); }
        draws[3].lightOffset = bridgeMarker;
        draws[3].lightStride = 0;
        CHECK(submit().size() == w*h && !raster.Extension_High_View());
        const auto bridge = visible();
        CHECK(bridge.size() == w*h && (bridge[10*w+25] & 65535) == 0x07ff);
        draws[3].lightOffset = 0;
        CHECK(submit().size() == w*h && (visible()[10*w+25] & 65535) == 0xf800);
        draws[3] = sprite;
    }
    CHECK(!bridgeMarker);
    // A CPU lock can materialize a building and its TMP before the weather
    // pass. Recover the same facade and sprite tags, but never repaint the
    // color or depth and never hand a later CPU edit to an extension.
    {
        const auto tile = draws[0], sprite = draws[3];
        const auto stream = input.planes.terrain;
        input.planes.terrain = {};
        const auto original = base;
        const unsigned roof = 8*w+25, gem = 8*w+26;
        std::vector<unsigned short> depth(w*h,0xffffu);
        input.planes.depth = depth;
        draws[0].voxelY = SpriteRasterCommand::MaterializedLight;
        draws[3].voxelX = SpriteRasterCommand::MaterializedLight;
        // Covered TMP pixels no longer match. Only the winning SHP can
        // supply its own height. Exercise both RLE and indexed rows.
        render.passes[0].parameters.words[0] = 5;
        for (const auto mode : {Mode::LitSprite, Mode::IndexedSprite}) {
            draws[3].mode = mode;
            for (const auto write : {0u, 1u}) {
                draws[3].depthWrite = write;
                const unsigned short z = write ? 10 : 0xffffu;
                for (unsigned y=6; y<15; ++y) for (unsigned x=24; x<30; ++x) {
                    base[y*w+x] = static_cast<unsigned short>(native[y*w+x]);
                    depth[y*w+x] = z;
                }
                for (auto* precision : {static_cast<ColorOutput888*>(nullptr), &color}) {
                    auto scene = submit(false,precision);
                    auto pass = visible();
                    CHECK(scene.size()==w*h && pass.size()==w*h);
                    CHECK((scene[roof]>>16)==z && (scene[gem]>>16)==z);
                    CHECK((scene[roof]&65535u)==base[roof] && (scene[gem]&65535u)==base[gem]);
                    CHECK((pass[roof]&65535u)==0x001f && (pass[gem]&65535u)==0xf800);
                }
                base[gem] = 0x0055;
                depth[roof] = 9;
                auto scene = submit();
                auto pass = visible();
                CHECK(scene.size()==w*h && pass.size()==w*h);
                CHECK((scene[gem]&65535u)==0x0055 && pass[gem]==scene[gem] && pass[roof]==scene[roof]);
                base[gem] = static_cast<unsigned short>(native[gem]);
                depth[roof] = z;
            }
        }
        alpha[gem] = 50;
        const auto boundary = render.worldEnd;
        render.worldEnd = 3;
        auto scene = submit();
        auto pass = visible();
        CHECK(scene.size()==w*h && pass.size()==w*h && pass[roof]==scene[roof]);
        render.worldEnd = boundary;
        scene = submit();
        pass = visible();
        CHECK(scene.size()==w*h && pass.size()==w*h && pass[gem]==scene[gem]);
        alpha[gem] = 127;
        draws[0] = tile;
        draws[3] = sprite;
        render.passes[0].parameters.words[0] = 8;
        base = original;
        input.planes.color = base.data();
        input.planes.depth = {};
        input.planes.terrain = stream;
        CHECK(submit()==native);
    }
    // Neutral measurement uses exactly the same paired samples as a lit
    // facade, even when the original gain would turn the runway black.
    {
        const auto original = draws[3];
        const auto stream = input.planes.terrain;
        input.planes.terrain = {};
        auto& gain = reinterpret_cast<unsigned char*>(bytes.data())[draws[3].lightOffset];
        const auto saved = gain;
        gain = 0;
        CHECK(submit() != native);
        for (unsigned layer : {1u,2u}) {
            draws[3].lightStride = original.lightStride | SpriteRasterCommand::MeasureOnly | (layer<<13);
            CHECK(draws[3].Light_Pitch() == 14 && draws[3].Relight(0xaabb,0) == 0xaabb);
            render.passes[0].parameters.words[0] = 11;
            render.passes[0].parameters.words[2] = layer;
            CHECK(submit() == native);
            CHECK((visible()[6*w+24]&65535) == 0x07ff && (visible()[8*w+26]&65535) == 0xf800);
        }
        gain = saved;
        draws[3] = original;
        input.planes.terrain = stream;
    }
    render.passes[0].program->inputs = 0;
    render.passes[0].parameters.words[0] = 1;
    // Project a real VXL column through the atlas. Only its winning pixel
    // replaces the ground. The same pixel in the HUD must be excluded.
    {
        const std::array<std::uint8_t,13> column{0,0,0,0,4,0,0,0,0,1,255,0,1};
        VoxelProjectionInput dot{};
        dot.bytes = column;
        dot.endTable = 4;
        dot.columnData = 8;
        dot.xCount = dot.yCount = dot.zCount = 1;
        dot.strideX = dot.strideY = 1;
        dot.origin = (128u<<24) | (128u<<8);
        input.voxels = {&dot, 1};
        const auto sprite = draws[3];
        draws[3].mode = Mode::Voxel;
        draws[3].lightOffset = draws[3].lightStride = 0;
        draws[3].Bind_Voxel(0, 124, 124);
        input.render = nullptr;
        const auto voxel = submit();
        input.render = &render;
        CHECK(submit() == voxel);
        const auto labels = visible();
        constexpr unsigned center = 10*w+28;
        CHECK(voxel.size() == native.size() && labels.size() == native.size());
        CHECK((voxel[center] & 65535u) == 0x07e0 && (labels[center] & 65535u) == 0x07ff);
        CHECK((labels[center-1] & 65535u) == 0xf800);
        render.passes[0].program->inputs = YR_RENDER_SURFACES;
        render.passes[0].parameters.words[0] = 9;
        CHECK(submit() == voxel && (visible()[center] & 65535u) == 0); // Borrowed bytes.
        auto model = VoxelModel::Read(unsigned(column.size()), [&](auto* data) {
            std::memcpy(data,column.data(),column.size()); return true;
        });
        dot.bytes = model->Bytes();
        dot.model = &model;
        dot.normalType = 1;
        voxelLightNormals[0][0][0] = 1.f;
        dot.stepX = 256;
        CHECK(submit() == voxel && (visible()[center] & 65535u) == 0xf800);
        dot.stepX = 1u<<24;
        CHECK(submit() == voxel && (visible()[center] & 65535u) == 0x07e0);
        CHECK(submit() == voxel && (visible()[center] & 65535u) == 0x07e0);
        model = VoxelModel::Read(unsigned(column.size()), [&](auto* data) {
            std::memcpy(data,column.data(),column.size()); data[11] = 1u; return true;
        });
        dot.bytes = model->Bytes();
        CHECK(submit() == voxel);
        CHECK((visible()[center] & 65535u) == 0);
        render.passes[0].program->inputs = 0;
        render.passes[0].parameters.words[0] = 1;
        --render.worldEnd;
        CHECK(submit() == voxel && visible()[center] == voxel[center]);
        ++render.worldEnd;
        input.voxels = {};
        draws[3] = sprite;
    }
    input.water.enabled = true;
    CHECK(submit() == native && raster.Water_View() && visible() == material);
    input.water.enabled = false;
    render.count = 2;
    render.passes[1].program = program();
    render.passes[1].program->cacheSlot = 1;
    render.passes[1].parameters.words[0] = 2;
    CHECK(submit() == native);
    const auto both = visible();
    CHECK(both.size() == native.size() && (both[8*w+10] & 65535) == 0x07ff && both[8*w+26] == material[8*w+26]);
    // A provider skipping the frame must not rebind another provider's
    // globals or make its cached shader depend on the transient order.
    std::swap(render.passes[0], render.passes[1]);
    render.count = 1;
    CHECK(submit() == native && visible() == native);
    render.count = 2;
    std::swap(render.passes[0], render.passes[1]);
    CHECK(submit() == native && visible() == both);
    render.passes[1].program->active = false;
    CHECK(!raster.Extension_View()); // Even before another submission.
    CHECK(submit() == native && visible() == material);
    render.count = 1;
    render.passes[0].parameters.words[0] = 3;
    CHECK(submit() == native);
    const auto partial = visible();
    CHECK(partial.size() == native.size() && partial[8*w+10] == native[8*w+10]);
    CHECK(partial[8*w+12] != native[8*w+12] && partial[8*w+12] != red[8*w+12]);
    // Native point and segment lights contribute only to visible pixels.
    // Read the same location after they disappear and after withdrawing the
    // channel. Neither the light field nor its old storage may bleed through.
    const unsigned here = 13u | (10u << 16);
    SpriteRasterCommand lamp{3, 4, 40, 25, 36, here, here, 0, 0xff0000u, Mode::LocalLight, 0};
    lamp.emission = 1.f;
    draws.insert(draws.begin() + 4, lamp);
    input.commands = draws;
    render.worldEnd = 5;
    render.passes[0].parameters.words[0] = 7;
    render.passes[0].program->inputs = YR_RENDER_LOCAL_LIGHT | YR_RENDER_TILE_GEOMETRY;
    const auto lit = submit();
    CHECK(lit.size() == native.size() && lit != native);
    auto field = visible();
    CHECK(field.size() == native.size() && (field[10*w+13] & 65535) == 0xf800);
    CHECK((field[10*w+58] & 65535) == 0 && field[10*w+32] == lit[10*w+32]);
    lamp.tint = 0x0000ff;
    lamp.paletteOffset = 35u | (10u << 16);
    draws.insert(draws.begin() + 5, lamp);
    input.commands = draws;
    render.worldEnd = 6;
    CHECK(submit().size() == native.size());
    field = visible();
    CHECK(field.size() == native.size() && (field[10*w+13] & 65535) == 0x07e0);
    // Isolate a red point behind a tall YRD1 facade. A blue line through
    // the receiver stays bright. A masked interval may not cast a shadow.
    draws[4].shadeOffset = draws[4].paletteOffset = 23u | (10u<<16);
    render.passes[0].program->inputs = RenderInputMask;
    render.passes[0].parameters.words[0] = 10;
    CHECK(submit().size() == w*h);
    const auto shadowed = visible();
    CHECK(shadowed.size() == w*h && (shadowed[10*w+27]&65535) == 0x001f);
    CHECK((shadowed[10*w+23]&65535) == 0x07e0 && (shadowed[10*w+25]&65535) == 0x07e0);
    draws[4].shadeOffset = draws[4].paletteOffset = 21u | (9u<<16);
    CHECK(submit().size() == w*h && (visible()[10*w+27]&65535) == 0x07e0);
    render.passes[0].program->inputs = YR_RENDER_LOCAL_LIGHT | YR_RENDER_TILE_GEOMETRY;
    render.passes[0].parameters.words[0] = 7;
    draws.erase(draws.begin() + 4, draws.begin() + 6);
    input.commands = draws;
    render.worldEnd = 4;
    CHECK(submit() == native && (visible()[10*w+13] & 65535) == 0);
    render.passes[0].program->inputs = 0;
    render.passes[0].parameters.words[0] = 3;
    CHECK(submit() == native && visible() == partial);
    // A stale mapping, old device or disabled extension must expose only native.
    --render.frame.left;
    CHECK(submit() == native && !raster.Extension_View());
    ++render.frame.left;
    CHECK(submit() == native && visible() == partial);
    YR::ECS::RetireWorldViews(); // Seek without a change to scenario or device.
    CHECK(!raster.Extension_View() && !raster.Extension_High_View());
    CHECK(submit() == native && !raster.Extension_View());
    render.world = YR::ECS::WorldLifetime();
    CHECK(submit() == native && visible() == partial);
    renderScenario = 0; // Clearing revokes both a retained result and a queued frame.
    CHECK(!raster.Extension_View() && submit() == native && !raster.Extension_View());
    renderScenario = 2;
    CHECK(submit() == native && !raster.Extension_View());
    render.frame.scenario = 2;
    CHECK(submit() == native && visible() == partial);
    live.Publish(true, !hardware);
    CHECK(!raster.Extension_View() && submit() == native && !raster.Extension_View());
    render.frame.device = live.Read();
    CHECK(submit() == native && visible() == partial);
    input.render = nullptr;
    CHECK(submit() == native && !raster.Extension_View() && !raster.Water_View());
    ComPtr<ID3D11UnorderedAccessView> uav;
    for (unsigned slot : {0u, 1u, 6u, 7u}) {
        context->CSGetUnorderedAccessViews(slot, 1, uav.ReleaseAndGetAddressOf());
        CHECK(!uav);
    }
    // Malformed paired rows cannot be used to address neighboring bytes.
    draws[3].lightStride = SpriteRasterCommand::PairedLight | 11u;
    CHECK(submit(true).empty());
    draws[3].lightStride = SpriteRasterCommand::PairedLight | 14u;
    draws[3].lightOffset += 3;
    CHECK(submit(true).empty());
    return CheckAtlas(*device.Get(), *context.Get(), live, program());
}
