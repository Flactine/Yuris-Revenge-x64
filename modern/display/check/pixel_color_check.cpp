// SPDX-License-Identifier: GPL-3.0-or-later
#include "../pixel_color.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr char shader[] =
#include "../dx11_color_shader.inc"
R"(
struct Result { uint4 values; uint4 blends; };
RWStructuredBuffer<Result> outputPixels : register(u0);
uint RGBWord(uint3 rgb) { return (rgb.r << 16) | (rgb.g << 8) | rgb.b; }
[numthreads(64,1,1)]
void CS(uint3 id : SV_DispatchThreadID) {
    uint pixel = id.x | 0xc3a50000u; // nonzero upper half must not leak into 565
    int3 beam = ExpandLine565(pixel);
    uint4 rgba = UnpackBGRA8(pixel);
    outputPixels[id.x].values = uint4(RGBWord(uint3(Unpack565(pixel) * 255.0f + 0.5f)),
        RGBWord(uint3(beam)), PackLine565(beam) | (PackLine565(beam * 2) << 16), RGBWord(rgba.rgb) | (rgba.a << 24));
    uint a = (id.x >> 8) * 0x010101u;
    uint b = (id.x & 255u) * 0x010101u;
    outputPixels[id.x].blends = uint4(MixScene8(a,b,64), MixScene8(a,b,128),
        MixScene8(a,b,192), MixScene8(a,b,id.x%257u));
}
)";

struct Result { unsigned display, beam, packed, bgra, blends[4]; };
constexpr unsigned count = 65536;

bool Check(const Result* results)
{
    for (unsigned i = 0; i < count; ++i) {
        const unsigned r = i / 2048, g = i / 32 % 64, b = i % 32;
        const unsigned display = (8*r + r/4)*65536 + (4*g + g/16)*256 + 8*b + b/4;
        const unsigned beam = 8*r*65536 + 4*g*256 + 8*b;
        const auto source = std::uint16_t(i);
        const auto visible = RGB8::Display565(source);
        const auto light = RGB8::Expand565(source);
        const auto& gpu = results[i];
        // Independent exhaustive 8-bit source/background pairs. The fourth
        // case exercises every possible 9-bit shadow weight, including 256.
        const unsigned a = i / 256, v = i % 256, weights[] = {64,128,192,i%257};
        for (unsigned j = 0; j < 4; ++j) {
            const unsigned w = weights[j];
            const auto value = (a * (256-w) + v*w + 128) / 256;
            const auto expected = 0xff000000u | (value * 0x010101u);
            if (gpu.blends[j] != expected ||
                MixScene8({a * 0x010101u}, {v * 0x010101u}, w).word != expected) {
                std::fprintf(stderr, "RGB888 blend mismatch at %u/%u weight %u\n",a,v,w);
                return false;
            }
        }
        if (gpu.display != display || gpu.beam != beam || (gpu.packed & 65535u) != i ||
            (gpu.packed >> 16) != PackLine565(light.r*2, light.g*2, light.b*2) ||
            PackLine565(light.r, light.g, light.b) != i ||
            gpu.bgra != (0xc3a50000u | i) || BGRA8::Pack(visible, 0).word != display ||
            BGRA8::Pack(light, 0).word != beam || visible.LegacyPixel<5,6,5>() != i ||
            light.LegacyPixel<5,6,5>() != i || RGB8::FromColorRef(visible.ColorRef()) != visible) {
            std::fprintf(stderr, "RGB565 mismatch at %04X\n", i);
            return false;
        }
    }
    return true;
}
static_assert(RGB8{0x12, 0x34, 0x56}.ColorRef() == 0x563412);
static_assert(BGRA8::Pack({0x12, 0x34, 0x56}, 0x78).word == 0x78123456);
static_assert(BGRA8::Pack({}).word == 0xff000000 && BGRA8::Pack({}, 0).word == 0);
}

int main()
{
    ComPtr<ID3DBlob> code, errors;
    if (FAILED(D3DCompile(shader, sizeof(shader)-1, nullptr, nullptr, nullptr, "CS", "cs_5_0",
        D3DCOMPILE_ENABLE_STRICTNESS, 0, &code, &errors))) {
        if (errors) std::fprintf(stderr, "%s", static_cast<const char*>(errors->GetBufferPointer()));
        return 1;
    }
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11ComputeShader> cs;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
            D3D11_SDK_VERSION, &device, nullptr, &context)) ||
        FAILED(device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &cs)))
        return 2;

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = count * sizeof(Result);
    desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride = sizeof(Result);
    ComPtr<ID3D11Buffer> output, staging;
    ComPtr<ID3D11UnorderedAccessView> uav;
    if (FAILED(device->CreateBuffer(&desc, nullptr, &output)) ||
        FAILED(device->CreateUnorderedAccessView(output.Get(), nullptr, &uav))) return 3;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device->CreateBuffer(&desc, nullptr, &staging))) return 4;
    context->CSSetShader(cs.Get(), nullptr, 0);
    context->CSSetUnorderedAccessViews(0, 1, uav.GetAddressOf(), nullptr);
    context->Dispatch(count / 64, 1, 1);
    context->CopyResource(staging.Get(), output.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return 5;
    const bool ok = Check(static_cast<const Result*>(mapped.pData));
    context->Unmap(staging.Get(), 0);
    return ok ? 0 : 6;
}
