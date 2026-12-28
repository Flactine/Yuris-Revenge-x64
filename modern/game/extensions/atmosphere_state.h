// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "atmosphere.h"
#include "display/render_pass.h"
#include "display/weather_controls.h"
#include <algorithm>
#include <cstring>
#include <string>

namespace GameExtensions::Rendering {
struct WeatherEffects {
    std::vector<std::string> weapons;
    YR_AtmosphereQueryV1 query{};
    YR_AtmosphereV1 sky{1.f};
    unsigned tick{}, lastStrike{}, distance{}, cursor{}, count{}, serial{};
    std::uint64_t token{}, due{};
    bool heard{};
    YR::Display::ImpactBatch history{};

    // No dynamic lookups in rules and no callback into a DLL on a hit.
    bool Guns(const char* list) {
        if (!list) return true;
        const auto n=strnlen(list,16384);
        if (n>=16384) return false;
        const auto* end=list+n;
        while (list<end) {
            const char* first=list;
            while (list<end && *list!=',') ++list;
            if (list==first || list-first>127) return false;
            weapons.emplace_back(first,list);
            for (char& c : weapons.back()) {
                if (c<'!' || c>'~') return false;
                if (c>='a' && c<='z') c-='a'-'A';
            }
            if (list<end) ++list;
        }
        std::sort(weapons.begin(),weapons.end());
        return true;
    }
    bool Matches(const char* name) const noexcept {
        if (!name || weapons.empty()) return false;
        char buffer[128];
        unsigned i=0;
        for (;name[i];++i) {
            if (i>=sizeof(buffer)-1) return false;
            const auto c=name[i];
            buffer[i]=c>='a' && c<='z' ? char(c-('a'-'A')) : c;
        }
        buffer[i]=0;
        return std::binary_search(weapons.begin(),weapons.end(),buffer);
    }
    void StopStorm() noexcept {
        sky={1.f};
        lastStrike=distance=0;
        token=due=0;
        heard=false;
        YR::Display::weatherSun=1.f;
    }
    void ResetScene() noexcept {
        StopStorm();
        tick=cursor=count=serial=0;
    }
    ThunderCue Advance(YR_AtmosphereV1 current,unsigned frame,std::uint64_t now,
                       std::uint64_t submitted,std::uint64_t& nextToken) noexcept {
        if (frame<tick) ResetScene();
        tick=frame;
        if (!(current.direct_light>=0.f && current.direct_light<=1.f)) current={1.f};
        const unsigned enabled=YR::Display::weatherPanel.options.flags;
        constexpr unsigned need=YR_WEATHER_LIGHTNING|YR_WEATHER_THUNDER|YR_WEATHER_PRECIPITATION;
        if (!current.storm || (enabled&need)!=need) {
            StopStorm();
            current.strike_tick=0;
        }
        sky=current;
        YR::Display::weatherSun=sky.direct_light;
        if (sky.strike_tick && sky.strike_tick!=lastStrike && frame-sky.strike_tick<16 &&
            sky.distance_metres>=100 && sky.distance_metres<=3000) {
            lastStrike=sky.strike_tick;
            distance=sky.distance_metres;
            if (!++nextToken) ++nextToken;
            token=nextToken;
            heard=false;
            due=0;
        }
        if (token && !heard && submitted==token) {
            if (!due) due=now+(distance*1000u+171u)/343u;
            if (now>=due) {
                heard=true;
                // A long pause or a suspended game must not replay old thunder.
                if (now-due<1000) return {distance,lastStrike};
            }
        }
        return {};
    }

    static unsigned Flag(unsigned kind) noexcept {
        return kind==YR_IMPACT_RICOCHET ? YR_WEATHER_RICOCHETS :
               kind==YR_IMPACT_BLOOD ? YR_WEATHER_BLOOD : 0u;
    }
    // Logical ticks, independent of the renderer and its frame rate. Keep the
    // same bounded ring and GPU batch. New hits can evict a drying stain.
    static constexpr unsigned Lifetime(unsigned kind) noexcept {
        return kind == YR_IMPACT_BLOOD ? 150u : 10u;
    }
    void Push(YR_ImpactV1 e) noexcept {
        if (!(YR::Display::weatherPanel.options.flags & Flag(e.kind))) return;
        // Suppress duplicate hit callbacks / simultaneous pellet stacks at
        // exactly one point. Give recent hits priority in very large battles.
        for (unsigned i=0;i<count;++i) {
            const auto& p=history.events[(cursor+YR_MAX_IMPACTS-1-i)%YR_MAX_IMPACTS];
            if (p.tick!=e.tick) break;
            if (p.x==e.x && p.y==e.y && p.kind==e.kind) return;
        }
        e.seed=(++serial*0x9e3779b9u) ^ (e.tick*0x85ebca6bu) ^ (unsigned(e.x)*31u+unsigned(e.y));
        history.events[cursor]=e;
        cursor=(cursor+1)%YR_MAX_IMPACTS;
        if (count<YR_MAX_IMPACTS) ++count;
    }
    std::shared_ptr<YR::Display::ImpactBatch> Snapshot(const YR_RenderFrameV1& f,unsigned& n) noexcept {
        std::shared_ptr<YR::Display::ImpactBatch> result;
        n=0;
        while (count) {
            const auto& oldest=history.events[(cursor+YR_MAX_IMPACTS-count)%YR_MAX_IMPACTS];
            if (f.tick-oldest.tick < Lifetime(oldest.kind)) break;
            --count;
        }
        for (unsigned i=0;i<count;++i) {
            const auto& e=history.events[(cursor+YR_MAX_IMPACTS-count+i)%YR_MAX_IMPACTS];
            if (!(YR::Display::weatherPanel.options.flags & Flag(e.kind)) ||
                f.tick-e.tick>=Lifetime(e.kind)) continue;
            const auto x=std::int64_t(e.x)-f.origin_x,y=std::int64_t(e.y)-f.origin_y;
            if (x<f.left || x>=f.right || y<f.top || y>=f.bottom) continue;
            if (!result) {
                try { result=std::make_shared<YR::Display::ImpactBatch>(); }
                catch (...) { return {}; }
            }
            result->events[n++]=e;
        }
        return result;
    }
};
} // namespace GameExtensions::Rendering
