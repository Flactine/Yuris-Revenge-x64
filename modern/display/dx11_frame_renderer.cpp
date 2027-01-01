// SPDX-License-Identifier: GPL-3.0-or-later
#include "display_program.h"
#include "vxl_benchmark.h"
#include "vxl_benchmark_gpu.h"
#include "dx11_frame_renderer.h"
#include "gpu_path_trace.h"
#include "window_viewport.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <utility>
#include "dx11_smaa.inc"

namespace YR::Display {
namespace {

using Microsoft::WRL::ComPtr;

struct SceneEffects {
    UINT world[4]; float intensity, exposure; UINT debug, enabled, visibility, waterEnabled;
    int x, y; float time, waves, reflection; UINT daylight;
    float relief, ao, clouds, clock, rayX, rayY, sunlight;
    UINT hasMotionInk;
    ScenePlaneRect halo;
};
static_assert(sizeof(SceneEffects) == 112);

struct SceneViewportConstants {
    UINT sceneWidth;
    UINT sceneHeight;
    UINT left;
    UINT top;
    UINT width;
    UINT height;
    UINT logicalWidth, logicalHeight;
    UINT worldX, worldY;
    UINT worldWidth, worldHeight;
    UINT sourceWorldWidth, sourceWorldHeight;
    UINT outsideX, outsideY;
    UINT cropX, cropY, cropWidth, cropHeight;
    UINT shift, panelWidth, panelHeight, passOption; // HUD backdrop opacity or world downsampling
    UINT imageX, imageY, imageWidth, imageHeight;
    POINT shake;
    UINT sceneColorFormat, padding;
};

static_assert(sizeof(SceneViewportConstants) == 128);

D3D11_VIEWPORT FitViewport(UINT width, UINT height, UINT sourceWidth, UINT sourceHeight, bool allowUpscale = true)
{
    const auto r = WindowPresentation::Fit_Viewport({LONG(width), LONG(height)},
        {LONG(sourceWidth), LONG(sourceHeight)}, allowUpscale);
    return {float(r.left), float(r.top), float(r.right-r.left), float(r.bottom-r.top), 0.0f, 1.0f};
}

SceneViewportConstants PrepareDraw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT clientWidth, UINT clientHeight, UINT width, UINT height, const BattlePresentation& layout,
    ID3D11Buffer* dimensions, ID3D11VertexShader* vertex, bool allowUpscale, bool bgra8 = false)
{
    const bool battle = layout.Matches(width, height);
    const UINT logicalWidth = battle ? UINT(layout.logical.cx) : width;
    const UINT logicalHeight = battle ? UINT(layout.logical.cy) : height;
    const auto viewport = FitViewport(clientWidth, clientHeight, logicalWidth, logicalHeight, battle || allowUpscale);
    SceneViewportConstants constants{width, height,
        UINT(viewport.TopLeftX), UINT(viewport.TopLeftY), UINT(viewport.Width), UINT(viewport.Height),
        logicalWidth, logicalHeight};
    if (battle) {
        const auto& d = layout.logicalWorld;
        const auto& s = layout.sourceWorld;
        constants.shake = layout.shake;
        constants.worldX = d.left;
        constants.worldY = d.top;
        constants.worldWidth = d.right - d.left;
        constants.worldHeight = d.bottom - d.top;
        if (layout.shift <= layout.panelWidth && layout.panelWidth < constants.worldWidth) {
            constants.shift = layout.shift;
            constants.panelWidth = layout.panelWidth;
            constants.panelHeight = layout.panelHeight;
        }
        constants.sourceWorldWidth = s.right - s.left;
        constants.sourceWorldHeight = s.bottom - s.top;
        constants.outsideX = layout.outside.cx;
        constants.outsideY = layout.outside.cy;
        const auto& crop = layout.crop;
        constants.cropX = crop.left;
        constants.cropY = crop.top;
        constants.cropWidth = crop.right ? crop.right - crop.left : constants.sourceWorldWidth;
        constants.cropHeight = crop.bottom ? crop.bottom - crop.top : constants.sourceWorldHeight;
        const auto& image = layout.image;
        constants.imageWidth = constants.worldWidth;
        constants.imageHeight = constants.worldHeight;
        if (image.left >= 0 && image.top >= 0 && image.right > image.left && image.bottom > image.top &&
            UINT(image.right) <= constants.worldWidth && UINT(image.bottom) <= constants.worldHeight) {
            constants.imageX = image.left;
            constants.imageY = image.top;
            constants.imageWidth = image.right - image.left;
            constants.imageHeight = image.bottom - image.top;
        }
        constants.passOption = layout.smoothDownscale && constants.cropWidth * 2 >= constants.imageWidth * 3;
    }
    constants.sceneColorFormat = bgra8 ? 1u : 0u;
    context.UpdateSubresource(dimensions, 0, nullptr, &constants, 0, 0);
    constexpr float black[] = {0.0f, 0.0f, 0.0f, 1.0f};
    // The scene and ordinary frame shaders cover the fitted triangle without discard.
    if (constants.width != clientWidth || constants.height != clientHeight)
        context.ClearRenderTargetView(&target, black);
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    context.RSSetViewports(1, &viewport);
    context.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context.VSSetShader(vertex, nullptr, 0);
    return constants;
}

} // namespace

