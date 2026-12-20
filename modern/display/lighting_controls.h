// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bloom_settings.h"
#include "local_lights.h"
#include "water_settings.h"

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

struct LightingPanel {
    struct Item { const wchar_t* name; int maximum; int scale; };
    static constexpr int rows = 8;
    static constexpr Item pages[][rows] = {
        {{L"Local lights",1,1},{L"Strength",60,20},{L"Daylight",1,1},{L"Time",95,4},
         {L"Shadows",1,1},{L"Opacity",20,20},{L"Auto time",1,1},{L"Time speed",SunLight::maxSpeed-1,4}},
        {{L"Bloom",1,1},{L"Intensity",80,20},{L"Threshold",320,20},{L"Knee",160,20},
         {L"Exposure",160,20},{L"Levels",5,1}},
        {{L"Water",1,1},{L"Waves",40,20},{L"Speed",80,20},{L"Reflection",20,20}},
        {{L"Relief",20,20},{L"Terrain AO",20,20},{L"Clouds",20,20},{L"VXL gloss",20,20},{L"SMAA",1,1}}
    };
    static constexpr int tabs = 4;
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
    } before{};

    int Count() const { return page == 0 ? rows : page == 1 ? 6 : page == 2 ? 4 : 5; }
    int Track() const { return x + 114; }
    int End() const { return x + width - 74; }
    int Top() const { return y + step * 2; }
    bool Contains(int px, int py) const
    {
        return open && px >= x && py >= y && px < x+width && py < y+height;
    }
    void Layout(int left, int top, int w, int h, int font)
    {
        step = std::clamp(font + 9, 23, 38);
        width = (std::min)(344,w - 20);
        height = (rows+3)*step + 4;
        if (width < 252 || height > h-16) { width = height = 0; return; }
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
        open = !open;
        width = height = 0;
        dragging = false;
        if (open) before = {local,strength,sunLight,Get_Bloom_Settings(),waterSettings.enabled.load(),
            waterSettings.waves.load(),waterSettings.speed.load(),waterSettings.reflection.load(),surfaceSettings};
    }
    void Reset()
    {
        Configure(before.local,before.strength);
        const int frame = sunLight.lastFrame;
        sunLight = before.sun;
        sunLight.lastFrame = frame;
        surfaceSettings = before.surface;
        Set_Bloom_Settings(before.bloom);
        waterSettings.Configure(before.water,before.waves,before.rate,before.reflection);
    }
    float Value(int i) const
    {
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
        case 26: return surfaceSettings.clouds;
        case 27: return surfaceSettings.metal;
        case 28: return float(surfaceSettings.smaa);
        default: return waterSettings.reflection;
        }
    }
    int Position(int i) const
    {
        if (page == 0 && i == 3) return sunLight.minutes/15;
        if (page == 0 && i == 7) return sunLight.speed-1;
        return int(Value(i)*pages[page][i].scale + 0.5f);
    }
    void Set(int index)
    {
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
        case 26: surfaceSettings.clouds = v; break;
        case 27: surfaceSettings.metal = v; break;
        case 28: surfaceSettings.smaa = index != 0; break;
        }
        if (page == 0 && row >= 6 && sunLight.automatic && !sunLight.shadows)
            sunLight.enabled = true;
        if (page == 1 && row) bloomSettings.enabled = true;
        if (page == 2 && row) waterSettings.enabled = true;
    }
    void Adjust(int delta) { Set(Position(row)+delta); }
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
            page = (px-x)*tabs/width;
            row = 0;
        } else if (line >= 2 && line < 2+Count()) {
            row = line-2;
            if (wheel) Adjust(wheel);
            else if (pages[page][row].maximum == 1) Set(!Position(row));
            else if (px >= Track()-5 && px <= End()+5) { dragging = true; Drag(px); }
        }
    }
};
inline thread_local LightingPanel lightingPanel;

} // namespace YR::Display
