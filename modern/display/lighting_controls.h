// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bloom_settings.h"
#include "render_budget.h"
#include "local_lights.h"
#include "water_settings.h"
#include "weather_controls.h"
#include <chrono>
#include <charconv>

namespace YR::Display {

struct SunLight {
    bool enabled{};
    int minutes = 720;
    bool shadows{};
    float opacity = 0.45f;

    bool automatic{};
    static constexpr int maxSpeed = 96; // quarter steps, 0.25x .. 24x
    int speed = 4;
    int startMinutes = 720;
    int lastFrame{}, fraction{};

    void SetTime(int value) noexcept
    {
        startMinutes = minutes = value;
        fraction = 0;
    }
    void SetSpeed(float value) noexcept
    {
        speed = std::isfinite(value) ? int(std::clamp(value,0.25f,maxSpeed/4.f)*4.f+0.5f) : 4;
    }
    void Begin(int frame) noexcept
    {
        lastFrame = frame;
        SetTime(startMinutes);
    }
    void Update(int frame) noexcept
    {
        // One local minute per 60 simulation ticks at 1x. A repeated frame
        // costs nothing and skipped frames (including replay seeks) catch up
        // in one operation. No wall clock, simulation writes or save state.
        if (frame == lastFrame) return;
        const auto delta = static_cast<long long>(frame) - lastFrame;
        lastFrame = frame;
        if (!automatic) return;
        constexpr int units = 4*60, day = 1440*units;
        int phase = int((minutes*units + fraction + delta*speed) % day);
        if (phase < 0) phase += day;
        minutes = phase / units;
        fraction = phase % units;
    }
    // Share a direction across five clock minutes to bound projection churn.
    float ShadowOpacity() const noexcept {
        // Diffuse skylight keeps a small contact shadow even in an overcast sky.
        return opacity*(0.13f+0.87f*weatherSun);
    }
    int ShadowMinutes() const noexcept { return minutes - minutes%5; }