HRESULT Dx11FrameRenderer::Initialize(ID3D11Device& device)
{
    Programs::Code vertex;
    HRESULT result = vertex.Load(Programs::FrameVS);
    if (FAILED(result)) return result;
    result = device.CreateVertexShader(vertex.data(), vertex.size(),
        nullptr, vertexShader.GetAddressOf());
    if (FAILED(result)) return result;

    Programs::Code pixel;
    result = pixel.Load(Programs::FramePS);
    if (FAILED(result)) return result;
    result = device.CreatePixelShader(pixel.data(), pixel.size(),
        nullptr, pixelShader.GetAddressOf());
    if (FAILED(result)) return result;

    result = pixel.Load(Programs::BattleHUD);
    if (FAILED(result)) return result;
    result = device.CreatePixelShader(pixel.data(), pixel.size(),
        nullptr, hudShader.GetAddressOf());
    if (FAILED(result)) return result;

    D3D11_BLEND_DESC blend{};
    auto& rt = blend.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    result = device.CreateBlendState(&blend, hudBlend.GetAddressOf());
    if (FAILED(result)) return result;

    D3D11_BUFFER_DESC viewportDesc{};
    viewportDesc.ByteWidth = sizeof(SceneViewportConstants);
    viewportDesc.Usage = D3D11_USAGE_DEFAULT;
    viewportDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    result = device.CreateBuffer(&viewportDesc, nullptr, spriteDimensions.GetAddressOf());
    if (FAILED(result)) return result;
    viewportDesc.ByteWidth = sizeof(SceneEffects);
    device.CreateBuffer(&viewportDesc, nullptr, bloomDimensions.GetAddressOf());
    tooltipBlur.Initialize(device); // Optional. A tint still works without this shader.

    // The normal presenter supports feature level 10. The indexed scene shader
    // is optional, so failure here leaves the software frame presenter active.
    if (device.GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0) {
        D3D11_SAMPLER_DESC clamp{};
        clamp.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        clamp.AddressU = clamp.AddressV = clamp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        clamp.ComparisonFunc = D3D11_COMPARISON_NEVER;
        clamp.MaxAnisotropy = 1;
        device.CreateSamplerState(&clamp, bloomClamp.GetAddressOf());
        auto create = [&](const Programs::Program& program, ID3D11PixelShader** output) {
            Programs::Code code;
            return SUCCEEDED(code.Load(program))
                && SUCCEEDED(device.CreatePixelShader(code.data(), code.size(), nullptr, output));
        };
        if (create(Programs::SpriteScene, spritePixelShader.GetAddressOf()))
            create(Programs::DryScene, dryPixelShader.GetAddressOf());
    }
    return S_OK;
}

