// SPDX-License-Identifier: GPL-3.0-or-later
#include "../render_probe.h"
#include <charconv>
#include <cwchar>
#include <cstring>
#include <limits>
#include "../lighting_controls.h"
#include "../../game/performance_hud.h"
using namespace YR::Display;
#define REQUIRE(test) do { if (!(test)) { std::fprintf(stderr,"FAIL %d %s\n",__LINE__,#test); return 1; } } while (false)
int main(int argc,char** argv) {
    REQUIRE(ParseRenderer("cPu")==RenderMode::CPU && ParseRenderer("GPU")==RenderMode::GPU);
    REQUIRE(ParseRenderer("GPU.Low")==RenderMode::Auto);
    RenderProfile slow{6,1,26};
    REQUIRE(!slow.ChooseGPU(RenderMode::Auto,true,16));
    REQUIRE(!slow.ChooseGPU(RenderMode::GPU,false,16));
    REQUIRE(slow.ChooseGPU(RenderMode::GPU,true,16));
    REQUIRE(!slow.ChooseGPU(RenderMode::CPU,true,16));
    // Relaxing the frame cap must not hide a large CPU advantage.
    REQUIRE(!slow.ChooseGPU(RenderMode::Auto,true,33));
    RenderBudget selection;
    selection.profile = {3.82f,0,7.50f};
    selection.SelectPath(true);
    REQUIRE(!selection.useGPU && !selection.actualGPU && !selection.Enhancements());
    REQUIRE(!std::strcmp(selection.decision,"cpu-advantage"));
    selection.requested = RenderMode::GPU;
    selection.SelectPath(true);
    REQUIRE(selection.useGPU && selection.actualGPU && selection.Enhancements());
    selection.SelectPath(false);
    REQUIRE(!selection.useGPU && !selection.actualGPU && !std::strcmp(selection.decision,"no-hardware"));
    selection.requested = RenderMode::Auto;
    selection.profile = {2.31f,0,0.86f};
    selection.SelectPath(true);
    REQUIRE(selection.useGPU && selection.actualGPU && selection.Enhancements());
    REQUIRE((!RenderProfile{3.73f,0,8.21f}.ChooseGPU(RenderMode::Auto,true,16)));
    REQUIRE((RenderProfile{4,0,6}.ChooseGPU(RenderMode::Auto,true,16)));
    REQUIRE((RenderProfile{0.5f,0,1.49f}.ChooseGPU(RenderMode::Auto,true,16)));
    REQUIRE((!RenderProfile{0.5f,0,1.50f}.ChooseGPU(RenderMode::Auto,true,16)));
    REQUIRE((RenderProfile{0,0,27}.ChooseGPU(RenderMode::Auto,true,16)));
    REQUIRE((RenderProfile{6,0,0}.ChooseGPU(RenderMode::Auto,true,16)));
    REQUIRE((RenderProfile{6,0,std::numeric_limits<float>::quiet_NaN()}.ChooseGPU(RenderMode::Auto,true,16)));
    std::puts("PASS automatic battle path: CPU 3.82 vs GPU 7.50 ms at 60 Hz, thresholds, overrides, unavailable adapter");
    RenderBudget budget;
    REQUIRE(budget.Predict(Effect::Water,false,false,true,0).current<0);
    budget.profile.gpu=5;
    budget.profile.cost[int(Effect::Water)]=2;
    budget.profile.cost[int(Effect::Reflection)]=3;
    budget.SetTarget(YR::PerfHud::SpeedTarget(1));
    auto on=budget.Predict(Effect::Water,false,false,true,0);
    REQUIRE(on.current==30 && on.projected==60 && on.changeTenths==300 && !on.disabling && on.target==60);
    REQUIRE(budget.Predict(Effect::Reflection,false,false,false,0)==on);
    auto off=budget.Predict(Effect::Water,true,true,true,5);
    REQUIRE(off.current==60 && off.projected==30 && off.changeTenths==-300 && off.disabling);
    REQUIRE(budget.Predict(Effect::Reflection,true,true,true,5).projected==42);
    budget.SetTarget(YR::PerfHud::SpeedTarget(2));
    REQUIRE(budget.Predict(Effect::Water,true,true,true,5).current==30);
    budget.Sample(20); budget.Sample(20); budget.Sample(20);
    budget.SetTarget(45);
    auto net=budget.Predict(Effect::Water,false,false,true,0);
    REQUIRE(net.current==90 && net.target==45 && net.warning && net.projected>100);
    budget.SetTarget(43);
    REQUIRE(budget.Predict(Effect::Water,true,true,true,0).current==86);
    budget.SetTarget(YR::PerfHud::SpeedTarget(0),true);
    REQUIRE(budget.Predict(Effect::Water,true,true,true,0).unlimited);
    budget.Restart();
    budget.Sample(1); budget.Sample(1); budget.Sample(1);
    auto clipped=budget.Predict(Effect::Water,true,true,true,5);
    REQUIRE(clipped.projected==0 && clipped.changeTenths==-60);
    LightingPanel panel;
    panel.Configure(true,1);
    sunLight.enabled=sunLight.shadows=sunLight.automatic=true;
    waterSettings.Configure(true,1,1,.5f);
    surfaceSettings={1,1,1,1,true};
    Set_Bloom_Settings(BloomSettings{true});
    panel.Toggle();
    auto saved=panel.Current();
    panel.ApplyLimits(1,true);
    REQUIRE(!panel.local && !sunLight.shadows && !sunLight.enabled && !sunLight.automatic);
    REQUIRE(!waterSettings.enabled && !surfaceSettings.clouds && surfaceSettings.Ground() && bloomSettings.enabled);
    panel.page=2; panel.row=3; panel.Set(14);
    REQUIRE(!waterSettings.enabled && !panel.pending);
    panel.ApplyLimits(0,true);
    REQUIRE(!surfaceSettings.Ground() && !bloomSettings.enabled && surfaceSettings.smaa && surfaceSettings.metal);
    panel.page=1; panel.row=2; panel.Adjust(1);
    REQUIRE(!panel.pending && !bloomSettings.enabled);
    panel.page=3; panel.row=4; panel.Set(0);
    int writes=0;
    REQUIRE(panel.SaveChanges(saved,[&](const char* k,const char*){++writes; return !std::strcmp(k,"SMAA");}));
    REQUIRE(writes==1);
    panel.Reset();
    REQUIRE(!bloomSettings.enabled && !waterSettings.enabled && surfaceSettings.smaa);
    panel.ApplyLimits(2,true);
    REQUIRE(panel.local && sunLight.enabled && sunLight.shadows && sunLight.automatic && waterSettings.enabled);
    REQUIRE(surfaceSettings.clouds && surfaceSettings.Ground() && bloomSettings.enabled);
    {
        REQUIRE(ControlEffect(26)==Effect::Clouds && ControlEffect(29)==Effect::Clouds && ControlEffect(30)==Effect::Clouds);
        panel.page=3; panel.row=5; panel.Set(11);
        REQUIRE(panel.Count()==7 && surfaceSettings.cloudEnabled && surfaceSettings.clouds==0.55f);
        panel.row=6; panel.Set(40);
        REQUIRE(surfaceSettings.cloudSpeed==2.f);
        panel.row=2; panel.Set(0);
        REQUIRE(!surfaceSettings.Clouds() && surfaceSettings.clouds==0.55f);
        int cloudWrites=0;
        REQUIRE(panel.SaveChanges(saved,[&](const char* key,const char* value) {
            if (!std::strcmp(key,"CloudShadow.Opacity") && !std::strcmp(value,"0.55")) cloudWrites|=1;
            if (!std::strcmp(key,"CloudShadow.Speed") && !std::strcmp(value,"2")) cloudWrites|=2;
            if (!std::strcmp(key,"CloudShadow.Enabled") && !std::strcmp(value,"no")) cloudWrites|=4;
            return true;
        }));
        REQUIRE(cloudWrites==7);
        panel.ApplyLimits(1,true);
        REQUIRE(!surfaceSettings.Clouds());
        panel.ApplyLimits(2,true);
        REQUIRE(!surfaceSettings.cloudEnabled && surfaceSettings.clouds==0.55f && surfaceSettings.cloudSpeed==2.f);
        panel.row=2; panel.Set(1);
        REQUIRE(surfaceSettings.Clouds()==0.55f);
        panel.row=5; panel.Set(0);
        REQUIRE(surfaceSettings.cloudEnabled && !surfaceSettings.Clouds());
        panel.row=2; panel.Set(0); panel.Set(1);
        REQUIRE(surfaceSettings.cloudEnabled && !surfaceSettings.clouds);
        panel.Reset();
        REQUIRE(surfaceSettings.Clouds()==1 && surfaceSettings.cloudSpeed==1);
    }
    renderBudget.profile=slow;
    renderBudget.profile.cost[int(Effect::Day)]=2;
    panel.page=0; panel.row=6;
    REQUIRE(panel.EstimateCost().disabling && !panel.EstimateCost().changeTenths);
    panel.Set(0);
    REQUIRE(!panel.EstimateCost().disabling && !panel.EstimateCost().changeTenths);
    sunLight.enabled=sunLight.shadows=false;
    REQUIRE(panel.EstimateCost().changeTenths==120);
    panel.Set(1);
    REQUIRE(sunLight.enabled);
    sunLight.shadows=true;
    renderBudget.profile.cost[int(Effect::Bloom)]=8;
    panel.page=1; panel.row=0; panel.Set(0);
    REQUIRE(panel.EstimateCost().warning && panel.EstimateCost().changeTenths==480);
    panel.Set(1);
    REQUIRE(bloomSettings.enabled && panel.EstimateCost().warning && panel.EstimateCost().changeTenths==-480);
    renderBudget.Path(false);
    panel.ApplyLimits(2,false);
    REQUIRE(!renderBudget.Enhancements() && !panel.open && !renderBudget.observing);
    REQUIRE(!bloomSettings.enabled && !surfaceSettings.smaa && !sunLight.shadows);
    const auto retained=panel.Requested();
    REQUIRE(retained.sun.shadows && retained.bloom.enabled && retained.surface.smaa);
    panel.page=0; panel.row=4;
    panel.Toggle();
    panel.Set(1);
    panel.Reset();
    REQUIRE(!panel.open && !panel.Available(4) && !sunLight.shadows && panel.EstimateCost().current==-1);
    renderBudget.Path(true);
    renderBudget.requested=RenderMode::CPU;
    REQUIRE(!renderBudget.Enhancements());
    renderBudget.requested=RenderMode::Auto;
    panel.ApplyLimits(2,true);
    REQUIRE(bloomSettings.enabled && surfaceSettings.smaa && sunLight.shadows);
    // Opening the weather tab is opt-in. A failed edit must not change
    // client values or mark unrelated settings for persistence.
    LightingPanel ui;
    REQUIRE(ui.Tabs()==4);
    YR_WeatherOptionsV1 initial{YR_WEATHER_AUTO,YR_WEATHER_FLAGS,1427,YR_WEATHER_FLAGS};
    REQUIRE(weatherPanel.Bind(8,"Aurora",initial,[](const YR_WeatherOptionsV1& v) noexcept {
        return v.mode!=YR_WEATHER_STORM;
    }));
    ui.Toggle();
    ui.Layout(0,0,480,440,16);
    REQUIRE(ui.Tabs()==5 && ui.width>0);
    ui.Press(ui.x+ui.width-5,ui.y+ui.step+1);
    REQUIRE(ui.Weather() && ui.Count()==12 && ui.Value(7)==1427 && !ui.pending);
    ui.Layout(0,0,480,440,16);
    REQUIRE(ui.height>0 && ui.Top()+ui.step*(ui.Count()+3)<=ui.y+ui.height);
    for (int i=8;i<ui.Count();++i) {
        REQUIRE(ui.Available(i) && ui.Value(i)==1);
        ui.Press(ui.Track(),ui.Top()+ui.step*i+2);
        REQUIRE(!ui.Value(i) && ui.Value(7)==1427);
        ui.Press(ui.Track(),ui.Top()+ui.step*i+2);
        REQUIRE(ui.Value(i)==1);
    }
    ui.pending=false;
    REQUIRE(ui.EstimateCost().current<0);
    ui.Press(ui.x+ui.width-15,ui.Top()+2);
    REQUIRE(ui.Position(0)==YR_WEATHER_CLEAR && ui.pending);
    ui.Press(ui.Track()+5,ui.Top()+2);
    REQUIRE(ui.Position(0)==YR_WEATHER_AUTO);
    ui.Press(ui.Track(),ui.Top()+2,-1);
    REQUIRE(ui.Position(0)==YR_WEATHER_SNOWFALL);
    ui.Set(YR_WEATHER_STORM);
    REQUIRE(weatherPanel.failed && ui.Position(0)==YR_WEATHER_SNOWFALL);
    ui.Press(ui.Track()+5,ui.Top()+ui.step+2);
    REQUIRE(!weatherPanel.failed && !ui.Value(1));
    int changes=0;
    bool matched=true;
    REQUIRE(weatherPanel.SaveChanges([&](const char* section,const char* key,const char* value) {
        ++changes;
        matched&=!std::strcmp(section,"Aurora") &&
            ((!std::strcmp(key,"Weather") && !std::strcmp(value,"Snowfall")) ||
            (!std::strcmp(key,"Rain") && !std::strcmp(value,"No")));
        return true;
    }));
    REQUIRE(matched && changes==2 && weatherPanel.saved.full_ticks==1427);
    LightingPanel::Snapshot unrelated{};
    REQUIRE(ui.SaveChanges(unrelated,[](auto,auto){return false;}) && !ui.pending);
    ui.Press(ui.End(),ui.Top()+ui.step*7+2);
    REQUIRE(ui.Value(7)==1000000 && ui.dragging);
    ui.dragging=false;
    REQUIRE(!weatherPanel.SaveChanges([](auto,auto,auto){return false;}));
    REQUIRE(weatherPanel.saveFailed && weatherPanel.saved.full_ticks==1427);
    ui.Reset();
    REQUIRE(ui.Position(0)==YR_WEATHER_AUTO && ui.Value(1)==1 && ui.Value(7)==1427);
    REQUIRE(weatherPanel.SaveChanges([](auto,auto,auto){return true;}) && !weatherPanel.saveFailed);
    weatherPanel.options.available=YR_WEATHER_PRECIPITATION|YR_WEATHER_WETNESS;
    ui.row=7;
    ui.Set(0);
    REQUIRE(!ui.Available(7) && ui.Value(7)==1427);
    ui.ApplyLimits(2,false);
    REQUIRE(!ui.Available(0) && !ui.open);
    ui.ApplyLimits(2,true);
    ui.Toggle();
    weatherPanel={};
    ui.Layout(0,0,480,440,16);
    REQUIRE(ui.Tabs()==4 && !ui.page && !ui.row && !ui.dragging);
    ui.Toggle();
    if (argc<2) return 0;
    D3D_DRIVER_TYPE driver=D3D_DRIVER_TYPE_WARP;
    RenderProbe::ComPtr<IDXGIAdapter> adapter;
    if (argc==3 && !strcmp(argv[1],"--adapter")) {
        unsigned index{};
        const auto* end=argv[2]+std::strlen(argv[2]);
        const auto parsed=std::from_chars(argv[2],end,index);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end) return 2;
        RenderProbe::ComPtr<IDXGIFactory> factory;
        DXGI_ADAPTER_DESC desc{};
        if (FAILED(CreateDXGIFactory(IID_PPV_ARGS(&factory))) ||
            FAILED(factory->EnumAdapters(index,&adapter)) || FAILED(adapter->GetDesc(&desc))) return 77;
        std::printf("Adapter %u: %ls\n",index,desc.Description);
        driver=D3D_DRIVER_TYPE_UNKNOWN;
    } else if (argc==2 && !strcmp(argv[1],"hardware")) driver=D3D_DRIVER_TYPE_HARDWARE;
    else if (argc!=2 || strcmp(argv[1],"warp")) return 2;
    RenderProbe::ComPtr<ID3D11Device> device;
    RenderProbe::ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(adapter.Get(),driver,nullptr,
        0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)) || device->GetFeatureLevel()<D3D_FEATURE_LEVEL_11_0)
        return 77;
    Dx11FrameRenderer renderer;
    REQUIRE(SUCCEEDED(renderer.Initialize(*device.Get())));
    RenderProbe::Field field;
    REQUIRE(field.tables[257]==0x2210 && field.tables[513]==0xff80);
    SceneColors888 colors;
    REQUIRE(field.CaptureColors(colors));
    REQUIRE(colors.Colors()[257].Color()==RenderProbe::Field::land);
    REQUIRE(colors.Colors()[513].Color()==RenderProbe::Field::object);
    RenderProbe::Cache legacy(false), high(true);
    REQUIRE(legacy.version!=high.version && std::wcscmp(legacy.FileName(),high.FileName())!=0);
    high.p.cpu=high.p.gpu=1.f;
    REQUIRE(high.Matches(high,true) && !legacy.Matches(high,true));
    high.p.gpu=0.f;
    REQUIRE(!high.Matches(high,true) && high.Matches(high,false));
    RenderProfile p;
    field.Cpu(p,9);
    REQUIRE(RenderProbe::Measure(*device.Get(),*context.Get(),renderer,field,9,p,false));
    REQUIRE(p.cpu>0 && p.gpu>0 && bloomSettings.enabled);
    std::printf("565 GPU %.2f ms\n",p.gpu);
    p.gpu=0;
    field.tables[0]=1; // Invalid shade row. Do not accept a 565 timing for 888.
    REQUIRE(!RenderProbe::Measure(*device.Get(),*context.Get(),renderer,field,9,p,true));
    REQUIRE(!p.gpu && bloomSettings.enabled);
    field.tables[0]=0;
    REQUIRE(RenderProbe::Measure(*device.Get(),*context.Get(),renderer,field,9,p,true));
    REQUIRE(p.cpu>0 && p.gpu>0 && bloomSettings.enabled);
    std::printf("CPU %.2f shadow %.2f 888 GPU %.2f\n",p.cpu,p.shadow,p.gpu);
    for (auto cost:p.cost) std::printf(" %.3f",cost);
    return 0;
}
