// SPDX-License-Identifier: GPL-3.0-or-later
// C3 storage probe, not a replacement for the production raster or a game benchmark.
#include "rgb888_layout_probe.h"
#include "../../terrain/dx11_tile_shader.h"
#include "../dx11_voxel_raster.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
using namespace YR::Display;
// Leave a non-aligned untouched border for alpha, row pitch and dispatch tails.
constexpr unsigned Width = 131, Height = 65, Count = Width * Height, Repeats = 64;
constexpr unsigned SceneWidth = 128, SceneHeight = 64;
struct Pixel {
    unsigned color, depthState;
};
// Rectangular commands stand in for decoded TMP/SHP rows. Production has bins,
// RLE, shade rows and cache invalidation; this probe deliberately does not time those.
struct Draw {
    unsigned left, top, right, bottom;
    int baseZ;
    unsigned flags, index, sample;
};
// flags: terrain, write Z, transparent index zero, patterned index.
constexpr std::array draws{
    Draw{0, 0, SceneWidth, SceneHeight, 65530, 3, 1, 10}, // TMP wrap to Z=4
    Draw{0, 2, SceneWidth, SceneHeight, 4, 3, 2, 0},      // TMP equal Z replaces
    Draw{0, 0, SceneWidth, SceneHeight, 5, 3, 3, 0},      // occluded TMP
    Draw{0, 0, 64, SceneHeight, 4, 6, 3, 0},              // equal SHP rejects
    Draw{0, 4, SceneWidth, SceneHeight, 3, 14, 1, 0},     // indexed SHP with transparent holes
    Draw{16, 8, 112, 56, 2, 6, 3, 0},                     // foreground blocker
    Draw{24, 16, 104, 48, 1, 4, 4, 0},                    // SHP color-only, Z preserved
    Draw{32, 20, 96, 44, 0, 7, 0, 0},                     // extra TMP zero skips
    Draw{40, 24, 88, 40, 0, 1, 0, 0},                     // ordinary TMP zero is visible
    Draw{48, 28, 80, 36, -1, 6, 2, 0},                    // signed sprite test, write wraps to 65535
    Draw{16, 0, 24, 2, 128, 6, 3, 0x7f},                  // signed ZShape +127, writes 1
    Draw{24, 0, 32, 2, 3, 6, 3, 0x80},                    // signed ZShape -128, rejected at 131
    Draw{32, 0, 40, 2, 0, 6, 3, 0xff}                     // signed ZShape -1, writes 1
};
static_assert(RGB8{16, 40, 8}.LegacyPixel<5, 6, 5>() == RGB8{17, 41, 9}.LegacyPixel<5, 6, 5>());
// Reference words deliberately independent of both palette generators.
constexpr std::array palette{0xff000000u, 0xff102808u, 0xff112909u, 0xffe61446u, 0xff31425fu};
void Require(HRESULT hr, const char* what)
{
    if (FAILED(hr)) {
        char s[160];
        std::snprintf(s, sizeof(s), "%s HRESULT=%08lX", what, static_cast<unsigned long>(hr));
        throw std::runtime_error(s);
    }
}
// Three voxels with the same art index and different normals produce two
// visible remapped indices and a transparent hole. Project through the
// production VXL pipeline and sample its SRV directly in the raster probe.
ID3D11ShaderResourceView* ProjectVoxels(Dx11VoxelRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context)
{
    const std::array<std::uint8_t, 17> bytes{
        0, 0, 0,  0, 8,  0, 0,  0, // start and inclusive end, relative to column data
        0, 3, 10, 3, 10, 5, 10, 7, 3};
    std::array<std::uint8_t, 256> normals{}, remap{};
    std::array<std::uint8_t, 32 * 256> lighting{};
    normals[3] = 2;
    normals[5] = 9;
    normals[7] = 31;
    lighting[2 * 256 + 10] = 90;
    lighting[9 * 256 + 10] = 24;
    lighting[31 * 256 + 10] = 30;
    remap[90] = 1;
    remap[24] = 2;
    remap[30] = 0;
    VoxelProjectionInput layer{};
    layer.bytes = bytes;
    layer.normalShades = normals;
    layer.palette = lighting;
    layer.endTable = 4;
    layer.columnData = 8;
    layer.xCount = layer.yCount = 1;
    layer.zCount = 3;
    layer.stepZ = 256;
    layer.lighting = true;
    const VoxelProjectionPart part{layer, 0, 0, 3, 1, 0, 0};
    VoxelProjectionInput composite{};
    composite.parts = {&part, 1};
    composite.indexTranslation = remap;
    if (!Is_Valid_Voxel_Projection(composite)) throw std::runtime_error("invalid VXL fixture");
    std::array<std::uint8_t, Dx11VoxelRaster::Pixels> replay{};
    Replay_Voxel_Projection(composite, replay);
    if (replay[0] != 1 || replay[1] != 2 || replay[2] != 0) throw std::runtime_error("VXL CPU index replay");
    auto* result = raster.Project(device, context, {&composite, 1});
    if (!result) throw std::runtime_error("VXL projection failed");
    return result;
}

