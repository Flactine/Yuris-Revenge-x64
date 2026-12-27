// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../game/extensions/render_api.h"
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iterator>

namespace YR::Display {
// Local presentation only. The UI owns no pointer into an extension. The
// host disconnects this binding before the DLL is unloaded.
struct WeatherPanel {
    using Change = bool (*)(const YR_WeatherOptionsV1&) noexcept;
    std::uint64_t owner{};
    char section[32]{};
    YR_WeatherOptionsV1 options{}, saved{};
    Change change{};
    bool failed{}, saveFailed{};

    static constexpr const char* modes[]{"Auto","Off","Drizzle","Rain","Storm","AfterRain","Showcase","Snowfall"};
    static constexpr const char* keys[]{"Rain","Splashes","Wetness","Reflections","SnowCover","BuildingSnow",
        "Lightning","Thunder","Ricochets","BloodParticles"};
    // Keep exact client-supplied values until the user touches the slider.
    static constexpr unsigned ticks[]{1,15,30,60,90,135,180,225,300,450,600,750,900,1050,1200,
        1350,1500,1650,1800,2100,2400,2700,3000,3600,4500,5400,7200,10800,14400,21600,
        43200,86400,172800,345600,691200,1000000};
    static constexpr int lastTick = int(std::size(ticks))-1;
    static_assert(std::size(modes)==YR_WEATHER_MODES && (1u<<std::size(keys))-1==YR_WEATHER_FLAGS);

    static bool Valid(const YR_WeatherOptionsV1& v) noexcept {
        return v.mode < YR_WEATHER_MODES && !((v.flags|v.available) & ~YR_WEATHER_FLAGS)
            && v.full_ticks && v.full_ticks <= ticks[lastTick];
    }
    bool Bind(std::uint64_t id, const char* name, const YR_WeatherOptionsV1& initial, Change fn) noexcept {
        if (!id || !name || !*name || !fn || !Valid(initial)) return false;
        WeatherPanel next{};
        for (unsigned i=0;i<sizeof(section);++i) {
            const char c=name[i];
            if (!c) {
                next.owner=id;
                next.options=next.saved=initial;
                next.change=fn;
                *this=next;
                return true;
            }
            if (!(c>='A' && c<='Z') && !(c>='a' && c<='z') &&
                !(c>='0' && c<='9') && c!='_' && c!='-') return false;
            next.section[i]=c;
        }
        return false;
    }
    static constexpr int rowCount = int(std::size(keys))+2;
    static constexpr unsigned Bit(int row) noexcept {
        // Both the building toggle and its duration depend on building snow.
        return 1u << (row < 7 ? row-1 : row-2);
    }
    bool Available(int row) const noexcept {
        return owner && row>=0 && row<rowCount && (!row || (options.available & Bit(row)));
    }
    int Value(int row) const noexcept {
        if (!row) return int(options.mode);
        if (row==7) return int(options.full_ticks);
        return int((options.flags & Bit(row))!=0);
    }
    int Position(int row) const noexcept {
        if (row!=7) return Value(row);
        const auto p=std::lower_bound(std::begin(ticks),std::end(ticks),options.full_ticks);
        const int i=int(p-std::begin(ticks));
        if (!i || i>lastTick) return (std::min)(i,lastTick);
        return i-int(*p-options.full_ticks > options.full_ticks-p[-1]);
    }
    bool Apply(const YR_WeatherOptionsV1& v) noexcept {
        if (!owner || !change || !Valid(v) || options.available!=v.available) return false;
        if (options.flags==v.flags && options.mode==v.mode && options.full_ticks==v.full_ticks) return false;
        failed=!change(v);
        if (!failed) options=v;
        return !failed;
    }
    bool Set(int row,int index) noexcept {
        if (!Available(row)) return false;
        auto v=options;
        if (!row) v.mode=unsigned(std::clamp(index,0,int(YR_WEATHER_MODES)-1));
        else if (row==7) v.full_ticks=ticks[std::clamp(index,0,lastTick)];
        else if (index) v.flags|=Bit(row);
        else v.flags&=~Bit(row);
        return Apply(v);
    }
    template<class Write>
    bool SaveChanges(Write put) {
        if (!owner) return true;
        saveFailed=false;
        if (options.mode!=saved.mode) {
            if (put(section,"Weather",modes[options.mode])) saved.mode=options.mode;
            else saveFailed=true;
        }
        for (unsigned i=0;i<std::size(keys);++i) {
            const unsigned bit=1u<<i;
            if (!((options.flags^saved.flags)&bit)) continue;
            if (put(section,keys[i],(options.flags&bit) ? "Yes":"No")) saved.flags^=bit;
            else saveFailed=true;
        }
        if (options.full_ticks!=saved.full_ticks) {
            char text[16]{};
            std::to_chars(text,text+sizeof(text)-1,options.full_ticks);
            if (put(section,"BuildingSnowFrames",text)) saved.full_ticks=options.full_ticks;
            else saveFailed=true;
        }
        return !saveFailed;
    }
};
inline thread_local WeatherPanel weatherPanel;
// Transient direct-light transmission, never persisted as the user's opacity.
inline thread_local float weatherSun=1.f;
} // namespace YR::Display
