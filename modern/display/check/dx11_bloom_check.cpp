// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_bloom.h"
#include <DirectXPackedVector.h>
#include <cstdio>
#include <vector>
#include <cstring>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

static float Half(unsigned short h)
{
    const float magnitude = (h & 1023) / 1024.0f;
    const unsigned exponent = (h >> 10) & 31;
    if (exponent == 31) return (h & 1023) ? NAN : INFINITY;
    return std::ldexp(exponent ? 1.0f + magnitude : magnitude, exponent ? int(exponent) - 15 : -14);
}

// Compare the complete FP16 texture, including zero regions. Reuse both
// pyramids while lights move, disappear and reappear at odd frame edges.
static bool CheckBounds(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr UINT width = 513, height = 273;
    using Pixel = DirectX::PackedVector::XMHALF4;
    std::vector<Pixel> pixels(width * height);
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = UINT(pixels.size() * sizeof(Pixel));
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride = sizeof(Pixel);
    ComPtr<ID3D11Buffer> input;
    ComPtr<ID3D11ShaderResourceView> view;
    if (FAILED(device.CreateBuffer(&desc, nullptr, &input)) ||
        FAILED(device.CreateShaderResourceView(input.Get(), nullptr, &view))) return false;

    Dx11Bloom full, bounded;
    ComPtr<ID3D11Texture2D> staging;
    BloomSettings settings{true};
    const auto capture = [&](Dx11Bloom& bloom, ScenePlaneRect bounds, std::vector<Pixel>& out) {
        auto* result = bloom.Build(device, context, *view.Get(), width, height,
            {0, 0, width, height}, settings, bounds);
        if (!result) return false;
        ComPtr<ID3D11Resource> resource;
        result->GetResource(&resource);
        constexpr UINT w = (width + 1) / 2, h = (height + 1) / 2;
        if (!staging) {
            D3D11_TEXTURE2D_DESC td{};
            td.Width = w; td.Height = h;
            td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
            td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            td.Usage = D3D11_USAGE_STAGING;
            td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            if (FAILED(device.CreateTexture2D(&td, nullptr, &staging))) return false;
        }
        context.CopyResource(staging.Get(), resource.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map))) return false;
        out.resize(w * h);
        for (UINT y = 0; y < h; ++y)
            std::memcpy(out.data() + y * w, static_cast<const char*>(map.pData) + y * map.RowPitch, w * sizeof(Pixel));
        context.Unmap(staging.Get(), 0);
        return true;
    };
    std::vector<Pixel> expected, actual;
    for (UINT levels : {5u, 3u, 6u, 4u, 5u}) {
        settings.levels = levels;
        for (UINT x : {0u, 1u, 222u, 225u, 511u, 512u, 512u, 0u}) {
            const UINT y = (x * (height - 1)) / (width - 1);
            pixels[y * width + x] = {x == 511 ? 0.f : 20.f, x == 511 ? 0.f : 3.f, 0.f, 0.f};
            context.UpdateSubresource(input.Get(), 0, nullptr, pixels.data(), 0, 0);
            pixels[y * width + x] = Pixel{};
            if (!capture(full, {}, expected) || !capture(bounded, {x, y, x + 1, y + 1}, actual) ||
                std::memcmp(actual.data(), expected.data(), actual.size() * sizeof(Pixel))) {
                std::fprintf(stderr, "FAIL: bounded Bloom levels=%u at %u,%u\n", levels, x, y);
                return false;
            }
        }
    }
    return true;
}

int main(int argc, char** argv)
{
    const bool hardware = argc > 1 && std::strcmp(argv[1], "hardware") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))) return hardware ? 77 : 1;
    if (!CheckBounds(*device.Get(), *context.Get())) return 1;
    Dx11Bloom bloom;
#ifdef YR_PRECOMPILED_RASTER
    // Match presenter startup and repeat initialization on the same device.
    if (!bloom.Initialize(*device.Get()) || !bloom.Initialize(*device.Get())) return 1;
