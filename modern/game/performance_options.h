// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/extension.h"
#include "extensions/client_plans.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace FrameCost::Local {
struct Options {
    bool enabled{}, standalone{}, native{}, render{}, plainNames{}, detail{};
    unsigned sampleFrames{1}, reportMs{5000}, sampleMs{2};
    double slowMs{2};
};

// Read only during scenario configuration. Invalid map values inherit.
inline Options Read(const YR_SidebarConfigV2* cfg, const uint32_t* logging=nullptr) noexcept {
    if (!cfg || !cfg->read) return {};
    constexpr auto controls = "GlobalControls";
    auto read = [&](const char* section, const char* key, auto fallback) {
        for (auto source : {YR_INI_MAP, YR_INI_RULES}) {
            char data[64]{};
            const auto n = cfg->read(cfg->context,source,section,key,data,sizeof data);
            if (n <= 0 || n >= int(sizeof data)) continue;
            data[sizeof(data)-1] = 0;
            const char* first = data + std::strspn(data," \t");
            if constexpr (std::is_same_v<decltype(fallback),bool>) {
                switch (*first) {
                case 'Y': case 'y': case 'T': case 't': case '1': return true;
                case 'N': case 'n': case 'F': case 'f': case '0': return false;
                }
            } else {
                auto last = first + std::strlen(first);
                while (last > first && (last[-1]==' ' || last[-1]=='\t')) --last;
                if (first < last && *first=='+') {
                    ++first;
                    if (first < last && *first=='-') continue;
                }
                decltype(fallback) value{};
                const auto r = std::from_chars(first,last,value);
                if (r.ec == std::errc{} && r.ptr == last && std::isfinite(value)) return value;
            }
        }
        return fallback;
    };
    if (!read(controls,"Performance.Diagnostics",false)) return {};
    Options result;
    result.standalone = read(controls,"Performance.Diagnostics.Standalone",false);
    if (!result.standalone && !(logging ? (*logging&YR_LOG_RECORD)!=0 : read("General","Debug.Recording",false)))
        return {};
    result.enabled = true;
    result.plainNames = logging ? (*logging&YR_LOG_PLAIN_NAMES)!=0 : read("General","Debug.Recording.PlainNames",false);
    result.detail = read(controls,"Performance.Diagnostics.RenderDetail",false);
    if (result.detail) result.sampleMs=std::clamp(read(controls,"Performance.Diagnostics.RenderSampleMS",2),1,20);
    result.render = result.detail || read(controls,"Performance.Diagnostics.RenderTiming",false);
    result.native = result.render || read(controls,"Performance.Diagnostics.Native",false);
    result.sampleFrames = std::clamp(read(controls,"Performance.Diagnostics.SampleFrames",result.standalone ? 30 : 1),1,120);
    result.reportMs = unsigned(1000 * std::clamp(read(controls,"Performance.Diagnostics.ReportSeconds",5.0),1.,60.));
    result.slowMs = std::clamp(read(controls,"Performance.Diagnostics.SlowCallMS",2.0),0.01,10000.);
    return result;
}

// Engine-local only. A supplied test stream remains caller-owned.
void Configure(Options options, std::FILE* stream = nullptr,
    const void* displayEntry=nullptr,const void* policyEntry=nullptr);
}