HRESULT Dx11FrameRenderer::Upload(ID3D11Device& device, ID3D11DeviceContext& context,
    Rgb565FrameView frame, FrameDamage damage, UINT* uploadedPixels)
{
    if (uploadedPixels) *uploadedPixels = 0;
    const auto rowBytes = std::size_t(frame.width) * sizeof(std::uint16_t);
    if (!frame.pixels || !frame.width || !frame.height || frame.pitch < rowBytes
        || frame.width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
        || frame.height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
        || (frame.height > 1 && frame.pitch > ((std::numeric_limits<std::size_t>::max)() - rowBytes)
            / (frame.height - 1))) {
        return E_INVALIDARG;
    }

    const auto address = reinterpret_cast<std::uintptr_t>(frame.pixels);
    const bool resized = frameWidth != frame.width || frameHeight != frame.height;
    const bool replaced = resized || sourceAddress != address || sourcePitch != frame.pitch;
    if (!replaced && !damage.edges) {
        Trace_Gpu_Path("base", "redraw");
        return S_OK;
    }
    if (resized) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = frame.width;
        desc.Height = frame.height;
        desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R16_UNORM;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;

        ComPtr<ID3D11Texture2D> texture;
        HRESULT result = device.CreateTexture2D(&desc, nullptr, texture.GetAddressOf());
        if (FAILED(result)) {
            // Clearing is optional. Retain the original upload-only path.
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            result = device.CreateTexture2D(&desc, nullptr, texture.ReleaseAndGetAddressOf());
            if (FAILED(result)) return result;
        }
        ComPtr<ID3D11ShaderResourceView> view;
        result = device.CreateShaderResourceView(texture.Get(), nullptr, view.GetAddressOf());
        if (FAILED(result)) return result;

        frameClear.Reset();
        if (desc.BindFlags & D3D11_BIND_RENDER_TARGET)
            device.CreateRenderTargetView(texture.Get(), nullptr, frameClear.GetAddressOf());
        frameTexture = std::move(texture);
        frameView = std::move(view);
        frameWidth = frame.width;
        frameHeight = frame.height;
    }

    // A previous draw may still bind this texture as an input.
    ID3D11ShaderResourceView* unbind = nullptr;
    context.PSSetShaderResources(0, 1, &unbind);
    const auto valid = [&](RECT r) {
        return r.left < r.right && r.top < r.bottom &&
            UINT(r.right) <= frame.width && UINT(r.bottom) <= frame.height;
    };
    const auto first = damage.First(), second = FrameDamage{damage.second}.First();
    // Validate both before writing either. A new or invalid base always
    // takes one complete transfer, independent of the pending rectangles.
    const bool partial = !replaced && valid(first) && (!damage.second || valid(second));
    const auto upload = [&](RECT r) {
        const D3D11_BOX box{UINT(r.left), UINT(r.top), 0, UINT(r.right), UINT(r.bottom), 1};
        const auto* source = static_cast<const std::byte*>(frame.pixels) +
            frame.pitch * box.top + sizeof(std::uint16_t) * box.left;
        const UINT bytes = (box.right - box.left) * sizeof(std::uint16_t);
        const auto pitch = box.bottom == box.top + 1 ? bytes : frame.pitch;
        if (pitch <= (std::numeric_limits<UINT>::max)()) {
            context.UpdateSubresource(frameTexture.Get(), 0, partial ? &box : nullptr, source, static_cast<UINT>(pitch), 0);
        } else {
            // The frame's size_t pitch can exceed the UINT accepted by D3D11.
            for (UINT y = box.top; y < box.bottom; ++y) {
                const D3D11_BOX row{box.left, y, 0, box.right, y + 1, 1};
                context.UpdateSubresource(frameTexture.Get(), 0, &row, source + pitch * (y - box.top), bytes, 0);
            }
        }
        return (box.right - box.left) * (box.bottom - box.top);
    };
    const bool clear = !replaced && frameClear && damage.Is_Black()
        && damage.edges == FrameDamage::Black(frame.width, frame.height).edges;
    UINT pixels = 0;
    if (clear) {
        constexpr float black[4]{};
        context.ClearRenderTargetView(frameClear.Get(), black);
    } else {
        pixels = upload(partial ? first : RECT{0, 0, LONG(frame.width), LONG(frame.height)});
        if (partial && damage.second) pixels += upload(second);
    }
    if (uploadedPixels) *uploadedPixels = pixels;
    const auto result = device.GetDeviceRemovedReason();
    sourceAddress = SUCCEEDED(result) ? address : 0;
    sourcePitch = frame.pitch;
    Trace_Gpu_Path("base", replaced ? "surface" : clear ? "clear" : partial ? "region" : "unknown",
        0, pixels, result);
    return result;
}

