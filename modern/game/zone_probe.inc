// SPDX-License-Identifier: GPL-3.0-or-later
// Only in the opt-in diagnostic build. All mutations happen after the stock run.
#include "overtype.h"
#include "builtype.h"
#include "building.h"
#include "hashtable.h"
#include "_astar.h"
#include "game/subzone_routes.h"
namespace ZoneProbe {
using namespace YR::Navigation;
using Clock = std::chrono::steady_clock;
using IDs = std::vector<unsigned short>;
struct Result {
    int best, count;
    IDs grid, labels;
    std::vector<unsigned> edges;
    explicit Result(int largest) : best(largest),count(Map.ZoneCount) {
        for (int i=0;i<Map.CellZoneCount;++i) grid.push_back(Map.CellZones[i].ZoneID);
        for (auto* row : Map.Zones) labels.insert(labels.end(),row,row+count);
        for (int i=0;i<256;++i) {
            const auto& bucket=Map.ZoneAdjacency->Buckets[i];
            for(int j=0;j<bucket.Count();++j) edges.push_back(bucket[j].Value);
        }
    }
    bool operator==(const Result&) const = default;
};
inline int Check(FILE* f,const char* event) {
    const auto cold=rebuilds, hot=reuses, rows=publications;
    Result actual(Map.Zone_Reset());
    const auto full=rebuilds-cold, saved=reuses-hot, published=publications-rows;
    Result warm(Map.Zone_Reset());
    reference=true;
    Result expected(Map.Zone_Reset());
    reference=false;
    Result rebuilt(Map.Zone_Reset());
    int bad=(actual!=expected)+(warm!=expected)+(rebuilt!=expected);
    std::fprintf(f,"zone_event,%s,%d,%d,%u,%u,%u,%d\n",event,actual.count,Map.ZoneConnections.Count(),
        full,saved,published,bad);
    std::fflush(f);
    return bad;
}
inline int RoutesTest(FILE* f) {
    verifyHits=false;
    std::fprintf(f,"route_live,%u,%u,%u,%u\n",routeCalls,routeHits,checkedHits,routeErrors);
    // Sample 64 distinct sites across the map for one fixed-size offline trial.
    Cell sites[64];
    std::vector<Cell> available;
    for (int i=0;i<Map.Array.Length();++i) {
        const auto* tile=Map.Array[i];
        if (!tile || tile->Passability!=PASSABLE_LAND || tile->IsUnderBridge ||
            !Map.In_Local_Radar(tile->CellID)) continue;
        available.push_back(tile->CellID);
    }
    if (available.size()<64) return 1;
    for (int i=0;i<64;++i) sites[i]=available[(2*i+1)*available.size()/128];
    int failed=routeErrors;
    for (int dispersed : {0,1}) for(int size : {1,8,32,100,500}) {
        long long samples[2][7]{};
        unsigned hits=0;
        int referenceDistance[500]{};
        for(int pass=0;pass<7;++pass) for(int n=0;n<2;++n) {
            const int mode=(pass+n)%2;
            bypassRoutes=mode==0;
            routes.Invalidate();
            const unsigned initial=routeHits;
            const auto start=Clock::now();
            for (int i=0;i<size;++i) {
                const auto a=sites[dispersed ? i%32 : i%4];
                const auto b=sites[dispersed ? 32+(i*11+i/32)%32 : 48];
                const int d=Search.Test_Cell_Walk(a,b,nullptr,false,false,MZONE_NORMAL);
                if(!pass && !mode) referenceDistance[i]=d;
                else failed+=d!=referenceDistance[i];
            }
            samples[mode][pass]=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            if (mode) hits=routeHits-initial;
        }
        for(auto& s:samples) std::sort(s,s+7);
        std::fprintf(f,"route_ns,%d,%d,%lld,%lld,%u,%d\n",dispersed,size,samples[0][3],samples[1][3],hits,failed);
    }
    bypassRoutes=false;
    routes.Invalidate();
    return failed;
}
inline void Run(FILE* f) {
    std::fprintf(f,"zone_start,%d,%d,%u,%u,%u\n",Map.CellZoneCount,Map.ZoneCount,rebuilds,reuses,publications);
    int errors=RoutesTest(f);
    errors+=Check(f,"stock");
    long long times[3][15]{};
    for(int pass=0;pass<15;++pass) for(int j=0;j<3;++j) {
        int k=(pass+j)%3;
        reference=k==0;
        if (k==1) InvalidateTerrain();
        if (k==2 && !terrainValid) Map.Zone_Reset();
        auto then=Clock::now();
        Map.Zone_Reset();
        times[k][pass]=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-then).count();
    }
    reference=false;
    for(auto& t:times) std::sort(t,t+15);
    std::fprintf(f,"zone_ns,%lld,%lld,%lld\n",times[0][7],times[1][7],times[2][7]);
    Map.Zone_Reset();
    int toggles=0;
    for (int i=0;i<Map.ZoneConnections.Count();++i) {
        auto& c=Map.ZoneConnections[i];
        if (c.Type!=0 || !c.IsPassable) continue;
        c.IsPassable=false;
        errors+=Check(f,"link_down");
        c.IsPassable=true;
        errors+=Check(f,"link_up");
        ++toggles;
    }

