// SPDX-License-Identifier: GPL-3.0-or-later
// Opt-in, offline only. Use real theater tiles so occupancy refresh preserves the bank.
#include "unit.h"
#include "unittype.h"
#include "event.h"
#include "ground.hh"
#include "isotype.h"
#include "astar.h"
#include "tube.hh"
#include "game/path_trace.h"
#include "game/bank_surface.h"
#include "game/bank_index.h"
#include "game/instance_state.h"
#include "game/zone_graph.h"
#include <vector>
#include "game/zone_probe.inc"
#include "game/traffic_probe.inc"
namespace PathBench {
// One homogeneous movement profile in this offline fixture. Live reservations
// and occupiers are never published to the background thread.
struct TerrainReader {
    Profile profile;
    int operator()(int x,int y) const {
        if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return 0;
        const Cell c(x,y);
        if (!Map.In_Local_Radar(c)) return 0;
        const auto& tile=Map[c];
        if (tile.IsUnderBridge || tile.Ramp || tile.Height!=profile.height || tile.Tube!=TUBE_NONE ||
            tile.Overlay!=OVERLAY_NONE || (tile.Passability!=PASSABLE_LAND &&
            tile.Passability!=PASSABLE_WATER && tile.Passability!=PASSABLE_BEACH)) return 0;
        const auto land=tile.Land_Type();
        if (land<0 || land>=LAND_COUNT) return 0;
        const float speed=Ground[land].Cost[profile.speed];
        return profile.speed==SPEED_HOVER && speed>0 ? 256 : YR::BankPath::Step(speed);
    }
};
static_assert(Tiles::Side==MAP_CELL_W && Tiles::Side==MAP_CELL_H);

// Once gameplay observation has finished, compare identical batches with
// fresh terrain, local memoization, and the shared snapshot. Include refresh.
inline void ProfileTiles(Batch& b) {
    b.Drain();
    b.map.view.reset();
    TerrainReader read{b.profile};
    auto& cache=b.cache;
    int errors=0,reads=0;
    const auto counted=[&](int x,int y){ ++reads; return Tiles::Read(x,y); };
    auto stable=cache.Acquire(b.windows,counted);
    if (!stable) return;
    const int pending=reads;
    const auto& j=b.jobs[0];
    // A no-op refresh must preserve the view. Then change one height
    // after the last frame, publish, and restore before timing.
    auto& tile=Map[Cell(j.x,j.y+6)];
    tile.Recalc_Passability();
    if (!cache.Current(stable,b.windows[0])) ++errors;
    const auto original=tile.Height;
    tile.Height=original^1;
    tile.Recalc_Passability();
    if (cache.Current(stable,b.windows[0]) || cache.Acquire(b.windows,counted)) ++errors;
    stable.reset();
    reads=0;
    stable=cache.Acquire(b.windows,counted);
    if (!stable || reads!=1 || b.map.Cost(stable->Get(j.x,j.y+6))!=0) ++errors;
    tile.Height=original;
    tile.Recalc_Passability();
    stable.reset();
    reads=0;
    stable=cache.Acquire(b.windows,counted);
    if (!stable || reads!=1 || b.map.Cost(stable->Get(j.x,j.y+6))==0) ++errors;
    stable.reset();
    std::fprintf(output,"refreshes,%d\n",Tiles::refreshes-b.firstRefresh-3);
    constexpr int samples=41;
    long long times[5][samples]{};
    int visits[2]{};
    decltype(b.live) results{};
    for (int pass=0;pass<=samples;++pass) for (int pos=0;pos<5;++pos) {
        const int mode=(pass+pos)%5;
        reads=0;
        const auto begin=Clock::now();
        if (mode==4) cache.Invalidate(j.x,j.y+6);
        if (mode>=2) {
            b.map.view=cache.Acquire(b.windows,counted);
            if (!b.map.view) return;
            if (mode==2) {
                for (int i=0;i<b.count;++i) results[i]=b.map.Solve(b.foreground,b.jobs[i]);
            }
            b.map.view.reset();
        } else {
            for (int i=0;i<b.count;++i) {
                const auto& job=b.jobs[i];
                const auto value=[&](int x,int y) {
                    if (!pass) ++visits[mode];
                    return read(job.x+x,job.y+y);
                };
                results[i]=mode ? b.foreground.Find(job.dx,job.dy,value)
                    : b.foreground.Find<false>(job.dx,job.dy,value);
            }
        }
        const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();
        if (pass) times[mode][pass-1]=elapsed;
        if (mode<=2) for (int i=0;i<b.count;++i)
            if (results[i]!=b.live[i]) ++errors;
        if (reads!=(mode==4 ? 1 : 0)) ++errors;
    }
    for (auto& row:times) std::sort(row,row+samples);
    std::fprintf(output,"terrain,%d,%d,%d,%d,%d,%d\n",b.coldReads,pending,b.stale,visits[0],visits[1],errors);
    std::fprintf(output,"terrain_ns,%lld,%lld,%lld,%lld,%lld\n",times[0][20],times[1][20],
        times[2][20],times[3][20],times[4][20]);
}

struct Member {
    TargetClass id;
    Cell start, goal, last;
};
// Play the original map unmodified up to the final checkpoint. Optional
// destructive tests run only after measuring the untouched game.
inline bool StockTick() {
    if (!Scen || (_stricmp(Scen->ScenarioName,"XMP22S8.MAP") &&
        _stricmp(Scen->ScenarioName,"XMP27T8.MAP") &&
        _stricmp(Scen->ScenarioName,"XMP32S8.MAP"))) return false;
    static int begin=-1, frames=360;
    static FILE* trace=nullptr;
    if (begin<0) {
        char mode[24]{};
        if (!GetEnvironmentVariableA("YR_PATH_TEST",mode,sizeof mode) || std::strcmp(mode,"stock")) return false;
        char name[64]="nav.csv";
        if (YR::Spawn::secondaryInstance) sprintf_s(name,"nav.%lu.csv",GetCurrentProcessId());
        if (fopen_s(&trace,name,"w")) return true;
        begin=Frame;
        if (GetEnvironmentVariableA("YR_PATH_ZONES",nullptr,0)) {
            YR::Navigation::verifyHits=true;
            YR::Navigation::routeCalls=YR::Navigation::routeHits=0;
            YR::Navigation::checkedHits=YR::Navigation::routeErrors=0;
            frames=1800;
        }
        int starts=0;
        for (int i=0;i<8;++i) starts+=Scen->Is_Valid_Waypoint(i);
        std::fprintf(trace,"stock,%d,%d,%d,%d,%d\n",starts,Map.PlayRect.Width,Map.PlayRect.Height,
            Tiles::prepared,Units.Count());
    }
    const bool end=Frame-begin>=frames;
    if (Frame!=begin && !end) return false;
    const Tiles::Window all[]={{0,0,63,63}};
    int refill=0,dryErrors=0,worldErrors=0,water=0,bridges=0,ramps=0,total=0;
    auto view=Tiles::world.Acquire(all,[&](int x,int y){ ++refill; return Tiles::Read(x,y); });
    if (!view) return true;
    for (int i=0;i<Map.Array.Length() && i<MAP_CELL_TOTAL;++i) {
        const auto* t=Map.Array[i];
        if (!t) continue;
        const int x=i%MAP_CELL_W,y=i/MAP_CELL_W;
        ++total;
        water+=t->Land_Type()==LAND_WATER;
        bridges+=t->IsUnderBridge;
        ramps+=t->Ramp!=0;
        dryErrors+=YR::BankPath::banks.Dry(x,y)!=(t->Land_Type()!=LAND_WATER);
        worldErrors+=view->Get(x,y)!=Tiles::Sample(*t);
    }
    std::fprintf(trace,"audit,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",Frame,total,water,bridges,ramps,
        refill,dryErrors,worldErrors,Tiles::refreshes);
    std::fflush(trace);
    if (!end) return false;
    // Standalone rebuild timings include the array walk. Production
    // piggybacks the normal terrain pass when starting a new match.
    using namespace YR::BankPath;
    static DryIndex scratch;
    static Tiles::Cache neutral;
    long long times[4][11]{};
    int check=0;
    for (int pass=0;pass<11;++pass) for (int n=0;n<4;++n) {
        const int mode=(pass+n)%4;
        const auto start=Clock::now();
        if (mode<2) {
            if (mode==0) scratch.Clear();
            else neutral.BeginWorld();
            for (int i=0;i<Map.Array.Length() && i<MAP_CELL_TOTAL;++i) {
                const auto* t=Map.Array[i];
                if (!t) continue;
                if (mode==0) scratch.Set(i%MAP_CELL_W,i/MAP_CELL_W,t->Land_Type()==LAND_WATER);
                else neutral.Update(i%MAP_CELL_W,i/MAP_CELL_W,Tiles::Sample(*t));
            }
        } else {
            // Same dry and wet chords, including boundary-adjacent cells.
            int hits=0;
            for (int y=0;y<MAP_CELL_H;y+=4) for (int x=0;x<MAP_CELL_W-32;x+=4) {
                if (!Map.Array[y*MAP_CELL_W+x] || !Map.Array[y*MAP_CELL_W+x+24]) continue;
                if (mode==3 && banks.AllDry(x,y,24,0,24)) continue;
                for (int i=1;i<24;++i) {
                    const Cell c(x+i,y);
                    if (!Map.In_Local_Radar(c)) break;
                    if (Map[c].Land_Type()==LAND_WATER) { ++hits; break; }
                }
            }
            check+=mode==2 ? hits : -hits;
        }
        times[mode][pass]=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
    }
    for (auto& t:times) std::sort(t,t+11);
    if (GetEnvironmentVariableA("YR_PATH_ZONES",nullptr,0)) ZoneProbe::Run(trace);
    std::fprintf(trace,"stock_ns,%lld,%lld,%lld,%lld,%d\n",times[0][5],times[1][5],times[2][5],times[3][5],check);
    std::fprintf(trace,"done,%d,%d\n",Frame,Units.Count());
    std::fclose(trace);
    trace=nullptr;
    begin=-1;
    return true;
}

inline bool Tick() {
    if (Session.Type==GAME_SKIRMISH && !Session.Play && YR::Spawn::Enabled()) {
        if (Scen && PlayerPtr && !_stricmp(Scen->ScenarioName,"XMP27T8.MAP") &&
            GetEnvironmentVariableA("YR_TRAFFIC",nullptr,0)) return Traffic::Tick();
        return StockTick();
    }
    if (Session.Type!=GAME_NORMAL || Session.Play || !YR::Spawn::Enabled() ||
        !Scen || !PlayerPtr || _stricmp(Scen->ScenarioName,"YRNAV.MAP")) return false;
    if (Traffic::active) return Traffic::Tick();
    static std::vector<Member> units;
    static int start=-1;
    if (start<0) {
        char mode[32]{};
        if (!GetEnvironmentVariableA("YR_PATH_TEST",mode,sizeof mode)) return false;
        if (!std::strcmp(mode,"traffic")) return Traffic::Tick();
        unrestricted=!std::strcmp(mode,"open");
        baseline=!std::strcmp(mode,"old");
        start=Frame;
        if (fopen_s(&output,"nav.csv","w")) return true;
        int shore=-1, sub=0;
        // Resolve one flat beach subtile once during fixture setup.
        for (int i=IsometricTileTypeClass::ShorePieces;i>=0 && i<IsometricTileTypes.Count() && shore<0;++i) {
            auto* set=IsometricTileTypes[i];
            if (!set || !set->Load_Tile_Image()) continue;
            for (int j=0;j<set->Width*set->Height;++j)
                if (set->Is_Tile_Index_Valid(j,false) && set->Land_Type(j)==LAND_BEACH && !set->Ramp_Type(j)) {
                    shore=i;
                    sub=j;
                    break;
                }
        }
        if (shore<0) return true;
        auto water=IsometricTileTypeClass::WaterSet;
        if (!IsometricTileTypes[water]->Is_Tile_Index_Valid(0,true)) return true;
        // Fifteen disjoint corridors, five distances per column. The 48
        // cells on the left of each 64-cell section become river and bank.
        for (int cx : {136,200,264}) for (int cy : {144,172,200,228,256}) {
            for (int x=cx-36;x<cx+12;++x) for (int y=cy-3;y<=cy+3;++y) {
                const Cell c(x,y);
                auto& tile=Map[c];
                const bool bank=abs(y-cy)==3;
                tile.ITType=bank ? IsometricTileType(shore) : water;
                tile.SubTile=bank ? sub : 0;
                tile.Recalc_Attributes();
                if (tile.Land!=(bank ? LAND_BEACH : LAND_WATER)) return true;
                tile.Recalc_Passability();
                Map.CellZones[Map.Get_Cell_Zone_Index(c)].Passability=tile.Passability;
            }
        }
        YR::Navigation::InvalidateTerrain();
        Map.Zone_Reset();
        Map.Reset_All_Subzones();
        for (int i=0;i<Units.Count();++i) {
            auto* u=Units[i];
            if (u->IsInLimbo || u->House!=PlayerPtr) continue;
            const Cell src=u->Get_Cell();
            auto speed=u->Class->Speed;
            const Cell goal(src.X,src.Y+12);
            std::fprintf(output,"unit,%d,%d,%d,%d,%d,%d,%d,%d,%.3f,%.3f,%.3f\n",Frame,
                u->Fetch_ID(),src.X,src.Y,goal.X,goal.Y,int(speed),int(u->Class->MZone),
                Ground[LAND_CLEAR].Cost[speed],Ground[LAND_BEACH].Cost[speed],Ground[LAND_WATER].Cost[speed]);
            units.push_back({TargetClass(u),src,goal,src});
        }
        if (!std::strcmp(mode,"worker") && units.size()==Batch::Capacity) {
            batch=std::make_unique<Batch>();
            auto* first=units.front().id.As_Unit();
            const auto speed=first->Class->Speed;
            const auto begin=Clock::now();
            batch->profile={int(speed),int(Map[units.front().start].Height)};
            for (auto& m:units) {
                batch->jobs[batch->count++]={m.id.As_Unit()->Fetch_ID(),m.start.X,m.start.Y,
                    m.goal.X-m.start.X,m.goal.Y-m.start.Y};
            }
            batch->map.height=static_cast<unsigned char>(batch->profile.height);
            for (int i=0;i<LAND_COUNT;++i) {
                const float v=Ground[i].Cost[speed];
                batch->map.costs[i+1]=speed==SPEED_HOVER && v>0 ? 256 : YR::BankPath::Step(v);
            }
            if (!Tiles::prepared || !batch->Freeze(Tiles::Read)) {
                batch.reset();
                return true;
            }
            batch->firstRefresh=Tiles::refreshes;
            const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();
            std::fprintf(output,"freeze_ns,%lld\n",static_cast<long long>(ns));
            std::fprintf(output,"preloaded,%d,%d\n",Tiles::prepared,Tiles::refreshes);
            batch->Start();
            if (batch->worker.joinable()) batch->Send();
        }
        for (auto& m:units) {
            EventClass move(PlayerPtr->HeapID,m.id,MISSION_MOVE,TargetClass(),TargetClass(m.goal),TargetClass());
            move.Execute();
        }
        std::fflush(output);
    }
    int arrived=0;
    for (auto& m:units) {
        auto* u=m.id.As_Unit();
        if (!u) continue;
        const Cell pos=u->Get_Cell();
        if (pos!=m.last) {
            m.last=pos;
            std::fprintf(output,"step,%d,%d,%d,%d,%d\n",Frame,u->Fetch_ID(),pos.X,pos.Y,int(Map[pos].Land_Type()==LAND_WATER));
        }
        if (m.goal==pos) ++arrived;
    }
    if (Frame-start<960 && arrived<int(units.size())) return false;
    if (batch) {
        batch->Report(output);
        ProfileTiles(*batch);
        batch.reset();
    }
    std::fprintf(output,"done,%d,%d\n",Frame,arrived);
    std::fclose(output);
    output=nullptr;
    units.clear();
    start=-1;
    return true;
}
}