bool Dx11FrameRenderer::Draw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT width, UINT height, const BattlePresentation& layout) const
{
    if (!frameView || !width || !height) return false;

    PrepareDraw(context, target, width, height, frameWidth, frameHeight, layout, spriteDimensions.Get(), vertexShader.Get(), allowUpscale);
    context.PSSetShader(pixelShader.Get(), nullptr, 0);
    auto* input = frameView.Get();
    context.PSSetShaderResources(0, 1, &input);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    YR_VXL_ADD(draws,1);
    context.Draw(3, 0);
    ID3D11Buffer* nullBuffer = nullptr;
    context.PSSetConstantBuffers(0, 1, &nullBuffer);
    return true;
}

bool Dx11FrameRenderer::Prepare_Motion(ID3D11Device& device)
{
    if (!triedMotion) {
        triedMotion = true;
        Programs::Code code;
        if (SUCCEEDED(code.Load(Programs::MotionScene)))
            device.CreatePixelShader(code.data(), code.size(), nullptr, motionPixelShader.GetAddressOf());
    }
    return motionPixelShader != nullptr;
}

bool Dx11FrameRenderer::Draw_Sprite_Scene(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT clientWidth, UINT clientHeight, ID3D11ShaderResourceView& pixels,
    UINT sceneWidth, UINT sceneHeight, const BattlePresentation& layout,
    ID3D11ShaderResourceView* bloom, RECT bloomWorld, float bloomIntensity, ID3D11ShaderResourceView* emissionMask,
    float exposure, unsigned debug, ID3D11ShaderResourceView* visibility,
    ID3D11ShaderResourceView* water, WaterView camera, ID3D11ShaderResourceView* reflectionRows,
    ScenePlaneRect bloomBounds, FrameSceneColor color, MotionTiles tiles) const
{
    if (!spritePixelShader || !spriteDimensions || !clientWidth || !clientHeight
        || !sceneWidth || !sceneHeight) return false;
    if (color != FrameSceneColor::RGB565 && color != FrameSceneColor::BGRA8) return false;
    const bool bgra8 = color == FrameSceneColor::BGRA8;
    if (tiles) {
        if (!motionPixelShader || (bgra8 && !tiles.high) ||
            (tiles.world && bgra8 && !tiles.world.high)) return false;
        visibility = tiles.visibility;
    }
    // Both formats use the same postprocessing constants. Without b1 even
    // neutral effects would read undefined state; leave the target untouched.
    if (!bloomDimensions) return false;

    const bool aa = camera.surface.smaa && bloomWorld.right > bloomWorld.left && bloomWorld.bottom > bloomWorld.top
        && smaa.Prepare(context,clientWidth,clientHeight);
    const auto viewport = PrepareDraw(context, aa ? *smaa.scene.target.Get() : target, clientWidth, clientHeight,
        sceneWidth, sceneHeight, layout, spriteDimensions.Get(), vertexShader.Get(), allowUpscale, bgra8);
    // Ground relief also uses the material plane. Only actual water needs
    // the wave and reflection code. The general program covers either case.
    const bool dry = !water || !camera.enabled;
    context.PSSetShader(tiles ? motionPixelShader.Get() :
        dry && dryPixelShader ? dryPixelShader.Get() : spritePixelShader.Get(), nullptr, 0);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    const bool replay = tiles && tiles.world;
    auto* input = replay ? (bgra8 ? tiles.world.high : tiles.world.base) : &pixels;
    context.PSSetShaderResources(0, 1, &input);
    // Debug views and non-unit exposure can affect pixels outside the halo.
    if (exposure != 1.f || debug || bloomBounds.left >= bloomBounds.right ||
        bloomBounds.top >= bloomBounds.bottom || bloomBounds.right > sceneWidth || bloomBounds.bottom > sceneHeight)
        bloomBounds = {0, 0, sceneWidth, sceneHeight};
    bool detail = (water && camera.surface.Ground()) || camera.surface.Clouds() > 0;
    if (detail) {
        if (!ground.attempted) {
            ComPtr<ID3D11Device> device;
            context.GetDevice(&device);
            ground.Prepare(*device.Get());
        }
        detail = ground.field.Get()!=nullptr;
    }
    const SceneEffects parameters{{UINT(bloomWorld.left), UINT(bloomWorld.top), UINT(bloomWorld.right), UINT(bloomWorld.bottom)},
        std::isfinite(bloomIntensity) ? std::clamp(bloomIntensity, 0.0f, 4.0f) : 0,
        std::isfinite(exposure) ? std::clamp(exposure, 0.0f, 8.0f) : 1,
        (std::min)(debug, 2u), bloom && emissionMask && bloomClamp ? 1u : 0u, visibility ? 1u : 0u,
        water && camera.enabled ? 1u : 0u, camera.x, camera.y, camera.time, camera.waves,
        reflectionRows ? camera.reflection : 0.f, camera.daylight,
        detail && water ? camera.surface.relief : 0.f, detail && water ? camera.surface.ao : 0.f,
        detail ? camera.surface.Clouds()*camera.sunStrength : 0.f, camera.cloudTime,
        camera.rayX, camera.rayY, camera.sunStrength, UINT(replay), bloomBounds};
    if (bloomDimensions) context.UpdateSubresource(bloomDimensions.Get(), 0, nullptr, &parameters, 0, 0);
    context.PSSetConstantBuffers(1, 1, bloomDimensions.GetAddressOf());
    ID3D11ShaderResourceView* effects[]{bloom, emissionMask, visibility, water,
        detail ? ground.field.Get() : nullptr, reflectionRows, tiles.map,
        bgra8 ? tiles.high : tiles.normal, tiles.water, tiles.emission, tiles.mirrors,
        tiles.world.receivers, tiles.world.ink};
    const UINT effectCount = replay ? ARRAYSIZE(effects) : tiles ? 11 : reflectionRows ? 6 : (detail ? 5 : 4);
    context.PSSetShaderResources(1, effectCount, effects);
    ID3D11SamplerState* filters[]{detail ? ground.wrap.Get() : nullptr, bloomClamp.Get()};
    const UINT filterCount = bloom ? 2 : (detail ? 1 : 0);
    if (filterCount) context.PSSetSamplers(0, filterCount, filters);
    YR_VXL_ADD(draws,1);
    context.Draw(3, 0);

#ifdef YR_ZEP_BENCHMARK
    VxlBench::ProjectionTiming::MarkOutput(context);
#endif
    // A subsequent sprite batch writes the same buffers as compute UAVs.
    ID3D11ShaderResourceView* emptyViews[ARRAYSIZE(effects) + 1]{};
    context.PSSetShaderResources(0, effectCount + 1, emptyViews);
    ID3D11SamplerState* emptyFilters[2]{};
    if (filterCount) context.PSSetSamplers(0, filterCount, emptyFilters);
    ID3D11Buffer* emptyBuffers[2]{};
    context.PSSetConstantBuffers(0, 2, emptyBuffers);
    if (aa) {
        RECT area = bloomWorld;
        if (viewport.worldWidth) {
            area = {LONG(viewport.worldX), LONG(viewport.worldY),
                LONG(viewport.worldX+viewport.worldWidth-viewport.shift),LONG(viewport.worldY+viewport.worldHeight)};
        }
        const auto x = [&](LONG v){return LONG(viewport.left + UINT(v)*viewport.width/viewport.logicalWidth);};
        const auto y = [&](LONG v){return LONG(viewport.top + UINT(v)*viewport.height/viewport.logicalHeight);};
        smaa.Apply(context,target,{x(area.left),y(area.top),x(area.right),y(area.bottom)},
            viewport.width == clientWidth && viewport.height == clientHeight);
#ifdef YR_ZEP_BENCHMARK
        VxlBench::ProjectionTiming::MarkOutput(context);
#endif
        context.PSSetConstantBuffers(0, 1, emptyBuffers);
    }
    return true;
}

