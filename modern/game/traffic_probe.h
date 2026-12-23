// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <chrono>
#include <cstdio>
namespace PathBench::Traffic {
inline bool active=false, original=false, prior=false, previous=false, originalSlots=false;
inline unsigned plans=0, retries=0, blocks=0, waits=0;
inline long long logicNs=0;
inline FILE* edges=nullptr;
inline unsigned searchID=0;
inline unsigned flowTerrain=0, flowZone=0, flowBlocked=0;
inline unsigned keptDeadline=0, boxedRetry=0, selfScatter=0;
inline bool noFlow=false, noConvoy=false, noRelief=false;
inline unsigned nearRetry=0, midRetry=0, farRetry=0, emptyRetry=0, sharedRetry=0, failedRetry=0, deferred=0, merges=0;
inline unsigned flowRequests=0, flowBuilt=0, flowSamples=0, flowLookups=0, flowHits=0;
inline bool shortSlots=false;
inline bool noCorridor=false;
inline unsigned candidates=0, reused=0, steps=0, expanded=0;
inline FILE* raw=nullptr;
template<class Path>
void Raw(const Path& path) {
    if (!raw) return;
    std::fprintf(raw,"%d,%d,%d,%d,",path.Start.X,path.Start.Y,path.Cost,path.Length);
    for (int i=0;i<path.Length-1;++i) std::fputc('0'+int(path.Command[i]),raw);
    std::fputc('\n',raw);
}
inline bool oldEdges=false;
// Exclusive stage timing. Only enabled by the offline --costs switch.
enum Stage { Other, Unit, Base, Driver, Motion, Start, CellStep, Mark, Basic, Search, Lane, FootCell, TechCell, Threat, Crush, Sight, Shadow, Count };
inline bool profile=false, oldSight=false;
inline Stage stage=Other;
inline long long costs[Count]{};
inline unsigned calls[Count]{};
inline auto since=std::chrono::steady_clock::time_point{};
inline void Switch(Stage next) {
    auto now=std::chrono::steady_clock::now();
    costs[stage]+=std::chrono::duration_cast<std::chrono::nanoseconds>(now-since).count();
    since=now;
    stage=next;
}
struct Scope {
    Stage parent=stage;
    explicit Scope(Stage next) { if (profile) { Switch(next); ++calls[next]; } }
    ~Scope() { if (profile) Switch(parent); }
};
struct Timer {
    std::chrono::steady_clock::time_point start;
    Timer() {
        if (profile) {
            for (int i=0;i<Count;++i) { costs[i]=0; calls[i]=0; }
            stage=Other;
        }
        if (active) since=start=std::chrono::steady_clock::now();
    }
    ~Timer() {
        if (profile) Switch(Other);
        if (active) logicNs=std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now()-start).count();
    }
};
}
