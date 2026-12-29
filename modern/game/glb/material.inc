// SPDX-License-Identifier: GPL-3.0-or-later
// Material conversion runs once per imported art type. Keep ordinary colors
// outside the owner-remap ramp and preserve it across texture and light changes.
unsigned char nearest(const Config& cfg, const Triple& rgb)
{
    float best=1.e10f;
    unsigned char result=1;
    for (int i=1;i<240;++i) {
        if (i>=16 && i<=31) continue;
        float error=0;
        for (int c=0;c<3;++c) {
            const float d=rgb[c]-cfg.palette[i*3+c];
            error+=d*d;
        }
        if (error<best) { best=error; result=static_cast<unsigned char>(i); }
    }
    return result;
}

std::shared_ptr<Ramps> makeRamps(const Config& cfg)
{
    auto table=std::make_shared<Ramps>();
    for (int i=1;i<256;++i) {
        for (int j=0;j<32;++j) {
            auto& entry=(*table)[i][j];
            if (i>=16 && i<=31) {
                entry=static_cast<unsigned char>(std::clamp(i+(16-j)/3,16,31));
            } else if (j==16) entry=static_cast<unsigned char>(i);
            else {
                Triple rgb;
                const float scale=.46f+.03375f*j;
                // Specular light is visible even on near-black glass and steel.
                const float white=std::max(0,j-22)*4.f;
                for (int c=0;c<3;++c) rgb[c]=std::min(255.f,scale*cfg.palette[3*i+c]+white);
                entry=nearest(cfg,rgb);
            }
        }
    }
    return table;
}

float linear(unsigned char channel)
{
    const float c=channel/255.f;
    return c<=.04045f ? c/12.92f : std::pow((c+.055f)/1.055f,2.4f);
}
float srgb(float c)
{
    return 255.f*(c<=.0031308f ? 12.92f*c : 1.055f*std::pow(c,1.f/2.4f)-.055f);
}
unsigned char surface(float metal, float rough)
{
    return static_cast<unsigned char>(int(metal*15+.5f) | (int(rough*15+.5f)<<4));
}
unsigned wrapMode(int mode)
{
    if (mode==TINYGLTF_TEXTURE_WRAP_REPEAT) return 0;
    if (mode==TINYGLTF_TEXTURE_WRAP_CLAMP_TO_EDGE) return 1;
    if (mode==TINYGLTF_TEXTURE_WRAP_MIRRORED_REPEAT) return 2;
    throw std::runtime_error("unsupported texture addressing");
}

unsigned packRGB(const Triple& rgb)
{
    auto channel=[](float v) { return unsigned(std::clamp(v,0.f,255.f)+.5f); };
    return (channel(rgb[0])<<16)|(channel(rgb[1])<<8)|channel(rgb[2]);
}

struct Materials {
    const Model& model;
    const Config& cfg;
    std::array<bool,256> owner{}, used{};
    size_t remaining=8*1024*1024;
    Bytes paletteCache;

    unsigned char mapped(const Triple& rgb, bool teamColor)
    {
        if (teamColor) return static_cast<unsigned char>(
            31-std::lround(8*std::clamp(*std::max_element(rgb.begin(),rgb.end()),0.f,255.f)/255.f));
        if (paletteCache.empty()) paletteCache.resize(32768);
        unsigned key=0;
        Triple center;
        for (int i=0;i<3;++i) {
            const unsigned bucket=unsigned(std::clamp(rgb[i],0.f,255.f))>>3;
            key=(key<<5)|bucket;
            center[i]=float(bucket*8+4);
        }
        if (!paletteCache[key]) paletteCache[key]=nearest(cfg,center);
        return paletteCache[key];
    }

    template<class Info, class Convert>
    void texture(const Info& info, Texels& out, Convert convert, bool packed=false)
    {
        if (info.index<0) return;
        require(info.texCoord==0 && info.extensions.empty(),"expected untransformed TEXCOORD_0");
        const auto& tex=model.textures.at(info.index);
        if (tex.sampler>=0) {
            const auto& sampler=model.samplers.at(tex.sampler);
            out.wrap=wrapMode(sampler.wrapS) | (wrapMode(sampler.wrapT)<<2);
        }
        const auto& image=model.images.at(tex.source);
        require(image.uri.empty() && image.bufferView>=0 &&
            (image.mimeType=="image/png" || image.mimeType=="image/jpeg"),"expected embedded PNG/JPEG");
        const auto& view=model.bufferViews.at(image.bufferView);
        const auto& bytes=model.buffers.at(view.buffer).data;
        require(view.byteLength && view.byteOffset<=bytes.size() &&
            view.byteLength<=bytes.size()-view.byteOffset,"bad image buffer view");
        auto raw=DecodeImage(bytes.data()+view.byteOffset,unsigned(view.byteLength),
                             image.mimeType=="image/png",remaining);
        out.width=raw.width;
        out.height=raw.height;
        const size_t count=out.width*out.height;
        remaining-=count;
        if (packed) {
            out.rgb.resize(count);
            for (size_t i=0;i<count;++i) out.rgb[i]=convert(raw.rgba.data()+4*i);
        } else {
            out.pixels.resize(count);
            for (size_t i=0;i<count;++i) out.pixels[i]=static_cast<unsigned char>(convert(raw.rgba.data()+4*i));
        }
    }

