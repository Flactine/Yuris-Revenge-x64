// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "render_budget.h"
#include "scene_color.h"
#include "dx11_bloom.h"
#include "dx11_voxel_raster.h"
#include "dx11_frame_renderer.h"
#include "dx11_sprite_raster.h"
#include "local_light_commands.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <intrin.h>

namespace YR::Display::RenderProbe {
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
constexpr unsigned W=640,H=360, Size=32, Count=112;

// A small deterministic field, including a strip of water, opaque land
// and overlapping animation masks. No game assets, RNG or surface locks.
struct Field {
    // Preserve the original 0x2210 and 0xff80 probe pixels on the 565 path.
    static constexpr RGB8 land{35,65,131}, object{253,242,4};
    std::vector<unsigned short> base=std::vector<unsigned short>(W*H,0x4210);
    std::array<unsigned,W/4> bytes{};
    std::array<unsigned,768> tables{};
    std::vector<SpriteRasterRow> rows;
    std::vector<SpriteRasterCommand> commands;
    Field() {
        bytes.fill(0x01010101);
        tables[257]=land.LegacyPixel<5,6,5>();
        tables[513]=object.LegacyPixel<5,6,5>();
        rows.insert(rows.end(),H,{0,W/4,SpriteRasterRow::FlatDepth,10,0,0,W/4});
        rows.insert(rows.end(),H,{0,3*W/4,SpriteRasterRow::FlatDepth,10,0,0,3*W/4});
        rows.insert(rows.end(),Size,{0,Size,SpriteRasterRow::FlatDepth,20,0,0,Size});
        commands.reserve(Count*2+2);
        commands.push_back({0,0,W/4,H,0,0,256,10,SpriteRasterCommand::Tile_Material(9),SceneRasterMode::Terrain,0});
        commands.push_back({W/4,0,3*W/4,H,H,0,256,10,0,SceneRasterMode::Terrain,0});
        for (unsigned i=0;i<Count;++i) {
            SpriteRasterCommand c{int(i*37%(W-Size)),int(i*53%(H-Size)),Size,Size,2*H,0,512,20,0,
                SceneRasterMode::IndexedSprite,0};
            c.emission=4;
            if (!(i%5)) c.Set_Water_Line(Size-1);
            commands.push_back(c);
        }
    }
    bool CaptureColors(SceneColors888& colors) const {
        using Role=SceneColors888::Role;
        // The synthetic map only uses index 1. Build both rows once, outside
        // all query spans, with the same identity as the legacy input below.
        const std::span<const unsigned> packed(tables);
        colors.Capture(packed.first(256),0,Role::Shades);
        std::array<BGRA8,256> row{};
        row[1]=BGRA8::Pack(land);
        colors.Capture(packed.first(512),256,Role::Palette,row);
        row[1]=BGRA8::Pack(object);
        colors.Capture(packed,512,Role::Palette,row);
        return colors.Matches(packed) && colors.Covers(0,256) && colors.Covers(0,512);
    }
    void Select(Effect e) {
        commands.resize(Count+2);
        if (e==Effect::Shadows) {
            for (unsigned i=2;i<Count+2;i+=4) {
                auto c=commands[i];
                c.mode=SceneRasterMode::ShadowSprite;
                c.tint=128u<<16;
                c.emission=0;
                commands.push_back(c);
            }
        } else if (e==Effect::Lights) {
            LocalLights lights;
            lights.Configure(true,1);
            for (int i=0;i<8;++i) {
                const int x=60+i*70,y=80+(i%3)*80;
                lights.Add({x,y,0,x,y,0,52,0xff8030,1});
            }
            Publish_Lights(lights,0,0,0,{0,0,W,H},{},[&](auto c){ commands.push_back(c); });
        }
    }
    // CPU estimate uses the palette/depth and shadow-mask operations only.
    // It excludes simulation, command generation, presentation and upload.
    void Cpu(RenderProfile& p, float scale) {
        std::vector<unsigned short> dest(W*H),depth(W*H);
        volatile unsigned sink=0;
        auto measure=[&](bool shadows) {
            Select(shadows ? Effect::Shadows : Effect::Count);
            const auto start=Clock::now();
            for (int repeat=0;repeat<5;++repeat) {
                if (!shadows) std::fill(depth.begin(),depth.end(),0);
                for (const auto& c : commands) {
                    if (shadows && c.mode!=SceneRasterMode::ShadowSprite) continue;
                    const auto* mask=reinterpret_cast<const unsigned char*>(bytes.data());
                    for (int y=0;y<c.height;++y) {
                        const int offset=(y+c.y)*W+c.x;
                        for (int x=0;x<c.width;++x) {
                            auto& z=depth[offset+x];
                            if (!mask[x] || z>c.baseZ) continue;
                            auto& color=dest[offset+x];
                            if (c.mode==SceneRasterMode::ShadowSprite) color=(color>>1)&0x7bef;
                            else color=static_cast<unsigned short>(tables[c.paletteOffset+mask[x]]);
                            z=static_cast<unsigned short>(c.baseZ);
                        }
                    }
                }
                sink=dest[repeat*37];
            }
            return std::chrono::duration<float,std::milli>(Clock::now()-start).count()*scale/5;
        };
        const auto baseMs=measure(false);
        const auto with=measure(true);
        p.cpu=(baseMs+measure(false))*.5f;
        p.shadow=with;
        (void)sink;
    }
};

// Gloss runs during lit VXL projection. Compare the same eight models
// without a pose cache so both variants actually execute the shader.
struct VoxelField {
    static constexpr unsigned side=24, columns=side*side, height=12, stride=3+2*height;
    std::vector<std::uint8_t> bytes=std::vector<std::uint8_t>(columns*(8+stride));
    std::array<std::uint8_t,256> normals{};
    std::array<std::uint8_t,32*256> palette{};
    std::array<VoxelProjectionInput,8> models{};
    Dx11VoxelRaster raster;

