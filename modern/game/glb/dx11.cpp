// SPDX-License-Identifier: GPL-3.0-or-later
#include "render.h"
#include <d3d11_1.h>
#include <wrl/client.h>
#include <cstring>
#include <memory>
#include "mesh_vs.h"
#include "mesh_ps.h"
#include "mesh_Resolve.h"
#include "mesh_Shadow.h"
#include "mesh_ground_vs.h"
#include "mesh_ground_ps.h"
#include <algorithm>
#include <optional>

namespace YR::Glb {
namespace {
using Microsoft::WRL::ComPtr;
struct Input { Vertex v; unsigned material; };
static_assert(sizeof(Input)==36 && sizeof(Sample)==16 && offsetof(Sample,color)==4);
struct Uniforms { Matrix view; float x,y,invW,invH; };
struct Geometry {
    ComPtr<ID3D11Buffer> vb, ib;
    ComPtr<ID3D11ShaderResourceView> materials;
    UINT count{};

    bool Upload(ID3D11Device* dev, const Part& part)
    {
        if (!part.triangles || part.batches.empty()) return false;
        std::vector<Input> vertices;
        std::vector<UINT> indices;
        std::vector<UINT> data;
        size_t size=0;
        for (auto& b:part.batches) size+=b.vertices.size();
        vertices.reserve(size);
        indices.reserve(3ull*part.triangles);
        for (auto& b:part.batches) {
            const auto base=UINT(vertices.size()), material=UINT(data.size());
            const UINT tag=material|(b.normal.width ? 0x80000000u : 0);
            for (auto& v:b.vertices) vertices.push_back({v,tag});
            for (auto i:b.indices) indices.push_back(base+i);
            data.resize(material+(b.emission ? 20 : b.normal.width ? 15 : 10));
            data[material+9]=b.rgb;
            data[material]=b.tint|(UINT(b.surface)<<8)|(b.emission ? 0x10000u : 0u);
            auto append=[&](const Texels& tex,UINT offset) {
                if (!tex.width) return;
                data[offset]=UINT(data.size());
                data[offset+1]=tex.width;
                data[offset+2]=tex.height;
                data[offset+3]=tex.wrap;
                if (tex.pixels.empty()) data.insert(data.end(),tex.rgb.begin(),tex.rgb.end());
                else if (tex.rgb.empty()) data.insert(data.end(),tex.pixels.begin(),tex.pixels.end());
                else for (size_t i=0;i<tex.rgb.size();++i)
                    data.push_back((tex.rgb[i]<<8)|tex.pixels[i]);
            };
            append(b.diffuse,material+1);
            append(b.metalRough,material+5);
            if (b.emission) {
                data[material+15]=b.emission;
                append(b.emissive,material+16);
            }
            if (b.normal.width) {
                if (b.tangents.size()!=b.vertices.size()) return false;
                append(b.normal,material+10);
                // Unsigned bias converts SV_VertexID into this batch's tangent address.
                data[material+14]=UINT(data.size())-base;
                data.insert(data.end(),b.tangents.begin(),b.tangents.end());
            }
        }
        auto buffer=[&](auto& data, UINT bind, ID3D11Buffer** out) {
            D3D11_BUFFER_DESC d{UINT(data.size()*sizeof(data[0])),D3D11_USAGE_IMMUTABLE,bind};
            D3D11_SUBRESOURCE_DATA src{data.data()};
            return SUCCEEDED(dev->CreateBuffer(&d,&src,out));
        };
        ComPtr<ID3D11Buffer> info;
        D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
        desc.Format=DXGI_FORMAT_R32_UINT;
        desc.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        desc.Buffer.NumElements=UINT(data.size());
        if (!buffer(vertices,D3D11_BIND_VERTEX_BUFFER,vb.GetAddressOf()) ||
            !buffer(indices,D3D11_BIND_INDEX_BUFFER,ib.GetAddressOf()) ||
            !buffer(data,D3D11_BIND_SHADER_RESOURCE,info.GetAddressOf()) ||
            FAILED(dev->CreateShaderResourceView(info.Get(),&desc,&materials))) return false;
        count=UINT(indices.size());
        return true;
    }
};

// The immediate context is shared with the scene renderer. Leave the caller's
// bindings (including targets, viewports, shaders and predication) untouched.
struct ScopedState {
    ID3D11DeviceContext1* ctx;
    ComPtr<ID3DDeviceContextState> previous;
    ScopedState(ID3D11DeviceContext1* c, ID3DDeviceContextState* state):ctx(c)
    {
        ctx->SwapDeviceContextState(state,&previous);
    }
    ~ScopedState()
    {
        ctx->ClearState();
        ctx->SwapDeviceContextState(previous.Get(),nullptr);
    }
};
struct Pipeline {
    ID3D11Device* device{};
    ComPtr<ID3D11DeviceContext1> ctx;
    ComPtr<ID3DDeviceContextState> isolated;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> test;
    ComPtr<ID3D11Buffer> uniform;
    ComPtr<ID3D11Texture2D> target, staging;
    ComPtr<ID3D11RenderTargetView> color;
    ComPtr<ID3D11DepthStencilView> depth;
    std::unordered_map<const Part*,Geometry> meshes;
    bool ready{};

#include "resolve.inc"