    void apply(Batch& b,int id)
    {
        if (id<0) { b.tint=48; b.rgb=0xffffff; return; }
        const auto& mat=model.materials.at(id);
        const bool team=owner.at(id);
        used[id]=true;
        const auto& pbr=mat.pbrMetallicRoughness;
        require(mat.alphaMode=="OPAQUE","transparent material");
        const auto fixed=cfg.overrides.at(id);
        if (fixed) require((fixed>=16 && fixed<=31)==team,"palette override conflicts with team mask");
        const float metal=float(pbr.metallicFactor), rough=float(pbr.roughnessFactor);
        require(metal>=0 && metal<=1 && rough>=0 && rough<=1,"invalid metal/roughness");
        b.surface=surface(metal,rough);
        Triple factor,rgb;
        for (int i=0;i<3;++i) {
            factor[i]=float(pbr.baseColorFactor.at(i));
            require(factor[i]>=0 && factor[i]<=1,"invalid base color");
            rgb[i]=srgb(factor[i]);
        }
        b.tint=fixed ? fixed : team ? mapped(rgb,true) : nearest(cfg,rgb);
        if (fixed) for (int c=0;c<3;++c) rgb[c]=cfg.palette[3*fixed+c];
        b.rgb=packRGB(rgb);
        // An explicit palette override replaces the albedo, not surface properties.
        if (!fixed && pbr.baseColorTexture.index>=0) {
            float lut[3][256];
            for (int c=0;c<3;++c) for (int k=0;k<256;++k)
                lut[c][k]=srgb(factor[c]*linear(static_cast<unsigned char>(k)));
            texture(pbr.baseColorTexture,b.diffuse,[&](const unsigned char* pixel) {
                const Triple value{lut[0][pixel[0]],lut[1][pixel[1]],lut[2][pixel[2]]};
                if (b.diffuse.rgb.empty()) b.diffuse.rgb.reserve(b.diffuse.pixels.size());
                b.diffuse.rgb.push_back(packRGB(value));
                return mapped(value,team);
            });
        }
        // Emissive texture is sRGB, while its factor and KHR strength are linear.
        // Bake the conversion once and leave both the owner palette and albedo overrides alone.
        if (!mat.emissiveFactor.empty()) {
            float strength=1.f;
            auto ext=mat.extensions.find("KHR_materials_emissive_strength");
            if (ext!=mat.extensions.end() && ext->second.Has("emissiveStrength")) {
                const auto& field=ext->second.Get("emissiveStrength");
                require(field.IsNumber(),"invalid emissive strength");
                strength=float(field.GetNumberAsDouble());
                require(std::isfinite(strength) && strength>=0,"invalid emissive strength");
            }
            Triple light{};
            for (int i=0;i<3;++i) {
                float f=float(mat.emissiveFactor.at(i));
                require(f>=0 && f<=1,"invalid emissive factor");
                light[i]=f*strength;
            }
            const float peak=std::max({light[0],light[1],light[2]});
            if (peak>0) {
                const float gain=std::max(1.f,peak);
                const unsigned hdr=unsigned(std::min(255.f,16*gain)+.5f)<<24;
                for (auto& c:light) c/=gain;
                b.emission=hdr|packRGB({srgb(light[0]),srgb(light[1]),srgb(light[2])});
                if (mat.emissiveTexture.index>=0) {
                    float lut[3][256];
                    for (int i=0;i<3;++i) for (int k=0;k<256;++k)
                        lut[i][k]=srgb(light[i]*linear(static_cast<unsigned char>(k)));
                    texture(mat.emissiveTexture,b.emissive,[&](const unsigned char* p) {
                        return hdr|packRGB({lut[0][p[0]],lut[1][p[1]],lut[2][p[2]]});
                    },true);
                }
            }
        }
        const auto& map=mat.normalTexture;
        if (map.index>=0 && map.scale!=0) {
            const float strength=float(map.scale);
            require(std::isfinite(strength),"invalid normal scale");
            texture(map,b.normal,[&](const unsigned char* p) {
                // Linear glTF normals. Apply XY strength once, before normalization.
                return packDirection({(2*p[0]-255)*strength,(2*p[1]-255)*strength,float(2*p[2]-255)},1);
            },true);
        }
        texture(pbr.metallicRoughnessTexture,b.metalRough,[&](const unsigned char* pixel) {
            return surface(metal*(pixel[2]/255.f),rough*(pixel[1]/255.f));
        });
    }
};
