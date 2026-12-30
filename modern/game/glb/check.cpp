// SPDX-License-Identifier: GPL-3.0-or-later
#include "render.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using namespace YR::Glb;

void check(bool success, const char* message)
{
    if (!success) throw std::runtime_error(message);
}

enum class Resource { Embedded, ExternalBuffer, ExternalImage };
Bytes triangle(bool textured=false, const char* normal=nullptr, int sign=0, bool mirror=false,
               const char* extra=nullptr, Resource resource=Resource::Embedded)
{
    std::string json = R"({
        "asset":{"version":"2.0"},
        "scene":0, "scenes":[{"nodes":[0,2,3]}],
        "nodes":[{"translation":[1,2,3],"children":[1]},
                 {"name":"body","mesh":0},{"name":"tur","mesh":0},{"name":"barrel","mesh":0}],
        "materials":[{"name":"paint"}],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"material":0,"indices":2}]}],
        "buffers":[{"byteLength":76}],
        "bufferViews":[{"buffer":0,"byteLength":72,"byteStride":24},
                       {"buffer":0,"byteOffset":72,"byteLength":3}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[3,3,0]},
                     {"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"},
                     {"bufferView":1,"componentType":5121,"count":3,"type":"SCALAR"}]
    })";
    if (textured) {
        auto replace=[&](const char* token,const char* value) {
            json.replace(json.find(token),std::strlen(token),value);
        };
        replace(R"("NORMAL":1)", R"("NORMAL":1,"TEXCOORD_0":3)");
        replace(R"("name":"paint")",R"("name":"paint","pbrMetallicRoughness":{
            "baseColorTexture":{"index":0},"metallicRoughnessTexture":{"index":0}})");
        replace(R"("buffers":[{"byteLength":76}])", R"("buffers":[{"byteLength":180}],
              "images":[{"bufferView":3,"mimeType":"image/png"}],"textures":[{"source":0}])");
        replace(R"("byteLength":3}])",R"("byteLength":3},
              {"buffer":0,"byteOffset":76,"byteLength":24},
              {"buffer":0,"byteOffset":100,"byteLength":77}])");
        replace(R"("SCALAR"}])",R"("SCALAR"},
              {"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"}])");
        if (extra) {
            const std::string field=std::string(R"("name":"paint",)")+extra;
            replace(R"("name":"paint")",field.c_str());
        }
        if (normal) {
            const std::string field=std::string(R"("name":"paint","normalTexture":)")+normal;
            replace(R"("name":"paint")",field.c_str());
        }
        if (sign) {
            replace(R"("TEXCOORD_0":3)",R"("TEXCOORD_0":3,"TANGENT":4)");
            replace(R"("byteLength":180)",R"("byteLength":228)");
            replace(R"("byteLength":77}])",R"("byteLength":77},{"buffer":0,"byteOffset":180,"byteLength":48}])");
            replace(R"("VEC2"}])",R"("VEC2"},{"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"}])");
        }
        if (mirror) replace(R"("name":"body")",R"("name":"body","scale":[-1,1,1])");
        if (resource == Resource::ExternalBuffer)
            replace(R"("byteLength":180)", R"("byteLength":180,"uri":"mesh.bin")");
        if (resource == Resource::ExternalImage)
            replace(R"("bufferView":3,"mimeType":"image/png")", R"("uri":"paint.png")");
    }
    const unsigned bytes=textured ? (sign ? 228u : 180u) : 76u;
    while (json.size() % 4) json += ' ';
    Bytes data;
    auto append = [&](const auto& v) {
        auto p = reinterpret_cast<const unsigned char*>(&v);
        data.insert(data.end(), p, p + sizeof(v));
    };
    const unsigned header[] = {0x46546c67, 2, unsigned(json.size()+28+bytes), unsigned(json.size()), 0x4e4f534a};
    append(header);
    data.insert(data.end(), json.begin(), json.end());
    append(bytes);
    append(0x004e4942u);
    const float geometry[] = {0,0,0,0,0,1, 3,0,0,0,0,1, 0,3,0,0,0,1};
    append(geometry);
    append(0x00020100u);
    if (textured) {
        const float uv[]={0,0,1,0,0,1};
        append(uv);
        // Embedded two-by-two RGB PNG with red, green, blue and white corners.
        const unsigned char png[80]={137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,
            0,0,0,2,0,0,0,2,8,2,0,0,0,253,212,154,115,0,0,0,20,73,68,65,84,120,
            156,99,248,207,192,192,0,194,12,255,255,255,255,15,0,31,238,5,251,176,
            184,151,201,0,0,0,0,73,69,78,68,174,66,96,130};
        append(png);
        if (sign) {
            const float tangent[]={1,0,0,float(sign)};
            for (int i=0;i<3;++i) append(tangent);
        }
    }
    return data;
}
Bytes animated(const char* interpolation="LINEAR",float end=1)
{
    auto a=triangle();
    unsigned jsonBytes{};
    std::memcpy(&jsonBytes,a.data()+12,4);
    std::string json(a.begin()+20,a.begin()+20+jsonBytes);
    auto replace=[&](const char* key,const std::string& text) {
        json.replace(json.find(key),std::strlen(key),text);
    };
    replace(R"("byteLength":76)", R"("byteLength":140)");
    replace(R"("byteLength":3}])",R"("byteLength":3},{"buffer":0,"byteOffset":76,"byteLength":8},
        {"buffer":0,"byteOffset":84,"byteLength":24},{"buffer":0,"byteOffset":108,"byteLength":32}])");
    replace(R"("SCALAR"}])",std::string(R"("SCALAR"},
        {"bufferView":2,"componentType":5126,"count":2,"type":"SCALAR"},
        {"bufferView":3,"componentType":5126,"count":2,"type":"VEC3"},
        {"bufferView":4,"componentType":5126,"count":2,"type":"VEC4"}],
        "animations":[{"name":"idle","channels":[
          {"sampler":0,"target":{"node":0,"path":"translation"}},
          {"sampler":1,"target":{"node":2,"path":"rotation"}}],
          "samplers":[{"input":3,"output":4,"interpolation":")")+interpolation+
          R"("},{"input":3,"output":5}]},
        {"name":"roll","channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}],
          "samplers":[{"input":3,"output":4}]},
        {"name":"shot","channels":[{"sampler":0,"target":{"node":2,"path":"rotation"}}],
          "samplers":[{"input":3,"output":5}]}])");
    while (json.size()%4) json+=' ';
    const unsigned h[]={0x46546c67,2,unsigned(json.size()+168),unsigned(json.size()),0x4e4f534a};
    const unsigned chunk[]={140,0x004e4942u};
    const float sample[]={0,end,1,2,3,1,2,7,0,0,0,1,0,0,1,0};
    Bytes out;
    auto put=[&](const auto& v){
        auto* p=reinterpret_cast<const unsigned char*>(&v);
        out.insert(out.end(),p,p+sizeof(v));
    };
    put(h);out.insert(out.end(),json.begin(),json.end());put(chunk);
    out.insert(out.end(),a.end()-76,a.end());put(sample);
    return out;
}