    bool Init(DeviceView gpu)
    {
        device=gpu.device;
        ComPtr<ID3D11Device1> dev;
        if (FAILED(device->QueryInterface(IID_PPV_ARGS(&dev))) ||
            FAILED(gpu.context->QueryInterface(IID_PPV_ARGS(&ctx)))) return false;
        const auto level=dev->GetFeatureLevel();
        const UINT flags=(dev->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED)
            ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0;
        if (FAILED(dev->CreateDeviceContextState(flags,&level,1,D3D11_SDK_VERSION,
                    __uuidof(ID3D11Device),nullptr,&isolated))) return false;
        D3D11_INPUT_ELEMENT_DESC attrs[]{
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"MATERIAL",0,DXGI_FORMAT_R32_UINT,0,32,D3D11_INPUT_PER_VERTEX_DATA,0}};
        D3D11_RASTERIZER_DESC r{};
        r.FillMode=D3D11_FILL_SOLID;
        r.CullMode=D3D11_CULL_NONE;
        r.DepthClipEnable=TRUE;
        D3D11_DEPTH_STENCIL_DESC z{};
        z.DepthEnable=TRUE;
        z.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;
        z.DepthFunc=D3D11_COMPARISON_GREATER;
        D3D11_BUFFER_DESC b{sizeof(Uniforms),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
        if (FAILED(dev->CreateVertexShader(mesh_vs,sizeof(mesh_vs),nullptr,&vs)) ||
            FAILED(dev->CreatePixelShader(mesh_ps,sizeof(mesh_ps),nullptr,&ps)) ||
            FAILED(dev->CreateInputLayout(attrs,4,mesh_vs,sizeof(mesh_vs),&layout)) ||
            FAILED(dev->CreateBuffer(&b,nullptr,&uniform)) ||
            FAILED(dev->CreateRasterizerState(&r,&raster)) ||
            FAILED(dev->CreateDepthStencilState(&z,&test))) return false;
        D3D11_TEXTURE2D_DESC t{512,512,1,1,DXGI_FORMAT_R32G32B32A32_UINT,{1,0},
                               D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
        if (FAILED(dev->CreateTexture2D(&t,nullptr,&target)) ||
            FAILED(dev->CreateRenderTargetView(target.Get(),nullptr,&color))) return false;
        t.Usage=D3D11_USAGE_STAGING;
        t.BindFlags=0;
        t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if (FAILED(dev->CreateTexture2D(&t,nullptr,&staging))) return false;
        ComPtr<ID3D11Texture2D> ds;
        t.Format=DXGI_FORMAT_D32_FLOAT;
        t.Usage=D3D11_USAGE_DEFAULT;
        t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        t.CPUAccessFlags=0;
        computeReady=InitResolve();
        return SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&ds)) &&
               SUCCEEDED(dev->CreateDepthStencilView(ds.Get(),nullptr,&depth));
    }

