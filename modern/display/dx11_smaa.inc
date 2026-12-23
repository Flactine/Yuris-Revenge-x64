// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by dx11_frame_renderer.cpp. SMAA 1x reference code and LUTs
// from iryoku/smaa 71c806a838bd, distributed under smaa/LICENSE.txt.
// Samplers have explicit DX11 registers. Embedded to avoid runtime loose files.
#include "smaa/AreaTex.h"
#ifdef YR_SMAA_CHECK
#include "smaa/SearchTex.h"
#endif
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
    static_assert(sizeof(areaTexBytes)==AREATEX_SIZE);
#ifdef YR_SMAA_CHECK
    static_assert(sizeof(searchTexBytes)==SEARCHTEX_SIZE);
    if (!lookup(searchTexBytes,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,SEARCHTEX_PITCH,DXGI_FORMAT_R8_UNORM,&distances))
        return false;
#endif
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
        && compile("Detect",&detect) && compile("Search",&search) && compile("Blend",&blend);
}

void Smaa::PrepareStencil(ID3D11Device& device)
{
    D3D11_DEPTH_STENCIL_DESC desc{};
    desc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    desc.StencilEnable = TRUE;
    desc.StencilReadMask = desc.StencilWriteMask = 1;
    desc.FrontFace = desc.BackFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP,
        D3D11_STENCIL_OP_REPLACE, D3D11_COMPARISON_ALWAYS};
    if (!mark && FAILED(device.CreateDepthStencilState(&desc,&mark))) return;
    desc.FrontFace = desc.BackFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP,
        D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_EQUAL};
    if (!test && FAILED(device.CreateDepthStencilState(&desc,&test))) return;
    D3D11_TEXTURE2D_DESC texture{};
    texture.Width = width;
    texture.Height = height;
    texture.MipLevels = texture.ArraySize = texture.SampleDesc.Count = 1;
    texture.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    texture.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> buffer;
    if (SUCCEEDED(device.CreateTexture2D(&texture,nullptr,&buffer)))
        device.CreateDepthStencilView(buffer.Get(),nullptr,&stencil);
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
    stencil.Reset();
    scene={}; edges={}; weights={};
    if (scene.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8B8A8_UNORM)
        && edges.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8_UNORM)
        && weights.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8B8A8_UNORM)) {
        PrepareStencil(*device.Get()); // Optional. The original full search needs no DSV.
        return true;
    }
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
    // Detect discards non-edges. Mark surviving fragments so hardware can
    // skip Search for the rest. Unwritten weights must be zero in all channels.
    if (!fullViewport) context.ClearRenderTargetView(&output,black);
    if (!fullViewport || stencil) {
        const float zero[4]{};
        context.ClearRenderTargetView(weights.target.Get(),zero);
    }
    context.ClearRenderTargetView(edges.target.Get(),black);
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> saved;
    UINT ref{};
    if (stencil) {
        context.OMGetDepthStencilState(&saved,&ref);
        context.ClearDepthStencilView(stencil.Get(),D3D11_CLEAR_STENCIL,1,0);
        context.OMSetDepthStencilState(mark.Get(),1);
    }
    context.OMSetRenderTargets(1,edges.target.GetAddressOf(),stencil.Get());
    context.PSSetShaderResources(0,1,scene.input.GetAddressOf());
    context.PSSetShader(detect.Get(),nullptr,0);
    context.Draw(3,0);
#ifdef YR_SMAA_CHECK
    if (afterDetect) context.End(afterDetect);
#endif
    context.OMSetRenderTargets(1,weights.target.GetAddressOf(),stencil.Get());
    if (stencil) context.OMSetDepthStencilState(test.Get(),1);
    ID3D11ShaderResourceView* inputs[]{edges.input.Get(),area.Get()};
    context.PSSetShaderResources(1,2,inputs);
#ifdef YR_SMAA_CHECK
    context.PSSetShaderResources(3,1,distances.GetAddressOf());
#endif
    context.PSSetShader(search.Get(),nullptr,0);
    context.Draw(3,0);
#ifdef YR_SMAA_CHECK
    if (afterSearch) context.End(afterSearch);
#endif
    if (stencil) context.OMSetDepthStencilState(saved.Get(),ref);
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