    // Use actual terrain recomputation and local update hooks on an empty site.
    int walls=0,buildings=0,broken=0,repaired=0;
    const auto wall=OverlayTypeClass::From_Name("GAWALL");
    const auto building=BuildingTypeClass::From_Name("GAPOWR");
    for(int i=0;i<Map.Array.Length();++i) {
        auto* t=Map.Array[i];
        if (!t || !Map.In_Local_Radar(t->CellID) || t->Height>20) continue;
        const auto origin=t->CellID;
        bool clear=true;
        for(int x=-2;x<=3 && clear;++x) for(int y=-2;y<=3;++y) {
            const Cell c=origin+Cell(x,y);
            if (!Map.In_Local_Radar(c) || Map[c].Passability!=PASSABLE_LAND || Map[c].IsUnderBridge ||
                Map[c].Height!=t->Height || Map[c].Overlay!=OVERLAY_NONE || Map[c].OccupierPtr) { clear=false; break; }
        }
        if (!clear) continue;
        if (wall!=OVERLAY_NONE) {
            t->Overlay=wall;
            t->Recalc_Attributes();
            Map.Update_Cell_Zone_Constructively(origin);
            Map.Update_Cell_Subzones(origin);
            errors+=Check(f,"wall");
            t->Overlay=OVERLAY_NONE;
            t->Recalc_Attributes();
            Map.Update_Cell_Zone(origin);
            Map.Update_Cell_Subzones(origin);
            errors+=Check(f,"opening");
            ++walls;
        }
        if (unsigned(building)<unsigned(BuildingTypes.Count()) && PlayerPtr) {
            auto* object=BuildingTypes[building]->Create_One_Of(PlayerPtr);
            if (object && object->Unlimbo(origin.As_Coord(0),DIR_N)) {
                errors+=Check(f,"placed");
                object->Limbo();
                errors+=Check(f,"removed");
                ++buildings;
            }
            delete object;
        }
        break;
    }
    if(toggles) {
        for(int idx=0;idx<Map.ZoneConnections.Count() && !broken;++idx) {
            const auto& link=Map.ZoneConnections[idx];
            if (link.Type!=0 || !link.IsPassable) continue;
            Cell c((link.From.X+link.To.X)/2,(link.From.Y+link.To.Y)/2);
            if (!Map[c].IsUnderBridge || !Map[c].Get_Bridge_Deck_CellClass()) continue;
            c=Map[c].Get_Bridge_Deck_CellClass()->CellID;
            const auto before=reuses, beforeCold=rebuilds;
            std::fprintf(f,"zone_span,%d,%d,%d\n",c.X,c.Y,idx);
            std::fflush(f);
            for(int n=0;n<5 && Map[c].IsUnderBridge && Map.ZoneConnections[idx].IsPassable;++n)
                Map.Damage_Bridge(c);
            std::fprintf(f,"zone_damage,%u,%u,%d\n",rebuilds-beforeCold,reuses-before,int(Map[c].IsUnderBridge));
            broken=!Map.ZoneConnections[idx].IsPassable;
            errors+=Check(f,"destroyed");
            const auto repairs=reuses, repairCold=rebuilds;
            Map.Repair_Bridge(c);
            std::fprintf(f,"zone_repair,%u,%u,%d\n",rebuilds-repairCold,reuses-repairs,int(Map[c].IsUnderBridge));
            repaired=broken && Map.ZoneConnections[idx].IsPassable;
            errors+=Check(f,"repaired");
        }
    }
    std::fprintf(f,"zone_done,%d,%d,%d,%d,%d,%d\n",toggles,walls,buildings,broken,repaired,errors);
}
}
