// Only included by the opt-in benchmark build. Offline mission driver.
#include "display/vxl_benchmark.h"
#include "unit.h"
#include "unittype.h"
#include "event.h"
#include "builtype.h"
#include "factory.h"
#include "houstype.h"
#include "isotype.h"
#include "game/zone_graph.h"
#include "game/ecs/parallel.h"
#include "game/ares_screenshot.h"
#include "building.h"
#include <cstring>
#include <vector>

extern Rect TacticalDimensions;

namespace ZepBenchmark {
#include "game/zep_building_audit.inc"
enum Scenario { Takeoff, Stationary, Turret, Turning, Counter, Mixed, Patrol, Combat, Base, Skirmish, Naval };
constexpr int PatrolLeg = 128;
struct Vehicle {
    TargetClass id;
    Coord start;
    Coord outward{};
    bool advanced = false;
};
struct Side {
    int live{}, advanced{}, health{}, shots{}, firstShot{}, lastShot{};
};
struct Sample {
    int tick, live, airborne, cruising, moved, inView, issued, advanced, returned;
    int buildings{}, mobiles{}, ai{}, shipCount{}, zeps{}, placed{};
    Side sides[2]{};
    unsigned long long randomState{}, sampleState = 14695981039346656037ULL;

    // Diagnostic only. Fold stable integers into the existing checkpoint
    // visit, before camera culling. Never inspect addresses or request an RNG draw.
    void Record(unsigned value) noexcept {
        sampleState = (sampleState ^ value) * 1099511628211ULL;
    }
};
// Only the isolated combat map sets these pointers. Count projectiles
// actually returned by Fire_At, never orders, turret motion or muzzle art.
struct CombatTick {
    HouseClass* owners[2]{};
    Side sides[2]{};
    int tick{};
};
static CombatTick combat;
static bool queueAllowed = true;

void RecordShot(HouseClass const* house) {
    if (!combat.tick || !house) return;
    auto* side = house == combat.owners[0] ? &combat.sides[0] :
        house == combat.owners[1] ? &combat.sides[1] : nullptr;
    if (!side) return;
    if (!side->shots++) side->firstShot = combat.tick;
    side->lastShot = combat.tick;
}

struct Run {
    int start = -1;
    int presentOrder = 0;

    // Timed combat only. Keep the first 32 frames synchronous and give
    // each arm both early and late blocks in every group of 48 frames.
    bool AllowQueue(int tick) const {
        if (!presentOrder) return true;
        if (tick < 32) return false;
        const int block = ((tick - 32) / 12) % 4;
        return (block == 1 || block == 2) == (presentOrder > 0);
    }

    int duration = 0;
    int orders = 0;
    int minFps = 0;
    int submissions = 0;
    LONGLONG windowStart = 0;
    LARGE_INTEGER hz{};
    std::vector<Vehicle> fleet;
    Scenario scenario = Takeoff;
    // Sized once before timing. Late GPU results refer to the original tick.
    std::vector<VxlBench::Counters> counters;
    YR::ECS::WorkTotals initialNavigation{}, initialAssault{}, initialFog{}, initialShroud{};
    bool localFog{}, reveal{};
    std::vector<LONGLONG> orderTicks;
    std::vector<LONGLONG> presents;
    std::vector<LONGLONG> timestamps;
    std::vector<Sample> samples;

    int placed = 0;
    bool Battle() const { return scenario == Combat || scenario == Naval; }

    // The ship lane must exist before Unlimbo. The two dry banks hold the
    // preplaced jumpjets. Rebuild connectivity once, outside the sample.
    bool Sea() {
        const auto water=IsometricTileTypeClass::WaterSet;
        if (unsigned(water)>=unsigned(IsometricTileTypes.Count()) ||
            !IsometricTileTypes[water]->Is_Tile_Index_Valid(0,true)) return false;
        for (int x=188;x<=212;++x) for (int y=160;y<=240;++y) {
            const Cell c(x,y);
            auto& tile=Map[c];
            tile.ITType=water;
            tile.SubTile=0;
            tile.Recalc_Attributes();
            if (tile.Land!=LAND_WATER) return false;
            tile.Recalc_Passability();
            Map.CellZones[Map.Get_Cell_Zone_Index(c)].Passability=tile.Passability;
        }
        YR::Navigation::InvalidateTerrain();
        Map.Zone_Reset();
        Map.Reset_All_Subzones();
        const auto destroyer=UnitTypeClass::From_Name("DEST");
        const auto aegis=UnitTypeClass::From_Name("AEGIS");
        if (unsigned(destroyer)>=unsigned(UnitTypes.Count()) || unsigned(aegis)>=unsigned(UnitTypes.Count())) return false;
        for (int side : {-1,1}) for (int i=0;i<24;++i) {
            const Cell pos(200+side*(6+3*(i/12)),189+2*(i%12));
            auto* type=UnitTypes[i>=12 && i%3==0 ? aegis : destroyer];
            auto* ship=type->Create_One_Of(side<0 ? PlayerPtr : combat.owners[1]);
            if (!ship || !ship->Unlimbo(pos.As_Coord(Map.Get_Height_GL(pos)),side<0 ? DIR_E : DIR_W)) {
                delete ship;
                return false;
            }
        }
        return true;
    }

