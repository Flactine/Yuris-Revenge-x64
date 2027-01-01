// SPDX-License-Identifier: GPL-3.0-or-later
// Only this fixture reads the generated dispatch dimensions and origins.
bool CheckWorldRegions(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
    using Microsoft::WRL::ComPtr;
    constexpr unsigned w=1920, h=1080, cols=w/32;
    constexpr unsigned left=24, up=232, right=24, down=56;
    constexpr auto count=(w/16)*(h/8);
    Dx11WorldRegions work;
    CHECK(!work.Ensure(device,65535,65535,1));
    CHECK(work.Ensure(device,w,h,YR_RenderMargins(left,up,right,down)));
    Dx11WorldRegions::Plane ink;
    CHECK(ink.Create(device,w*h,false));
    Programs::Code code;
    ComPtr<ID3D11ComputeShader> gather,clear;
    CHECK(SUCCEEDED(code.Load(Programs::GatherWorldCS)) &&
        SUCCEEDED(device.CreateComputeShader(code.data(),code.size(),nullptr,&gather)));
    CHECK(SUCCEEDED(code.Load(Programs::ClearWorldCS)) &&
        SUCCEEDED(device.CreateComputeShader(code.data(),code.size(),nullptr,&clear)));
    YR_RenderFrameV1 frame{sizeof(YR_RenderFrameV1),1,119,{},w,h,7,3,w-9,h-3};
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(frame);
    desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA input{&frame};
    ComPtr<ID3D11Buffer> constants, sizes, origins;
    CHECK(SUCCEEDED(device.CreateBuffer(&desc,&input,&constants)));
    desc={};
    desc.Usage=D3D11_USAGE_STAGING;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.ByteWidth=12;
    CHECK(SUCCEEDED(device.CreateBuffer(&desc,nullptr,&sizes)));
    desc.ByteWidth=count*4;
    CHECK(SUCCEEDED(device.CreateBuffer(&desc,nullptr,&origins)));
    ComPtr<ID3D11Resource> mask, pages;
    work.changes.view->GetResource(&mask);
    work.pages.view->GetResource(&pages);
    std::array<unsigned,2*cols> bits{};
    const auto check = [&](unsigned x,unsigned y,unsigned changed) {
        // A group on either side of row 1024 must see changes in both
        // adjacent words, including bit 31. A zero count must reset Z.
        bits.fill(changed==count ? 0xffffffffu : 0u);
        if (changed == 1) bits[(y/1024)*cols+x/32] = 1u << ((y/32)%32);
        ctx.UpdateSubresource(mask.Get(),0,nullptr,bits.data(),0,0);
        ctx.CSSetConstantBuffers(0,1,constants.GetAddressOf());
        work.Gather(ctx,gather.Get(),clear.Get(),ink.output.Get());
        ID3D11Buffer* empty{};
        ctx.CSSetConstantBuffers(0,1,&empty);
        ctx.CSSetShader(nullptr,nullptr,0);
        ctx.CopyResource(sizes.Get(),work.arguments.Get());
        ctx.CopyResource(origins.Get(),pages.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        CHECK(SUCCEEDED(ctx.Map(sizes.Get(),0,D3D11_MAP_READ,0,&data)));
        unsigned args[3]{};
        std::memcpy(args,data.pData,sizeof(args));
        ctx.Unmap(sizes.Get(),0);
        CHECK(args[0]==2 && args[1]==1 && args[2]<=count);
        CHECK(SUCCEEDED(ctx.Map(origins.Get(),0,D3D11_MAP_READ,0,&data)));
        std::array<unsigned char,count> selected{};
        bool valid=true;
        for (unsigned i=0;i<args[2];++i) {
            const unsigned xy=static_cast<const unsigned*>(data.pData)[i];
            const unsigned ax=xy&65535u, ay=xy>>16u;
            if (ax>=w || ay>=h || ax%16 || ay%8 || selected[(ay/8)*(w/16)+ax/16]++) valid=false;
        }
        ctx.Unmap(origins.Get(),0);
        CHECK(valid);
        const unsigned x0=x&~31u, y0=y&~31u;
        for (unsigned i=0;i<count;++i) {
            const unsigned ax=(i%(w/16))*16, ay=(i/(w/16))*8;
            const bool needed=changed==count || (changed==1 && ax+15+right>=x0 &&
                ax<=x0+31+left && ay+7+down>=y0 && ay<=y0+31+up);
            CHECK(selected[i]==unsigned(needed));
        }
        std::printf("PASS regional GPU 1920x1080: changed=%u at (%u,%u), %u/%u unique pages.\n",
            changed,x,y,args[2],count);
        return true;
    };
    CHECK(check(960,512,1) && check(32,1023,1) && check(1888,1024,1) &&
        check(0,0,count) && check(0,0,0));
    return true;
}