std::vector<Pixel> Reference()
{
    std::vector<Pixel> result(Count);
    // One bounded scan is necessary to produce and check every probe pixel;
    // only this standalone check executes it, never the engine frame path.
    for (unsigned y = 0; y < Height; ++y)
        for (unsigned x = 0; x < Width; ++x) {
            Pixel p{0xa1123456u, 0xc35a0064u};
            for (const auto& d : draws) {
                if (x < d.left || x >= d.right || y < d.top || y >= d.bottom) continue;
                unsigned index = (d.flags & 8) ? ((x + y) % 3) : d.index;
                if ((d.flags & 4) && index == 0) continue;
                const int z = (d.flags & 1) ? int((unsigned(d.baseZ) + d.sample) & 65535)
                                            : d.baseZ - int(std::int8_t(d.sample));
                unsigned old = p.depthState & 65535;
                if ((d.flags & 1) ? ((d.flags & 2) && unsigned(z) > old) : z >= int(old)) continue;
                p.color = palette[index];
                if (d.flags & 2) p.depthState = (p.depthState & 0xffff0000u) | (unsigned(z) & 65535);
            }
            if (y == 60 && x >= 102 && x < 104) p.color = palette[x - 101];
            result[y * Width + x] = p;
        }
    // These regions must survive later commands, including the first
    // wrapped terrain sample and the equal-Z terrain/SHP disagreement.
    const auto guard = [&](unsigned x, unsigned y, unsigned index, unsigned depth) {
        const Pixel p = result[y * Width + x];
        if (p.color != palette[index] || (p.depthState & 65535u) != depth) throw std::runtime_error("lost coverage");
    };
    guard(0, 0, 1, 4);
    guard(0, 2, 2, 4);
    guard(16, 0, 3, 1);
    guard(24, 0, 1, 4);
    guard(32, 0, 3, 1);
    guard(48, 28, 2, 65535);
    guard(40, 24, 0, 2);
    guard(102, 60, 1, 4);
    guard(103, 60, 2, 3);
    guard(104, 60, 2, 3);
    return result;
}
constexpr char body[] = R"(
struct Draw { uint left,top,right,bottom; int baseZ; uint flags,index,sample; };
StructuredBuffer<Draw> draws : register(t0);
StructuredBuffer<uint> terrain : register(t1);
StructuredBuffer<uint> sprites : register(t2);
StructuredBuffer<uint> projected : register(t3);
#if PAIR
RWStructuredBuffer<uint2> pixels : register(u0);
#else
// BGRA8 words use R32_UINT instead of BGRA8_UNORM: compute requires exact
// integer loads/stores and does not require optional UNORM typed UAV loads.
RWBuffer<uint> colors : register(u0);
RWBuffer<uint> depths : register(u1); // DXGI_FORMAT_R16_UINT, no stencil/state bits
#endif
[numthreads(8,8,1)] void CS(uint3 id:SV_DispatchThreadID) {
 if(id.x>=SCENE_WIDTH || id.y>=SCENE_HEIGHT) return;
 uint offset=id.y*SCENE_WIDTH+id.x;
 #if PAIR
 uint2 before=pixels[offset]; uint color=before.x,state=before.y;
#else
 uint color=colors[offset],state=depths[offset];
#endif
 for(uint i=0;i<DRAW_COUNT;++i) {
  Draw d=draws[i];
  if(id.x<d.left || id.x>=d.right || id.y<d.top || id.y>=d.bottom) continue;
  uint index=(d.flags&8)? ((id.x+id.y)%3):d.index;
  if((d.flags&4) && !index) continue;
  int shape = int(d.sample) - (d.sample >= 128u ? 256 : 0);
  int z=(d.flags&1)? int((uint(d.baseZ)+d.sample)&65535u):d.baseZ-shape;
  uint old=state&65535u;
  if((d.flags&1)? ((d.flags&2)&&uint(z)>old):z>=int(old)) continue;
  color=(d.flags&1)?terrain[index]:sprites[index];
  if(d.flags&2) {
   // Execute production TMP depth/wrap helper, retaining our separate BGRA word.
   uint next=(d.flags&1)? Terrain_Apply_Pixel(old<<16,0,uint(d.baseZ),d.sample,true)>>16:uint(z)&65535u;
   state=(state&0xffff0000u)|next;
  }
 }
 if(id.y==60 && id.x>=102 && id.x<105 && (state&65535u)>1u) {
  uint index=projected[id.x-102u]&255u;
  if(index!=0u) color=sprites[index];
 }
#if PAIR
 pixels[offset]=uint2(color,state);
#else
 colors[offset]=color; depths[offset]=state&65535u;
#endif
}
)";
struct Buffer {
    ComPtr<ID3D11Buffer> resource, readback;
    ComPtr<ID3D11UnorderedAccessView> uav;
    ComPtr<ID3D11ShaderResourceView> srv;
};
Buffer Make(ID3D11Device* device, unsigned bytes, unsigned stride, DXGI_FORMAT format, const void* data,
            bool input = false)
{
    Buffer b;
    D3D11_BUFFER_DESC d{};
    d.ByteWidth = bytes;
    d.BindFlags = input ? D3D11_BIND_SHADER_RESOURCE : D3D11_BIND_UNORDERED_ACCESS;
    if (!input && format != DXGI_FORMAT_R16_UINT) d.BindFlags |= D3D11_BIND_SHADER_RESOURCE;
    if (stride) {
        d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        d.StructureByteStride = stride;
    }
    D3D11_SUBRESOURCE_DATA initial{data, 0, 0};
    Require(device->CreateBuffer(&d, data ? &initial : nullptr, &b.resource), "CreateBuffer");
    const unsigned elements = bytes / (stride ? stride : format == DXGI_FORMAT_R16_UINT ? 2 : 4);
    if (d.BindFlags & D3D11_BIND_SHADER_RESOURCE) {
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format = format;
        view.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        view.Buffer.NumElements = elements;
        Require(device->CreateShaderResourceView(b.resource.Get(), &view, &b.srv), "Create SRV");
    }
    if (!input) {
        D3D11_UNORDERED_ACCESS_VIEW_DESC u{};
        u.Format = format;
        u.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        u.Buffer.NumElements = elements;
        Require(device->CreateUnorderedAccessView(b.resource.Get(), &u, &b.uav), "Create UAV");
        d.BindFlags = d.MiscFlags = d.StructureByteStride = 0;
        d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        Require(device->CreateBuffer(&d, nullptr, &b.readback), "Create staging");
    }
    return b;
}
std::vector<unsigned char> Read(ID3D11DeviceContext* ctx, Buffer& b, unsigned bytes)
{
    std::vector<unsigned char> out(bytes);
    ctx->CopyResource(b.readback.Get(), b.resource.Get());
    D3D11_MAPPED_SUBRESOURCE m{};
    Require(ctx->Map(b.readback.Get(), 0, D3D11_MAP_READ, 0, &m), "Map");
    std::memcpy(out.data(), m.pData, bytes);
    ctx->Unmap(b.readback.Get(), 0);
    return out;
}
ComPtr<ID3DBlob> Compile(const std::string& source, const D3D_SHADER_MACRO* macros, const char* entry,
                         const char* profile)
{
    ComPtr<ID3DBlob> code, errors;
    HRESULT hr = D3DCompile(source.data(), source.size(), nullptr, macros, nullptr, entry, profile,
                            D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(hr) && errors) std::fprintf(stderr, "%s\n", static_cast<const char*>(errors->GetBufferPointer()));
    Require(hr, entry);
    return code;
}

