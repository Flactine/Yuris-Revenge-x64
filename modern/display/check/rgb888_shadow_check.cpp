// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone C3 storage probe; does not change the production renderer.
// Link d3d11.lib dxgi.lib d3dcompiler.lib. Default WARP; --hardware / --adapter N.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace {
using Microsoft::WRL::ComPtr;
constexpr unsigned Count = 6;
using Words = std::array<unsigned, Count>;
constexpr Words Initial{0xff102808u, 0xff112909u, 0xff000000u, 0x00112909u, 0xff010203u, 0xffabcdefu};
// Preserve the production 9-bit opacity / 7-bit generation positions, but
// move the original color to its own full BGRA8 word. State low 16 bits unused.
struct Receiver { unsigned color, original{}, opacity{}, generation{}; };
struct Command { unsigned pixel, kind, value, generation; };
static_assert(sizeof(Command) == 16);

// Independent scalar reference: alpha is authored straight alpha, never a
// validity sentinel. RGB888 truncation here is a storage probe, not C5 mixing.
unsigned Shade(unsigned color, unsigned opacity)
{
    unsigned out = color & 0xff000000u;
    for (unsigned shift : {0u, 8u, 16u})
        out |= ((((color >> shift) & 255u) * (256 - opacity)) / 256) << shift;
    return out;
}
void Reference(std::array<Receiver, Count>& receivers, const Command& c)
{
    auto& r = receivers[c.pixel];
    if (c.kind != 0) {
        r.color = c.value;
        // Opaque/base writes invalidate state; an untracked CPU write leaves
        // it stale and must be detected by the recomputed-color guard.
        if (c.kind == 1) r.opacity = r.generation = 0;
        return;
    }
    const unsigned alpha = ((c.value & 511u) * (c.value >> 16) + 127) / 255;
    if (!alpha) return;
    unsigned original = r.color;
    if (r.generation == c.generation && Shade(r.original, r.opacity) == r.color) {
        if (r.opacity >= alpha) return;
        original = r.original;
    }
    r.original = original;
    r.opacity = alpha;
    r.generation = c.generation;
    r.color = Shade(original, alpha);
}
constexpr const char Shader[] = R"(
cbuffer Operation : register(b0) { uint pixel, kind, value, generation; };
RWStructuredBuffer<uint> colors : register(u0);
RWStructuredBuffer<uint> originals : register(u1);
RWStructuredBuffer<uint> states : register(u2);
uint Shade(uint color, uint opacity) {
    uint3 rgb = (color >> uint3(16,8,0)) & 255u;
    rgb = (rgb * (256u-opacity)) >> 8;
    return (color & 0xff000000u) | (rgb.r << 16) | (rgb.g << 8) | rgb.b;
}
[numthreads(1,1,1)]
void main() {
    if (kind != 0u) {
        colors[pixel] = value;
        if (kind == 1u) states[pixel] = 0u;
        return;
    }
    uint opacity = (((value & 511u) * (value >> 16)) + 127u) / 255u;
    if (!opacity) return;
    uint color = colors[pixel], base = color;
    uint state = states[pixel], previous = (state >> 16) & 511u;
    if ((state >> 25) == generation && Shade(originals[pixel], previous) == color) {
        if (previous >= opacity) return;
        base = originals[pixel];
    }
    originals[pixel] = base;
    states[pixel] = (generation << 25) | (opacity << 16);
    colors[pixel] = Shade(base, opacity);
}
)";