    // Submit normal factory requests and place finished buildings. A missed
    // placement or blocked exit cannot count as production in the report.
    void Produce() {
        const auto station=BuildingTypeClass::From_Name("NAPOWR");
        const auto tank=UnitTypeClass::From_Name("HTNK");
        if (unsigned(station)>=unsigned(BuildingTypes.Count()) || unsigned(tank)>=unsigned(UnitTypes.Count())) return;
        auto line=[&](RTTIType type,int id,int category,Cell where) {
            auto* factory=PlayerPtr->Fetch_Factory(type,false,category);
            if (!factory || !factory->Get_Object()) {
                if (PlayerPtr->Begin_Production(type,id,false,false)==PROD_OK) ++orders;
            } else if (factory->Has_Completed() && PlayerPtr->Place_Object(type,id,false,where) &&
                type==RTTI_BUILDINGTYPE) ++placed;
        };
        if (placed<4) line(RTTI_BUILDINGTYPE,station,BuildingTypes[station]->BuildCat,Cell(193+3*placed,201));
        line(RTTI_UNITTYPE,tank,0,CELL_NONE);
    }

    void SampleFleet(int tick) {
        Sample s{tick};
        s.randomState = Scen->RandomNumber.Diagnostic_State_Hash();
        s.issued = orders;
        s.placed = placed;
        if (scenario==Base || scenario==Skirmish) {
            // Read maintained counts for the eight slots, not a scan of the armies.
            for (int i=0;i<Houses.Count();++i) {
                const auto* h=Houses[i];
                if (!h || !h->Class || h->Class->IsMultiplayPassive || h->IsDefeated) continue;
                s.ai+=!h->Is_Human_Player();
                s.buildings+=h->CurBuildings;
                s.mobiles+=h->CurUnits+h->CurInfantry+h->CurAircraft;
                s.Record(i);
                s.Record(h->CurBuildings);
                s.Record(h->CurUnits);
                s.Record(h->CurInfantry);
                s.Record(h->CurAircraft);
            }
        }
        if (Battle()) {
            s.sides[0] = combat.sides[0];
            s.sides[1] = combat.sides[1];
        }
        // Resolve only the initial cohort, at fixed checkpoints. A destroyed
        // unit must not leave a dangling pointer or inflate the success count.
        for (auto& entry : fleet) {
            auto* unit = entry.id.As_Unit();
            if (!unit || !unit->IsActive || unit->IsInLimbo || unit->Strength <= 0) continue;
            const Coord pos = unit->Get_Coord();
            const int height = unit->HeightAGL;
            s.Record(entry.id.Value());
            s.Record(pos.X);
            s.Record(pos.Y);
            s.Record(pos.Z);
            s.Record(height);
            s.Record(unit->Strength);
            s.Record(unit->Ammo);
            s.Record(unsigned(unit->Get_Mission()));
            if (localFog) {
                // Read only this cohort's occupied cells, never the whole map.
                const auto& cell = Map[pos];
                s.Record(cell.IsMapped | (cell.IsVisible << 1) |
                    (cell.IsFogMapped << 2) | (cell.IsFogVisible << 3) | (cell.IsToFog << 4));
            }
            ++s.live;
            if (scenario==Naval) {
                if (unit->Class->Naval) ++s.shipCount;
                else if (height>0) ++s.zeps;
            }
            s.airborne += height > 0;
            s.cruising += height >= 750; // stock ZEP, in leptons
            s.moved += pos.X != entry.start.X || pos.Y != entry.start.Y;
            if (Battle()) {
                const int team = unit->House == PlayerPtr ? 0 : 1;
                auto& side = s.sides[team];
                ++side.live;
                side.health += unit->Strength;
                const int delta = pos.X - entry.start.X + pos.Y - entry.start.Y;
                side.advanced += (team ? -delta : delta) >= 512;
            }
            if (scenario == Patrol && tick && tick % PatrolLeg == 0) {
                // Require a genuine round trip in world coordinates, even
                // if congestion delays arrival at the exact target cell.
                if (tick / PatrolLeg % 2) {
                    entry.outward = pos;
                    entry.advanced = pos.X - entry.start.X >= 512 && pos.Y - entry.start.Y >= 512;
                } else if (entry.advanced && entry.outward.X - pos.X >= 512 && entry.outward.Y - pos.Y >= 512) {
                    ++s.returned;
                }
                s.advanced += entry.advanced;
            }
            Point2D p;
            s.inView += TacticalMap->Coord_To_Pixel(pos, p) &&
                unsigned(p.X) < unsigned(TacticalDimensions.Width) &&
                unsigned(p.Y) < unsigned(TacticalDimensions.Height);
        }
        samples.push_back(s);
    }