constexpr char outputShader[] =
#include "../dx11_color_shader.inc"
    R"(
#if PAIR
StructuredBuffer<uint2> scene : register(t0);
#else
Buffer<uint> scene : register(t0);
#endif
float4 VS(uint vertex : SV_VertexID) : SV_Position {
    return float4(vertex == 2u ? 3.0f : -1.0f, vertex == 1u ? 3.0f : -1.0f, 0.0f, 1.0f);
}
float4 PS(float4 pos : SV_Position) : SV_Target {
    const uint address = uint(pos.y) * SCENE_WIDTH + uint(pos.x);
#if PAIR
    const uint word = scene[address].x;
#else
    const uint word = scene[address];
#endif
    return float4(UnpackBGRA8(word)) / 255.0f;
}
)";

// Bind the compute result directly. A CPU expansion or re-upload here could
// hide a shader view mismatch. The output is the swap chain format, offscreen.
void CheckDisplay(ID3D11Device* device, ID3D11DeviceContext* ctx, const D3D_SHADER_MACRO* macros,
                  ID3D11ShaderResourceView* colors, const std::vector<Pixel>& expected)
{
    const auto vertex = Compile(outputShader, macros, "VS", "vs_5_0");
    const auto pixel = Compile(outputShader, macros, "PS", "ps_5_0");
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    Require(device->CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr, &vs),
            "Create VS");
    Require(device->CreatePixelShader(pixel->GetBufferPointer(), pixel->GetBufferSize(), nullptr, &ps), "Create PS");

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = Width;
    desc.Height = Height;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, staging;
    ComPtr<ID3D11RenderTargetView> view;
    Require(device->CreateTexture2D(&desc, nullptr, &target), "Create BGRA8 target");
    Require(device->CreateRenderTargetView(target.Get(), nullptr, &view), "Create RTV");
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Require(device->CreateTexture2D(&desc, nullptr, &staging), "Create BGRA8 staging");
    const D3D11_VIEWPORT viewport{0.0f, 0.0f, float(Width), float(Height), 0.0f, 1.0f};
    ctx->RSSetViewports(1, &viewport);
    ctx->OMSetRenderTargets(1, view.GetAddressOf(), nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs.Get(), nullptr, 0);
    ctx->PSSetShader(ps.Get(), nullptr, 0);
    ctx->PSSetShaderResources(0, 1, &colors);
    ctx->Draw(3, 0);
    ID3D11ShaderResourceView* empty = nullptr;
    ctx->PSSetShaderResources(0, 1, &empty);
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ctx->CopyResource(staging.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE m{};
    Require(ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m), "Map BGRA8 staging");
    for (unsigned i = 0; i < Count; ++i) {
        unsigned word;
        std::memcpy(
            &word, static_cast<const unsigned char*>(m.pData) + (i / Width) * m.RowPitch + (i % Width) * sizeof(word),
            sizeof(word));
        if (word != expected[i].color) {
            ctx->Unmap(staging.Get(), 0);
            std::fprintf(stderr, "BGRA8 pixel %u: got %08X, expected %08X\n", i, word, expected[i].color);
            throw std::runtime_error("render target mismatch");
        }
    }
    ctx->Unmap(staging.Get(), 0);
}