struct Plane {
    ComPtr<ID3D11Buffer> buffer, staging;
    ComPtr<ID3D11UnorderedAccessView> view;
    bool Create(ID3D11Device& device, const Words& initial)
    {
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = sizeof(Words);
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
        d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        d.StructureByteStride = sizeof(unsigned);
        D3D11_SUBRESOURCE_DATA data{initial.data()};
        if (FAILED(device.CreateBuffer(&d, &data, &buffer))) return false;
        D3D11_UNORDERED_ACCESS_VIEW_DESC u{};
        u.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        u.Buffer.NumElements = Count;
        if (FAILED(device.CreateUnorderedAccessView(buffer.Get(), &u, &view))) return false;
        d.Usage = D3D11_USAGE_STAGING;
        d.BindFlags = d.MiscFlags = d.StructureByteStride = 0;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        return SUCCEEDED(device.CreateBuffer(&d, nullptr, &staging));
    }
    bool Read(ID3D11DeviceContext& context, Words& words)
    {
        context.CopyResource(staging.Get(), buffer.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
        std::memcpy(words.data(), m.pData, sizeof(words));
        context.Unmap(staging.Get(), 0);
        return true;
    }
};

bool Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    ComPtr<ID3DBlob> bytecode, errors;
    if (FAILED(D3DCompile(Shader, sizeof(Shader)-1, "rgb888_shadow_check", nullptr, nullptr,
        "main", "cs_5_0", D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
        0, &bytecode, &errors))) {
        if (errors) std::fprintf(stderr, "%.*s\n", int(errors->GetBufferSize()),
            static_cast<const char*>(errors->GetBufferPointer()));
        return false;
    }
    ComPtr<ID3D11ComputeShader> shader;
    if (FAILED(device.CreateComputeShader(bytecode->GetBufferPointer(), bytecode->GetBufferSize(),
        nullptr, &shader))) return false;
    Plane color, original, state;
    if (!color.Create(device, Initial) || !original.Create(device, {}) || !state.Create(device, {})) return false;
    D3D11_BUFFER_DESC d{};
    d.ByteWidth = sizeof(Command);
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ComPtr<ID3D11Buffer> operation;
    if (FAILED(device.CreateBuffer(&d, nullptr, &operation))) return false;
    ID3D11UnorderedAccessView* views[]{color.view.Get(), original.view.Get(), state.view.Get()};
    context.CSSetUnorderedAccessViews(0, 3, views, nullptr);
    context.CSSetShader(shader.Get(), nullptr, 0);
    context.CSSetConstantBuffers(0, 1, operation.GetAddressOf());
    std::array<Receiver, Count> reference{};
    for (unsigned i = 0; i < Count; ++i) reference[i].color = Initial[i];
    const auto apply = [&](Command c) {
        Reference(reference, c);
        context.UpdateSubresource(operation.Get(), 0, nullptr, &c, 0, 0);
        context.Dispatch(1, 1, 1);
    };
    const auto shadow = [&](unsigned pixel, unsigned opacity, unsigned generation = 1, unsigned coverage = 255) {
        apply({pixel, 0, opacity | (coverage << 16), generation});
    };
    const auto check = [&](const char* phase) {
        Words c{}, o{}, s{};
        if (!color.Read(context,c) || !original.Read(context,o) || !state.Read(context,s)) return false;
        for (unsigned i = 0; i < Count; ++i) {
            const auto& r = reference[i];
            const unsigned expectedState = (r.generation << 25) | (r.opacity << 16);
            if (c[i] != r.color || o[i] != r.original || s[i] != expectedState) {
                std::fprintf(stderr, "%s pixel %u: color/original/state %08x/%08x/%08x expected %08x/%08x/%08x\n",
                    phase, i, c[i], o[i], s[i], r.color, r.original, expectedState);
                return false;
            }
        }
        return true;
    };

    // Six receivers, a handful of ordered operations; no screen-sized sweep.
    for (unsigned i = 0; i < Count; ++i) shadow(i, 1);
    if (!check("low bits and visible/transparent black") || reference[0].color == reference[1].color ||
        reference[2].color != 0xff000000u || (reference[3].color >> 24) != 0) return false;
    shadow(0,192); shadow(0,64); shadow(0,192); // weaker/equal overlap cannot compound
    shadow(1,64); shadow(1,192);
    shadow(2,256); shadow(2,128); // fully dark visible black retains valid state
    shadow(3,128,1,128); shadow(4,256,1,0); // coverage rounding and zero no-op
    if (!check("maximum overlap and coverage endpoints")) return false;
    // Fixed expected values prevent both implementations agreeing on a
    // compounded or rounded-twice result for the overlap sequence.
    if (reference[0].color != 0xff040a02u || reference[1].color != 0xff040a02u ||
        reference[2].opacity != 256 || reference[3].color != 0x000c1e06u ||
        reference[4].opacity != 1) {
        std::fputs("fixed maximum/coverage expectations failed\n",stderr);
        return false;
    }