    bool Begin() {
        start = Frame;
        initialNavigation = YR::ECS::navigationWork;
        initialAssault = YR::ECS::assaultWork;
        initialFog = YR::ECS::fogWork;
        initialShroud = YR::ECS::shroudWork;
        YR::ECS::shroudAudit = {};
        QueryPerformanceFrequency(&hz);
        char fps[8]{};
        const DWORD length = GetEnvironmentVariableA("YR_ZEP_BENCH_MIN_FPS", fps, sizeof(fps));
        if (length && length < sizeof(fps)) minFps = std::clamp(atoi(fps), 0, 60);
        presents.reserve(duration + 1);
        timestamps.reserve(duration + 1);
        samples.reserve(6 + duration / 64);
        counters.resize(duration);
        orderTicks.resize(duration);
        const auto type = UnitTypeClass::From_Name(scenario == Takeoff ? "ZEP" : "HTNK");
        if (type == UNIT_NONE) return false;
        if (Battle()) combat.owners[0] = PlayerPtr;
        if (scenario==Naval) {
            for (int i=0;i<Houses.Count();++i)
                if (Houses[i] && !_stricmp(Houses[i]->IniName,"Americans")) combat.owners[1]=Houses[i];
            if (!combat.owners[1] || !Sea()) return false;
        }
        char fog[2]{};
        localFog = GetEnvironmentVariableA("YR_ZEP_BENCH_FOG", fog, sizeof fog) == 1 && fog[0] == '1';
        char full[2]{};
        reveal = GetEnvironmentVariableA("YR_ZEP_BENCH_REVEAL", full, sizeof full) == 1 && full[0] == '1';
        if (reveal && (!localFog || duration < 256)) return false;
        if (localFog) {
            if ((scenario != Combat && scenario != Patrol) || !Scen->Special.IsFogOfWar ||
                PlayerPtr->IsVisionary || PlayerPtr->IsDefeated || Session.MultiplayerObserver) return false;
            YR::DebugLog::Write("bench-visibility: local-fog");
        } else if (Battle() || scenario==Base) Map.Reveal_The_Map(PlayerPtr);
        if (scenario==Skirmish) { SampleFleet(0); return true; }
        // One pass over preplaced units before timing. Preserve map order.
        fleet.reserve(Units.Count());
        for (int i = 0; i < Units.Count(); ++i) {
            auto* unit = Units[i];
            if (unit->IsInLimbo) continue;
            if (Battle()) {
                if (unit->House != PlayerPtr) {
                    if (!unit->House || _stricmp(unit->House->IniName, "Americans") ||
                        unit->House->Is_Ally(PlayerPtr) || PlayerPtr->Is_Ally(unit->House)) continue;
                    combat.owners[1] = unit->House;
                }
                fleet.push_back({TargetClass(unit), unit->Get_Coord()});
                continue;
            }
            if (unit->House != PlayerPtr) continue;
            if (scenario == Patrol || unit->Class == UnitTypes[type] || (scenario == Mixed && !_stricmp(unit->Class->IniName,"MTNK")))
                fleet.push_back({TargetClass(unit), unit->Get_Coord()});
        }
        SampleFleet(0);
        return true;
    }