    // White at noon, warm at dawn and dusk.
    unsigned Tint() const noexcept
    {
        if (!enabled || minutes == 720) return 0;
        const float day = std::clamp(1.f - std::abs(minutes - 720) / 360.f, 0.f, 1.f);
        const float twilight = std::clamp(1.f - std::abs(minutes - 720) / 480.f, 0.f, 0.25f) * 4.f;
        const auto channel = [&](float dark, float horizon) {
            const float base = dark + (horizon-dark)*twilight;
            return unsigned(base + (255-base)*day + 0.5f);
        };
        return (channel(95,245)<<16) | (channel(119,171)<<8) | channel(168,125);
    }
};
inline thread_local SunLight sunLight;

// Spend at most one facade and one stable pose on each of the last eleven
// simulation ticks. A seek, manual change or missed slot is handled on demand.
struct ShadowSchedule {
    int frame{}, clock=-1, next=-1;
    bool facade{}, pose{};
    void Begin(const SunLight& sun) noexcept
    {
        const int current=sun.ShadowMinutes();
        if (clock==current && frame==sun.lastFrame) return;
        const bool consecutive=clock==current && static_cast<long long>(frame)+1==sun.lastFrame;
        clock=current;
        frame=sun.lastFrame;
        const int remaining=(current+5-sun.minutes)*240-sun.fraction;
        facade=pose=consecutive && sun.shadows && sun.opacity>0 && sun.automatic &&
            sun.speed>0 && remaining<=11*sun.speed;
        next=(current+5)%1440;
    }
};

struct LightingPanel {
    struct Item { const char* key; const wchar_t* name; int maximum; int scale; };
    static constexpr int rows = 8;
    static constexpr int maxRows=WeatherPanel::rowCount;
    static constexpr Item pages[][maxRows] = {
        {{"YRHUD:Lights",L"Local lights",1,1},{"YRHUD:Strength",L"Strength",60,20},{"YRHUD:Daylight",L"Daylight",1,1},{"YRHUD:Time",L"Time",95,4},
         {"YRHUD:Shadows",L"Shadows",1,1},{"YRHUD:Opacity",L"Opacity",20,20},{"YRHUD:AutoTime",L"Auto time",1,1},{"YRHUD:TimeSpeed",L"Time speed",SunLight::maxSpeed-1,4}},
        {{"YRHUD:Bloom",L"Bloom",1,1},{"YRHUD:Intensity",L"Intensity",80,20},{"YRHUD:Threshold",L"Threshold",320,20},{"YRHUD:Knee",L"Knee",160,20},
         {"YRHUD:Exposure",L"Exposure",160,20},{"YRHUD:Levels",L"Levels",5,1}},
        {{"YRHUD:Water",L"Water",1,1},{"YRHUD:Waves",L"Waves",40,20},{"YRHUD:Speed",L"Speed",80,20},{"YRHUD:Reflection",L"Reflection",20,20}},
        {{"YRHUD:Relief",L"Relief",20,20},{"YRHUD:AO",L"Terrain AO",20,20},{"YRHUD:Clouds",L"Clouds",1,1},{"YRHUD:Gloss",L"VXL gloss",20,20},{"YRHUD:SMAA",L"SMAA",1,1},
         {"YRHUD:CloudOpacity",L"Cloud opacity",20,20},{"YRHUD:CloudSpeed",L"Cloud speed",80,20}},
        {{"YRHUD:WeatherMode",L"Weather mode",YR_WEATHER_MODES-1,1},
         {"YRHUD:Precipitation",L"Rain / snow",1,1},{"YRHUD:Splashes",L"Splashes",1,1},
         {"YRHUD:Wetness",L"Wet surfaces",1,1},{"YRHUD:WetReflection",L"Wet reflection",1,1},
         {"YRHUD:SnowCover",L"Snow cover",1,1},{"YRHUD:BuildingSnow",L"Roof snow",1,1},
         {"YRHUD:SnowFrames",L"Snow ticks",WeatherPanel::lastTick,1},
         {"YRHUD:Lightning",L"Lightning",1,1},{"YRHUD:Thunder",L"Thunder",1,1},
         {"YRHUD:Ricochets",L"Ricochets",1,1},{"YRHUD:Blood",L"Blood drops",1,1}}
    };
    static constexpr int weatherTab=4;
    int Tabs() const noexcept { return weatherTab + int(weatherPanel.owner!=0); }
    bool Weather() const noexcept { return page==weatherTab; }
    bool Available(int i) const {
        return Weather() ? hardware && weatherPanel.Available(i) : Allowed(ControlEffect(page*rows+i));
    }
    std::uint64_t weatherOwner{};
    YR_WeatherOptionsV1 weatherBefore{};
    bool open{}, held{}, dragging{};
    int x{}, y{}, width{}, height{}, step{}, page{}, row{};
    bool local{};
    float strength = 1;
    struct Snapshot {
        bool local;
        float strength;
        SunLight sun;
        BloomSettings bloom;
        bool water;
        float waves, rate, reflection;
        SurfaceSettings surface;
    } before{}, retained{};
    int detail = 2;
    bool hardware = true;
    bool Allowed(Effect e) const {
        return hardware && detail >= RequiredDetail(e);
    }
    // Preserve settings hidden by the current detail level or renderer.
    // Only the effective values reach the game and the render queues.
    Snapshot Requested() const {
        auto v=Current();
        if (!Allowed(Effect::Lights)) {
            v.local=retained.local;
            v.sun.enabled=retained.sun.enabled;
            v.sun.automatic=retained.sun.automatic;
            v.water=retained.water;
            v.surface.clouds=retained.surface.clouds;
            v.surface.cloudEnabled=retained.surface.cloudEnabled;
        }
        if (!Allowed(Effect::Shadows)) v.sun.shadows=retained.sun.shadows;
        if (!Allowed(Effect::Bloom)) {
            v.bloom.enabled=retained.bloom.enabled;
            v.surface.relief=retained.surface.relief;
            v.surface.ao=retained.surface.ao;
        }
        if (!hardware) {
            v.surface.metal=retained.surface.metal;
            v.surface.smaa=retained.surface.smaa;
        }
        return v;
    }
    void ApplyLimits(int level, bool gpu) {
        if (detail==level && hardware==gpu) return;
        retained=Requested();
        detail=level;
        hardware=gpu;
        Configure(Allowed(Effect::Lights) && retained.local, retained.strength);
        sunLight.enabled=Allowed(Effect::Day) && retained.sun.enabled;
        sunLight.automatic=Allowed(Effect::Day) && retained.sun.automatic;
        sunLight.shadows=Allowed(Effect::Shadows) && retained.sun.shadows;
        waterSettings.enabled=Allowed(Effect::Water) && retained.water;
        bloomSettings.enabled=Allowed(Effect::Bloom) && retained.bloom.enabled;
        surfaceSettings=retained.surface;
        if (!Allowed(Effect::Clouds)) { surfaceSettings.clouds=0; surfaceSettings.cloudEnabled=false; }
        if (!Allowed(Effect::Relief)) surfaceSettings.relief=surfaceSettings.ao=0;
        if (!hardware) {
            surfaceSettings.smaa=false;
            surfaceSettings.metal=0;
            if (open) Toggle();
        }
        dragging=false;
        renderBudget.Restart();
    }
    RenderBudget::Estimate EstimateCost() const {
        if (Weather()) return {}; // No measured model for extension controls.
        const auto effect=ControlEffect(page*rows+row);
        if (!Allowed(effect)) return {};
        const bool water=waterSettings.enabled.load();
        const bool reflects=waterSettings.reflection.load()>0;
        const bool enabled[EffectCount]={local, sunLight.enabled, sunLight.shadows,
            bloomSettings.enabled.load(), water, water && reflects, surfaceSettings.relief>0,
            surfaceSettings.ao>0,surfaceSettings.Clouds()>0,surfaceSettings.metal>0,surfaceSettings.smaa};
        float sum=0;
        // Fixed UI controls only, until live frame samples are ready.
        if (renderBudget.samples<3)
            for (int i=0;i<EffectCount;++i) if (enabled[i]) sum+=renderBudget.Cost(Effect(i));
        // Stopping the clock leaves daylight and shadows running. Starting
        // it only brings up the daylight pass if neither is already active.
        if (page==0 && row>=6) {
            const bool activate=!sunLight.automatic && !sunLight.enabled && !sunLight.shadows;
            return renderBudget.Preview(sunLight.automatic,activate ? renderBudget.Cost(Effect::Day) : 0,sum);
        }
        return renderBudget.Predict(effect,enabled[int(effect)],water,reflects,sum);
    }
    using Clock = std::chrono::steady_clock;
    Clock::time_point changedAt{};
    bool pending{}, videoPending{};
    void Edited(bool video=true) noexcept {
        renderBudget.Restart();
        videoPending=video || (pending && videoPending);
        pending=true;
        changedAt=Clock::now();
    }
    bool ReadyToSave() const noexcept
    {
        return pending && !held && !dragging &&
            (!open || Clock::now()-changedAt >= std::chrono::milliseconds(300));
    }
    Snapshot Current() const
    {
        return {local,strength,sunLight,Get_Bloom_Settings(),waterSettings.enabled.load(),
            waterSettings.waves.load(),waterSettings.speed.load(),waterSettings.reflection.load(),surfaceSettings};
    }
    // Only commit changed controls, including switches enabled implicitly by a slider.
    // The simulation clock advances independently of the user's selected start hour.
    template<class Write>
    bool SaveChanges(Snapshot& saved, Write write)
    {
        if (!pending) return true;
        if (!videoPending) { pending=false; return true; }
        const auto now=Requested();
        bool ok=true;
        const auto put=[&](const char* key, auto oldValue, auto value) {
            if (oldValue==value) return;
            char text[32]{};
            if constexpr (std::is_same_v<decltype(value),bool>) {
                if (!write(key,value ? "yes" : "no")) ok=false;
            } else {
                const auto result=std::to_chars(text,text+sizeof(text)-1,value);
                if (result.ec!=std::errc{} || !write(key,text)) ok=false;
            }
        };
        put("DynamicLighting",saved.local,now.local);
        put("DynamicLighting.Intensity",saved.strength,now.strength);
        put("Daylight",saved.sun.enabled,now.sun.enabled);
        put("Daylight.Hour",saved.sun.startMinutes/60.f,now.sun.startMinutes/60.f);
        put("Daylight.Auto",saved.sun.automatic,now.sun.automatic);
        put("Daylight.Speed",saved.sun.speed/4.f,now.sun.speed/4.f);
        put("DynamicBuildingShadows",saved.sun.shadows,now.sun.shadows);
        put("DynamicBuildingShadows.Opacity",saved.sun.opacity,now.sun.opacity);
        put("Bloom",saved.bloom.enabled,now.bloom.enabled);
        put("Bloom.Intensity",saved.bloom.intensity,now.bloom.intensity);
        put("Bloom.Threshold",saved.bloom.threshold,now.bloom.threshold);
        put("Bloom.Knee",saved.bloom.knee,now.bloom.knee);
        put("Bloom.Exposure",saved.bloom.exposure,now.bloom.exposure);
        put("Bloom.Levels",saved.bloom.levels,now.bloom.levels);
        put("DynamicWater",saved.water,now.water);
        put("Water.WaveStrength",saved.waves,now.waves);
        put("Water.Speed",saved.rate,now.rate);
        put("Water.Reflections",saved.reflection>0,now.reflection>0);
        put("Water.ReflectionStrength",saved.reflection,now.reflection);
        put("Terrain.Relief",saved.surface.relief,now.surface.relief);
        put("Terrain.AO",saved.surface.ao,now.surface.ao);
        put("CloudShadow.Opacity",saved.surface.clouds,now.surface.clouds);
        put("CloudShadow.Enabled",saved.surface.cloudEnabled,now.surface.cloudEnabled);
        put("CloudShadow.Speed",saved.surface.cloudSpeed,now.surface.cloudSpeed);
        put("Voxel.Gloss",saved.surface.metal,now.surface.metal);
        put("SMAA",saved.surface.smaa,now.surface.smaa);
        pending=false; // Retry a failed write on the next edit, never on every frame.
        if (ok) saved=now;
        return ok;
    }