Bytes lampTriangle()
{
    return triangle(true,nullptr,0,false,
        R"("emissiveFactor":[1,0.5,0],"emissiveTexture":{"index":0},
           "extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":2}})");
}
Config testPalette()
{
    Config cfg;
    for (int i=0;i<3;++i) {
        cfg.palette[(40+i)*3+i]=255;
        cfg.palette[43*3+i]=255;
    }
    return cfg;
}
} // namespace

#include "gpu_check.inc"

int main(int argc, char** argv)
{
    using namespace YR::Glb;
    try {
        if (argc>1) { gpuCheck(argv[1],argc>2 ? argv[2] : nullptr,argc>3 && std::string(argv[3])=="pbr"); return 0; }
        {
            Config c;
            c.animation="idle"; c.ticks=2; c.scale=3;
            c.nodes={"body","tur","barrel"};
            auto a=Import(animated(),c);
            check(a.error.empty(),a.error.c_str());
            auto& body=a.parts[0];
            check(body.clip.size()==2 && body.Motion(0,0)==Identity &&
                  body.Motion(0,1)[3]==6 && body.Motion(0,2)==Identity &&
                  a.parts[2].clip.empty(),"parent translation and loop");
            const auto& spin=a.parts[1].Motion(0,1);
            check(std::abs(spin[9]-1)<.001f && std::abs(spin[6]+1)<.001f,"quaternion slerp");
            c.animation="#0";
            check(Import(animated("STEP"),c).parts[0].clip.at(1)==Identity,"step interpolation");
            check(!Import(animated("LINEAR",0),c).error.empty(),"duplicate key time");
            check(!Import(animated("LINEAR",3000),c).error.empty(),"clip limit");
            c.animation="missing";
            check(!Import(animated(),c).error.empty(),"absent clip");
            c.animation.clear();
            check(Import(animated(),c).parts[0].clip.empty(),"opt in only");
            c.move="roll";
            c.fire="#2";
            auto rig=Import(animated(),c);
            check(rig.error.empty(),rig.error.c_str());
            auto& hull=rig.parts[0];
            auto& turret=rig.parts[1];
            const auto both=Action::At(11,10,true);
            check(hull.Motion(0,11,both)[3]==6 && turret.Motion(0,11,both)==spin &&
                  !hull.Firing(both) && turret.Firing(both),"moving hull and firing turret");
            check(hull.Motion(0,11)==Identity && turret.Motion(0,11)==Identity &&
                  turret.Motion(0,12,Action::At(12,10))==Identity &&
                  turret.Motion(0,13,Action::At(13,10))==Identity,"stop and one shot only");
            check(turret.Motion(0,11,Action::At(11,11))==Identity &&
                  turret.Firing(Action::At(11,11)) && !turret.Firing(Action::At(0,-100)) &&
                  !turret.Firing(Action::At(11,12)),"burst restart and invalid timestamps");
            hull.fire={Identity};
            check(hull.Motion(0,11,Action::At(11,11,true))==Identity &&
                  hull.Motion(0,13,Action::At(13,11,true))[3]==6,"resume move after fire");
            c.nodes[1].clear();
            check(!Import(animated(),c).error.empty(),"fire on unselected part");
            c.fire.clear();
            c.move="missing";
            check(!Import(animated(),c).error.empty(),"bad move clip");
        }
        {
            std::unordered_map<std::string,std::string> tags;
            auto get=[&](const char* k,const char* def) {
                auto it=tags.find(k);
                return it==tags.end() ? std::string(def) : it->second;
            };
            Config c;
            tags={{"Model3D.Turret","tur"},{"Model3D.Barrel","barrel"}};
            check(DebrisSlot(Role::Vehicle,1)==1 && DebrisSlot(Role::Turret,0)==-1 &&
                  DebrisSlot(Role::Turret,1)==0 && DebrisSlot(Role::Turret,2)==1 &&
                  DebrisSlot(Role::Barrel,2)==0 && DebrisSlot(Role::Barrel,1)==-1,
                  "shared debris remaps the correct source layer");
            const auto mount=RigidNodes(c,Role::Turret,get);
            auto site=Import(triangle(),c);
            check(site.error.empty() && site.parts[0].triangles==1 && site.parts[1].triangles==1 &&
                  !site.parts[2].triangles && !strcmp(mount[0],"Model3D.Turret.HVA") &&
                  !strcmp(mount[1],"Model3D.Barrel.HVA") && !mount[2],"building mount and gun");
            const auto gun=RigidNodes(c,Role::Barrel,get);
            check(c.nodes[0]=="barrel" && c.nodes[1].empty() && !strcmp(gun[0],mount[1]) &&
                  !gun[1] && Import(triangle(),c).error.empty(),"barrel-only structure");
            tags["Model3D.Barrel"]="missing";
            RigidNodes(c,Role::Turret,get);
            check(!Import(triangle(),c).error.empty(),"missing barrel rejects whole turret");
            for (auto role : {Role::Aircraft,Role::Projectile,Role::Debris}) {
                const auto motion=RigidNodes(c,role,get);
                check(!strcmp(motion[0],"Model3D.Body.HVA") && !motion[1] &&
                      c.nodes[0]=="body" && c.nodes[1].empty() && Import(triangle(),c).error.empty(),
                      "single rigid role ignores unrelated turret keys");
            }
            c={};
            Variants v;
            tags={{"Model3D.Turret.1","barrel"},{"Model3D.Turret.2","tur"},
                  {"Model3D.Turret.3","-"}};
            check(!v.Read(c,true,4,false,0,false,get),"four mounts");
            auto loaded=Import(triangle(),c);
            check(loaded.error.empty() && loaded.extra.size()==1 &&
                  loaded.Get(v.Select(1,false)[1]).triangles==1,"extra node import");
            check(v.Select(2,false)[1]==1 && v.Select(3,false)[1]<0 &&
                  v.Select(-1,false)[1]<0 && v.Select(4,false)[1]<0,"mapped and hidden mounts");
            tags["Model3D.Turret.1"]="missing";
            c={};v={};
            check(!v.Read(c,true,2,false,0,false,get) &&
                  !Import(triangle(),c).error.empty(),"atomic missing node failure");
            c={};v={};tags.clear();
            check(v.Read(c,true,2,false,0,false,get),"missing mount mapping");
            c={};v={};
            check(v.Read(c,false,0,false,0,true,get),"missing alternate hull");
            c={};v={};tags={{"Model3D.NoSpawnAlt","barrel"}};
            check(!v.Read(c,false,0,false,0,true,get) && v.Select(0,false)[0]==0 &&
                  v.Select(0,true)[0]==3 && !Import(triangle(),c).extra.empty(),"empty rack");
            tags={{"Model3D.Turret.1","barrel"},{"Model3D.Barrel.2","barrel"}};
            c={};v={};
            check(!v.Read(c,true,1,true,3,false,get) &&
                  v.Select(1,false)[1]==3 && v.Select(2,false)[1]==1 &&
                  v.Select(2,false)[2]==3 && v.Select(100,false)[1]==1 &&
                  v.Select(0,false)[1]==1,"gatling stage and decay");
            c={};v={};tags.clear();
            check(!v.Read(c,true,1,true,3,false,get) && c.extraNodes.empty() &&
                  v.Select(2,false)[1]==1,"shared gatling mesh");
        }
        auto textured=triangle(true);
        auto paint=testPalette();
        auto fixture=Import(textured,paint);
        check(fixture.error.empty(),fixture.error.c_str());
        for (auto source : {Resource::ExternalBuffer, Resource::ExternalImage})
            check(!Import(triangle(true,nullptr,0,false,nullptr,source),paint).error.empty(),
                  "GLB resources must stay inside the binary");
        auto& material=fixture.parts[0].batches.at(0);
        check(material.diffuse.pixels==Bytes{40,41,42,43},"PNG albedo color space");
        check(material.diffuse.rgb==std::vector<unsigned>{0xff0000,0xff00,0xff,0xffffff},
              "embedded texture preserves RGB");
        check(material.metalRough.pixels==Bytes{0,240,15,255},"roughness G, metallic B");
        const char* normal=R"({"index":0,"scale":0.5})";
        const auto generated=Import(triangle(true,normal),paint);
        const auto authored=Import(triangle(true,normal,1),paint);
        check(generated.error.empty() && authored.error.empty(),"normal map import");
        const auto& normalBatch=generated.parts[0].batches.at(0);
        check(generated.parts[0].generated==1 && authored.parts[0].generated==0 &&
              normalBatch.tangents.size()==3 && normalBatch.tangents==authored.parts[0].batches[0].tangents,
              "generated matches authored tangent");
        check((normalBatch.normal.rgb.at(0)&1023u)==720u,"linear half scale normal X");
        auto mirrored=Import(triangle(true,normal,1,true),paint);
        auto reflected=Import(triangle(true,normal,0,true),paint);
        check(mirrored.error.empty() && reflected.error.empty() &&
              (mirrored.parts[0].batches[0].tangents[0]&0x80000000u) &&
              mirrored.parts[0].batches[0].tangents==reflected.parts[0].batches[0].tangents,
              "mirrored transform handedness");
        auto disabled=Import(triangle(true,R"({"index":0,"scale":0})"),paint);
        check(disabled.error.empty() && disabled.parts[0].batches[0].tangents.empty(),"zero strength");
        auto flat=triangle(true,normal);
        std::memset(flat.data()+flat.size()-104,0,24);
        auto collapsed=Import(std::move(flat),paint);
        check(collapsed.error.empty() && collapsed.parts[0].batches[0].tangents==std::vector<unsigned>(3),
              "collapsed UV uses mesh normal");
        check(!Import(triangle(true,normal,2),paint).error.empty(),"invalid tangent sign");
        check(!Import(triangle(true,R"({"index":0,"texCoord":1})"),paint).error.empty(),"UV set rejection");
        check(!material.emission && !fixture.parts[0].emitters,"unlit material stays compact");
        auto lamps=Import(lampTriangle(),paint);
        check(lamps.error.empty() && lamps.parts[0].emitters==1,"emission fixture");
        const auto& light=lamps.parts[0].batches[0];
        check(light.emission==0x20ffbc00 && light.emissive.rgb==
              std::vector<unsigned>{0x20ff0000,0x2000bc00,0x20000000,0x20ffbc00},"emission texture and HDR scale");
        auto lampCfg=paint;
        lampCfg.overrides[0]=85;
        const auto constant=Import(triangle(true,nullptr,0,false,R"("emissiveFactor":[0,0,1])"),lampCfg);
        check(constant.error.empty() && constant.parts[0].batches[0].emission==0x100000ff,
              "constant emission survives paint override");
        auto invalid=triangle(true,nullptr,0,false,R"("emissiveFactor":[1,1,1],"emissiveTexture":{"index":4})");
        check(!Import(invalid,paint).error.empty(),"bad emissive texture");
        paint.team="paint";
        auto teamPaint=Import(textured,paint);
        check(teamPaint.error.empty(),"textured remap");
        for (auto c:teamPaint.parts[0].batches.at(0).diffuse.pixels)
            check(c>=16 && c<=31,"textured owner ramp");
        paint.team.clear();
        paint.overrides[0]=85;
        auto fixed=Import(textured,paint);
        check(fixed.error.empty() && fixed.parts[0].batches[0].tint==85 &&
              fixed.parts[0].batches[0].diffuse.pixels.empty() &&
              fixed.parts[0].batches[0].metalRough.width==2,"override albedo only");
        textured[textured.size()-80]=0;
        check(!Import(textured,paint).error.empty(),"invalid embedded PNG");
        auto bytes = triangle();
        Config cfg;
        cfg.nodes = {"body","tur","barrel"};
        cfg.team = "paint";
        auto result = Import(bytes, cfg);
        check(result.error.empty(), result.error.c_str());
        for (const auto& part : result.parts) {
            check(part.triangles == 1 && part.remapped == 1 && part.frames.at(0)==Identity, "rigid part");
        }
        check(result.parts[0].batches.at(0).vertices.at(0).p==Triple{3,1,2}, "axis conversion");
        Matrix side{0,1,0,0, 0,0,1,0, 1,0,0,0};
        Cache a,b;
        Bitmap image, shadow;
        auto& part=result.parts[0];
        const auto& layer=a.Project(part,side);
        check(&layer==&a.Project(part,side) && a.recent.size()==1, "same-pose reuse");
        Composite({&layer,nullptr,nullptr},image,&shadow);
        check(image.w==3 && image.h==3 && image.x==1 && image.y==-5, "projection");
        check(image.pixels.at(0)>=16 && image.pixels.at(0)<=31 && !image.pixels.at(2), "team coverage");
        auto turret=part;
        turret.batches[0].tint=85;
        side[11]=1;
        const auto& front=b.Project(turret,side);
        Composite({&front,&layer,nullptr},image);
        check(image.pixels.at(0)>0 && (image.pixels.at(0)<16 || image.pixels.at(0)>31), "depth independent of draw order");
        ModelArt art;
        const auto& first=art.Resolve({&layer,nullptr,nullptr},720,0,.75f);
        check(first.shadow.w>0 && first.image.pixels.at(0)>=16, "projected shadow");
        check(&first==&art.Resolve({&layer,nullptr,nullptr},720,0,.75f), "same image reused");
        auto& next=art.Resolve({&layer,&front,nullptr},-1,0,0);
        check(!next.shadow.w && next.image.pixels.at(0)==image.pixels.at(0), "turret and shadow invalidation");
        for (int i=0;i<80;++i) { side[3]=float(i); a.Project(part,side); }
        check(a.recent.size()==64 && a.index.size()==64, "bounded pose cache");
        Bytes hva(88);
        hva[16]=hva[20]=1;
        std::memcpy(hva.data()+40,Identity.data(),48);
        check(DecodeMotion(hva,part) && part.frames.at(0)==Identity,"decoded identity");
        check(ValidMotion(hva), "identity motion");
        hva[16] = 2;
        check(!ValidMotion(hva), "truncated motion");
        hva.resize(136);
        check(ValidMotion(hva), "two frames");
        hva[20] = 2;
        check(!ValidMotion(hva), "layer mismatch");
        hva[20] = 1;
        hva[43] = 0x7f;
        check(!ValidMotion(hva), "excessive transform");
        cfg.team = "#0";
        check(Import(bytes,cfg).parts[0].remapped == 1, "indexed material");
        cfg.team.clear();
        check(Import(bytes,cfg).parts[0].remapped == 0, "unmarked material");
        cfg.teams=" #0 ";
        check(Import(bytes,cfg).parts[0].remapped==1,"team list");
        for (auto bad:{"#0,paint","#0,","#0,missing"}) {
            cfg.teams=bad;
            check(!Import(bytes,cfg).error.empty(),"invalid team list");
        }
        cfg.teams.clear();
        cfg.team = "typo";
        check(!Import(bytes,cfg).error.empty(), "unknown material");
        cfg.team.clear();
        cfg.overrides[0] = 23;
        check(!Import(bytes,cfg).error.empty(), "ordinary color in remap ramp");
        cfg.overrides[0] = 0;
        cfg.nodes[2] = "tur";
        auto failed = Import(bytes,cfg);
        check(!failed.error.empty() && failed.parts[0].batches.empty(), "partial model on late failure");
        cfg.nodes[2].clear();
        cfg.scale = 500;
        check(!Import(bytes,cfg).error.empty(), "oversized mesh");
        cfg.scale = 1;
        bytes[bytes.size()-2] = 3;
        check(!Import(bytes,cfg).error.empty(), "bad index");
        bytes.pop_back();
        check(!Import(bytes,cfg).error.empty(), "truncated file");
        std::cout << "GLB import checks passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