HRESULT Dx11FrameRenderer::HudTexture::Update(ID3D11Device& device, ID3D11DeviceContext& context,
    const BattleHud::Layer& layer)
{
    if (revision == layer.revision) return S_OK;
    const RECT& rect = layer.bounds;
    const UINT w = layer.RowWidth(), h = rect.bottom - rect.top;
    if (w > layer.pitch / sizeof(unsigned short)) return E_INVALIDARG;
    if (w > width || h > height) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = (std::max)(width, (w + 63u) & ~63u);
        desc.Height = (std::max)(height, (h + 15u) & ~15u);
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R16_UNORM;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> next;
        HRESULT result = device.CreateTexture2D(&desc, nullptr, next.GetAddressOf());
        if (FAILED(result)) return result;
        ComPtr<ID3D11ShaderResourceView> nextView;
        result = device.CreateShaderResourceView(next.Get(), nullptr, nextView.GetAddressOf());
        if (FAILED(result)) return result;
        texture = std::move(next);
        view = std::move(nextView);
        width = desc.Width;
        height = desc.Height;
    }
    const D3D11_BOX box{0, 0, 0, w, h, 1};
    context.UpdateSubresource(texture.Get(), 0, &box, layer.data, layer.pitch, 0);
    revision = layer.revision;
    return S_OK;
}