    VoxelField() {
        palette.fill(1);
        for (unsigned i=0;i<columns;++i) {
            const unsigned start=i*stride, end=start+stride-1;
            std::memcpy(bytes.data()+4*i,&start,4);
            std::memcpy(bytes.data()+4*(i+columns),&end,4);
            auto* run=bytes.data()+8*columns+start;
            run[1]=run[stride-1]=height;
            for (unsigned z=0;z<height;++z) run[2+2*z]=1;
        }
        for (auto& model:models) {
            model.bytes=bytes;
            model.normalShades=normals;
            model.palette=palette;
            model.endTable=4*columns;
            model.columnData=8*columns;
            model.xCount=model.yCount=side;
            model.zCount=height;
            model.strideX=1;
            model.strideY=side;
            model.origin=(128u<<24)|(128u<<8);
            model.stepX=1u<<24;
            model.stepY=1u<<8;
            model.stepZ=0xffffff00u;
            model.lighting=true;
            model.normalType=1;
        }
    }
    bool Draw(ID3D11Device& device, ID3D11DeviceContext& context, bool gloss) {
        for (auto& model:models) model.gloss={0,0,1,float(gloss)};
        return raster.Project(device,context,models)!=nullptr;
    }
};

inline bool Measure(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& renderer,
    Field& field, float scale, RenderProfile& out, bool high)
{
    SceneColors888 colors;
    if (high && !field.CaptureColors(colors)) return false;
    ColorOutput888 output{colors,ColorOutput888::DefaultBudget};
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=W; desc.Height=H;
    desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target;
    ComPtr<ID3D11RenderTargetView> view;
    if (FAILED(device.CreateTexture2D(&desc,nullptr,&target)) ||
        FAILED(device.CreateRenderTargetView(target.Get(),nullptr,&view))) return false;
    Dx11SpriteRaster raster;
    Dx11Bloom bloom;
    constexpr RECT world{0,0,W,H};
    struct Restore {
        BloomSettings saved=Get_Bloom_Settings();
        ~Restore() { Set_Bloom_Settings(saved); }
    } restore;
    VoxelField voxels;
    constexpr int glossPass=1+int(Effect::Gloss), unlitPass=EffectCount+1;
    auto draw=[&](int pass) {
        if (pass==glossPass || pass==unlitPass) return voxels.Draw(device,context,pass==glossPass);
        const auto e=pass ? Effect(pass-1) : Effect::Count;
        field.Select(e);
        SpriteRasterInput input{W,H,{},{},field.commands,field.rows,field.bytes,field.tables};
        input.planes.color=field.base.data();
        input.planes.pitch=W*2;
        input.planes.world={0,0,W,H};
        auto& water=input.water;
        water.enabled=e==Effect::Water || e==Effect::Reflection;
        water.waves=1;
        water.reflection=e==Effect::Reflection ? .55f : 0;
        water.daylight=e==Effect::Day ? 0x909090 : 0;
        water.surface={float(e==Effect::Relief),float(e==Effect::AO),float(e==Effect::Clouds),
            0,e==Effect::SMAA};
        BloomSettings settings{};
        settings.enabled=e==Effect::Bloom;
        Set_Bloom_Settings(settings);
        RasterFailure failure{};
        auto* scene=raster.Render_Checked(device,context,input,failure,high ? &output : nullptr);
        if (!scene) return false;
        // A fallback is fine during play, but its timing would poison the
        // high-color cache. Discard the entire incomplete measurement.
        if (high) {
            if (output.status!=ColorStatus888::Ready || !output.view) return false;
            scene=output.view;
        }
        auto* emission=raster.Emission_View();
        auto* glow=emission ? bloom.Build(device,context,*emission,W,H,world,settings) : nullptr;
        if (settings.enabled && !glow) return false;
        const bool ok=renderer.Draw_Sprite_Scene(context,*view.Get(),W,H,*scene,W,H,{},glow,world,
            settings.intensity,emission,settings.exposure,0,raster.Bloom_Visibility_View(),raster.Water_View(),
            water,raster.Reflection_View(),{},high ? FrameSceneColor::BGRA8 : FrameSceneColor::RGB565);
        context.OMSetRenderTargets(0,nullptr,nullptr);
        return ok;
    };
    // A single fenced batch at calibration, never wait during play. Warm
    // each variant before measuring so shader creation is outside the span.
    constexpr int variants=EffectCount+2, passes=variants*3;
    ComPtr<ID3D11Query> disjoint,marks[passes][2];
    D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT};
    if (FAILED(device.CreateQuery(&q,&disjoint))) return false;
    q.Query=D3D11_QUERY_TIMESTAMP;
    for (auto& pair : marks) for (auto& mark : pair)
        if (FAILED(device.CreateQuery(&q,&mark))) return false;
    bool ok=true;
    context.Begin(disjoint.Get());
    for (int i=0;i<passes;++i) {
        const int e=i%variants;
        if (i<variants && !draw(e)) { ok=false; break; }
        context.End(marks[i][0].Get());
        ok=draw(e);
        context.End(marks[i][1].Get());
        if (!ok) break;
    }
    context.End(disjoint.Get());
    if (!ok) return false;
    context.Flush();
    const auto until=Clock::now()+std::chrono::milliseconds(450);
    auto read=[&](ID3D11Query* query, auto& data) {
        do {
            const auto hr=context.GetData(query,&data,sizeof(data),D3D11_ASYNC_GETDATA_DONOTFLUSH);
            if (hr!=S_FALSE) return hr==S_OK;
            Sleep(1);
        } while (Clock::now()<until);
        return false;
    };
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT timing{};
    if (!read(disjoint.Get(),timing) || timing.Disjoint || !timing.Frequency) return false;
    RenderProfile measured=out;
    float spans[passes]{};
    for (int i=0;i<passes;++i) {
        UINT64 a{},b{};
        if (!read(marks[i][0].Get(),a) || !read(marks[i][1].Get(),b) || b<=a) return false;
        spans[i]=float(double(b-a)*1000*scale/timing.Frequency);
    }
    auto median=[&](int i) {
        const float a=spans[i], b=spans[i+variants], c=spans[i+2*variants];
        return std::clamp(c,(std::min)(a,b),(std::max)(a,b));
    };
    for (int i=0;i<=EffectCount;++i) {
        const float ms=median(i);
        if (i==0) measured.gpu=ms;
        else {
            float baseline=i==glossPass ? median(unlitPass) : measured.gpu;
            if (Effect(i-1)==Effect::Reflection) baseline+=measured.cost[int(Effect::Water)];
            measured.cost[i-1]=(std::max)(0.f,ms-baseline);
        }
    }
    out=measured;
    return true;
}

