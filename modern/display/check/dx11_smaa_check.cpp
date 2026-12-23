// SPDX-License-Identifier: GPL-3.0-or-later
#define YR_SMAA_CHECK
#include "../dx11_smaa.h"
#include "../display_program.h"
#include "../dx11_smaa.inc"
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "SMAA failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(int argc, char** argv)
{
    // Every possible two-channel binary pseudo-gather, both directions.
    const auto sample = [](unsigned bits) {
        return (bits&1)*21 + ((bits>>1)&1)*7 + ((bits>>2)&1)*3 + (bits>>3);
    };
    for (unsigned i=0;i<512;++i) {
        const unsigned x=sample(i&15), y=sample((i>>4)&15), side=i>>8;
        const unsigned u=(std::min)(63u,x+side*33), v=(std::min)(15u,32-y);
        const bool open=x==0 || x==1 || x==7 || x==8;
        const unsigned steps=(y>=21 && (!side || open)) + (y>=28 && (side ? x==0 : open));
        CHECK(searchTexBytes[v*SEARCHTEX_WIDTH+u]==steps*127);
    }
    const bool hardware = argc > 1 && !std::strcmp(argv[1],"hardware");
    const bool large = hardware && argc == 4 && !std::strcmp(argv[3],"4k");
    const bool bench = hardware && (argc == 3 || large);
    ComPtr<IDXGIAdapter1> adapter;
    if (hardware) {
        ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) ||
            FAILED(factory->EnumAdapters1(bench ? std::atoi(argv[2]) : 0, &adapter))) return 77;
        DXGI_ADAPTER_DESC desc{};
        CHECK(SUCCEEDED(adapter->GetDesc(&desc)));
        std::printf("GPU %ls\n",desc.Description);
    }
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    if (FAILED(D3D11CreateDevice(adapter.Get(), hardware ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_WARP,
        nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&ctx))) return hardware ? 77 : 1;
    Programs::Code vs;
    ComPtr<ID3D11VertexShader> vertex;
    CHECK(SUCCEEDED(vs.Load(Programs::FrameVS)));
    CHECK(SUCCEEDED(device->CreateVertexShader(vs.data(), vs.size(), nullptr, &vertex)));
    ctx->VSSetShader(vertex.Get(),nullptr,0);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ComPtr<ID3DBlob> code;
    ComPtr<ID3D11PixelShader> reference;
    const D3D_SHADER_MACRO flags[]{{"YR_SMAA_REFERENCE", "1"}, {nullptr, nullptr}};
    CHECK(SUCCEEDED(D3DCompile(SmaaSource,sizeof(SmaaSource)-1,"reference",flags,nullptr,"Search","ps_5_0",
        D3DCOMPILE_ENABLE_STRICTNESS,0,&code,nullptr)));
    CHECK(SUCCEEDED(device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&reference)));

    Smaa aa;
    const UINT w = large ? 3840 : bench ? 1920 : 513;
    const UINT h = large ? 2160 : bench ? 1080 : 313;
    CHECK(aa.Prepare(*ctx.Get(),w,h));
    const auto candidate = aa.search;
    const auto stencil = aa.stencil;
    const auto lookup = aa.distances;
    CHECK(stencil);
    Smaa::Image output;
    CHECK(output.Create(*device.Get(),w,h,DXGI_FORMAT_R8G8B8A8_UNORM));
    ComPtr<ID3D11Resource> source, weights, color;
    aa.scene.target->GetResource(&source);
    aa.weights.target->GetResource(&weights);
    output.target->GetResource(&color);
    D3D11_TEXTURE2D_DESC td{};
    td.Width=w; td.Height=h;
    td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;
    td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    td.Usage=D3D11_USAGE_STAGING;
    td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    CHECK(SUCCEEDED(device->CreateTexture2D(&td,nullptr,&readback)));
    const auto capture = [&](ID3D11Resource* resource) {
        ctx->CopyResource(readback.Get(),resource);
        std::vector<UINT> result;
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&m))) return result;
        result.resize(w*h);
        for (UINT y=0;y<h;++y)
            std::memcpy(result.data()+w*y,static_cast<const char*>(m.pData)+m.RowPitch*y,w*4);
        ctx->Unmap(readback.Get(),0);
        return result;
    };
    const D3D11_VIEWPORT vp{0,0,float(w),float(h),0,1};
    ctx->RSSetViewports(1,&vp);
    const RECT world{3,1,LONG(w)-40,LONG(h)-10};
    const auto draw = [&] { aa.Apply(*ctx.Get(),*output.target.Get(),world,true); };
    std::vector<UINT> pixels(w*h);
    for (unsigned pattern : {0u,1u,2u,3u}) {
        // Long runs, crossings, high-frequency detail and cleared history.
        UINT seed=17;
        for (UINT y=0;y<h;++y) for (UINT x=0;x<w;++x) {
            seed=1664525u*seed+1013904223u;
            const UINT stripes = ((x+y/3)/49 ^ (y+x/7)/41)&1;
            const UINT grain = (seed>>24)&63;
            UINT c = pattern==0 ? stripes*255 : pattern==1 ? seed>>24 :
                pattern==2 ? 0 : (x<w/5 ? 0 : grain+60+stripes*92);
            pixels[y*w+x]=0xff000000u | (0x10101u*c);
        }
        ctx->UpdateSubresource(source.Get(),0,nullptr,pixels.data(),w*4,0);
        aa.stencil = pattern==1 ? nullptr : stencil.Get();
        aa.distances=lookup;
        aa.search=reference;
        draw();
        const auto expected=capture(weights.Get()), image=capture(color.Get());
        CHECK(!image.empty() && !expected.empty());
        aa.distances.Reset();
        aa.search=candidate;
        draw();
        const auto actual=capture(weights.Get());
        CHECK(actual.size()==expected.size());
        unsigned mismatches=0;
        for (unsigned i=0;i<actual.size();++i) if (actual[i]!=expected[i]) {
            if (!mismatches) std::printf("Pattern %u at %u,%u ref %08x actual %08x\n",pattern,i%w,i/w,expected[i],actual[i]);
            ++mismatches;
        }
        if (mismatches) std::printf("%u different weights\n",mismatches);
        CHECK(!mismatches);
        CHECK(capture(color.Get())==image);
    }
    std::puts("SMAA weights and output matched");
    if (!bench || large) return 0;

    constexpr unsigned samples=32;
    ComPtr<ID3D11Query> clock;
    D3D11_QUERY_DESC query{D3D11_QUERY_TIMESTAMP_DISJOINT};
    CHECK(SUCCEEDED(device->CreateQuery(&query,&clock)));
    query.Query=D3D11_QUERY_TIMESTAMP;
    std::array<ComPtr<ID3D11Query>,3*samples+1> stamps;
    for (auto& q : stamps) CHECK(SUCCEEDED(device->CreateQuery(&query,&q)));
    const auto read=[&](ID3D11Query* q,auto& v) {
        for (unsigned i=0;i<5000;++i) {
            HRESULT hr=ctx->GetData(q,&v,sizeof v,0);
            if (hr!=S_FALSE) return hr==S_OK;
            Sleep(1);
        }
        return false;
    };
    for (bool optimized : {false,true,true,false}) {
        aa.distances=optimized ? nullptr : lookup.Get();
        aa.search=optimized ? candidate : reference;
        for (unsigned i=0;i<12;++i) draw();
        ctx->Begin(clock.Get());
        ctx->End(stamps[0].Get());
        for (unsigned i=0;i<samples;++i) {
            aa.afterDetect=stamps[3*i+1].Get();
            aa.afterSearch=stamps[3*i+2].Get();
            draw();
            ctx->End(stamps[3*i+3].Get());
        }
        aa.afterDetect=aa.afterSearch=nullptr;
        ctx->End(clock.Get());
        ctx->Flush();
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq{};
        CHECK(read(clock.Get(),freq) && !freq.Disjoint && freq.Frequency);
        double ms[3]{};
        UINT64 last=0;
        for (unsigned i=0;i<stamps.size();++i) {
            UINT64 now=0;
            CHECK(read(stamps[i].Get(),now) && now>=last);
            if (i) ms[(i-1)%3]+=1000.0*(now-last)/freq.Frequency/samples;
            last=now;
        }
        std::printf("%s detect %.3f search %.3f blend %.3f total %.3f ms\n",
            optimized ? "new" : "ref", ms[0],ms[1],ms[2],ms[0]+ms[1]+ms[2]);
    }
}