void Dx11FrameRenderer::TooltipBlur::Initialize(ID3D11Device& device)
{
    Programs::Code code;
    if (FAILED(code.Load(Programs::TooltipBlur))) return;
    if (FAILED(device.CreatePixelShader(code.data(), code.size(),
        nullptr, shader.GetAddressOf()))) return;
    D3D11_SAMPLER_DESC desc{};
    desc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    desc.MaxAnisotropy = 1;
    if (FAILED(device.CreateSamplerState(&desc, sampler.GetAddressOf()))) shader.Reset();
}

bool Dx11FrameRenderer::TooltipBlur::Reserve(ID3D11Device& device, UINT w, UINT h)
{
    if (width >= w && height >= h) return true;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = (w + 63u) & ~63u;
    desc.Height = (h + 31u) & ~31u;
    // Bound the two retained BGRA surfaces together to 16 MiB.
    constexpr UINT maxPixels = 2u * 1024u * 1024u;
    if (desc.Width * desc.Height > maxPixels) return false;
    const auto wide = (std::max)(width, desc.Width), tall = (std::max)(height, desc.Height);
    if (wide * tall <= maxPixels) {
        desc.Width = wide;
        desc.Height = tall;
    }
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> next, temporary;
    ComPtr<ID3D11ShaderResourceView> source, filtered;
    ComPtr<ID3D11RenderTargetView> output;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, next.GetAddressOf())) ||
        FAILED(device.CreateShaderResourceView(next.Get(), nullptr, source.GetAddressOf()))) return false;
    desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, temporary.GetAddressOf())) ||
        FAILED(device.CreateShaderResourceView(temporary.Get(), nullptr, filtered.GetAddressOf())) ||
        FAILED(device.CreateRenderTargetView(temporary.Get(), nullptr, output.GetAddressOf()))) return false;
    snapshot = std::move(next);
    input = std::move(source);
    intermediate = std::move(filtered);
    scratch = std::move(output);
    width = desc.Width;
    height = desc.Height;
    return true;
}