// Per-user, local estimates only. A cache miss never prevents game startup.
struct Cache {
    // Keep the legacy record layout and filename. The two versions cannot
    // validate each other even if the files are copied or renamed.
    static constexpr unsigned HighVersion=4;
    explicit Cache(bool high=false) : version(high ? HighVersion : 3u) {}
    const wchar_t* FileName() const noexcept {
        return version==HighVersion ? L"\\renderer888.bin" : L"\\renderer.bin";
    }
    unsigned version, width{}, height{}, vendor{}, device{}, sub{}, driverLo{}, driverHi{};
    int cpu[4]{};
    RenderProfile p{};
    bool Matches(const Cache& other, bool gpu) const noexcept {
        return !std::memcmp(this,&other,offsetof(Cache,p)) && other.Valid(gpu);
    }
    bool Valid(bool gpu) const noexcept {
        const auto valid=[](float v){ return v>=0 && v<1000; };
        if (!(p.cpu>0) || !valid(p.cpu) || !valid(p.shadow) || !valid(p.gpu) || (gpu && !p.gpu)) return false;
        for (float v:p.cost) if (!valid(v)) return false;
        return true;
    }
};

// DX9/GDI require no DXGI adapter or driver-specific cache. Reuse the
// software measurements within the same window and resolution.
inline bool ConfigureCpu(unsigned width, unsigned height) noexcept
{
    auto& budget = renderBudget;
    budget.useGPU = false;
    budget.Path(false);
    if (budget.width == width && budget.height == height && budget.profile.cpu > 0) return true;
    budget.Restart();
    budget.profile = {};
    budget.width = width;
    budget.height = height;
    if (!width || !height || width > 16384 || height > 16384) return false;
    try {
        Field field;
        field.Cpu(budget.profile, float(width) * height / (W * H));
    } catch (const std::bad_alloc&) {}
    return false;
}

