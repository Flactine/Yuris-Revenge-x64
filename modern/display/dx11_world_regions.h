// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <utility>

namespace YR::Display {

// Private to one raster. Never map the list or synchronize on its length.
// One bit per 32x32 input block, one uint per possible 16x8 output page.
struct Dx11WorldRegions {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Plane {
        Ptr<ID3D11ShaderResourceView> view;
        Ptr<ID3D11UnorderedAccessView> output;

        bool Create(ID3D11Device& device, UINT count, bool append)
        {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = count * sizeof(UINT);
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            desc.StructureByteStride = sizeof(UINT);
            Ptr<ID3D11Buffer> memory;
            D3D11_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
            uav.Buffer.NumElements = count;
            uav.Buffer.Flags = append ? D3D11_BUFFER_UAV_FLAG_APPEND : 0;
            return SUCCEEDED(device.CreateBuffer(&desc, nullptr, &memory)) &&
                SUCCEEDED(device.CreateShaderResourceView(memory.Get(), nullptr, &view)) &&
                SUCCEEDED(device.CreateUnorderedAccessView(memory.Get(), &uav, &output));
        }
    } changes, pages;
    Ptr<ID3D11Buffer> reach, arguments;
    UINT width{}, height{}, margins{};

    bool Ensure(ID3D11Device& device, UINT w, UINT h, UINT distances)
    {
        if (width == w && height == h && margins == distances && arguments) return true;
        // DispatchIndirect uses the page count as Z, and packs XY to 16 bits.
        if (!w || !h || !distances || w > 65535u || h > 65535u) return false;
        const UINT pageCount = ((w+15u)/16u) * ((h+7u)/8u);
        if (pageCount > D3D11_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION) return false;
        Dx11WorldRegions next;
        if (!next.changes.Create(device, ((w+31u)/32u) * ((h+1023u)/1024u), false) ||
            !next.pages.Create(device, pageCount, true)) return false;
        const UINT bounds[]{distances,0,0,0};
        D3D11_SUBRESOURCE_DATA input{bounds};
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(bounds);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        if (FAILED(device.CreateBuffer(&desc, &input, &next.reach))) return false;
        const UINT dimensions[]{2,1,0};
        input.pSysMem = dimensions;
        desc = {};
        desc.ByteWidth = sizeof(dimensions);
        desc.MiscFlags = D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
        if (FAILED(device.CreateBuffer(&desc, &input, &next.arguments))) return false;
        next.width = w;
        next.height = h;
        next.margins = distances;
        *this = std::move(next);
        return true;
    }

    // Called with the sealed b0/b1/b2 and with all private raster views
    // unbound. Only the public page origin list will go to the provider.
    void Gather(ID3D11DeviceContext& ctx, ID3D11ComputeShader* gather, ID3D11ComputeShader* clear,
        ID3D11UnorderedAccessView* ink) const
    {
        ID3D11ShaderResourceView* empty{};
        ID3D11UnorderedAccessView* none{};
        ID3D11Buffer* unbind{};
        constexpr UINT reset = 0;
        ctx.CSSetConstantBuffers(3, 1, reach.GetAddressOf());
        ctx.CSSetShaderResources(0, 1, changes.view.GetAddressOf());
        ctx.CSSetUnorderedAccessViews(3, 1, pages.output.GetAddressOf(), &reset);
        ctx.CSSetShader(gather, nullptr, 0);
        ctx.Dispatch((width+127u)/128u, (height+63u)/64u, 1);
        ctx.CSSetUnorderedAccessViews(3, 1, &none, nullptr);
        ctx.CSSetConstantBuffers(3, 1, &unbind);
        ctx.CopyStructureCount(arguments.Get(), 2u*sizeof(UINT), pages.output.Get());
        ctx.CSSetShaderResources(0, 1, pages.view.GetAddressOf());
        ctx.CSSetUnorderedAccessViews(0, 1, &ink, nullptr);
        ctx.CSSetShader(clear, nullptr, 0);
        ctx.DispatchIndirect(arguments.Get(), 0);
        ctx.CSSetUnorderedAccessViews(0, 1, &none, nullptr);
        ctx.CSSetShaderResources(0, 1, &empty);
    }
};
} // namespace YR::Display
