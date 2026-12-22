// Only included by the opt-in benchmark build. Offline mission driver.
#include "display/vxl_benchmark.h"
#include "unit.h"
#include "unittype.h"
#include "event.h"
#include <vector>

extern Rect TacticalDimensions;

namespace ZepBenchmark {
enum Scenario { Takeoff, Stationary, Turret, Turning, Counter, Mixed, Patrol, Combat };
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
    Side sides[2]{};
};
// Only the isolated combat map sets these pointers. Count projectiles
// actually returned by Fire_At, never orders, turret motion or muzzle art.
struct CombatTick {
    HouseClass const* owners[2]{};
    Side sides[2]{};
    int tick{};
};
static CombatTick combat;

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
    std::vector<LONGLONG> orderTicks;
    std::vector<LONGLONG> presents;
    std::vector<LONGLONG> timestamps;
    std::vector<Sample> samples;

    void SampleFleet(int tick) {
        Sample s{tick};
        s.issued = orders;
        if (scenario == Combat) {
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
            ++s.live;
            s.airborne += height > 0;
            s.cruising += height >= 750; // stock ZEP, in leptons
            s.moved += pos.X != entry.start.X || pos.Y != entry.start.Y;
            if (scenario == Combat) {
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

    void Begin() {
        start = Frame;
        QueryPerformanceFrequency(&hz);
        char fps[8]{};
        const DWORD length = GetEnvironmentVariableA("YR_ZEP_BENCH_MIN_FPS", fps, sizeof(fps));
        if (length && length < sizeof(fps)) minFps = std::clamp(atoi(fps), 0, 60);
        presents.reserve(duration + 1);
        timestamps.reserve(duration + 1);
        samples.reserve(6 + duration / 64);
        counters.resize(duration);
        orderTicks.resize(duration);
        char mode[8]{};
        const auto n = GetEnvironmentVariableA("YR_ZEP_BENCH_SCENE",mode,sizeof(mode));
        if (n == 1 && mode[0] >= '0' && mode[0] <= '7') scenario = Scenario(mode[0]-'0');
        const auto type = UnitTypeClass::From_Name(scenario == Takeoff ? "ZEP" : "HTNK");
        if (type == UNIT_NONE) return;
        if (scenario == Combat) {
            combat.owners[0] = PlayerPtr;
            Map.Reveal_The_Map(PlayerPtr);
        }
        // One pass over preplaced units before timing. Preserve map order.
        fleet.reserve(Units.Count());
        for (int i = 0; i < Units.Count(); ++i) {
            auto* unit = Units[i];
            if (unit->IsInLimbo) continue;
            if (scenario == Combat) {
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
            if (scenario == Combat) {
                auto* unit = entry.id.As_Unit();
                if (!unit || !unit->House) continue;
                const int step = unit->House == PlayerPtr ? 12 : -12;
                const Cell goal(origin.X + step, origin.Y + step);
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
            (scenario == Combat && tick % 64 == 0) ||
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
        fprintf(file, "tick,frame_us,present_start_us,order_us\n");
        for (int i = 1; i <= tick; ++i)
            fprintf(file, "%d,%lld,%lld,%lld\n", i, (timestamps[i] - timestamps[i-1]) * 1000000 / hz.QuadPart,
                presents[i], orderTicks[i-1] * 1000000 / hz.QuadPart);
        fclose(file);
        if (fopen_s(&file, "zep-checkpoints.csv", "w")) return;
        fprintf(file, "tick,live,airborne,at_750,moved_xy,in_view,orders,advanced,returned");
        if (scenario == Combat)
            fprintf(file, ",red_live,red_advanced,red_hp,red_shots,red_first,red_last,blue_live,blue_advanced,blue_hp,blue_shots,blue_first,blue_last");
        fputc('\n', file);
        for (const auto& s : samples) {
            fprintf(file, "%d,%d,%d,%d,%d,%d,%d,%d,%d", s.tick, s.live, s.airborne, s.cruising,
                s.moved, s.inView, s.issued, s.advanced, s.returned);
            if (scenario == Combat) {
                for (const auto& side : s.sides)
                    fprintf(file, ",%d,%d,%d,%d,%d,%d", side.live, side.advanced, side.health,
                        side.shots, side.firstShot, side.lastShot);
            }
            fputc('\n', file);
        }
        fclose(file);
    }
};

bool Tick() {
    if (Session.Type != GAME_NORMAL || Session.Play || !YR::Spawn::Enabled() ||
        !Scen || !PlayerPtr || _stricmp(Scen->ScenarioName, "ZEPBENCH.MAP")) return false;
    static Run run;
    if (run.start < 0) {
        char value[16]{};
        const DWORD length = GetEnvironmentVariableA("YR_ZEP_BENCH_FRAMES", value, sizeof(value));
        if (!length || length >= sizeof(value)) return false;
        run.duration = atoi(value);
        if (run.duration < 30 || run.duration > 1200) return false;
        run.Begin();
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
        combat = {};
        return true;
    }
    if (run.scenario == Combat) combat.tick = tick + 1;
    VxlBench::current = &run.counters[tick];
    LARGE_INTEGER begin, end;
    QueryPerformanceCounter(&begin);
    if (run.scenario != Takeoff && run.scenario != Patrol && run.scenario != Combat) {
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