    int PanelRows() const { return Weather() ? maxRows : rows; }
    int Count() const { return Weather() ? maxRows : page == 0 ? rows : page == 1 ? 6 : page == 2 ? 4 : 7; }
    int Track() const { return x + 114; }
    int End() const { return x + width - 74; }
    int Top() const { return y + step * 2; }
    bool Contains(int px, int py) const
    {
        return open && px >= x && py >= y && px < x+width && py < y+height;
    }
    void Layout(int left, int top, int w, int h, int font)
    {
        if (page>=Tabs()) { page=row=0; dragging=false; }
        step = std::clamp(font + 9, 23, 38);
        width = (std::min)(344,w - 20);
        // Use an extra footer row when there is space, without losing the
        // controls at 640x480 with a large font.
        step = (std::min)(step,(h-20)/(PanelRows()+5));
        height = (PanelRows()+5)*step + 4;
        if (width < 252 || step < (std::max)(16,font+1) || height > h-16) { width = height = 0; return; }
        x = left + 10;
        y = top + (h-height)/2;
    }
    void Configure(bool on, float scale)
    {
        local = on;
        strength = std::isfinite(scale) ? std::clamp(scale,0.f,3.f) : 1.f;
        localLights.Configure(local, strength);
    }
    void Toggle()
    {
        if (!open && !hardware) return;
        open = !open;
        width = height = 0;
        dragging = false;
        renderBudget.observing=open;
        if (open) {
            before = Requested();
            weatherOwner=weatherPanel.owner;
            weatherBefore=weatherPanel.options;
            if (page>=Tabs()) page=row=0;
            renderBudget.Restart();
        }
    }
    void Reset()
    {
        if (!hardware) return;
        const int level=detail;
        const bool gpu=hardware;
        detail=2; hardware=true;
        Configure(before.local,before.strength);
        const int frame = sunLight.lastFrame;
        sunLight = before.sun;
        sunLight.lastFrame = frame;
        surfaceSettings = before.surface;
        Set_Bloom_Settings(before.bloom);
        waterSettings.Configure(before.water,before.waves,before.rate,before.reflection);
        ApplyLimits(level,gpu);
        if (weatherOwner && weatherOwner==weatherPanel.owner) weatherPanel.Apply(weatherBefore);
        Edited();
    }
    float Value(int i) const
    {
        if (Weather()) return float(weatherPanel.Value(i));
        switch (page*rows+i) {
        case 0: return float(local);
        case 1: return strength;
        case 2: return float(sunLight.enabled);
        case 3: return sunLight.minutes / 60.f;
        case 4: return float(sunLight.shadows);
        case 5: return sunLight.opacity;
        case 6: return float(sunLight.automatic);
        case 7: return sunLight.speed / 4.f;
        case 8: return float(bloomSettings.enabled.load());
        case 9: return bloomSettings.intensity;
        case 10: return bloomSettings.threshold;
        case 11: return bloomSettings.knee;
        case 12: return bloomSettings.exposure;
        case 13: return float(bloomSettings.levels.load()-1);
        case 16: return float(waterSettings.enabled.load());
        case 17: return waterSettings.waves;
        case 18: return waterSettings.speed;
        case 24: return surfaceSettings.relief;
        case 25: return surfaceSettings.ao;
        case 26: return float(surfaceSettings.cloudEnabled);
        case 27: return surfaceSettings.metal;
        case 28: return float(surfaceSettings.smaa);
        case 29: return surfaceSettings.clouds;
        case 30: return surfaceSettings.cloudSpeed;
        default: return waterSettings.reflection;
        }
    }
    int Position(int i) const
    {
        if (Weather()) return weatherPanel.Position(i);
        if (page == 0 && i == 3) return sunLight.minutes/15;
        if (page == 0 && i == 7) return sunLight.speed-1;
        return int(Value(i)*pages[page][i].scale + 0.5f);
    }
    void Set(int index)
    {
        if (!Available(row)) return;
        if (Weather()) {
            if (weatherPanel.Set(row,index)) Edited(false);
            return;
        }
        const auto& spec = pages[page][row];
        index = std::clamp(index,0,spec.maximum);
        const float v = float(index)/spec.scale;
        switch (page*rows+row) {
        case 0: Configure(index != 0,strength); break;
        case 1: Configure(true,v); break;
        case 2: sunLight.enabled = index != 0; break;
        case 3: sunLight.enabled = true; sunLight.SetTime(index*15); break;
        case 4: sunLight.shadows = index != 0; break;
        case 5: sunLight.shadows = true; sunLight.opacity = v; break;
        case 6: sunLight.automatic = index != 0; break;
        case 7: sunLight.automatic = true; sunLight.speed = index+1; break;
        case 8: bloomSettings.enabled = index != 0; break;
        case 9: bloomSettings.intensity = v; break;
        case 10: bloomSettings.threshold = v; break;
        case 11: bloomSettings.knee = v; break;
        case 12: bloomSettings.exposure = v; break;
        case 13: bloomSettings.levels = unsigned(index+1); break;
        case 16: waterSettings.enabled = index != 0; break;
        case 17: waterSettings.waves = v; break;
        case 18: waterSettings.speed = v; break;
        case 19: waterSettings.reflection = v; break;
        case 24: surfaceSettings.relief = v; break;
        case 25: surfaceSettings.ao = v; break;
        case 26:
            surfaceSettings.cloudEnabled = index != 0;
            break;
        case 27: surfaceSettings.metal = v; break;
        case 28: surfaceSettings.smaa = index != 0; break;
        case 29: surfaceSettings.clouds = v; surfaceSettings.cloudEnabled = true; break;
        case 30: surfaceSettings.cloudSpeed = v; break;
        }
        if (page == 0 && row >= 6 && sunLight.automatic && !sunLight.shadows)
            sunLight.enabled = true;
        if (page == 1 && row) bloomSettings.enabled = true;
        if (page == 2 && row) waterSettings.enabled = true;
        Edited();
    }
    void Adjust(int delta) {
        int value=Position(row)+delta;
        if (Weather() && row==0) value=(value+YR_WEATHER_MODES)%YR_WEATHER_MODES;
        Set(value);
    }
    void Drag(int px)
    {
        const int span = End()-Track();
        if (dragging && span > 0)
            Set((std::clamp(px-Track(),0,span)*pages[page][row].maximum + span/2)/span);
    }
    void Press(int px, int py, int wheel = 0)
    {
        if (!Contains(px,py)) return;
        const int line = (py-y)/step;
        if (line == 0 && !wheel) {
            if (px >= x+width-36) Toggle();
            else if (px >= x+width-106) Reset();
        } else if (line == 1 && !wheel) {
            page = (px-x)*Tabs()/width;
            row = 0;
            dragging=false;
        } else if (line >= 2 && line < 2+Count()) {
            row = line-2;
            if (!Available(row)) return;
            if (wheel) Adjust(wheel);
            else if (Weather() && !row) Adjust(px < (Track()+x+width)/2 ? -1 : 1);
            else if (pages[page][row].maximum == 1) Set(!Position(row));
            else if (px >= Track()-5 && px <= End()+5) { dragging = true; Drag(px); }
        }
    }
};
inline thread_local LightingPanel lightingPanel;
void Save_Lighting_Settings();

} // namespace YR::Display
