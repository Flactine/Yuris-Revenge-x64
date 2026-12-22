// SPDX-License-Identifier: GPL-3.0-or-later
// Only included in the offline navigation benchmark.
#include "game/traffic_probe.h"
namespace PathBench::Traffic {
struct Sample {
    TargetClass id;
    Cell start, goal, last;
    int reached=-1, idle=0, longest=0;
    bool crossed=false;
};

inline bool Tick() {
    static FILE* stream=nullptr;
    static std::vector<Sample> samples;
    static int begin=0, limit=0, firstOre=-1;
    static bool ore=false, attack=false, bridge=false, vertical=false;
    static bool reroute=false;
    static int middle=200, exitDistance=8;
    static int money=0;
    if (!active) {
        char scene[32]{};
        if (!GetEnvironmentVariableA("YR_TRAFFIC",scene,sizeof scene)) return true;
        original=GetEnvironmentVariableA("YR_TRAFFIC_BASELINE",nullptr,0)!=0;
        prior=original || GetEnvironmentVariableA("YR_TRAFFIC_PRIOR",nullptr,0)!=0;
        reroute=!std::strcmp(scene,"singleOrder");
        const bool single=reroute || !std::strcmp(scene,"single") || !std::strcmp(scene,"singleY") ||
            !std::strcmp(scene,"singleOne") || !std::strcmp(scene,"singleLate");
        vertical=!std::strcmp(scene,"vertical") || !std::strcmp(scene,"singleY");
        bridge=!std::strcmp(scene,"bridge");
        const bool pass=single || !std::strcmp(scene,"pass") || !std::strcmp(scene,"oneway") || vertical;
        ore=!std::strcmp(scene,"ore");
        attack=!std::strcmp(scene,"attack");
        if (!bridge && !pass && !ore && !attack && std::strcmp(scene,"column")) return true;
        if (fopen_s(&stream,"nav.csv","w")) return true;
        if (pass) {
            // A one- or three-cell causeway between two banks, long detours on either side.
            auto water=IsometricTileTypeClass::WaterSet;
            if (!IsometricTileTypes[water]->Is_Tile_Index_Valid(0,true)) return true;
            for (int x=193;x<=207;++x) for (int y=134;y<=266;++y) {
                if (abs(y-200)<=(single ? 0 : 1)) continue;
                const Cell c=vertical ? Cell(y,x) : Cell(x,y);
                auto& t=Map[c];
                t.ITType=water;
                t.SubTile=0;
                t.Recalc_Attributes();
                if (t.Land!=LAND_WATER) return true;
                t.Recalc_Passability();
                Map.CellZones[Map.Get_Cell_Zone_Index(c)].Passability=t.Passability;
            }
            YR::Navigation::InvalidateTerrain();
            Map.Zone_Reset();
            Map.Reset_All_Subzones();
        }
        if (ore) {
            Map.Reveal_The_Map(PlayerPtr);
            for (int j=0;j<10;++j) for (int x=210;x<218;++x)
                for (int y=133+j*14;y<141+j*14;++y)
                    if (!Map[Cell(x,y)].Place_Tiberium(TiberiumType(0),10)) return true;
        }
        if (bridge) {
            if (!Map.ZoneConnections.Count()) return true;
            const auto& link=Map.ZoneConnections[0];
            if (link.Type!=0 || !link.IsPassable) return true;
            const auto type=UnitTypeClass::From_Name("HTNK");
            if (unsigned(type)>=unsigned(UnitTypes.Count())) return true;
            vertical=link.From.X==link.To.X;
            int a=vertical ? link.From.Y : link.From.X, b=vertical ? link.To.Y : link.To.X;
            if (a>b) std::swap(a,b);
            middle=(a+b)/2;
            exitDistance=(b-a)/2;
            const int axis=vertical ? link.From.X : link.From.Y;
            std::fprintf(stream,"bridge,%d,%d,%d,%d\n",int(vertical),axis,a,b);
            for (int side : {-1,1}) for (int i=1;i<=2;++i) for (int j=-1;j<=1;++j) {
                const int x=side<0 ? a-i : b+i;
                Cell from=vertical ? Cell(axis+j,x) : Cell(x,axis+j);
                const int y=side<0 ? b+4+i : a-4-i;
                Cell to=vertical ? Cell(axis+j,y) : Cell(y,axis+j);
                auto* obj=UnitTypes[type]->Create_One_Of(PlayerPtr);
                if (!obj || !obj->Unlimbo(from.As_Coord(Map.Get_Height_GL(from)),DIR_N)) {
                    std::fprintf(stream,"failed,%d,%d\n",from.X,from.Y);
                    delete obj;
                    std::fclose(stream);
                    return true;
                }
                samples.push_back({TargetClass(obj),from,to,from});
            }
        } else for (int i=0;i<Units.Count();++i) {
            auto* u=Units[i];
            if (u->IsInLimbo || (!attack && u->House!=PlayerPtr)) continue;
            const Cell start=u->Get_Cell();
            const Cell goal=vertical ? Cell(start.X,start.Y+(start.Y<200 ? 64 : -64)) :
                Cell(start.X+(start.X<200 ? 64 : -64),start.Y);
            samples.push_back({TargetClass(u),start,goal,start});
        }
        active=true;
        begin=Frame;
        money=PlayerPtr->Available_Money();
        limit=ore ? 1800 : 1200;
        std::fprintf(stream,"start,%s,%d,%d,%d,%d\n",scene,int(samples.size()),limit,int(prior),money);
        for (auto& s:samples) {
            auto* u=s.id.As_Unit();
            if (ore) {
                u->QueueMission(MISSION_HARVEST,true);
                u->Storage.Increase_Amount(u->Class->Capacity,0);
            } else {
                EventClass order(u->House->HeapID,s.id,attack ? MISSION_ATTACK_MOVE : MISSION_MOVE,
                    TargetClass(),TargetClass(s.goal),TargetClass());
                order.Execute();
            }
        }
        std::fflush(stream);
        return false;
    }
    const int elapsed=Frame-begin;
    int arrived=0, alive=0, crossed=0, stopped=0, longest=0;
    for (auto& s:samples) {
        auto* u=s.id.As_Unit();
        if (!u || !u->IsActive || u->IsInLimbo) continue;
        ++alive;
        const Cell pos=u->Get_Cell();
        if (reroute && elapsed==140 && s.start.X>200) {
            if (s.start.X==218)
                std::fprintf(stream,"change,%d,%d,%d\n",pos.X,pos.Y,int(u->IsToPathAroundBlockage));
            s.goal=Cell(s.start.X+10,212);
            EventClass order(u->House->HeapID,s.id,MISSION_MOVE,TargetClass(),TargetClass(s.goal),TargetClass());
            order.Execute();
        }
        const int initial=vertical ? s.start.Y : s.start.X;
        const int now=vertical ? pos.Y : pos.X;
        if (initial<middle ? now>=middle+exitDistance : now<=middle-exitDistance) s.crossed=true;
        crossed+=s.crossed;
        if (s.reached<0 && (ore ? u->Tiberium_Load()==0 :
            (abs(pos.X-s.goal.X)<=1 && abs(pos.Y-s.goal.Y)<=1))) s.reached=elapsed;
        if (s.reached>=0) ++arrived;
        if (s.reached<0 && u->NavCom && pos==s.last) {
            ++stopped;
            s.longest=(std::max)(s.longest,++s.idle);
        } else s.idle=0;
        s.last=pos;
        longest=(std::max)(longest,s.longest);
    }
    const int credits=PlayerPtr->Available_Money()-money;
    if (credits>0 && firstOre<0) firstOre=elapsed;
    std::fprintf(stream,"tick,%d,%lld,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d\n",elapsed,logicNs,
        plans,retries,blocks,waits,alive,crossed,arrived,stopped,longest,credits);
    if (elapsed<limit) return false;
    for (auto& s:samples)
        std::fprintf(stream,"end,%d,%d,%d,%d,%d,%d\n",s.start.X,s.start.Y,s.last.X,s.last.Y,s.reached,s.longest);
    std::fprintf(stream,"done,%d,%d\n",elapsed,firstOre);
    std::fclose(stream);
    return true;
}
}