    apply({0,1,0xff214365u,0}); shadow(0,96);
    apply({1,2,0xff274563u,0}); shadow(1,64); // stale state must not resurrect old ground
    shadow(2,0,2); // zero opacity must not change generation or original
    if (!check("opaque invalidation and untracked CPU overwrite")) return false;

    const auto before = reference[1].color;
    shadow(1,32,2); // new generation uses current color, not last generation's base
    if (!check("new generation rejects old original") || reference[1].original != before) return false;
    for (unsigned i = 0; i < Count; ++i) apply({i,1,Initial[i],0});
    if (!check("explicit base repaint removes occluder")) return false;
    for (unsigned i = 0; i < Count; ++i)
        if (reference[i].color != Initial[i] || reference[i].opacity || reference[i].generation) return false;

    shadow(5,192,1); // dormant generation-one stamp can survive until wrap
    shadow(0,128,127);
    if (!check("last generation and dormant stamp")) return false;
    // Production clears stamps on allocation or before generation 127 -> 1.
    // Original BGRA8 words need not be cleared: state zero is invalid.
    constexpr unsigned zero[4]{};
    context.ClearUnorderedAccessViewUint(state.view.Get(), zero);
    for (auto& r : reference) r.opacity = r.generation = 0;
    shadow(5,64,1);
    shadow(0,128,1);
    if (!check("generation wrap clears stale validity")) return false;
    if (reference[5].color != 0xff1f262cu || reference[5].opacity != 64) {
        std::fputs("dormant generation-one receiver was incorrectly reused\n",stderr);
        return false;
    }
    ID3D11UnorderedAccessView* unbind[3]{};
    context.CSSetUnorderedAccessViews(0,3,unbind,nullptr);
    std::puts("PASS RGB888 shadow: separate BGRA8 original/state, maximum opacity, repaint, generation, black and low bits");
    std::puts("Probe only: 12 bytes/receiver for color + original + state, excluding Z; no production integration or performance claim.");
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    D3D_DRIVER_TYPE driver = D3D_DRIVER_TYPE_WARP;
    ComPtr<IDXGIAdapter> adapter;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--hardware") && driver == D3D_DRIVER_TYPE_WARP)
            driver = D3D_DRIVER_TYPE_HARDWARE;
        else if (!std::strcmp(argv[i], "--adapter") && driver == D3D_DRIVER_TYPE_WARP && i+1 < argc) {
            ++i;
            unsigned index{};
            const auto end = argv[i] + std::strlen(argv[i]);
            const auto parsed = std::from_chars(argv[i], end, index);
            if (parsed.ec != std::errc{} || parsed.ptr != end) return 2;
            ComPtr<IDXGIFactory> factory;
            if (FAILED(CreateDXGIFactory(IID_PPV_ARGS(&factory))) || FAILED(factory->EnumAdapters(index,&adapter)))
                return 77;
            driver = D3D_DRIVER_TYPE_UNKNOWN;
        } else {
            std::fputs("Usage: yr_rgb888_shadow_check [--hardware | --adapter N]\n", stderr);
            return 2;
        }
    }
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    constexpr D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    const HRESULT hr = D3D11CreateDevice(adapter.Get(), driver, nullptr,
        D3D11_CREATE_DEVICE_SINGLETHREADED, &level, 1, D3D11_SDK_VERSION, &device, nullptr, &context);
    if (FAILED(hr)) {
        std::fprintf(stderr,"D3D11CreateDevice failed: %08lx\n",static_cast<unsigned long>(hr));
        return driver == D3D_DRIVER_TYPE_WARP ? 1 : 77;
    }
    return Run(*device.Get(),*context.Get()) ? 0 : 1;
}