    bool Draw(const Part& part, const Matrix& m, Layer& image, Atlas* atlas=nullptr, UINT slice=0)
    {
        auto [it,inserted]=meshes.try_emplace(&part);
        auto& mesh=it->second;
        if (inserted && !mesh.Upload(device,part)) return false;
        if (!mesh.count) return false;
        std::optional<ScopedState> scope;
        if (!atlas) scope.emplace(ctx.Get(),isolated.Get());
        const UINT width=image.w*2, height=image.h*2, stride=sizeof(Input), offset=0;
        Uniforms data{m,float(image.x),float(image.y),1.f/image.w,1.f/image.h};
        ctx->UpdateSubresource(uniform.Get(),0,nullptr,&data,0,0);
        ctx->IASetInputLayout(layout.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetVertexBuffers(0,1,mesh.vb.GetAddressOf(),&stride,&offset);
        ctx->IASetIndexBuffer(mesh.ib.Get(),DXGI_FORMAT_R32_UINT,0);
        ctx->VSSetShader(vs.Get(),nullptr,0);
        ctx->VSSetShaderResources(0,1,mesh.materials.GetAddressOf());
        ctx->VSSetConstantBuffers(0,1,uniform.GetAddressOf());
        ctx->PSSetShader(ps.Get(),nullptr,0);
        ctx->PSSetShaderResources(0,1,mesh.materials.GetAddressOf());
        D3D11_VIEWPORT vp{0,0,float(width),float(height),0,1};
        ctx->RSSetViewports(1,&vp);
        ctx->RSSetState(raster.Get());
        const float empty[4]{};
        ctx->ClearRenderTargetView(color.Get(),empty);
        ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,0,0);
        ctx->OMSetDepthStencilState(test.Get(),0);
        ctx->OMSetRenderTargets(1,color.GetAddressOf(),depth.Get());
        ctx->DrawIndexed(mesh.count,0,0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        D3D11_BOX box{0,0,0,width,height,1};
        if (atlas) {
            // Copy the clear margin too, so loads outside tighter poses read zero.
            box.right=atlas->width;
            box.bottom=atlas->height;
            ctx->CopySubresourceRegion(atlas->texture.Get(),slice,0,0,0,target.Get(),0,&box);
            ++residentDraws;
            return true;
        }
        ctx->CopySubresourceRegion(staging.Get(),0,0,0,0,target.Get(),0,&box);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))) return false;
        for (UINT y=0; y<height; ++y) {
            auto* row=image.samples.data()+width*y;
            std::memcpy(row,static_cast<const char*>(mapped.pData)+mapped.RowPitch*y,width*sizeof(Sample));
            for (UINT x=0;x<width;++x) if (!row[x].color) row[x].depth=Sample{}.depth;
        }
        ctx->Unmap(staging.Get(),0);
        return true;
    }
};

Pipeline* activePipeline{};
struct Owner {
    std::unique_ptr<Pipeline> pipeline;
    ~Owner() { activePipeline=nullptr; }
};
}

static bool Activate(DeviceView gpu)
{
    if (!gpu.device || !gpu.context) return false;
    static Owner owner;
    if (!activePipeline || activePipeline->device!=gpu.device) {
        owner.pipeline=std::make_unique<Pipeline>();
        activePipeline=owner.pipeline.get();
        activePipeline->ready=activePipeline->Init(gpu);
    }
    return activePipeline->ready;
}

bool RasterDX(DeviceView gpu, const Part& part, const Matrix& m, Layer& image)
{
    return Activate(gpu) && activePipeline->Draw(part,m,image);
}

Picture* ComposeDX(DeviceView gpu, const ModelArt& art, const std::array<Matrix,3>& matrices,
                   int minutes, float dx, float dy, ResolveStats* stats, PartIds selected)
{
    return Activate(gpu) ? activePipeline->Compose(art,matrices,minutes,dx,dy,stats,selected) : nullptr;
}

ModelArt::~ModelArt()
{
    if (activePipeline) {
        activePipeline->models.erase(this);
        for (auto& part:model.parts) activePipeline->meshes.erase(&part);
        for (auto& part:model.extra) activePipeline->meshes.erase(&part);
    }
}

void DropDevice(ID3D11Device* device) noexcept
{
    if (activePipeline && activePipeline->device==device) *activePipeline=Pipeline{};
}
}