void Run(ID3D11Device* device, ID3D11DeviceContext* ctx, bool pair, const std::vector<Pixel>& expected,
         std::span<const BGRA8> ground, std::span<const BGRA8> sprite, ID3D11ShaderResourceView* projected)
{
    std::string source = std::string(TerrainPixelHlsl) + body;
    std::string count = std::to_string(draws.size()), width = std::to_string(Width), height = std::to_string(Height);
    D3D_SHADER_MACRO macros[] = {{"PAIR", pair ? "1" : "0"},
                                 {"DRAW_COUNT", count.c_str()},
                                 {"SCENE_WIDTH", width.c_str()},
                                 {"SCENE_HEIGHT", height.c_str()},
                                 {nullptr, nullptr}};
    auto code = Compile(source, macros, "CS", "cs_5_0");
    ComPtr<ID3D11ComputeShader> shader;
    Require(device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader),
            "Create shader");
    auto commands = Make(device, sizeof(draws), sizeof(Draw), DXGI_FORMAT_UNKNOWN, draws.data(), true);
    auto terrain =
        Make(device, unsigned(ground.size_bytes()), sizeof(BGRA8), DXGI_FORMAT_UNKNOWN, ground.data(), true);
    auto sprites =
        Make(device, unsigned(sprite.size_bytes()), sizeof(BGRA8), DXGI_FORMAT_UNKNOWN, sprite.data(), true);
    std::vector<Pixel> seedPair(Count, Pixel{0xa1123456u, 0xc35a0064u});
    std::vector<unsigned> seedColor(Count, 0xa1123456u);
    std::vector<unsigned short> seedDepth(Count, 100);
    auto color = Make(device, Count * (pair ? 8 : 4), pair ? 8 : 0, pair ? DXGI_FORMAT_UNKNOWN : DXGI_FORMAT_R32_UINT,
                      pair ? static_cast<const void*>(seedPair.data()) : seedColor.data());
    Buffer depth;
    if (!pair) depth = Make(device, Count * 2, 0, DXGI_FORMAT_R16_UINT, seedDepth.data());
    ID3D11ShaderResourceView* srvs[] = {commands.srv.Get(), terrain.srv.Get(), sprites.srv.Get(), projected};
    ID3D11UnorderedAccessView* uavs[] = {color.uav.Get(), depth.uav.Get()};
    ctx->CSSetShader(shader.Get(), nullptr, 0);
    ctx->CSSetShaderResources(0, 4, srvs);
    ctx->CSSetUnorderedAccessViews(0, 2, uavs, nullptr);
    auto verify = [&](const std::vector<unsigned char>& c, const std::vector<unsigned char>& z) {
        for (unsigned i = 0; i < Count; ++i) {
            Pixel p{};
            std::memcpy(&p.color, c.data() + i * (pair ? 8 : 4), 4);
            if (pair)
                std::memcpy(&p.depthState, c.data() + i * 8 + 4, 4);
            else {
                unsigned short v;
                std::memcpy(&v, z.data() + i * 2, 2);
                p.depthState = v;
            }
            if (p.color != expected[i].color ||
                p.depthState != (pair ? expected[i].depthState : expected[i].depthState & 65535u))
                throw std::runtime_error("CPU/GPU mismatch at pixel " + std::to_string(i));
        }
    };
    ctx->Dispatch((Width + 7) / 8, (Height + 7) / 8, 1);
    // Check the first draw independently: retained-buffer replay must not hide
    // first-frame initialization, transparency or depth-comparison errors.
    ID3D11UnorderedAccessView* firstEmpty[2]{};
    ctx->CSSetUnorderedAccessViews(0, 2, firstEmpty, nullptr);
    auto firstColor = Read(ctx, color, Count * (pair ? 8 : 4));
    std::vector<unsigned char> firstDepth;
    if (!pair) firstDepth = Read(ctx, depth, Count * 2);
    verify(firstColor, firstDepth);
    CheckDisplay(device, ctx, macros, color.srv.Get(), expected);
    ctx->CSSetUnorderedAccessViews(0, 2, uavs, nullptr);
    ComPtr<ID3D11Query> disjoint, start, end;
    D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
    D3D11_QUERY_DESC stamp{D3D11_QUERY_TIMESTAMP, 0};
    const bool timed = SUCCEEDED(device->CreateQuery(&q, &disjoint)) &&
                       SUCCEEDED(device->CreateQuery(&stamp, &start)) && SUCCEEDED(device->CreateQuery(&stamp, &end));
    if (timed) {
        ctx->Begin(disjoint.Get());
        ctx->End(start.Get());
    }
    auto begin = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < Repeats; ++i) ctx->Dispatch((Width + 7) / 8, (Height + 7) / 8, 1);
    if (timed) {
        ctx->End(end.Get());
        ctx->End(disjoint.Get());
    }
    ID3D11UnorderedAccessView* empty[2]{};
    ctx->CSSetUnorderedAccessViews(0, 2, empty, nullptr);
    auto c = Read(ctx, color, Count * (pair ? 8 : 4));
    std::vector<unsigned char> z;
    if (!pair) z = Read(ctx, depth, Count * 2);
    const double wall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    verify(c, z);
    CheckDisplay(device, ctx, macros, color.srv.Get(), expected);
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT timing{};
    UINT64 a = 0, b = 0;
    const bool validTime = timed && ctx->GetData(disjoint.Get(), &timing, sizeof(timing), 0) == S_OK &&
                           !timing.Disjoint && timing.Frequency &&
                           ctx->GetData(start.Get(), &a, sizeof(a), 0) == S_OK &&
                           ctx->GetData(end.Get(), &b, sizeof(b), 0) == S_OK && b >= a;
    std::printf("%s: PASS Z and BGRA8 render target pixels=%u storage=%u readback=%u bytes "
                "dispatch+sync+readback=%.3f ms/%u dispatches\n",
                pair ? "uint2" : "BGRA8-word + R16_UINT", Count, Count * (pair ? 8 : 6), Count * (pair ? 8 : 6), wall,
                Repeats);
    if (validTime)
        std::printf("  timestamp %.6f ms/dispatch (synthetic retained-buffer replay)\n",
                    1000.0 * double(b - a) / double(timing.Frequency) / Repeats);
    else
        std::printf("  timestamp unavailable/disjoint\n");
    ID3D11ShaderResourceView* noSrvs[4]{};
    ctx->CSSetShaderResources(0, 4, noSrvs);
}
} // namespace

