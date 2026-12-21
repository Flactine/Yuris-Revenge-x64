// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_bloom.h"
#include "../dx11_frame_renderer.h"
#include <DirectXPackedVector.h>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

int main(int argc, char** argv)
{
    const bool hardware = argc > 1 && std::strcmp(argv[1], "hardware") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))) return hardware ? 77 : 1;
    constexpr unsigned width = 9, height = 7, covered = 3 * width + 3;
    const auto require = [](bool value, const char* label) {
        if (!value) std::fprintf(stderr, "FAIL: %s\n", label);
        return value;
    };
    const auto makeBuffer = [&](const void* bytes, unsigned stride, ComPtr<ID3D11ShaderResourceView>& view) {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = width * height * stride;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = stride;
        D3D11_SUBRESOURCE_DATA initial{bytes};
        ComPtr<ID3D11Buffer> buffer;
        return SUCCEEDED(device->CreateBuffer(&desc, &initial, &buffer)) &&
            SUCCEEDED(device->CreateShaderResourceView(buffer.Get(), nullptr, &view));
    };
    std::vector<unsigned> colors(width * height);
    colors[covered] = 31;
    std::vector<DirectX::PackedVector::XMHALF4> energy(width * height);
    energy[3 * width + 4] = {8.f, 0.f, 0.f, 0.f};
    energy[covered].w = DirectX::PackedVector::XMConvertFloatToHalf(1.f);
    ComPtr<ID3D11ShaderResourceView> scene, emission;
    if (!makeBuffer(colors.data(), 4, scene) || !makeBuffer(energy.data(), sizeof(energy[0]), emission)) return 1;
    Dx11Bloom bloom;
    const RECT world{1, 1, 8, 6};
    auto* glow = bloom.Build(*device.Get(), *context.Get(), *emission.Get(), width, height, world, {true});
    if (!require(glow != nullptr, "Multilevel energy output")) return 1;
    Dx11FrameRenderer renderer;
    if (FAILED(renderer.Initialize(*device.Get()))) return 1;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = width; td.Height = height;
    td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, staging;
    ComPtr<ID3D11RenderTargetView> targetView;
    if (FAILED(device->CreateTexture2D(&td, nullptr, &target)) ||
        FAILED(device->CreateRenderTargetView(target.Get(), nullptr, &targetView))) return 1;
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device->CreateTexture2D(&td, nullptr, &staging))) return 1;
    ID3D11ShaderResourceView* visibilityInput = nullptr;
    const auto draw = [&](bool enabled, BattlePresentation layout = {}, float exposure = 1, unsigned debug = 0, float intensity = 1) {
        std::vector<unsigned> result;
        if (!renderer.Draw_Sprite_Scene(*context.Get(), *targetView.Get(), width, height,
                *scene.Get(), width, height, layout, enabled ? glow : nullptr, world, intensity, emission.Get(), exposure, debug, visibilityInput)) return result;
        context->OMSetRenderTargets(0, nullptr, nullptr);
        context->CopyResource(staging.Get(), target.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return result;
        result.resize(width * height);
        for (unsigned y = 0; y < height; ++y)
            std::memcpy(result.data() + y * width, static_cast<const char*>(mapped.pData) + y * mapped.RowPitch, width * 4);
        context->Unmap(staging.Get(), 0);
        return result;
    };
    const auto off = draw(false), on = draw(true);
    if (!require(off.size() == width * height && on.size() == off.size(), "Read final composition")) return 1;
    if (!require(on[covered] == off[covered] && (on[covered] & 0xffffffu) == 0xff0000u, "Inline HUD keeps exact blue")) return 1;
    if (!require((on[3 * width + 5] & 255u) > 0 && (off[3 * width + 5] & 255u) == 0, "Visible halo reaches neighbor")) return 1;
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width; ++x) {
            if (x < 1 || x >= 8 || y < 1 || y >= 6)
                if (!require(on[y * width + x] == off[y * width + x], "No world-edge or sidebar contamination")) return 1;
            if (y * width + x != covered)
                if (!require((on[y * width + x] & 0xffff00u) == 0, "Halo preserves red hue")) return 1;
        }
    }
    if (!require(draw(true) == on, "Retained redraw reuses unchanged bloom")) return 1;
    if (!require(draw(false) == off, "Disabled composition remains byte-exact")) return 1;
    if (!require(draw(true, {}, 1, 0, 0) == off, "Unity exposure without halo is byte-exact")) return 1;
    BattlePresentation shake{{width, height}, {width, height}, world, world};
    shake.shake.x = 1;
    const auto moved = draw(true, shake);
    if (!require(moved.size() == on.size() && moved[3 * width + 4] == on[covered] &&
            moved[3 * width + 6] == on[3 * width + 5], "Shake moves base, HUD mask and halo together")) return 1;
    BattlePresentation crop{{width, height}, {width, height}, {0, 0, width, height}, {0, 0, 6, 5}};
    crop.crop = {2, 1, 8, 6};
    const auto cropped = draw(true, crop);
    if (!require(cropped.size() == on.size() && cropped[2 * width + 1] == on[covered] &&
            cropped[2 * width + 3] == on[3 * width + 5], "Crop preserves source-coordinate halo and HUD")) return 1;
    crop.logicalWorld = {0, 0, width, height};
    crop.crop = {2, 2, 5, 5};
    const auto zoomed = draw(true, crop), zoomedOff = draw(false, crop);
    if (!require(zoomed.size() == on.size() && zoomedOff.size() == on.size() &&
            zoomed[3 * width + 4] == zoomedOff[3 * width + 4] &&
            (zoomed[3 * width + 6] & 255u) > 0, "Zoom keeps HUD exact and halo aligned")) return 1;
    crop.logicalWorld = {0, 0, 3, 3};
    crop.crop = {2, 1, 8, 6};
    crop.smoothDownscale = true;
    const auto smooth = draw(true, crop), smoothOff = draw(false, crop);
    if (!require(smooth.size() == on.size() && smoothOff.size() == on.size() &&
            smooth[width] == smoothOff[width] && (smooth[0] & 255u) > 0,
            "Smooth downscale shares source coordinates and HUD mask")) return 1;
    colors[width + 1] = 0x8410;
    if (!makeBuffer(colors.data(), 4, scene)) return 1;
    const auto gray = draw(false), dark = draw(true, {}, 0.5f, 0, 0), light = draw(true, {}, 2, 0, 0);
    if (!require(gray.size() == on.size() && dark.size() == on.size() && light.size() == on.size() &&
        (dark[width + 1] & 255) < (gray[width + 1] & 255) && (light[width + 1] & 255) > (gray[width + 1] & 255),
        "Exposure grades only world HDR")) return 1;
    if (!require(light[covered] == gray[covered] && dark[covered] == gray[covered], "Exposure leaves opaque HUD exact")) return 1;
    D3D11_TEXTURE2D_DESC constantDesc{};
    constantDesc.Width = constantDesc.Height = constantDesc.MipLevels = constantDesc.ArraySize = constantDesc.SampleDesc.Count = 1;
    constantDesc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    constantDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const float hdrColor[4]{4, 1, 0, 0};
    const D3D11_SUBRESOURCE_DATA hdrData{hdrColor, sizeof hdrColor};
    ComPtr<ID3D11Texture2D> hdrTexture;
    ComPtr<ID3D11ShaderResourceView> hdrView;
    if (FAILED(device->CreateTexture2D(&constantDesc, &hdrData, &hdrTexture)) ||
        FAILED(device->CreateShaderResourceView(hdrTexture.Get(), nullptr, &hdrView))) return 1;
    glow = hdrView.Get();
    colors[width + 1] = 0xbdf7;
    if (!makeBuffer(colors.data(), 4, scene)) return 1;
    const auto dayOff = draw(false), dayOn = draw(true, {}, 1, 0, 0.05f);
    if (!require(dayOff.size() == on.size() && dayOn.size() == on.size(), "Daylight color-spill readbacks")) return 1;
    const int redGain = int(dayOn[width + 1] & 255u) - int(dayOff[width + 1] & 255u);
    const int greenGain = int((dayOn[width + 1] >> 8) & 255u) - int((dayOff[width + 1] >> 8) & 255u);
    if (!require(redGain >= 12 && greenGain > 0 && greenGain < redGain &&
        (dayOn[width + 1] & 0xff0000u) == (dayOff[width + 1] & 0xff0000u),
        "Daylight retains visible colored spill without whitening unaffected channels")) return 1;
    std::printf("Daylight spill RGB8 delta: red %d green %d\n", redGain, greenGain);
    colors[width + 1] = 0x8410;
    if (!makeBuffer(colors.data(), 4, scene)) return 1;
    const auto mapped = draw(true), sourceOnly = draw(true, {}, 1, 1), haloOnly = draw(true, {}, 1, 2);
    if (!require(mapped.size() == on.size() && sourceOnly.size() == on.size() && haloOnly.size() == on.size(), "HDR diagnostic readbacks")) return 1;
    if (!require((mapped[3 * width + 4] & 255u) > (mapped[3 * width + 5] & 255u) &&
        (mapped[3 * width + 4] & 0xff00u) == (mapped[3 * width + 5] & 0xff00u),
        "Compact source core adds local detail without coloring unrelated channels")) return 1;
    if (!require((mapped[width + 1] & 255) > (gray[width + 1] & 255) && (mapped[width + 1] & 255) < 255,
        "Tone mapping keeps HDR highlight shoulder instead of clipping")) return 1;
    if (!require((sourceOnly[width + 1] & 0xffffffu) == 0 && (haloOnly[width + 1] & 255) > 0 &&
        sourceOnly[covered] == gray[covered] && haloOnly[covered] == gray[covered], "Separate source and halo diagnostics preserve HUD")) return 1;
    std::vector<unsigned> visibility(width * height, 127);
    visibility[width + 1] = 16;
    visibility[3 * width + 4] = visibility[3 * width + 5] = 0;
    D3D11_TEXTURE2D_DESC visibilityDesc{};
    visibilityDesc.Width = width; visibilityDesc.Height = height;
    visibilityDesc.MipLevels = visibilityDesc.ArraySize = visibilityDesc.SampleDesc.Count = 1;
    visibilityDesc.Format = DXGI_FORMAT_R32_UINT;
    visibilityDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA visibilityData{visibility.data(), width * sizeof(unsigned)};
    ComPtr<ID3D11Texture2D> visibilityTexture;
    ComPtr<ID3D11ShaderResourceView> visibilityView;
    if (FAILED(device->CreateTexture2D(&visibilityDesc, &visibilityData, &visibilityTexture)) ||
        FAILED(device->CreateShaderResourceView(visibilityTexture.Get(), nullptr, &visibilityView))) return 1;
    visibilityInput = visibilityView.Get();
    const auto hidden = draw(true), hiddenSource = draw(true, {}, 1, 1), hiddenHalo = draw(true, {}, 1, 2);
    if (!require(hidden.size() == on.size() && hiddenSource.size() == on.size() && hiddenHalo.size() == on.size(),
        "Read shroud-clipped composition and diagnostics")) return 1;
    for (unsigned p : {3 * width + 4, 3 * width + 5}) {
        if (!require(hidden[p] == gray[p] && (hiddenSource[p] & 0xffffffu) == 0 && (hiddenHalo[p] & 0xffffffu) == 0,
            "Opaque shroud blocks source and neighboring halo in final composition")) return 1;
    }
    if (!require(hidden[width + 1] == mapped[width + 1], "Nonzero visibility does not attenuate normal-light bloom")) return 1;
    std::printf("Bloom composition: world, HUD, hue, retained, disabled, shake, crop, zoom, smooth, exposure, HDR shoulder and diagnostics passed (%s)\n",
        hardware ? "hardware" : "WARP");
    return 0;
}
