// SPDX-License-Identifier: GPL-3.0-or-later
#include "../render_probe.h"
#include "../lighting_controls.h"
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
    REQUIRE(slow.ChooseGPU(RenderMode::Auto,true,33));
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
    renderBudget.profile=slow;
    renderBudget.profile.cost[int(Effect::Bloom)]=8;
    panel.page=1; panel.row=0; panel.Set(0);
    REQUIRE(panel.EstimateCost().warning);
    panel.Set(1);
    REQUIRE(bloomSettings.enabled && panel.EstimateCost().warning);
    renderBudget.Path(false);
    panel.ApplyLimits(2,false);
    REQUIRE(!bloomSettings.enabled && !surfaceSettings.smaa && sunLight.shadows);
    panel.page=0; panel.row=4;
    REQUIRE(panel.EstimateCost().extra==10 && !panel.EstimateCost().warning);
    panel.ApplyLimits(2,true);
    REQUIRE(bloomSettings.enabled && surfaceSettings.smaa);
    panel.Toggle();
    if (argc<2) return 0;
    const bool warp=!strcmp(argv[1],"warp");
    RenderProbe::ComPtr<ID3D11Device> device;
    RenderProbe::ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr,warp? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,nullptr,
        0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)) || device->GetFeatureLevel()<D3D_FEATURE_LEVEL_11_0)
        return 77;
    Dx11FrameRenderer renderer;
    REQUIRE(SUCCEEDED(renderer.Initialize(*device.Get())));
    RenderProbe::Field field;
    RenderProfile p;
    field.Cpu(p,9);
    REQUIRE(RenderProbe::Measure(*device.Get(),*context.Get(),renderer,field,9,p));
    REQUIRE(p.cpu>0 && p.gpu>0 && bloomSettings.enabled);
    std::printf("CPU %.2f shadow %.2f GPU %.2f\n",p.cpu,p.shadow,p.gpu);
    for (auto cost:p.cost) std::printf(" %.3f",cost);
    return 0;
}
