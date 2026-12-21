// Only included by the opt-in benchmark build. No gameplay or network hooks.
#include "unit.h"
#include "unittype.h"
#include "event.h"
#include <vector>

extern Rect TacticalDimensions;

namespace ZepBenchmark {
struct Aircraft {
    TargetClass id;
    Coord start;
};
struct Sample {
    int tick, live, airborne, cruising, moved, inView;
};
struct Run {
    int start = -1;
    int duration = 0;
    int orders = 0;
    int minFps = 0;
    int submissions = 0;
    LONGLONG windowStart = 0;
    LARGE_INTEGER hz{};
    std::vector<Aircraft> fleet;
    LONGLONG orderTicks = 0;
    std::vector<LONGLONG> presents;
    std::vector<LONGLONG> timestamps;
    std::vector<Sample> samples;

    void SampleFleet(int tick) {
        Sample s{tick};
        // Resolve only the initial cohort, at fixed checkpoints. A destroyed
        // unit must not leave a dangling pointer or inflate the success count.
        for (const auto& entry : fleet) {
            auto* unit = entry.id.As_Unit();
            if (!unit || !unit->IsActive || unit->IsInLimbo || unit->Strength <= 0) continue;
            const Coord pos = unit->Get_Coord();
            const int height = unit->HeightAGL;
            ++s.live;
            s.airborne += height > 0;
            s.cruising += height >= 750; // stock ZEP, in leptons
            s.moved += pos.X != entry.start.X || pos.Y != entry.start.Y;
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
        samples.reserve(6);
        const auto type = UnitTypeClass::From_Name("ZEP");
        if (type == UNIT_NONE) return;
        // One pass over preplaced units before timing. Preserve map order.
        fleet.reserve(Units.Count());
        for (int i = 0; i < Units.Count(); ++i) {
            auto* unit = Units[i];
            if (unit->Class == UnitTypes[type] && unit->House == PlayerPtr && !unit->IsInLimbo)
                fleet.push_back({TargetClass(unit), unit->Get_Coord()});
        }
        SampleFleet(0);
    }

    void Order() {
        // Same tick, same native event handler as a player move. Bypass
        // packet batching and give each airship a distinct destination.
        for (const auto& entry : fleet) {
            const Cell origin = entry.start.As_Cell();
            const Cell dest(origin.X + 20, origin.Y + 20);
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
        if (slow || tick == duration || tick == 1 || tick == 30 || tick == 125 || tick == 160)
            SampleFleet(tick);
        if (window || tick == duration || tick == 1 || tick == 160) Write(tick);
        if (slow) YR::DebugLog::Write("ZEP benchmark: below %d FPS, stopped at tick %d", minFps, tick);
        return slow || tick == duration;
    }

    void Write(int tick) const {
        FILE* file = nullptr;
        if (fopen_s(&file, "zep-frames.csv", "w")) return;
        fprintf(file, "tick,frame_us,present_start_us,order_us\n");
        for (int i = 1; i <= tick; ++i)
            fprintf(file, "%d,%lld,%lld,%lld\n", i, (timestamps[i] - timestamps[i-1]) * 1000000 / hz.QuadPart,
                presents[i], i == 1 ? orderTicks * 1000000 / hz.QuadPart : 0LL);
        fclose(file);
        if (fopen_s(&file, "zep-checkpoints.csv", "w")) return;
        fprintf(file, "tick,live,airborne,at_750,moved_xy,in_view,orders\n");
        for (const auto& s : samples)
            fprintf(file, "%d,%d,%d,%d,%d,%d,%d\n", s.tick, s.live, s.airborne, s.cruising,
                s.moved, s.inView, s.tick ? orders : 0);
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
    if (tick == 0) {
        run.Order();
        LARGE_INTEGER end;
        QueryPerformanceCounter(&end);
        run.orderTicks = end.QuadPart - now.QuadPart;
    }
    return run.Checkpoint(tick);
}
}
