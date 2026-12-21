// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by dx11_frame_renderer.cpp. SMAA 1x reference code and LUTs
// from iryoku/smaa 71c806a838bd, distributed under smaa/LICENSE.txt.
// Samplers have explicit DX11 registers. Embedded to avoid runtime loose files.
#include "smaa/AreaTex.h"
#include "smaa/SearchTex.h"
#include "smaa_shader.h"
namespace YR::Display {
bool Smaa::Image::Create(ID3D11Device& device, UINT w, UINT h, DXGI_FORMAT format)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=w; desc.Height=h;
    desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
    desc.Format=format;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> buffer;
    return SUCCEEDED(device.CreateTexture2D(&desc,nullptr,&buffer))
        && SUCCEEDED(device.CreateRenderTargetView(buffer.Get(),nullptr,&target))
        && SUCCEEDED(device.CreateShaderResourceView(buffer.Get(),nullptr,&input));
}

bool Smaa::Initialize(ID3D11Device& device)
{
    const auto compile=[&](const char* name,ID3D11PixelShader** shader) {
#ifdef YR_PRECOMPILED_RASTER
        const auto data=RasterBytecode(name);
        return !data.empty() && SUCCEEDED(device.CreatePixelShader(data.data(),data.size(),nullptr,shader));
#else
        Microsoft::WRL::ComPtr<ID3DBlob> blob;
        return CompileSmaaProgram(name,&blob) &&
            SUCCEEDED(device.CreatePixelShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,shader));
#endif
    };
    const auto lookup=[&](const unsigned char* bytes,UINT w,UINT h,UINT pitch,DXGI_FORMAT format,
                           ID3D11ShaderResourceView** view) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=w; desc.Height=h;
        desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=format;
        desc.Usage=D3D11_USAGE_IMMUTABLE;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        const D3D11_SUBRESOURCE_DATA initial{bytes,pitch,0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        return SUCCEEDED(device.CreateTexture2D(&desc,&initial,&texture))
            && SUCCEEDED(device.CreateShaderResourceView(texture.Get(),nullptr,view));
    };
    static_assert(sizeof(areaTexBytes)==AREATEX_SIZE && sizeof(searchTexBytes)==SEARCHTEX_SIZE);
    D3D11_SAMPLER_DESC sampler{};
    sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;
    sampler.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    if (FAILED(device.CreateSamplerState(&sampler,&linear))) return false;
    sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;
    D3D11_BUFFER_DESC params{};
    params.ByteWidth=32;
    params.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    return SUCCEEDED(device.CreateSamplerState(&sampler,&point))
        && SUCCEEDED(device.CreateBuffer(&params,nullptr,&dimensions))
        && lookup(areaTexBytes,AREATEX_WIDTH,AREATEX_HEIGHT,AREATEX_PITCH,DXGI_FORMAT_R8G8_UNORM,&area)
        && lookup(searchTexBytes,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,SEARCHTEX_PITCH,DXGI_FORMAT_R8_UNORM,&distances)
        && compile("Detect",&detect) && compile("Search",&search) && compile("Blend",&blend);
}

bool Smaa::Prepare(ID3D11DeviceContext& context, UINT w, UINT h)
{
    if (width==w && height==h) return scene.target.Get()!=nullptr;
    if (attempted && !ready) return false;
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    context.GetDevice(&device);
    if (!attempted) {
        attempted=true;
        ready=Initialize(*device.Get());
        if (!ready) return false;
    }
    width=w;
    height=h;
    scene={}; edges={}; weights={};
    if (scene.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8B8A8_UNORM)
        && edges.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8_UNORM)
        && weights.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8B8A8_UNORM)) return true;
    scene={}; edges={}; weights={};
    return false;
}

void Smaa::Apply(ID3D11DeviceContext& context, ID3D11RenderTargetView& output, const RECT& world, bool fullViewport)
{
    // Reuse the scene's full-screen triangle and fitted viewport. Letterboxing
    // stays black. The HUD, menus and cursor are composed separately.
    const float params[]{1.f/width,1.f/height,float(width),float(height),
        float(world.left),float(world.top),float(world.right),float(world.bottom)};
    context.UpdateSubresource(dimensions.Get(),0,nullptr,params,0,0);
    context.PSSetConstantBuffers(0,1,dimensions.GetAddressOf());
    ID3D11SamplerState* samplers[]{linear.Get(),point.Get()};
    context.PSSetSamplers(0,2,samplers);
    const float black[]{0,0,0,1};
    // Search writes zero for non-edges and Blend returns a color everywhere.
    // Only Detect discards. Preserve black bars outside the fitted viewport.
    if (!fullViewport) {
        context.ClearRenderTargetView(&output,black);
        context.ClearRenderTargetView(weights.target.Get(),black);
    }
    context.ClearRenderTargetView(edges.target.Get(),black);
    context.OMSetRenderTargets(1,edges.target.GetAddressOf(),nullptr);
    context.PSSetShaderResources(0,1,scene.input.GetAddressOf());
    context.PSSetShader(detect.Get(),nullptr,0);
    context.Draw(3,0);
    context.OMSetRenderTargets(1,weights.target.GetAddressOf(),nullptr);
    ID3D11ShaderResourceView* inputs[]{edges.input.Get(),area.Get(),distances.Get()};
    context.PSSetShaderResources(1,3,inputs);
    context.PSSetShader(search.Get(),nullptr,0);
    context.Draw(3,0);
    auto* target=&output;
    context.OMSetRenderTargets(1,&target,nullptr);
    context.PSSetShaderResources(4,1,weights.input.GetAddressOf());
    context.PSSetShader(blend.Get(),nullptr,0);
    context.Draw(3,0);
    ID3D11ShaderResourceView* empty[5]{};
    ID3D11SamplerState* none[2]{};
    context.PSSetShaderResources(0,5,empty);
    context.PSSetSamplers(0,2,none);
}
} // namespace YR::Display
