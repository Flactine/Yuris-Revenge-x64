// SPDX-License-Identifier: GPL-3.0-or-later
// Only included in the offline navigation benchmark.
#include "game/traffic_probe.h"
#include "infantry.h"
namespace PathBench::Traffic {
struct Sample {
    TargetClass id;
    Cell start, goal, last;
    int reached=-1, idle=0, longest=0;
    bool crossed=false;
    Cell idleAt{}, idleGoal{};
    int idleTick=0, changes=0, reaims=0, expired=0, turning=0;
    int longestChanges=0, longestReaims=0, longestExpired=0, longestTurning=0;
    int lastDir=-1;
    Cell lastGoal{};
};

inline bool Tick() {
    static FILE* stream=nullptr;
    static FILE* timings=nullptr;
    static bool checkSight=false;
    static std::vector<Sample> samples;
    static int begin=0, limit=0, firstOre=-1;
    static bool ore=false, attack=false, bridge=false, vertical=false;
    static bool redirect=false, lake=false, recall=false;
    static bool reroute=false, junction=false, turn=false, detour=false;
    static int middle=200, exitDistance=8;
    static int money=0;
    if (!active) {
        char scene[32]{};
        if (!GetEnvironmentVariableA("YR_TRAFFIC",scene,sizeof scene)) return true;
        checkSight=GetEnvironmentVariableA("YR_TRAFFIC_CHECK_SIGHT",nullptr,0)!=0;
        noRelief=GetEnvironmentVariableA("YR_TRAFFIC_NO_RELIEF",nullptr,0)!=0;
        noConvoy=GetEnvironmentVariableA("YR_TRAFFIC_NO_CONVOY",nullptr,0)!=0;
        nearRetry=midRetry=farRetry=emptyRetry=sharedRetry=failedRetry=deferred=merges=keptDeadline=boxedRetry=selfScatter=0;
        noFlow=GetEnvironmentVariableA("YR_TRAFFIC_NO_FLOW",nullptr,0)!=0;
        shortSlots=GetEnvironmentVariableA("YR_TRAFFIC_SHORT_SLOTS",nullptr,0)!=0;
        noCorridor=GetEnvironmentVariableA("YR_TRAFFIC_NO_CORRIDOR",nullptr,0)!=0;
        if (GetEnvironmentVariableA("YR_TRAFFIC_ROUTES",nullptr,0) &&
            fopen_s(&raw,"nav-raw.csv","w")) return true;
        oldEdges=GetEnvironmentVariableA("YR_TRAFFIC_OLD_EDGES",nullptr,0)!=0;
        oldSight=GetEnvironmentVariableA("YR_TRAFFIC_OLD_SIGHT",nullptr,0)!=0;
        original=GetEnvironmentVariableA("YR_TRAFFIC_BASELINE",nullptr,0)!=0;
        prior=original || GetEnvironmentVariableA("YR_TRAFFIC_PRIOR",nullptr,0)!=0;
        previous=prior || GetEnvironmentVariableA("YR_TRAFFIC_PREVIOUS",nullptr,0)!=0;
        originalSlots=previous || GetEnvironmentVariableA("YR_TRAFFIC_OLD_SLOTS",nullptr,0)!=0;
        const bool flowVertical=!std::strcmp(scene,"flowUp") || !std::strcmp(scene,"flowDown");
        const bool flowReverse=!std::strcmp(scene,"flowUp") || !std::strcmp(scene,"flowWest");
        lake=!std::strcmp(scene,"flowLake");
        redirect=!std::strcmp(scene,"flowRedirect");
        recall=!std::strcmp(scene,"flowRecall");
        const bool flowBank=lake || !std::strcmp(scene,"flowBank");
        const bool attackGoal=!std::strcmp(scene,"flowAttack");
        const bool sharedGoal=!std::strncmp(scene,"flow",4);
        const bool combined=!std::strcmp(scene,"formCombined");
        detour=!std::strcmp(scene,"formDetour");
        const bool diagonal=detour || !std::strcmp(scene,"formDiagonal");
        const bool reverse=!std::strcmp(scene,"formReverse");
        turn=!std::strcmp(scene,"formTurn");
        const bool formation=!std::strncmp(scene,"form",4);
        const bool mirror=!std::strcmp(scene,"formFallbackLeft");
        const bool rotated=!std::strcmp(scene,"formFallbackY");
        const bool fogTest=!std::strcmp(scene,"formFog");
        const bool hidden=!std::strcmp(scene,"formHidden");
        const bool sealed=!std::strcmp(scene,"formSealed") || hidden;
        const bool fallback=!std::strcmp(scene,"formFallback") || rotated || mirror || sealed;
        const bool obstructed=!std::strcmp(scene,"formBlocked");
        const bool longWay=!std::strcmp(scene,"singleLong") || !std::strcmp(scene,"singleLongY") ||
            !std::strcmp(scene,"singleLongLate") || !std::strcmp(scene,"singleLongMixed");
        const bool openCross=!std::strcmp(scene,"cross");
        junction=openCross || !std::strcmp(scene,"junction") || !std::strcmp(scene,"junctionRev") ||
            !std::strcmp(scene,"junctionLate");
        if (longWay) exitDistance=20;
        reroute=!std::strcmp(scene,"singleOrder");
        const bool single=longWay || junction || !std::strcmp(scene,"mixed") || !std::strcmp(scene,"mixedOne") || reroute || !std::strcmp(scene,"single") || !std::strcmp(scene,"singleY") ||
            !std::strcmp(scene,"singleOne") || !std::strcmp(scene,"singleLate");
        vertical=flowVertical || rotated || !std::strcmp(scene,"formY") || !std::strcmp(scene,"singleLongY") || !std::strcmp(scene,"vertical") || !std::strcmp(scene,"singleY");
        bridge=!std::strcmp(scene,"bridge");
        const bool pass=single || !std::strcmp(scene,"formFunnel") || !std::strcmp(scene,"formPass") || !std::strcmp(scene,"pass") || !std::strcmp(scene,"oneway") || (vertical && !formation && !flowVertical);
        ore=!std::strcmp(scene,"ore");
        attack=!std::strcmp(scene,"attack");
        if (!sharedGoal && !formation && !bridge && !pass && !ore && !attack && std::strcmp(scene,"column") && std::strcmp(scene,"mixedOpen")) return true;
        if (fopen_s(&stream,"nav.csv","w")) return true;
        if (flowBank || detour || fallback || obstructed || (pass && !openCross)) {
            // A one- or three-cell causeway between two banks, long detours on either side.
            auto water=IsometricTileTypeClass::WaterSet;
            if (!IsometricTileTypes[water]->Is_Tile_Index_Valid(0,true)) return true;
            const bool blocked=fallback || obstructed;
            const int bank=mirror ? 199 : 201;
            const int width=hidden ? 7 : sealed ? 15 : rotated ? 9 : mirror ? 8 : 7;
            const int firstX=flowBank ? 215 : detour ? 198 : blocked ? (fallback ? 247-width : 244) : 201-exitDistance;
            const int lastX=flowBank ? 217 : detour ? 202 : blocked ? (fallback ? 246 : 244) : 199+exitDistance;
            for (int x=firstX;x<=lastX;++x)
            for (int y=flowBank ? 198 : detour ? 219 : blocked ? bank : 134;
                 y<=(flowBank ? 202 : detour ? 225 : blocked ? bank : 266);++y) {
                if (junction && (x==200 || abs(y-200)>=exitDistance)) continue;
                if (!flowBank && !blocked && abs(y-200)<=(single ? 0 : 1)) continue;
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
        }
        const int along=flowReverse ? 167 : 233;
        const int across=!std::strcmp(scene,"flowNorth") ? 194 : !std::strcmp(scene,"flowSouth") ? 206 : 200;
        const Cell sharedCell=flowVertical ? Cell(across,along) : Cell(along,across);
        if (!bridge) for (int i=0;i<Units.Count();++i) {
            auto* u=Units[i];
            if (u->IsInLimbo || (!attack && u->House!=PlayerPtr)) continue;
            const Cell start=u->Get_Cell();
            const int length=longWay ? 80 : 64;
            const Cell goal=sharedGoal ? sharedCell : (vertical || (junction && start.X==200)) ?
                Cell(start.X,start.Y+(start.Y<200 ? length : -length)) :
                Cell(start.X+(start.X<200 ? length : -length),start.Y);
            samples.push_back({TargetClass(u),start,goal,start});
        }
        if (combined) {
            for (int i=0;i<Infantry.Count();++i) {
                auto* u=Infantry[i];
                if (u->IsInLimbo || u->House!=PlayerPtr) continue;
                const Cell start=u->Get_Cell();
                samples.push_back({TargetClass(u),start,start+Cell(64,0),start});
            }
        }
        if (formation) {
            Map.Reveal_The_Map(PlayerPtr);
            if (CurrentObject.Count() || OutList.Count) {
                std::fprintf(stream,"not-empty,%d,%d\n",CurrentObject.Count(),OutList.Count);
                std::fclose(stream);
                return true;
            }
            for (auto& s:samples) {
                auto* u=s.id.As_Foot();
                u->IsSelected=true;
                CurrentObject.Add(u);
            }
        }
        if (GetEnvironmentVariableA("YR_TRAFFIC_COSTS",nullptr,0)) {
            if (fopen_s(&timings,"nav-cost.csv","w")) return true;
            expanded=candidates=reused=steps=0; flowRequests=flowBuilt=flowSamples=flowLookups=flowHits=flowTerrain=flowZone=flowBlocked=0;
            profile=true;
            std::fprintf(timings,"tick,ns,expanded,candidates,reused,steps,flow_requests,flow_builds,flow_cells,flow_queries,flow_hits,flow_terrain,flow_zone,flow_blocked,retry_near,retry_mid,retry_far,retry_empty,retry_shared,retry_failed,deferred,merges,kept_deadline,boxed_retry,self_scatter_avoided");
            for (auto name:{"other","unit","base","driver","motion","start","cell","mark","basic","search","lane","footcell","techcell","threat","crush","sight","shadow"})
                std::fprintf(timings,",%s_ns,%s_calls",name,name);
            std::fprintf(timings,"\n");
        }
        if (GetEnvironmentVariableA("YR_TRAFFIC_EDGES",nullptr,0)) {
            if (fopen_s(&edges,"nav-edges.csv","w")) return true;
            std::fprintf(edges,"frame,search,x,y,face,height,layer,speed,zone,move,empty\n");
        }
        active=true;
        begin=Frame;
        money=PlayerPtr->Available_Money();
        limit=recall ? 2600 : combined ? 2000 : longWay ? 2200 : ore ? 1800 : 1200;
        std::fprintf(stream,"start,%s,%d,%d,%d,%d\n",scene,int(samples.size()),limit,int(originalSlots),money);
        if (formation) {
            const Cell click=diagonal ? Cell(221,244) : reverse ? Cell(179,156) : vertical ? Cell(200,241) : Cell(samples.size()==1 ? 246 : 241,200);
            // Hide one water cell only while issuing the command.
            auto* masked=hidden ? &Map[Cell(243,201)] : nullptr;
            if (masked) masked->IsMapped=false;
            const bool hadFog=Scen->Special.IsFogOfWar, clear=PlayerPtr->IsVisionary;
            const bool fogged=Map[click].IsFogged;
            if (fogTest) {
                Scen->Special.IsFogOfWar=true;
                PlayerPtr->IsVisionary=false;
                Map[click].IsFogged=true;
            }
            auto start=std::chrono::steady_clock::now();
            Map.Active_Click(nullptr,click,ACTION_MOVE);
            auto end=std::chrono::steady_clock::now();
            if (fogTest) {
                Map[click].IsFogged=fogged;
                PlayerPtr->IsVisionary=clear;
                Scen->Special.IsFogOfWar=hadFog;
            }
            if (masked) masked->IsMapped=true;
            std::fprintf(stream,"click,%d,%d,%d,%lld\n",click.X,click.Y,OutList.Count,
                std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count());
            for (int i=0;i<OutList.Count;++i) {
                const auto& order=OutList[i].Data.MegaMission;
                auto* cell=order.Destination.As_Cell();
                auto* unit=order.Whom.As_Foot();
                if (OutList[i].Type!=EventClass::MEGAMISSION || order.Mission!=MISSION_MOVE || !cell || !unit) {
                    std::fprintf(stream,"invalid,%d\n",i);
                    std::fclose(stream);
                    return true;
                }
                auto from=unit->Get_Cell();
                if (i>=int(samples.size()) || samples[i].start!=from) {
                    std::fprintf(stream,"unexpected actor,%d\n",i);
                    std::fclose(stream);
                    return true;
                }
                // Keep the original unshifted target as a reference for
                // shared-click controls. Python checks actual slots independently.
                if (fallback && !sealed && !originalSlots && !shortSlots)
                    samples[i].goal=cell->CellID;
                std::fprintf(stream,"slot,%d,%d,%d,%d\n",from.X,from.Y,cell->CellID.X,cell->CellID.Y);
            }
        }
        for (auto& s:samples) {
            auto* u=s.id.As_Unit();
            if (formation) {
                if (diagonal || reverse) s.goal=s.start+(reverse ? Cell(-44,-44) : Cell(44,44));
                if (obstructed && s.start.Y==201 && s.start.X<=180) --s.goal.X;
                continue;
            }
            if (ore) {
                u->QueueMission(MISSION_HARVEST,true);
                u->Storage.Increase_Amount(u->Class->Capacity,0);
            } else {
                EventClass order(u->House->HeapID,s.id,(attack || attackGoal) ? MISSION_ATTACK_MOVE : MISSION_MOVE,
                    TargetClass(),TargetClass(s.goal),TargetClass());
                order.Execute();
            }
        }
        std::fflush(stream);
        return false;
    }
    const int elapsed=Frame-begin;
    // Diagnostic only, outside the simulation timer. Sample the whole grid
    // on selected ticks so cells behind the convoy are also checked.
    if (checkSight && (elapsed==1 || elapsed==2 || elapsed==13 || elapsed==46 ||
                       elapsed==300 || elapsed==600 || elapsed==limit)) {
        unsigned long long hash=14695981039346656037ULL, dirty=hash, art=hash;
        auto add=[&](unsigned value) { hash=(hash^value)*1099511628211ULL; };
        for (int i=0;i<Map.Array.Length();++i) {
            const auto* c=Map.Array[i];
            if (!c) continue;
            add(i);
            add(c->ShroudCounter);
            add(c->GapsCoveringThisCell);
            // CellClass drawing can recompute these frames on presentation.
            art=(art^unsigned(c->ShadowFrame))*1099511628211ULL;
            art=(art^unsigned(c->FogFrame))*1099511628211ULL;
            add(c->IsMapped | c->IsVisible<<1 | c->IsFogMapped<<2 | c->IsFogVisible<<3 |
                c->IsToFog<<4 | c->IsToShroud<<5);
            // Tactical::Flag_Cell consumes this flag only inside the current
            // viewport. Record it separately from simulated visibility.
            if (c->VisibilityChanged) dirty=(dirty^unsigned(i))*1099511628211ULL;
        }
        std::fprintf(stream,"sight,%d,%016llx\n",elapsed,hash);
        std::fprintf(stream,"redraw,%d,%016llx,%016llx\n",elapsed,dirty,art);
    }
    if (profile) {
        std::fprintf(timings,"%d,%lld,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",elapsed,logicNs,expanded,candidates,reused,steps,
            flowRequests,flowBuilt,flowSamples,flowLookups,flowHits,flowTerrain,flowZone,flowBlocked);
        std::fprintf(timings,",%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",nearRetry,midRetry,farRetry,emptyRetry,sharedRetry,failedRetry,deferred,merges,keptDeadline,boxedRetry,selfScatter);
        nearRetry=midRetry=farRetry=emptyRetry=sharedRetry=failedRetry=deferred=merges=keptDeadline=boxedRetry=selfScatter=0;
        expanded=candidates=reused=steps=0; flowRequests=flowBuilt=flowSamples=flowLookups=flowHits=flowTerrain=flowZone=flowBlocked=0;
        for (int i=0;i<Count;++i) std::fprintf(timings,",%lld,%u",costs[i],calls[i]);
        std::fprintf(timings,"\n");
    }
    if (turn && elapsed==160) {
        const Cell second=Cell(193,246);
        if (OutList.Count) return true;
        Map.Active_Click(nullptr,second,ACTION_MOVE);
        if (OutList.Count!=int(samples.size())) return true;
        for (int i=0;i<OutList.Count;++i) {
            auto& event=OutList[i];
            const auto& order=event.Data.MegaMission;
            auto* u=samples[i].id.As_Unit();
            if (!u || event.Type!=EventClass::MEGAMISSION || order.Mission!=MISSION_MOVE ||
                order.Whom.As_Unit()!=u || order.Destination.RTTI!=RTTI_CELL) return true;
            const Cell pos=u->Get_Cell(), dest=order.Destination.As_Cell()->CellID;
            std::fprintf(stream,"turn,%d,%d,%d,%d,%d,%d\n",samples[i].start.X,samples[i].start.Y,
                pos.X,pos.Y,dest.X,dest.Y);
        }
        for (auto& s:samples) {
            s.goal=s.start+Cell(15,46);
            s.reached=-1;
        }
    }
    int arrived=0, alive=0, crossed=0, stopped=0, longest=0;
    static unsigned long long positions=14695981039346656037ULL;
    for (auto& s:samples) {
        auto* u=s.id.As_Foot();
        if (checkSight) {
            // Keep the original sample order, including units no longer present.
            auto add=[&](unsigned value) { positions=(positions^value)*1099511628211ULL; };
            if (u && u->IsActive && !u->IsInLimbo) {
                add(u->PositionCoord.X);
                add(u->PositionCoord.Y);
                add(u->PositionCoord.Z);
            } else add(~0u);
        }
        if (!u || !u->IsActive || u->IsInLimbo) continue;
        ++alive;
        const Cell pos=u->Get_Cell();
        if ((lake || detour) && Map[pos].Land_Type()==LAND_WATER) {
            std::fprintf(stream,"water,%d,%d,%d\n",elapsed,pos.X,pos.Y);
            std::fclose(stream);
            return true;
        }
        if (recall && elapsed==800) {
            const bool blocked=u->IsToPathAroundBlockage;
            const int delay=u->PathDelay;
            s.goal=Cell(180+(s.start.X-184)*3,200+(s.start.Y-200)*3);
            s.reached=-1;
            s.idle=0;
            EventClass order(u->House->HeapID,s.id,MISSION_MOVE,TargetClass(),TargetClass(s.goal),TargetClass());
            order.Execute();
            std::fprintf(stream,"recall,%d,%d,%d,%d,%d,%d,%d,%d\n",s.start.X,s.start.Y,s.goal.X,s.goal.Y,
                int(blocked),delay,int(u->IsToPathAroundBlockage),int(u->PathDelay));
        }
        if (redirect && elapsed==45 && s.start.X==179 && s.start.Y==200) {
            s.goal=Cell(165,200);
            EventClass order(u->House->HeapID,s.id,MISSION_MOVE,TargetClass(),TargetClass(s.goal),TargetClass());
            order.Execute();
            std::fprintf(stream,"redirect,%d,%d,%d\n",elapsed,s.goal.X,s.goal.Y);
        }
        if (reroute && elapsed==140 && s.start.X>200) {
            if (s.start.X==218)
                std::fprintf(stream,"change,%d,%d,%d\n",pos.X,pos.Y,int(u->IsToPathAroundBlockage));
            s.goal=Cell(s.start.X+10,212);
            EventClass order(u->House->HeapID,s.id,MISSION_MOVE,TargetClass(),TargetClass(s.goal),TargetClass());
            order.Execute();
        }
        const bool alongY=vertical || (junction && s.start.X==200);
        const int initial=alongY ? s.start.Y : s.start.X;
        const int now=alongY ? pos.Y : pos.X;
        if (turn ? (elapsed>=160 && pos.Y>=220) : initial<middle ? now>=middle+exitDistance : now<=middle-exitDistance) s.crossed=true;
        crossed+=s.crossed;
        if (s.reached<0 && (ore ? static_cast<UnitClass*>(u)->Tiberium_Load()==0 :
            (abs(pos.X-s.goal.X)<=1 && abs(pos.Y-s.goal.Y)<=1))) s.reached=elapsed;
        if (s.reached>=0) ++arrived;
        if (s.reached<0 && u->NavCom && pos==s.last) {
            ++stopped;
            ++s.idle;
            if (profile) {
                const Cell dest=u->NavCom->Destination_Coord().As_Cell();
                if (s.idle==1) s.changes=s.reaims=s.expired=s.turning=0;
                else {
                    s.changes+=s.lastDir!=int(u->Path[0]);
                    s.reaims+=s.lastGoal!=dest;
                }
                s.lastDir=int(u->Path[0]);
                s.lastGoal=dest;
                s.expired+=u->IsToPathAroundBlockage && u->BlockagePathDelay==0;
                s.turning+=u->PrimaryFacing.Is_Rotating();
                if (s.idle>s.longest) {
                    s.idleTick=elapsed;
                    s.idleAt=pos;
                    s.idleGoal=dest;
                    s.longestChanges=s.changes;
                    s.longestReaims=s.reaims;
                    s.longestExpired=s.expired;
                    s.longestTurning=s.turning;
                }
            }
            s.longest=(std::max)(s.longest,s.idle);
        } else s.idle=0;
        s.last=pos;
        longest=(std::max)(longest,s.longest);
    }
    const int credits=PlayerPtr->Available_Money()-money;
    if (credits>0 && firstOre<0) firstOre=elapsed;
    std::fprintf(stream,"tick,%d,%lld,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d\n",elapsed,logicNs,
        plans,retries,blocks,waits,alive,crossed,arrived,stopped,longest,credits);
    if (elapsed<limit) return false;
    if (checkSight) std::fprintf(stream,"positions,%016llx\n",positions);
    for (const auto& s:samples) {
        if (profile && s.longest>=60)
            std::fprintf(stream,"stall,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",s.start.X,s.start.Y,
                s.longest,s.idleTick,s.idleAt.X,s.idleAt.Y,s.idleGoal.X,s.idleGoal.Y,
                s.longestChanges,s.longestReaims,s.longestExpired,s.longestTurning);
        std::fprintf(stream,"end,%d,%d,%d,%d,%d,%d\n",s.start.X,s.start.Y,s.last.X,s.last.Y,s.reached,s.longest);
    }
    std::fprintf(stream,"done,%d,%d\n",elapsed,firstOre);
    if (profile) { std::fclose(timings); timings=nullptr; profile=false; }
    if (raw) { std::fclose(raw); raw=nullptr; }
    if (edges) { std::fclose(edges); edges=nullptr; }
    std::fclose(stream);
    return true;
}
}