bool Dx11FrameRenderer::TooltipBlur::Draw(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11RenderTargetView& target, ID3D11Buffer& dimensions, const D3D11_VIEWPORT& fit,
    SIZE logical, const BattleHud::Layer& layer)
{
    if (!shader || !std::isfinite(layer.backdropBlur)) return false;
    // Invert the HUD shader's integer pixel-center transform exactly. Rounding
    // outward like the foreground (which uses discard) would bleed a pixel.
    auto edge = [](UINT p, UINT scaled, UINT original) {
        return UINT((2ull * p * scaled + original - 1) / (2ull * original));
    };
    const auto& r = layer.bounds;
    const UINT x = edge(r.left, UINT(fit.Width), logical.cx);
    const UINT y = edge(r.top, UINT(fit.Height), logical.cy);
    const UINT w = edge(r.right, UINT(fit.Width), logical.cx) - x;
    const UINT h = edge(r.bottom, UINT(fit.Height), logical.cy) - y;
    if (!w || !h || (w == UINT(fit.Width) && h == UINT(fit.Height))) return false;
    D3D11_RENDER_TARGET_VIEW_DESC desc{};
    target.GetDesc(&desc);
    if (desc.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || desc.Texture2D.MipSlice ||
        desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || !Reserve(device, w, h)) return false;
    ComPtr<ID3D11Resource> backBuffer;
    target.GetResource(backBuffer.GetAddressOf());
    const UINT left = UINT(fit.TopLeftX) + x, top = UINT(fit.TopLeftY) + y;
    const D3D11_BOX region{left, top, 0, left + w, top + h, 1};
    context.OMSetRenderTargets(1, scratch.GetAddressOf(), nullptr);
    context.OMSetBlendState(nullptr, nullptr, ~0u);
    context.CopySubresourceRegion(snapshot.Get(), 0, 0, 0, 0, backBuffer.Get(), 0, &region);
    context.PSSetShader(shader.Get(), nullptr, 0);
    context.PSSetSamplers(0, 1, sampler.GetAddressOf());
    // Reuse the bound viewport buffer. Two draws over just the visible box
    // read the current scene and all earlier HUD layers, never the new text.
    const float step = (std::min)(layer.backdropBlur, 64.0f) * 0.6f;
    auto pass = [&](float ox, float oy, float dx, float dy, ID3D11ShaderResourceView* source) {
        const D3D11_VIEWPORT clip{ox, oy, float(w), float(h), 0, 1};
        const float params[sizeof(SceneViewportConstants) / sizeof(float)]{
            ox, oy, dx, dy, float(w), float(h), 1.0f / width, 1.0f / height};
        context.UpdateSubresource(&dimensions, 0, nullptr, params, 0, 0);
        context.RSSetViewports(1, &clip);
        context.PSSetShaderResources(0, 1, &source);
        YR_VXL_ADD(draws,1);
        context.Draw(3, 0);
    };
    pass(0, 0, step * fit.Width / logical.cx, 0, input.Get());
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    pass(float(left), float(top), 0, step * fit.Height / logical.cy, intermediate.Get());
    ID3D11SamplerState* unbind = nullptr;
    context.PSSetSamplers(0, 1, &unbind);
    return true;
}