#endif
    {
        constexpr unsigned size = 512, center = size / 4;
        std::vector<DirectX::PackedVector::XMHALF4> pixels(size * size);
        pixels[(size / 2) * size + size / 2] = {1000.f, 0.f, 0.f, 0.f};
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = unsigned(pixels.size() * sizeof pixels[0]);
        bd.Usage = D3D11_USAGE_IMMUTABLE; bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; bd.StructureByteStride = sizeof pixels[0];
        D3D11_SUBRESOURCE_DATA init{pixels.data()};
        ComPtr<ID3D11Buffer> buffer;
        ComPtr<ID3D11ShaderResourceView> view;
        if (FAILED(device->CreateBuffer(&bd, &init, &buffer)) ||
            FAILED(device->CreateShaderResourceView(buffer.Get(), nullptr, &view))) return 1;
        auto* output = bloom.Build(*device.Get(), *context.Get(), *view.Get(), size, size, {0, 0, size, size}, {true});
        if (!output) return 1;
        ComPtr<ID3D11Resource> resource; output->GetResource(&resource);
        ComPtr<ID3D11Texture2D> texture, staging;
        if (FAILED(resource.As(&texture))) return 1;
        D3D11_TEXTURE2D_DESC td{}; texture->GetDesc(&td);
        td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(device->CreateTexture2D(&td, nullptr, &staging))) return 1;
        context->CopyResource(staging.Get(), texture.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return 1;
        const auto at = [&](int x, int y) {
            const auto* row = reinterpret_cast<const unsigned short*>(static_cast<const char*>(mapped.pData) + y * mapped.RowPitch);
            return Half(row[x * 4]);
        };
        const auto sample = [&](float x, float y) {
            const int ix = int(std::floor(x)), iy = int(std::floor(y));
            const float fx = x - ix, fy = y - iy;
            return std::lerp(std::lerp(at(ix, iy), at(ix + 1, iy), fx),
                std::lerp(at(ix, iy + 1), at(ix + 1, iy + 1), fx), fy);
        };
        bool balanced = true;
        for (int r : {1, 2, 4, 6, 8, 12, 16, 24}) {
            const float d = float(r / std::sqrt(2.0));
            const float axis = (at(center+r,center) + at(center-r,center) + at(center,center+r) + at(center,center-r)) / 4;
            const float diagonal = (sample(center+d,center+d) + sample(center-d,center+d) + sample(center+d,center-d) + sample(center-d,center-d)) / 4;
            std::printf("Profile r=%d axis=%.7f diagonal=%.7f ratio=%.3f\n", r, axis, diagonal, axis / (std::max)(diagonal, 1e-8f));
            const float ratio = axis / (std::max)(diagonal, 1e-8f);
            if (r >= 8 && r <= 16 && (ratio < 0.85f || ratio > 1.15f)) balanced = false;
            if (r == 24 && (ratio < 0.75f || ratio > 1.25f)) balanced = false;
        }
        context->Unmap(staging.Get(), 0);
        if (!balanced) { std::fputs("FAIL: coarse halo is square or directionally biased\n", stderr); return 1; }
    }
    unsigned checks = 0;
    const auto require = [&](bool result, const char* message) {
        ++checks;
        if (!result) std::fprintf(stderr, "FAIL: %s\n", message);
        return result;
    };
    for (const unsigned width : {65u, 1u, 64u}) {
        const unsigned height = width == 1 ? 1 : 33;
        std::vector<DirectX::PackedVector::XMHALF4> pixels(width * height);
        const unsigned cx = width / 2, cy = height / 2;
        pixels[cy * width + cx] = {8.f, 0.f, 0.f, 0.f};
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = UINT(pixels.size() * sizeof(pixels[0]));
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = sizeof(pixels[0]);
        D3D11_SUBRESOURCE_DATA initial{pixels.data()};
        ComPtr<ID3D11Buffer> input;
        ComPtr<ID3D11ShaderResourceView> view;
        if (FAILED(device->CreateBuffer(&desc, &initial, &input)) ||
            FAILED(device->CreateShaderResourceView(input.Get(), nullptr, &view))) return 1;
        const RECT world{0, 0, LONG(width), LONG(height)};
        BloomSettings settings{true};
        const auto read = [&](ID3D11ShaderResourceView* output, bool expected) {
            if (!require(output != nullptr, "Bloom output")) return false;
            ComPtr<ID3D11Resource> resource;
            output->GetResource(&resource);
            ComPtr<ID3D11Texture2D> texture;
            if (FAILED(resource.As(&texture))) return false;
            D3D11_TEXTURE2D_DESC td{};
            texture->GetDesc(&td);
            if (!require(td.Width == (width + 1) / 2 && td.Height == (height + 1) / 2, "Odd output size")) return false;
            td.Usage = D3D11_USAGE_STAGING;
            td.BindFlags = td.MiscFlags = 0;
            td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ComPtr<ID3D11Texture2D> staging;
            if (FAILED(device->CreateTexture2D(&td, nullptr, &staging))) return false;
            context->CopyResource(staging.Get(), texture.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
            float red = 0, greenBlue = 0, outside = 0;
            for (unsigned y = 0; y < td.Height; ++y) {
                const auto* row = reinterpret_cast<const unsigned short*>(static_cast<const char*>(mapped.pData) + y * mapped.RowPitch);
                for (unsigned x = 0; x < td.Width; ++x) {
                    const float r = Half(row[4*x]);
                    red += r;
                    greenBlue += Half(row[4*x+1]) + Half(row[4*x+2]);
                    if (x != cx/2 || y != cy/2) outside += r;
                }
            }
            context->Unmap(staging.Get(), 0);
            return require(std::isfinite(red) && (expected ? red > 0 : red == 0), "Threshold and world gating") &&
                require(greenBlue == 0, "Color preserved") &&
                require(!expected || width == 1 || outside > 0, "Multilevel glow spreads beyond seed");
        };
        if (!read(bloom.Build(*device.Get(), *context.Get(), *view.Get(), width, height, world, settings), true)) return 1;
        settings.threshold = 16;
        if (!read(bloom.Build(*device.Get(), *context.Get(), *view.Get(), width, height, world, settings), false)) return 1;
        settings.threshold = BloomSettings{}.threshold;
        const RECT empty{};
        if (!read(bloom.Build(*device.Get(), *context.Get(), *view.Get(), width, height, empty, settings), false)) return 1;
        pixels[cy * width + cx] = {1e8f, 0.f, 0.f, 0.f};
        ComPtr<ID3D11Buffer> highInput;
        ComPtr<ID3D11ShaderResourceView> highView;
        if (FAILED(device->CreateBuffer(&desc, &initial, &highInput)) ||
            FAILED(device->CreateShaderResourceView(highInput.Get(), nullptr, &highView))) return 1;
        if (!read(bloom.Build(*device.Get(), *context.Get(), *highView.Get(), width, height, world, settings), true)) return 1;
        settings.enabled = false;
        if (!require(!bloom.Build(*device.Get(), *context.Get(), *view.Get(), width, height, world, settings), "Disabled has no output")) return 1;
    }
    Set_Bloom_Settings({true, NAN, INFINITY, -1, 99});
    if (!require(bloomSettings.intensity == 0.35f && bloomSettings.threshold == 0.25f &&
        bloomSettings.knee == 0 && bloomSettings.levels == 6, "Settings bounded")) return 1;
    {
        BloomEmissionScope outer(3, true);
        if (!require(bloomEmission == 3 && bloomBuilding, "Emission scope")) return 1;
        {
            BloomEmissionScope inner(NAN);
            if (!require(bloomEmission == 0 && !bloomBuilding, "Invalid nested emission")) return 1;
        }
        if (!require(bloomEmission == 3 && bloomBuilding, "Nested scope restores source")) return 1;
    }
    if (!require(bloomEmission == 0 && !bloomBuilding, "Scope leaves no light on later HUD")) return 1;
    if (!require(Bloom_Level_Limit(5) == 3 && Bloom_Level_Limit(6) == 4 && Bloom_Level_Limit(1) == 1,
        "Quarter maximum diffusion scale keeps at least one level")) return 1;
    if (!require(Animation_Bloom_Emission(-1, false, false) == 0 &&
        Animation_Bloom_Emission(-1, true, false) == 0 && Animation_Bloom_Emission(16, true, false) == 0,
        "Shroud rejects ordinary, Bright and authored animation input")) return 1;
    if (!require(Animation_Bloom_Emission(-1, true) == 6 && Animation_Bloom_Emission(-1, false) == 1 &&
        Animation_Bloom_Emission(-1, false, true, true) == 4 && Animation_Bloom_Emission(-1, true, true, true) == 6,
        "All animation instances inherit emission, Bright uses its multiplier")) return 1;
    if (!require(Animation_Bloom_Emission(0, false, true, true) == 0 &&
        Animation_Bloom_Emission(5, true, true, true) == 5 && Animation_Bloom_Emission(16, false, false, true) == 0,
         "Authored combat strengths and shroud take precedence")) return 1;
    if (!require(Animation_Bloom_Emission(-1, false, true, false, true) == 0.35f &&
        Animation_Bloom_Emission(-1, false) > Animation_Bloom_Emission(-1, false, true, false, true) &&
        Animation_Bloom_Emission(-1, false, true, true, true) == 4 &&
        Animation_Bloom_Emission(-1, true, true, false, true) == 6 &&
        Animation_Bloom_Emission(2, false, true, false, true) == 2 &&
        Animation_Bloom_Emission(2, true, false, true, true) == 0,
        "Building animation is weaker without overriding authored, combat, Bright or shroud")) return 1;
    if (!require(Building_Bloom_Emission(true, true) == 1 && Building_Bloom_Emission(false, true) == 0 &&
        Building_Bloom_Emission(true, false) == 0, "Building source excludes units, bibs and shroud")) return 1;
    {
        BloomEmissionScope parent(Animation_Bloom_Emission(-1, true, true, true));
        {
            BloomEmissionScope body(Building_Bloom_Emission(true, true));
            if (!require(bloomEmission == 1, "Building body does not inherit animation gain")) return 1;
        }
        if (!require(bloomEmission == 6, "Body scope restores animation gain")) return 1;
        {
            BloomEmissionScope unit(Building_Bloom_Emission(false, true));
            if (!require(bloomEmission == 0, "Unit body excludes inherited combat gain")) return 1;
        }
    }
    if (!require(Animation_Bloom_Emission(0, true) == 0 && Animation_Bloom_Emission(5, true) == 5 &&
        Animation_Bloom_Emission(5, false) == 5, "Authored animation emission overrides Bright")) return 1;
    BloomSettings brightSettings{true};
    brightSettings.bright = 7;
    brightSettings.animation = 2;
    Set_Bloom_Settings(brightSettings);
    if (!require(Animation_Bloom_Emission(-1, true) == 7 && Animation_Bloom_Emission(-1, false) == 2,
        "Client Bright and ordinary animation strength")) return 1;
    brightSettings.animation = 0;
    Set_Bloom_Settings(brightSettings);
    if (!require(Animation_Bloom_Emission(-1, false) == 0 && Animation_Bloom_Emission(5, false) == 5,
        "Automatic animation exclusion preserves explicit source")) return 1;
    brightSettings.bright = INFINITY;
    Set_Bloom_Settings(brightSettings);
    if (!require(Animation_Bloom_Emission(-1, true) == 6, "Nonfinite Bright strength fallback")) return 1;
    brightSettings.maxBrightness = INFINITY;
    brightSettings.exposure = NAN;
    brightSettings.debug = 100;
    brightSettings.building = INFINITY;
    brightSettings.combat = NAN;
    brightSettings.buildingAnimation = INFINITY;
    Set_Bloom_Settings(brightSettings);
    const auto bounded = Get_Bloom_Settings();
    if (!require(bounded.maxBrightness == 100 && bounded.exposure == 1 && bounded.debug == 2 &&
        bounded.building == 1 && bounded.combat == 4 && bounded.buildingAnimation == 0.35f,
        "Reconstruction, exposure and debug settings are bounded")) return 1;
    Set_Bloom_Settings({false});
    {
        BloomEmissionScope disabled(3);
        if (!require(bloomEmission == 0, "Disabled source scope")) return 1;
    }
    std::printf("Bloom: %u checks passed (%s)\n", checks, hardware ? "hardware" : "WARP");
    return 0;
}
