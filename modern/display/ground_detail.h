// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <new>
#include <d3d11.h>
#include <wrl/client.h>

namespace YR::Display {
// One immutable, seamless world-space tile per device. RG stores signed
// derivatives, B the obscured sky fraction and A an independent cloud field.
struct GroundDetail {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> field;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> wrap;
    bool attempted{};
    static constexpr int Size = 512;
    static constexpr int Index(int x,int y) { return (y & (Size-1))*Size + (x & (Size-1)); }

    static float Noise(int x, int y, int step, unsigned seed) noexcept {
        const auto hash = [&](int i,int j) {
            unsigned h = unsigned(Index(i,j))*0x9e3779b1u + seed;
            h = (h ^ (h >> 16))*0x7feb352du;
            h = (h ^ (h >> 15))*0x846ca68bu;
            return float((h ^ (h >> 16)) & 65535u)/65535.f;
        };
        const auto smooth = [](float t) { return t*t*(3.f-2.f*t); };
        const int i=x&-step, j=y&-step;
        const float u=smooth(float(x-i)/step), v=smooth(float(y-j)/step);
        const auto row = [&](int py) { return hash(i,py)*(1-u) + hash(i+step,py)*u; };
        return row(j)*(1-v)+row(j+step)*v;
    }

    bool Prepare(ID3D11Device& device) {
        if (attempted) return field.Get()!=nullptr;
        attempted=true;
        std::unique_ptr<float[]> h(new(std::nothrow) float[Size*Size]);
        std::unique_ptr<unsigned[]> pixels(new(std::nothrow) unsigned[Size*Size]);
        if (!h || !pixels) return false;
        for (int y=0;y<Size;++y) for (int x=0;x<Size;++x) {
            // Rotate the octaves independently so their zero slopes don't
            // line up on a square grid. Integer transforms preserve wrapping.
            h[Index(x,y)] = 15*Noise(2*x-y,x+2*y,128,107) + 6*Noise(x+y,y-x,64,271) +
                2.5f*Noise(3*x+y,3*y-x,64,331) + 0.8f*Noise(x,y,8,41) +
                0.24f*Noise(2*x+y,2*y-x,8,179);
        }
        const auto byte=[](float a){ return unsigned(std::clamp(a,0.f,1.f)*255.f+0.5f); };
        for (int y=0;y<Size;++y) for (int x=0;x<Size;++x) {
            const float center=h[Index(x,y)];
            const float dx=(h[Index(x+1,y)]-h[Index(x-1,y)])*0.5f;
            const float dy=(h[Index(x,y+1)]-h[Index(x,y-1)])*0.5f;
            // Horizon above the local tangent. A flat incline has no occlusion.
            const auto horizon=[&](int u,int v) {
                float slope=0;
                const float tangent=dx*u+dy*v;
                for (const int r : {3,9,24}) {
                    const float rise=h[Index(x+u*r,y+v*r)]-center;
                    slope=(std::max)(slope,rise/r-tangent);
                }
                return slope/std::sqrt(float(u*u+v*v)+slope*slope);
            };
            const float ao=horizon(1,0)+horizon(0,1)+horizon(-1,0)+horizon(0,-1)
                +horizon(1,1)+horizon(1,-1)+horizon(-1,1)+horizon(-1,-1);
            const float clouds=0.58f*Noise(x,y,64,719)+0.29f*Noise(x,y,32,817)+0.13f*Noise(x,y,16,181);
            pixels[Index(x,y)]=byte(0.5f+dx*0.55f) | byte(0.5f+dy*0.55f)<<8 |
                byte(ao*0.125f)<<16 | byte(clouds)<<24;
        }
        D3D11_SAMPLER_DESC sampler{};
        sampler.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;
        if (FAILED(device.CreateSamplerState(&sampler,&wrap))) return false;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=desc.Height=Size;
        desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.Usage=D3D11_USAGE_IMMUTABLE;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data{pixels.get(),Size*4,0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        return SUCCEEDED(device.CreateTexture2D(&desc,&data,&texture)) &&
            SUCCEEDED(device.CreateShaderResourceView(texture.Get(),nullptr,&field));
    }
};
} // namespace YR::Display