HRESULT Dx11FrameRenderer::Draw_Battle_Hud(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11RenderTargetView& target, UINT clientWidth, UINT clientHeight, const BattleHudView& hud)
{
    if (!hud.mask || !clientWidth || !clientHeight) return S_FALSE;
    const SIZE logical = hud.logical;
    const auto fit = FitViewport(clientWidth, clientHeight, logical.cx, logical.cy);
    SceneViewportConstants constants{0, 0, UINT(fit.TopLeftX), UINT(fit.TopLeftY),
        UINT(fit.Width), UINT(fit.Height), UINT(logical.cx), UINT(logical.cy)};
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    context.OMSetBlendState(nullptr, nullptr, ~0u);
    context.RSSetState(nullptr);
    context.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context.VSSetShader(vertexShader.Get(), nullptr, 0);
    context.PSSetShader(hudShader.Get(), nullptr, 0);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    HRESULT status = S_OK;
    // Visit only published layers in painter order. Cursor-only redraws
    // reuse each texture. No full-screen layer or CPU resampling is needed.
    // Presentation overlays are below native messages and tooltips.
    bool blending = false;
    for (BattleHudOrder order(hud.mask); order;) {
        const unsigned index = order.Next();
        const auto& layer = hud.layers[index];
        auto& cache = hudTextures[index];
        status = cache.Update(device, context, layer);
        if (FAILED(status)) break;
        const auto& r = layer.bounds;
        constants.worldX = r.left;
        constants.worldY = r.top;
        constants.worldWidth = r.right - r.left;
        constants.worldHeight = r.bottom - r.top;
        constants.cropX = index == BattleHud::DrawerSlot
            ? constants.worldWidth - (std::min)(constants.worldWidth, hud.drawerWidth) : 0;
        constants.cropY = index == BattleHud::RadarSlot ? hud.radarLift : 0;
        constants.passOption = layer.backdropOpacity;
        constants.sceneWidth = layer.opacity;
        const bool tooltip = index == BattleHud::TooltipSlot;
        constants.sceneHeight = tooltip ? (0x1000000u | layer.backdropRGB) : 0;
        constants.padding = tooltip && layer.glyphCoverage ? (0x1000000u | layer.inkRGB) : 0;
        constants.cropWidth = tooltip ? layer.cornerRadius : 0;
        constants.cropHeight = tooltip ? layer.border565 : 0;
        if (tooltip && layer.backdropBlur > 0 && layer.backdropOpacity < 100 &&
            tooltipBlur.Draw(device, context, target, *spriteDimensions.Get(), fit, logical, layer)) {
            blending = false;
            context.PSSetShader(hudShader.Get(), nullptr, 0);
        }
        if (blending != (tooltip || layer.backdropOpacity || layer.opacity != 1000)) {
            blending = !blending;
            context.OMSetBlendState(blending ? hudBlend.Get() : nullptr, nullptr, ~0u);
        }
        context.UpdateSubresource(spriteDimensions.Get(), 0, nullptr, &constants, 0, 0);
        const UINT x = r.left * constants.width / logical.cx;
        const UINT y = r.top * constants.height / logical.cy;
        const UINT endX = (r.right * constants.width + logical.cx - 1) / logical.cx;
        const UINT endY = (r.bottom * constants.height + logical.cy - 1) / logical.cy;
        const D3D11_VIEWPORT clip{fit.TopLeftX + x, fit.TopLeftY + y, float(endX - x), float(endY - y), 0, 1};
        context.RSSetViewports(1, &clip);
        context.PSSetShaderResources(0, 1, cache.view.GetAddressOf());
        YR_VXL_ADD(draws,1);
        context.Draw(3, 0);
    }
    ID3D11ShaderResourceView* nullView = nullptr;
    context.PSSetShaderResources(0, 1, &nullView);
    ID3D11Buffer* nullBuffer = nullptr;
    context.PSSetConstantBuffers(0, 1, &nullBuffer);
    if (blending) context.OMSetBlendState(nullptr, nullptr, ~0u);
    return status;
}

} // namespace YR::Display