    // Synthetic pose load, not a navigation benchmark. Use the same 32
    // headings as the draw matrices. A full cycle takes 32 ticks. Only the
    // fixed cohort is touched, once per pose change, before FrameCost::Begin.
    void Pose(int tick) {
        if (scenario == Stationary && tick) return;
        unsigned index = 0;
        for (const auto& entry : fleet) {
            const unsigned i = index++;
            auto* unit = entry.id.As_Unit();
            if (!unit || !unit->IsActive || unit->IsInLimbo || unit->Strength <= 0) continue;
            const unsigned phase = scenario == Stationary ? 0 : (i * 13) & 31u;
            const unsigned body = (scenario == Stationary || scenario == Turret) ? 0u : (phase + tick) & 31u;
            const unsigned turret = scenario == Counter || scenario == Mixed ? (i/32 - tick) & 31u :
                scenario == Turret ? (phase + tick) & 31u : body;
            unit->PrimaryFacing.Set(DirType(Dir32(body)));
            unit->SecondaryFacing.Set(DirType(Dir32(turret)));
        }
    }

    void Order(int tick) {
        // Same tick, same native event handler as a player move. Bypass
        // packet batching and give each vehicle a distinct destination.
        for (const auto& entry : fleet) {
            const Cell origin = entry.start.As_Cell();
            if (Battle()) {
                auto* unit = entry.id.As_Unit();
                if (!unit || !unit->House) continue;
                // Jumpjets need a valid landing cell on the opposite bank.
                const int distance = scenario == Naval && !unit->Class->Naval ? 28 : 12;
                const int step = unit->House == PlayerPtr ? distance : -distance;
                const Cell goal(origin.X + step, origin.Y + (scenario==Naval ? 0 : step));
                EventClass attack(unit->House->HeapID, entry.id, MISSION_ATTACK_MOVE,
                    TargetClass(), TargetClass(goal), TargetClass());
                attack.Execute();
                ++orders;
                continue;
            }
            const int distance = scenario == Patrol ? (tick / PatrolLeg % 2 ? 0 : 4) : 20;
            const Cell dest(origin.X + distance, origin.Y + distance);
            EventClass move(PlayerPtr->HeapID, entry.id, MISSION_MOVE, TargetClass(), TargetClass(dest), TargetClass());
            move.Execute();
            ++orders;
        }
    }

    // Only checkpoint between measurement windows, never do per-frame IO.
    bool Checkpoint(int tick) {
        const auto now = timestamps.back();
        if (!tick) {
            windowStart = now;
            return false;
        }
        submissions += presents.back() >= 0;
        const auto elapsed = now - windowStart;
        const bool window = elapsed >= 4 * hz.QuadPart;
        const bool slow = window && tick < duration && submissions * hz.QuadPart < minFps * elapsed;
        if (window) {
            submissions = 0;
            windowStart = now;
        }
        if (slow || tick == duration || tick == 1 || tick == 30 || tick == 125 || tick == 160 ||
            (scenario >= Combat && tick % 64 == 0) ||
            (scenario == Patrol && tick % PatrolLeg == 0))
            SampleFleet(tick);
        if (window || tick == duration || tick == 1 || tick == 160) Write(tick);
        if (slow) YR::DebugLog::Write("ZEP benchmark: below %d FPS, stopped at tick %d", minFps, tick);
        return slow || tick == duration;
    }