bool CheckRgb888Layouts(ID3D11Device* device, ID3D11DeviceContext* ctx, std::span<const BGRA8> ground,
                        std::span<const BGRA8> sprite, bool pairOnly)
{
    try {
        if (ground.size() != 256 || sprite.size() != 256 || sprite[0].word != 0)
            throw std::runtime_error("palette input");
        ComPtr<IDXGIDevice> dxgi;
        Require(device->QueryInterface(IID_PPV_ARGS(&dxgi)), "DXGI device");
        ComPtr<IDXGIAdapter> adapter;
        Require(dxgi->GetAdapter(&adapter), "Adapter");
        DXGI_ADAPTER_DESC desc{};
        Require(adapter->GetDesc(&desc), "Adapter description");
        std::printf("adapter=%ls feature=%04x scene=%ux%u commands=%zu\n", desc.Description,
                    unsigned(device->GetFeatureLevel()), Width, Height, draws.size());
        // R16_UINT typed UAV loads are optional. Missing FormatSupport2 on
        // older runtimes also leaves the two-word baseline usable.
        bool split = !pairOnly;
        for (auto format : {DXGI_FORMAT_R16_UINT, DXGI_FORMAT_R32_UINT}) {
            D3D11_FEATURE_DATA_FORMAT_SUPPORT2 s{format, 0};
            const HRESULT hr = device->CheckFeatureSupport(D3D11_FEATURE_FORMAT_SUPPORT2, &s, sizeof(s));
            constexpr unsigned required =
                D3D11_FORMAT_SUPPORT2_UAV_TYPED_LOAD | D3D11_FORMAT_SUPPORT2_UAV_TYPED_STORE;
            std::printf("  format %u typed UAV support=%08x hr=%08lx\n", unsigned(format), s.OutFormatSupport2,
                        static_cast<unsigned long>(hr));
            if (FAILED(hr) || (s.OutFormatSupport2 & required) != required) split = false;
        }
        auto expected = Reference();
        unsigned nearA = 0, nearB = 0, zero = 0;
        for (auto p : expected) {
            nearA += p.color == palette[1];
            nearB += p.color == palette[2];
            zero += p.color == palette[0];
        }
        if (!nearA || !nearB || !zero) throw std::runtime_error("fixture lost required coverage");
        Dx11VoxelRaster raster;
        auto* projected = ProjectVoxels(raster, *device, *ctx);
        Run(device, ctx, true, expected, ground, sprite, projected);
        if (split)
            Run(device, ctx, false, expected, ground, sprite, projected);
        else
            std::puts(pairOnly ? "Forced pair-only path." : "Split unavailable: no typed R16/R32 UAV access.");
        std::printf("VXL projection, remap and signed Z passed. Low-bit colors retained: %u/%u pixels; ordinary TMP "
                    "index zero: %u. uint2 upper state preserved.\n",
                    nearA, nearB, zero);
        ctx->ClearState();
        return true;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return false;
    }
}
