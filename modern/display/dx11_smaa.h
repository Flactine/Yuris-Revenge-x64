// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <d3d11.h>
#include <wrl/client.h>

namespace YR::Display {
struct Smaa {
    struct Image {
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> input;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
        bool Create(ID3D11Device& device, UINT w, UINT h, DXGI_FORMAT format);
    } scene, edges, weights;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> detect, search, blend;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> linear, point;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> area;
    Microsoft::WRL::ComPtr<ID3D11Buffer> dimensions;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> mark, test;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> stencil;
#ifdef YR_SMAA_CHECK
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> distances;
    ID3D11Query *afterDetect{}, *afterSearch{};
#endif
    void PrepareStencil(ID3D11Device& device);
    UINT width{}, height{};
    bool attempted{}, ready{};
    bool Initialize(ID3D11Device& device);
    bool Prepare(ID3D11DeviceContext& context, UINT w, UINT h);
    void Apply(ID3D11DeviceContext& context, ID3D11RenderTargetView& output, const RECT& world, bool fullViewport);
};
}