    void Write(int tick) const {
        FILE* file = nullptr;
        if (!fopen_s(&file, "vxl-counters.csv", "w")) {
            VxlBench::Counters::Header(file);
            for (int i=0; i<tick; ++i) counters[i].Write(file,i+1);
            fclose(file);
        }
        if (fopen_s(&file, "zep-frames.csv", "w")) return;
        fprintf(file, "tick,frame_us,present_start_us,order_us%s\n", presentOrder ? ",game_frame,allow_queue" : "");
        for (int i = 1; i <= tick; ++i) {
            fprintf(file, "%d,%lld,%lld,%lld", i, (timestamps[i] - timestamps[i-1]) * 1000000 / hz.QuadPart,
                presents[i], orderTicks[i-1] * 1000000 / hz.QuadPart);
            if (presentOrder) fprintf(file, ",%d,%d", start + i - 1, int(AllowQueue(i - 1)));
            fputc('\n', file);
        }
        fclose(file);
        if (fopen_s(&file, "zep-checkpoints.csv", "w")) return;
        fprintf(file, "tick,live,airborne,at_750,moved_xy,in_view,orders,advanced,returned");
        if (Battle())
            fprintf(file, ",red_live,red_advanced,red_hp,red_shots,red_first,red_last,blue_live,blue_advanced,blue_hp,blue_shots,blue_first,blue_last");
        if (scenario>=Base) fprintf(file,",buildings,mobiles,ai,ships,flying_zeps,placed");
        fputs(",rng_state,sample_state\n", file);
        for (const auto& s : samples) {
            fprintf(file, "%d,%d,%d,%d,%d,%d,%d,%d,%d", s.tick, s.live, s.airborne, s.cruising,
                s.moved, s.inView, s.issued, s.advanced, s.returned);
            if (Battle()) {
                for (const auto& side : s.sides)
                    fprintf(file, ",%d,%d,%d,%d,%d,%d", side.live, side.advanced, side.health,
                        side.shots, side.firstShot, side.lastShot);
            }
            if (scenario>=Base) fprintf(file,",%d,%d,%d,%d,%d,%d",s.buildings,s.mobiles,s.ai,s.shipCount,s.zeps,s.placed);
            fprintf(file,",%llu,%llu\n",s.randomState,s.sampleState);
        }
        fclose(file);
    }
};

bool Tick() {
    if (Session.Play || !YR::Spawn::Enabled() || !Scen || !PlayerPtr) return false;
    static Run run;
    static int warmUntil=-1;
    if (run.start < 0) {
        char value[16]{};
        const DWORD length = GetEnvironmentVariableA("YR_ZEP_BENCH_FRAMES", value, sizeof(value));
        if (!length || length >= sizeof(value)) return false;
        run.duration = atoi(value);
        if (run.duration < 30 || run.duration > 1200) return false;
        char mode[8]{};
        const auto n=GetEnvironmentVariableA("YR_ZEP_BENCH_SCENE",mode,sizeof(mode));
        if (!n || n >= sizeof(mode)) return false;
        char* end = nullptr;
        const long scene = strtol(mode, &end, 10);
        if (*end || scene < Takeoff || scene > Naval) return false;
        run.scenario = Scenario(scene);
        if (run.scenario==Skirmish) {
            if (Session.Type!=GAME_SKIRMISH || _stricmp(Scen->ScenarioName,"XMP27T8.MAP")) return false;
            if (warmUntil<0) {
                PlayerPtr->AI_Takeover();
                PlayerPtr->IsBaseBuilding=PlayerPtr->IsStarted=true;
                Map.Reveal_The_Map(PlayerPtr);
                warmUntil=Frame+7200;
                buildingAudit.Begin();
            }
            if (buildingAudit.active) buildingAudit.Tick();
            if (Frame<warmUntil) return false;
        } else if (Session.Type!=GAME_NORMAL || _stricmp(Scen->ScenarioName,"ZEPBENCH.MAP")) return false;
        if (run.scenario == Combat) {
            char order[5]{};
            if (GetEnvironmentVariableA("YR_ZEP_BENCH_PRESENT_ORDER", order, sizeof(order)) == 4) {
                if (!std::strcmp(order, "ABBA")) run.presentOrder = 1;
                if (!std::strcmp(order, "BAAB")) run.presentOrder = -1;
            }
        }
        if (!run.Begin()) { YR::DebugLog::Write("Benchmark setup failed"); return true; }
        char unpaced[2]{};
        VxlBench::uncapped = GetEnvironmentVariableA("YR_ZEP_BENCH_UNCAPPED", unpaced, sizeof unpaced) == 1 &&
            unpaced[0] == '1' && !Session.Record && !YR::Spawn::Replay::Active();
        if (VxlBench::uncapped) YR::DebugLog::Write("bench-pacing: no local wait, sync interval 0");
    }
    const int tick = Frame - run.start;
    if (tick != int(run.timestamps.size())) return false; // repeated message pumps
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    run.timestamps.push_back(now.QuadPart);
    // Peek before PerfHud::Tick consumes the previous battlefield present.
    run.presents.push_back(YR::PerfHud::presentation.stamp);
    VxlBench::current = nullptr;
    if (run.Checkpoint(tick)) {
        // Scope the CPU work to this measurement, excluding load and the
        // skirmish warmup. Timings and worker scheduling never enter the
        // deterministic checkpoints that the suite compares.
        if (YR::ECS::SimulationConfigured()) {
            const auto report = [&](const char* group, const YR::ECS::WorkTotals& a, const YR::ECS::WorkTotals& b) {
                const auto us = [&](std::uint64_t ticks) { return ticks * 1000000ull / run.hz.QuadPart; };
                YR::DebugLog::Write("bench-ecs: group=%s limit=%u batches=%llu submissions=%llu assisted=%llu items=%llu offloaded=%llu elapsed_us=%llu join_us=%llu",
                    group, YR::Workers::SimulationLimit(), b.batches - a.batches, b.submissions - a.submissions,
                    b.assisted - a.assisted, b.items - a.items, b.offloaded - a.offloaded,
                    us(b.elapsedTicks - a.elapsedTicks), us(b.joinTicks - a.joinTicks));
            };
            report("navigation", run.initialNavigation, YR::ECS::navigationWork);
            report("assault", run.initialAssault, YR::ECS::assaultWork);
            report("fog", run.initialFog, YR::ECS::fogWork);
            report("shroud", run.initialShroud, YR::ECS::shroudWork);
        }
        const auto& audit = YR::ECS::shroudAudit;
        YR::DebugLog::Write("bench-shroud: cells=%llu reused=%llu digest=%llu changes=%llu",
            audit.cells, audit.reused, audit.digest, audit.changes);
        if (run.reveal) {
            // Once, after the final measured timestamp and file capture. Check
            // every final cell, including cells the sparse pass did not visit.
            Sample end{};
            unsigned cells{};
            Map.Reset_Iterator();
            for (auto* cell = Map.Iterate(); cell; cell = Map.Iterate()) {
                end.Record(cell->CellID.X + cell->CellID.Y * MAP_CELL_W);
                end.Record(std::uint8_t(cell->ShadowFrame) | (std::uint8_t(cell->FogFrame) << 8) |
                    (cell->IsMapped << 16) | (cell->IsVisible << 17) | (cell->IsFogMapped << 18) |
                    (cell->IsFogVisible << 19) | (cell->IsToFog << 20) | (cell->IsToShroud << 21) |
                    (cell->IsFogged << 22));
                ++cells;
            }
            YR::DebugLog::Write("bench-shroud-final: cells=%u digest=%llu reveal_us=%llu refresh_us=%llu refresh_cells=%llu",
                cells, end.sampleState, audit.revealTicks * 1000000ull / run.hz.QuadPart,
                audit.refreshTicks * 1000000ull / run.hz.QuadPart, audit.refreshedCells);
        }
        VxlBench::uncapped = false;
        combat = {};
        return true;
    }
    if (run.Battle()) combat.tick = tick + 1;
    VxlBench::current = &run.counters[tick];
    if (run.reveal && tick == 64) {
        // One normal full reveal after warmup. No synthetic per-frame
        // invalidation, forced timer, mod dependency or extra map walk.
        LARGE_INTEGER before, after;
        QueryPerformanceCounter(&before);
        Map.Reveal(PlayerPtr);
        QueryPerformanceCounter(&after);
        YR::ECS::shroudAudit.revealTicks = after.QuadPart - before.QuadPart;
        YR::ECS::shroudAudit.awaitingRefresh = true;
        if (PlayerPtr->IsVisionary)
            YR::DebugLog::Write("bench-visibility: full-reveal tick=64");
    }
    queueAllowed = run.AllowQueue(tick);
    LARGE_INTEGER begin, end;
    QueryPerformanceCounter(&begin);
    if (run.scenario==Base) {
        if (!(tick%8)) run.Produce();
    } else if (run.scenario==Skirmish) {
        // All production, target selection and movement belong to the native AI.
    } else if (run.scenario != Takeoff && run.scenario != Patrol && !run.Battle()) {
        run.Pose(tick);
        QueryPerformanceCounter(&end);
        VxlBench::current->pose_setup_us = (end.QuadPart-begin.QuadPart)*1000000/run.hz.QuadPart;
    } else if (!tick || (run.scenario == Patrol && tick % PatrolLeg == 0)) {
        run.Order(tick);
        QueryPerformanceCounter(&end);
        run.orderTicks[tick] = end.QuadPart - begin.QuadPart;
    }
    return false;
}
}
