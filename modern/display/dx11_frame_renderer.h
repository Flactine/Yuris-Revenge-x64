// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_presenter.h"
#include "battle_hud_frame.h"
#include "scene_plane_damage.h"
#include "water_settings.h"
#include "ground_detail.h"
#include "dx11_smaa.h"

#include <d3d11.h>
#include <wrl/client.h>

namespace YR::Display {

// packedScene t0 stays a StructuredBuffer<uint>. BGRA8 stores 0xAARRGGBB;
// the final scene is opaque, so its authored alpha is not blended again.
enum class FrameSceneColor { RGB565, BGRA8 };

class Dx11FrameRenderer {
public:
    HRESULT Initialize(ID3D11Device& device);
    HRESULT Upload(ID3D11Device& device, ID3D11DeviceContext& context, Rgb565FrameView frame,
        FrameDamage damage = FrameDamage::Full(), UINT* uploadedPixels = nullptr);
    void Invalidate_Base() noexcept { sourceAddress = 0; }
    void Allow_Upscale(bool allow) noexcept { allowUpscale = allow; }
    bool Draw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target, UINT width, UINT height,
        const BattlePresentation& layout = {}) const;
    // Both input formats share scaling and all scene postprocessing. Optional
    // resources retain the same effect-specific fallback as the RGB565 path.
    bool Draw_Sprite_Scene(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
        UINT clientWidth, UINT clientHeight, ID3D11ShaderResourceView& pixels,
        UINT sceneWidth, UINT sceneHeight, const BattlePresentation& layout = {},
        ID3D11ShaderResourceView* bloom = nullptr, RECT bloomWorld = {}, float bloomIntensity = 0,
        ID3D11ShaderResourceView* emissionMask = nullptr, float exposure = 1, unsigned debug = 0,
        ID3D11ShaderResourceView* visibility = nullptr,
        ID3D11ShaderResourceView* water = nullptr, WaterView camera = {},
        ID3D11ShaderResourceView* reflectionRows = nullptr, ScenePlaneRect bloomBounds = {},
        FrameSceneColor color = FrameSceneColor::RGB565, MotionTiles tiles = {}) const;
    bool Prepare_Motion(ID3D11Device& device);
    HRESULT Draw_Battle_Hud(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
        UINT clientWidth, UINT clientHeight, const BattleHudView& hud = BattleHudView::Current());

private:
    bool allowUpscale = true;
#ifndef YR_MODERN_BUILD
    friend struct FrameCheck;
#endif
    mutable GroundDetail ground;
    mutable Smaa smaa;
    struct HudTexture {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        UINT width{}, height{};
        std::uint64_t revision{};
        HRESULT Update(ID3D11Device& device, ID3D11DeviceContext& context, const BattleHud::Layer& layer);
    };
    HudTexture hudTextures[BattleHud::Capacity];
    struct TooltipBlur {
        Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> snapshot;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> input, intermediate;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> scratch;
        UINT width{}, height{};
        void Initialize(ID3D11Device& device);
        bool Reserve(ID3D11Device& device, UINT w, UINT h);
        bool Draw(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
            ID3D11Buffer& dimensions, const D3D11_VIEWPORT& fit, SIZE logical, const BattleHud::Layer& layer);
    } tooltipBlur;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> hudShader;
    Microsoft::WRL::ComPtr<ID3D11BlendState> hudBlend;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> spritePixelShader, dryPixelShader, motionPixelShader;
    bool triedMotion{};
    Microsoft::WRL::ComPtr<ID3D11Buffer> spriteDimensions;
    Microsoft::WRL::ComPtr<ID3D11Buffer> bloomDimensions;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> bloomClamp;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> frameTexture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> frameView;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> frameClear;
    UINT frameWidth = 0;
    UINT frameHeight = 0;
    std::uintptr_t sourceAddress = 0;
    std::size_t sourcePitch = 0;
};

} // namespace YR::Display
