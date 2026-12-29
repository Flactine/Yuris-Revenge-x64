// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside Pipeline. This table belongs exclusively to the current
// device. Neither a world object nor an art type owns a reference to it.
struct MeshPose {
    const Part* part;
    Matrix matrix;
    bool operator==(const MeshPose&) const = default;
};
struct Slot {
    MeshPose pose;
    Layer bounds;
    UINT slice;
};
struct HashPose {
    size_t operator()(const MeshPose& key) const { return PoseHash(key.matrix)^std::hash<const Part*>{}(key.part); }
};
struct Atlas {
    UINT width{}, height{}, capacity{};
    size_t serial{};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> samples;
    std::list<Slot> recent;
    std::unordered_map<MeshPose,std::list<Slot>::iterator,HashPose> index;

    bool Ensure(ID3D11Device* dev, const Layer& layer)
    {
        if (2*layer.w<=int(width) && 2*layer.h<=int(height)) return true;
        const UINT w=std::max(width,UINT((2*layer.w+31)&~31));
        const UINT h=std::max(height,UINT((2*layer.h+31)&~31));
        const UINT n=std::min(64u,UINT(4194304u/(w*h*sizeof(Sample))));
        D3D11_TEXTURE2D_DESC desc{w,h,1,n,DXGI_FORMAT_R32G32B32A32_UINT,
                                  {1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
        ComPtr<ID3D11Texture2D> next;
        ComPtr<ID3D11ShaderResourceView> srv;
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format=desc.Format;
        view.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        view.Texture2DArray.ArraySize=n;
        view.Texture2DArray.MipLevels=1;
        if (FAILED(dev->CreateTexture2D(&desc,nullptr,&next)) ||
            FAILED(dev->CreateShaderResourceView(next.Get(),&view,&srv))) return false;
        texture=std::move(next);
        samples=std::move(srv);
        width=w; height=h; capacity=n;
        // Keep serial monotonic so old composite keys cannot alias a new pose.
        index.clear();
        recent.clear();
        return true;
    }
};
struct HashLayers {
    size_t operator()(const std::array<size_t,3>& ids) const {
        size_t hash=0;
        for (auto id:ids) hash=(hash^id)*1099511628211ull;
        return hash;
    }
};
struct Residency {
    std::array<Atlas,3> poses;
    ComPtr<ID3D11ShaderResourceView> ramps;
    bool BindPalette(ID3D11Device* dev,const Part& part)
    {
        if (ramps) return true;
        if (!part.ramps) return false;
        D3D11_TEXTURE2D_DESC t{32,256,1,1,DXGI_FORMAT_R8_UINT,
                               {1,0},D3D11_USAGE_IMMUTABLE,D3D11_BIND_SHADER_RESOURCE};
        D3D11_SUBRESOURCE_DATA src{part.ramps->data(),32};
        ComPtr<ID3D11Texture2D> tex;
        return SUCCEEDED(dev->CreateTexture2D(&t,&src,&tex)) &&
               SUCCEEDED(dev->CreateShaderResourceView(tex.Get(),nullptr,&ramps));
    }
    // Direct-mapped collisions would force a synchronous GPU read every frame.
    std::list<Picture> pictures;
    std::unordered_map<std::array<size_t,3>,std::list<Picture>::iterator,HashLayers> index;

    Picture& Lookup(const std::array<size_t,3>& ids)
    {
        auto found=index.find(ids);
        if (found!=index.end()) {
            pictures.splice(pictures.begin(),pictures,found->second);
        } else {
            if (pictures.size()==32) {
                index.erase(pictures.back().generation);
                pictures.splice(pictures.begin(),pictures,std::prev(pictures.end()));
            } else pictures.emplace_front();
            pictures.front().generation=ids;
            pictures.front().minutes=-2;
            index.emplace(ids,pictures.begin());
        }
        return pictures.front();
    }
};
std::unordered_map<const ModelArt*,Residency> models;
ComPtr<ID3D11ComputeShader> resolve, shadow;
ComPtr<ID3D11Buffer> bounds, output, readback, mask;
ComPtr<ID3D11UnorderedAccessView> words, coverage;
size_t residentDraws{};
bool computeReady{};
struct Bounds {
    int origin[3][2], image[2];
    UINT width, height, shadowStart, castShadow;
    float sun[2];
    UINT turret, barrel;
    UINT slices[4];
    Lighting lighting;
};
static_assert(sizeof(Bounds)==112);

bool InitResolve()
{
    if (device->GetFeatureLevel()<D3D_FEATURE_LEVEL_11_0) return false;
    D3D11_BUFFER_DESC cb{sizeof(Bounds),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
    if (FAILED(device->CreateBuffer(&cb,nullptr,&bounds)) ||
        FAILED(device->CreateComputeShader(mesh_Resolve,sizeof(mesh_Resolve),nullptr,&resolve)) ||
        FAILED(device->CreateComputeShader(mesh_Shadow,sizeof(mesh_Shadow),nullptr,&shadow))) return false;
    auto make=[&](UINT bytes, ID3D11Buffer** buffer, ID3D11UnorderedAccessView** view) {
        D3D11_BUFFER_DESC b{bytes,D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS};
        D3D11_UNORDERED_ACCESS_VIEW_DESC desc{};
        desc.Format=DXGI_FORMAT_R32_UINT;
        desc.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
        desc.Buffer.NumElements=bytes/4;
        return SUCCEEDED(device->CreateBuffer(&b,nullptr,buffer)) &&
               SUCCEEDED(device->CreateUnorderedAccessView(*buffer,&desc,view));
    };
    constexpr UINT maxBytes=8*256*256+320*320;
    D3D11_BUFFER_DESC stage{maxBytes,D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};
    return make(maxBytes,output.GetAddressOf(),words.GetAddressOf()) &&
           make(320*320*4,mask.GetAddressOf(),coverage.GetAddressOf()) &&
           SUCCEEDED(device->CreateBuffer(&stage,nullptr,&readback));
}

Picture* Compose(const ModelArt& art, const std::array<Matrix,3>& matrices,
                 int minutes, float dx, float dy, ResolveStats* stats, PartIds selected)
{
    if (!computeReady) return nullptr;
    std::optional<ScopedState> scope;
    auto isolate=[&] {
        if (!scope) scope.emplace(ctx.Get(),isolated.Get());
    };
    auto& resident=models[&art];
    if (!resident.BindPalette(device,art.model.parts[0])) return nullptr;
    ID3D11ShaderResourceView* textures[4]{};
    textures[3]=resident.ramps.Get();
    std::array<size_t,3> ids{};
    Bounds info{};
    int l=128,t=128,r=-128,b=-128;
    const size_t before=residentDraws;
    for (int i=0;i<3;++i) {
        const Part& part=art.model.Get(selected[i]);
        if (!part.frames.empty()) {
            auto& atlas=resident.poses[i];
            const auto& m=matrices[i];
            const MeshPose pose{&part,m};
            auto it=atlas.index.find(pose);
            if (it!=atlas.index.end()) {
                atlas.recent.splice(atlas.recent.begin(),atlas.recent,it->second);
            } else {
                auto box=ProjectBounds(part,m);
                if (!box.w || !atlas.Ensure(device,box)) return nullptr;
                UINT slice=UINT(atlas.recent.size());
                if (slice==atlas.capacity) {
                    slice=atlas.recent.back().slice;
                    atlas.index.erase(atlas.recent.back().pose);
                    atlas.recent.pop_back();
                }
                isolate();
                if (!Draw(part,m,box,&atlas,slice)) return nullptr;
                box.generation=++atlas.serial;
                atlas.recent.push_front({pose,std::move(box),slice});
                atlas.index.emplace(pose,atlas.recent.begin());
            }
            const auto& p=atlas.recent.front().bounds;
            info.slices[i]=atlas.recent.front().slice;
            if (part.emitters) info.slices[3]=1;
            textures[i]=atlas.samples.Get();
            ids[i]=p.generation;
            info.origin[i][0]=2*p.x;
            info.origin[i][1]=2*p.y;
            l=std::min(l,p.x); t=std::min(t,p.y);
            r=std::max(r,p.x+p.w); b=std::max(b,p.y+p.h);
        }
    }
    if (!textures[0] || r<=l || b<=t) return nullptr;
    if (stats) stats->draws+=residentDraws-before;
    auto& entry=resident.Lookup(ids);
    if (entry.minutes==minutes && entry.dx==dx && entry.dy==dy) return &entry;
    info.lighting=Sun(dx,dy);

    info.image[0]=l;
    info.image[1]=t;
    info.width=r-l;
    info.height=b-t;
    info.turret=textures[1]!=nullptr;
    info.barrel=textures[2]!=nullptr;
    info.sun[0]=dx;
    info.sun[1]=dy+.8660254f;
    info.castShadow=minutes>=0;
    const UINT count=info.width*info.height;
    const UINT footprint=info.castShadow ? (info.width+64)*(info.height+64) : 0;
    const UINT stride=1+info.slices[3];
    info.shadowStart=count*stride;
    const UINT bytes=4*(info.shadowStart+(footprint+3)/4);
    // Invalidate before resizing so an aborted read cannot poison a cache hit.
    entry.minutes=-2;
    auto& image=entry.image;
    auto& shade=entry.shadow;
    image.pixels.resize(count);
    image.emissive=stride==2;
    image.rgb.resize(info.shadowStart);
    shade.pixels.resize(footprint);
    isolate();
    ctx->UpdateSubresource(bounds.Get(),0,nullptr,&info,0,0);
    ctx->CSSetConstantBuffers(0,1,bounds.GetAddressOf());
    ctx->CSSetShaderResources(0,4,textures);
    ID3D11UnorderedAccessView* outputs[]{words.Get(),coverage.Get()};
    const UINT zero[4]{};
    if (footprint) ctx->ClearUnorderedAccessViewUint(coverage.Get(),zero);
    ctx->CSSetUnorderedAccessViews(0,2,outputs,nullptr);
    ctx->CSSetShader(resolve.Get(),nullptr,0);
    ctx->Dispatch((count+63)/64,1,1);
    if (footprint) {
        ctx->CSSetShader(shadow.Get(),nullptr,0);
        ctx->Dispatch((footprint+255)/256,1,1);
    }
    ID3D11UnorderedAccessView* unbound[2]{};
    ctx->CSSetUnorderedAccessViews(0,2,unbound,nullptr);
    D3D11_BOX range{0,0,0,bytes,1,1};
    ctx->CopySubresourceRegion(readback.Get(),0,0,0,0,output.Get(),0,&range);
    D3D11_MAPPED_SUBRESOURCE data{};
    if (FAILED(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&data))) return nullptr;
    std::memcpy(image.rgb.data(),data.pData,info.shadowStart*sizeof(unsigned));
    for (UINT k=0;k<count;++k) image.pixels[k]=static_cast<unsigned char>(image.rgb[k*stride]>>24);
    if (footprint) std::memcpy(shade.pixels.data(),
        static_cast<const unsigned*>(data.pData)+info.shadowStart,footprint);
    ctx->Unmap(readback.Get(),0);
    if (stats) { ++stats->maps; stats->bytes+=bytes; }
    image.x=l; image.y=t; image.w=r-l; image.h=b-t;
    shade.x=l-32; shade.y=t-32;
    shade.w=footprint ? image.w+64 : 0;
    shade.h=footprint ? image.h+64 : 0;
    entry.minutes=minutes; entry.dx=dx; entry.dy=dy;
    return &entry;
}