inline bool Configure(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& renderer,
    unsigned width, unsigned height, bool software, bool cache=true) noexcept
{
    auto& state=renderBudget;
    state.Restart();
    state.width=width; state.height=height;
    const bool capable=!software && device.GetFeatureLevel()>=D3D_FEATURE_LEVEL_11_0;
    const bool testGPU=capable && state.requested!=RenderMode::CPU;
    state.profile={};
    state.useGPU=testGPU;
    state.Path(testGPU);
    if (!width || !height || width>16384 || height>16384) return false;
    try {
        const bool high=testGPU && requestRgb888;
        Cache info(high);
        info.width=width; info.height=height;
        __cpuid(info.cpu,1);
        info.cpu[1]&=0x00ffffff; // Ignore the executing core's APIC id.
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter1> adapter;
        ComPtr<IDXGIAdapter> base;
        DXGI_ADAPTER_DESC1 desc{};
        LARGE_INTEGER driver{};
        wchar_t path[MAX_PATH]{};
        const DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",path,MAX_PATH);
        const bool disk=cache && len && len<MAX_PATH-40 &&
            SUCCEEDED(device.QueryInterface(IID_PPV_ARGS(&dxgi))) &&
            SUCCEEDED(dxgi->GetAdapter(&base)) && SUCCEEDED(base.As(&adapter)) &&
            SUCCEEDED(adapter->GetDesc1(&desc)) &&
            SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&driver));
        bool hit=false;
        if (disk) {
            info.vendor=desc.VendorId; info.device=desc.DeviceId; info.sub=desc.SubSysId;
            info.driverLo=driver.LowPart; info.driverHi=driver.HighPart;
            wcscat_s(path,L"\\YR-x64");
            CreateDirectoryW(path,nullptr);
            wcscat_s(path,info.FileName());
            FILE* file{};
            if (!_wfopen_s(&file,path,L"rb")) {
                Cache old{};
                hit=std::fread(&old,sizeof old,1,file)==1 &&
                    info.Matches(old,testGPU);
                if (hit) info.p=old.p;
                std::fclose(file);
            }
        }
        if (!hit) {
            const float scale=float(width)*float(height)/(W*H);
            Field field;
            field.Cpu(info.p,scale);
            if (testGPU) Measure(device,context,renderer,field,scale,info.p,high);
            if (disk && info.Valid(testGPU)) {
                FILE* file{};
                if (!_wfopen_s(&file,path,L"wb")) {
                    std::fwrite(&info,sizeof info,1,file);
                    std::fclose(file);
                }
            }
        }
        if (info.Valid(false)) state.profile=info.p;
        state.useGPU=state.profile.ChooseGPU(state.requested,capable,state.budget);
        state.Path(state.useGPU);
        return hit;
    } catch (const std::bad_alloc&) { return false; }
}
} // namespace YR::Display::RenderProbe
