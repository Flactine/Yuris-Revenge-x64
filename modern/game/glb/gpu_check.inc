// SPDX-License-Identifier: GPL-3.0-or-later
#define NOMINMAX
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>

namespace {
void gpuCheck(const char* mode, const char* path, bool pbr)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    const auto type=std::string(mode)=="warp" ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,type,nullptr,D3D11_CREATE_DEVICE_SINGLETHREADED,
        nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&ctx)), "create test device");
    DeviceView gpu{device.Get(),ctx.Get()};
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP);
    D3D11_VIEWPORT view{7,9,37,42,0,1};
    ctx->RSSetViewports(1,&view);

    ModelArt art;
    Config cfg;
    cfg.team="paint";
    art.model=Import(triangle(),cfg);
    check(art.model.error.empty(),"GPU fixture");
    auto& part=art.model.parts[0];
    auto behind=part.batches[0];
    for (auto& v:behind.vertices) v.p[0]-=1;
    behind.tint=85;
    part.batches.push_back(behind);
    part.triangles++;
    part.lo[0]-=1;
    Matrix side{0,1,0,.13f, 0,0,1,.07f, 1,0,0,-8};
    Cache cpu, accelerated;
    const auto& a=cpu.Project(part,side);
    const auto& b=accelerated.Project(part,side,gpu);
    check(b.gpu && &b==&accelerated.Project(part,side,gpu),"DX11 and pose reuse");
    check(a.samples.size()==b.samples.size(),"projection bounds");
    size_t drawn=0;
    for (size_t i=0;i<a.samples.size();++i) {
        const auto& q=a.samples[i];
        const auto& r=b.samples[i];
        check(q.color==r.color && std::abs(q.depth-r.depth)<.0001f,"coverage, palette and depth");
        if (r.color) {
            check(r.color>=16 && r.color<=31,"occluded material");
            ++drawn;
        }
    }
    check(drawn>0 && drawn<a.samples.size(),"nonempty coverage");
    auto compare=[](const Bitmap& old, const Bitmap& current, const char* name) {
        check(old.x==current.x && old.y==current.y && old.w==current.w && old.h==current.h &&
              old.pixels==current.pixels && old.emissive==current.emissive && old.rgb==current.rgb,name);
    };
    std::array<Matrix,3> matrices{side,side,side};
    ResolveStats stats;
    Bitmap reference, footprint;
    Composite({&b,nullptr,nullptr},reference,&footprint,-.55f,.3f);
    auto* first=ComposeDX(gpu,art,matrices,660,-.55f,.3f,&stats);
    check(first && stats.draws==1 && stats.maps==1,"resident body");
    compare(reference,first->image,"single part");
    compare(footprint,first->shadow,"single shadow");
    check(ComposeDX(gpu,art,matrices,660,-.55f,.3f,&stats)==first &&
          stats.draws==1 && stats.maps==1,"no map on hit");
    auto* unlit=ComposeDX(gpu,art,matrices,-1,0,0,&stats);
    check(unlit && unlit->shadow.pixels.empty() && stats.draws==1 && stats.maps==2,
          "disable shadow without reprojecting");
    check(!ComposeDX({},art,matrices,0,0,0),"missing device");
    {
        // Identical camera silhouettes at two depths. The rear part has
        // no visible samples, but its ground projection must still exist.
        ModelArt hidden;
        hidden.model.parts[0]=part;
        hidden.model.parts[1]=part;
        Matrix rearPose=side,nearby=side;
        rearPose[11]=0;
        nearby[11]=24;
        std::array<Matrix,3> views{nearby,rearPose,{}};
        ResolveStats counts{};
        auto* frontOnly=ComposeDX(gpu,hidden,views,660,-.9f,.4f,&counts,{0,-1,-1});
        check(frontOnly && counts.shadowDraws==1,"single caster");
        auto* both=ComposeDX(gpu,hidden,views,660,-.9f,.4f,&counts,{0,1,-1});
        check(both && counts.shadowDraws==3,"two casters");
        compare(frontOnly->image,both->image,"hidden part changes no color");
        const auto coverage=[](const Bitmap& mask) {
            return std::count(mask.pixels.begin(),mask.pixels.end(),1);
        };
        check(coverage(frontOnly->shadow)>0 && coverage(both->shadow)>coverage(frontOnly->shadow),
              "occluded caster must contribute");
        auto& nearLayer=hidden.caches[0].Project(hidden.model.parts[0],nearby);
        auto& farLayer=hidden.caches[1].Project(hidden.model.parts[1],rearPose);
        auto& cpuCast=hidden.Resolve({&nearLayer,&farLayer,nullptr},660,-.9f,.4f);
        compare(cpuCast.shadow,both->shadow,"hidden caster mask parity");
        check(ComposeDX(gpu,hidden,views,660,-.9f,.4f,&counts,{0,1,-1})==both &&
              counts.shadowDraws==3 && counts.maps==2,"shadow cache reuses complete silhouette");
    }
    {
        // Repeated poses must switch meshes without aliasing cached layers,
        // final colors or cast shadows. Keep the hull across turret changes.
        ModelArt modes;
        modes.model.parts.fill(part);
        modes.model.extra={part,part};
        for (int k=0;k<2;++k) {
            auto& q=modes.model.extra[k];
            q.batches[0].tint=static_cast<unsigned char>(80+k);
            for (auto& batch:q.batches) for (auto& v:batch.vertices) v.p[1]+=3;
            q.lo[1]+=3;
            q.hi[1]+=3;
        }
        auto views=matrices;
        views[1][11]+=2;
        views[2][11]+=3;
        ResolveStats counts{};
        auto verify=[&](PartIds ids) {
            std::array<const Layer*,3> layers{};
            for (int k=0;k<3;++k) if (ids[k]>=0)
                layers[k]=&modes.caches[k].Project(modes.model.Get(ids[k]),views[k]);
            auto& sw=modes.Resolve(layers,660,-.55f,.3f);
            auto* hw=ComposeDX(gpu,modes,views,660,-.55f,.3f,&counts,ids);
            check(hw,"variant compose");
            compare(sw.image,hw->image,"variant pixel parity");
            compare(sw.shadow,hw->shadow,"variant shadow parity");
            return hw->image.pixels;
        };
        const auto original=verify({0,1,-1});
        const auto changed=verify({0,3,-1});
        check(original!=changed && counts.draws==3 && counts.maps==2,"different mount, same pose");
        check(original==verify({0,1,-1}) && counts.draws==3 && counts.maps==2,"restore mount");
        verify({0,3,2});
        const auto hullOnly=verify({0,-1,-1});
        check(verify({4,-1,-1})!=hullOnly && counts.draws==5,"undocked hull");
        check(counts.draws==5 && counts.maps==5 && verify({0,-1,-1})==hullOnly &&
              counts.maps==5,"dock again");
        verify({1,-1,-1}); // Only the detached turret, drawn at the debris pose.
        verify({2,-1,-1});
    }
    ModelArt painted;
    painted.model=Import(triangle(true),testPalette());
    check(painted.model.error.empty(),"GPU texture fixture");
    auto& patch=painted.model.parts[0];
    Matrix uvView=side;
    uvView[1]=uvView[6]=4;
    const auto& fromCPU=painted.caches[0].Project(patch,uvView);
    Cache read;
    const auto& fromGPU=read.Project(patch,uvView,gpu);
    check(fromGPU.gpu && fromGPU.samples.size()==fromCPU.samples.size(),"textured mesh draw");
    unsigned seen=0;
    for (size_t i=0;i<fromCPU.samples.size();++i) {
        const auto &lhs=fromCPU.samples[i], &rhs=fromGPU.samples[i];
        check(lhs.color==rhs.color && (!lhs.color || (lhs.surface==rhs.surface && lhs.rgb==rhs.rgb)),"texture UV parity");
        if (rhs.color>=40 && rhs.color<=43) seen|=1<<(rhs.color-40);
    }
    check((seen&7)==7,"three different texels visible");
    Composite({&fromCPU,nullptr,nullptr},reference,nullptr,-.55f,.3f);
    auto* withTexture=ComposeDX(gpu,painted,{uvView,{},{}},-1,-.55f,.3f);
    check(withTexture,"GPU texture resolve");
    compare(reference,withTexture->image,"texture lighting");
    for (int sign : {0,1,-1}) {
        ModelArt bumped;
        bumped.model=Import(triangle(true,R"({"index":0,"scale":0.5})",sign),testPalette());
        check(bumped.model.error.empty(),"normal fixture");
        auto& mapped=bumped.model.parts[0];
        Cache actual;
        const auto& sw=bumped.caches[0].Project(mapped,uvView);
        const auto& hw=actual.Project(mapped,uvView,gpu);
        check(hw.gpu && hw.samples.size()==sw.samples.size(),"normal draw");
        unsigned changed=0;
        for (size_t i=0;i<sw.samples.size();++i) {
            const auto &x=sw.samples[i], &y=hw.samples[i], &plain=fromCPU.samples[i];
            check(x.color==y.color && x.color==plain.color && x.depth==plain.depth,
                  "normal mapping leaves depth and coverage unchanged");
            if (!x.color) continue;
            check(x.nx==y.nx && x.ny==y.ny,"CPU/GPU mapped normal parity");
            if (x.color==40) check(x.nx>127 && (sign<0 ? x.ny>127 : x.ny<127),"tangent direction");
            if (x.nx!=plain.nx || x.ny!=plain.ny) ++changed;
        }
        check(changed>0,"normal texture changes shading direction");
        Composite({&sw,nullptr,nullptr},reference,nullptr,-.55f,.3f);
        auto* resolved=ComposeDX(gpu,bumped,{uvView,{},{}},-1,-.55f,.3f);
        check(resolved,"normal map resident resolve");
        compare(reference,resolved->image,"normal map lighting");
    }
    {
        ModelArt lamps;
        lamps.model=Import(lampTriangle(),testPalette());
        check(lamps.model.error.empty(),"emissive GPU import");
        auto& mesh=lamps.model.parts[0];
        Cache hardware;
        const auto& sw=lamps.caches[0].Project(mesh,uvView);
        const auto& hw=hardware.Project(mesh,uvView,gpu);
        check(hw.gpu && hw.samples.size()==sw.samples.size(),"emissive raster");
        unsigned lit=0;
        for (size_t i=0;i<sw.samples.size();++i) {
            check(sw.samples[i].emission==hw.samples[i].emission,"emission UV sampling");
            lit+=bool(sw.samples[i].emission&0xffffffu);
        }
        check(lit>0,"visible emitter");
        Composite({&sw,nullptr,nullptr},reference,&footprint,-.55f,.3f);
        auto* frame=ComposeDX(gpu,lamps,{uvView,{},{}},660,-.55f,.3f);
        check(frame && frame->image.emissive && frame->image.rgb.size()==2*frame->image.pixels.size(),
              "interleaved lamp buffer");
        compare(reference,frame->image,"emission resolve");
        compare(footprint,frame->shadow,"emission leaves shadow intact");
        auto front=fromCPU;
        for (auto& s:front.samples) if (s.color) s.depth+=1;
        Composite({&sw,&front,nullptr},reference,nullptr,-.55f,.3f);
        for (size_t i=1;i<reference.rgb.size();i+=2)
            check(!reference.rgb[i],"occluded lamp cannot leak");
    }
    auto* beforeSun=ComposeDX(gpu,art,matrices,-1,-1.5f,.3f,&stats);
    check(beforeSun,"initial sun");
    auto colors=beforeSun->image.pixels;
    auto* afterSun=ComposeDX(gpu,art,matrices,-1,0.f,0.f,&stats);
    check(afterSun && colors!=afterSun->image.pixels && stats.draws==1 && stats.maps==4,
          "relight without shadow or mesh redraw");
    ModelArt multiple;
    multiple.model.parts.fill(part);
    for (int i=1;i<3;++i)
        multiple.model.parts[i].batches[0].tint=static_cast<unsigned char>(80+i);
    matrices[1][3]+=1;
    matrices[1][11]+=2;
    matrices[2][7]+=1;
    matrices[2][11]+=3;
    std::array<const Layer*,3> three;
    for (int i=0;i<3;++i)
        three[i]=&multiple.caches[i].Project(multiple.model.parts[i],matrices[i],gpu);
    Composite(three,reference,&footprint,-.55f,.3f);
    stats={};
    auto* merged=ComposeDX(gpu,multiple,matrices,660,-.55f,.3f,&stats);
    check(merged && stats.maps==1 && stats.draws==3,"three layers one read");
    compare(reference,merged->image,"barrel occlusion");
    compare(footprint,merged->shadow,"merged footprint");
    matrices[1][3]-=.75f;
    check(ComposeDX(gpu,multiple,matrices,660,-.55f,.3f,&stats) &&
        stats.draws==4 && stats.maps==2,"reuse body and barrel");
    D3D11_PRIMITIVE_TOPOLOGY topology{};
    ctx->IAGetPrimitiveTopology(&topology);
    UINT n=1;
    D3D11_VIEWPORT restored{};
    ctx->RSGetViewports(&n,&restored);
    check(topology==D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP && n==1 &&
        !std::memcmp(&restored,&view,sizeof(view)),"restore immediate context");
    DropDevice(device.Get());
    stats={};
    check(ComposeDX(gpu,multiple,matrices,660,-.55f,.3f,&stats) &&
        stats.draws==3 && stats.maps==1,"discard resident textures after reset");
    side[11]=3;
    check(accelerated.Project(part,side,gpu).gpu,"rebuild after reset");
    // Reuse the same 12 poses in reverse, then force eviction and atlas growth.
    stats={};
    for (int j=0;j<24;++j) {
        matrices[0][3]=float(j<12 ? j : 23-j)+.13f;
        check(ComposeDX(gpu,art,matrices,660,-.55f,.3f,&stats)!=nullptr,"reuse resident poses");
    }
    check(stats.maps==12 && stats.draws==12,"resident LRU collision");
    for (int j=0;j<70;++j) {
        matrices[0][3]=float(j)+.13f;
        check(ComposeDX(gpu,art,matrices,660,-.55f,.3f)!=nullptr,"eviction");
    }
    ResolveStats hot{};
    for (int j=0;j<70;++j) {
        matrices[0][3]=float(j)+.13f;
        check(ComposeDX(gpu,art,matrices,660,-.55f,.3f,&hot)!=nullptr,"hot cycle");
    }
    check(!hot.maps && !hot.draws,"composite reuse after layer eviction");
    for (int j=70;j<105;++j) {
        matrices[0][3]=float(j)+.13f;
        check(ComposeDX(gpu,art,matrices,660,-.55f,.3f),"evict finished sprites");
    }
    matrices[0][3]=.13f;
    check(ComposeDX(gpu,art,matrices,660,-.55f,.3f,&hot) && hot.maps==1,"bounded finished LRU");
    matrices[0][1]=12;
    matrices[0][3]=.13f;
    check(ComposeDX(gpu,art,matrices,660,-.55f,.3f)!=nullptr,"grow array");
    matrices[0][1]=1;
    auto* rebuilt=ComposeDX(gpu,art,matrices,660,-.55f,.3f);
    check(rebuilt!=nullptr,"refill after growth");
    Composite({&b,nullptr,nullptr},reference,&footprint,-.55f,.3f);
    compare(reference,rebuilt->image,"post-eviction image");
    compare(footprint,rebuilt->shadow,"post-eviction shadow");
    if (path) {
        std::ifstream file(path,std::ios::binary);
        check(bool(file),"model path");
        Bytes bytes((std::istreambuf_iterator<char>(file)),{});
        cfg.team="GZ_\xe8\xaf\x86\xe5\x88\xab\xe8\x89\xb2_\xe9\x92\xa2\xe8\x93\x9d\xe7\x83\xa4\xe6\xbc\x86";
        cfg.nodes[1]="tur";
        cfg.scale=20.5f;
        cfg.origin[2]=.23f;
        if (pbr) {
            cfg.nodes={"Body","Turret",""};
            cfg.team.clear();
            cfg.teams="#1, #3";
            cfg.origin[2]=.389474f;
        }
        for (unsigned i=0;i<cfg.palette.size();++i)
            cfg.palette[i]=static_cast<unsigned char>((i*73u+(i*i>>1))&255u);
        ModelArt tank;
        tank.model=Import(std::move(bytes),cfg);
        check(tank.model.error.empty(),tank.model.error.c_str());
        if (pbr) {
            for (int i=0;i<2;++i) {
                const auto& part=tank.model.parts[i];
                check(part.remapped && part.remapped<part.triangles && part.normalBatches && part.emitters,
                      "tank owner masks and textures");
            }
        }
        Matrix poses[33]{};
        for (int i=0;i<33;++i) {
            float c=std::cos(i*.19f),s=std::sin(i*.19f);
            poses[i]={c,s,0,0, -.5f*s,.5f*c,.8660254f,0, .8660254f*s,-.8660254f*c,.5f,0};
        }
        std::array<Picture,33> prior{};
        for (int mode=0;mode<3;++mode) {
            const auto backend=mode ? gpu : DeviceView{};
            stats={};
            DropDevice(device.Get());
            size_t sourceBytes=0;

            using Clock=std::chrono::steady_clock;
            tank.caches={};
            tank.pictures={};
            auto& hull=tank.caches[0];
            auto& turret=tank.caches[1];
            auto draw=[&](const Matrix& m) {
                if (mode==2) {
                    check(ComposeDX(gpu,tank,{m,m,{}},660,-.55f,.3f,&stats)!=nullptr,"tank resolve");
                    return;
                }
                auto& h=hull.Project(tank.model.parts[0],m,backend);
                auto& t=turret.Project(tank.model.parts[1],m,backend);
                auto& picture=tank.Resolve({&h,&t,nullptr},660,-.55f,.3f);
                check(picture.image.w>0,"projection result");
                check(h.gpu==bool(backend.device) && t.gpu==h.gpu && h.w && t.w,"real tank backend");
            };
            auto start=Clock::now();
            draw(poses[0]);
            auto cold=Clock::now();
            for (int i=1;i<=32;++i) draw(poses[i]);
            auto end=Clock::now();
            for (int i=0;i<10000;++i) draw(poses[32]);
            auto hit=Clock::now();
            using Us=std::chrono::duration<double,std::micro>;
            if (mode==1) {
                for (int i=0;i<=32;++i) {
                    const auto& m=poses[i];
                    auto& h=hull.Project(tank.model.parts[0],m,backend);
                    auto& t=turret.Project(tank.model.parts[1],m,backend);
                    sourceBytes+=h.Cost()+t.Cost();
                    prior[i]=tank.Resolve({&h,&t,nullptr},660,-.55f,.3f);
                }
                std::cout<<"per_part_bytes="<<sourceBytes<<" ";
            }
            if (mode==2) {
                check(stats.draws==66 && stats.maps==33,"hits must not read back");
                for (int i=0;i<=32;++i) {
                    const auto& m=poses[i];
                    auto* frame=ComposeDX(gpu,tank,{m,m,{}},660,-.55f,.3f);
                    check(frame!=nullptr,"resident refetch");
                    compare(prior[i].image,frame->image,"tank color mismatch");
                    compare(prior[i].shadow,frame->shadow,"tank shadow mismatch");
                }
                check(stats.maps==33 && stats.draws==66 && stats.shadowDraws==66,
                      "warm rotation must survive atlas eviction");
                std::cout<<"packed_bytes="<<stats.bytes<<" maps="<<stats.maps<<" ";
            }
            std::cout<<(mode==2?"Resident":mode==1?"DX11":"CPU")<<" cold_us="<<Us(cold-start).count()
                <<" new_pose_us="<<Us(end-cold).count()/32<<" hit_us="<<Us(hit-end).count()/10000<<"\n";
        }
    }
    DropDevice(device.Get());
}
}
