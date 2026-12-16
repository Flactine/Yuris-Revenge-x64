// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "frame_cost.h"
#include "path_edges.h"
#include "shroud_changes.h"
#include <cstdio>
#include <bit>
#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>
#include <windows.h>
#include <string>
#include <sstream>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "failed line %d: %s\n", __LINE__, #expr); return 1; } } while (false)
struct Edges : std::vector<unsigned> {
    int Count() const { return int(size()); }
    void Insert(int index, unsigned edge) { insert(begin() + index, edge); }
};
struct XY { int X, Y; };
static int LocalCapture() {
    using namespace FrameCost;
    namespace fs = std::filesystem;
    const auto cwd = fs::current_path();
    const auto root = fs::temp_directory_path() / ("yr-cost-" + std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(root));
    fs::current_path(root);
    CHECK(fs::create_directory("YR-Performance"));
    std::ofstream("YR-Performance/capture.ini") << "[Performance]\nFrameCost=1\n";
    SetEnvironmentVariableW(L"YR_X64_FRAME_COST", nullptr);
    Begin(0);
    CHECK(active);
    Finish();
    WIN32_FIND_DATAW entry{};
    HANDLE search = FindFirstFileW(L"YR-Performance\\frame-cost-*.csv", &entry);
    CHECK(search != INVALID_HANDLE_VALUE);
    FindClose(search);
    const auto output = root / "YR-Performance" / entry.cFileName;
    CHECK(fs::file_size(output) > 0);
    fs::current_path(cwd);
    for (unsigned f = 1; f < 600; ++f) { Begin(f); Finish(); }
    const auto first = fs::file_size(output);
    for (unsigned f = 600; f < 2400; ++f) { Begin(f); Finish(); }
    CHECK(fs::file_size(output) > first);
    // Simulate 129 long frames without sleeping. The first 128 exercise
    // the bounded buffer, the last is closed by the match-end flush.
    LARGE_INTEGER hz;
    CHECK(QueryPerformanceFrequency(&hz));
    DWORD_PTR allowed{}, system{};
    CHECK(GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system));
    const unsigned cpus = std::popcount(allowed);
    const unsigned ddraw = GetModuleHandleW(L"ddraw.dll") != nullptr;
    SceneSample sample{};
    for (unsigned i = 2400; i < 2529; ++i) {
        Begin(i, [](unsigned index) { return index == 72 ? "TEST_AI" : "TEST,DRAW"; });
        if (i == 2401) RecordScene(sample, 1753);
        if (i == 2400) {
            sample = CaptureScene();
            RecordCall(ExecuteEvent, 17, Now() - hz.QuadPart / 500);
            RecordCall(ExecuteEvent, 8, Now());
            RecordCall(AiAnims, 4, Now() - hz.QuadPart / 100, 73);
            Record(BlitPublish, Now() - hz.QuadPart / 500);
            Add(TerrainReused, 2601);
            RecordCall(DrawAnims, 4, Now() - hz.QuadPart / 1000, 74);
            {
                ReplayScope anim(AnimReplay);
                { ReplayScope light(SpotlightReplay); Record(ReplaySelected, Now() - hz.QuadPart / 500); }
                Record(ReplaySelected, Now() - hz.QuadPart / 1000);
            }
            CHECK(replayParent == Count);
            RecordCall(AiBuildings, 6, Now());
            Record(ReplaySelect, Now() - hz.QuadPart / 1000);
            Timer chain(QueueAI);
            chain.Next(Callback);
            Add(ClientLaunch);
            Add(GameSpeed, 2);
            Add(WarpPresents);
            Record(SceneRaster, Now() - hz.QuadPart / 500);
            Record(LogicMap, Now() - hz.QuadPart / 500);
            Add(UnitDraws, 5);
            Add(UnitDraws, 2);
            Add(ReplayCommands, 4321);
            RecordAudioMiss(74, Now() - hz.QuadPart / 200);
            RecordAudioMiss(6, Now());
            Add(AudioHits, 3);
            Record(ReplayDependencies, Now() - hz.QuadPart / 1000);
            Record(ReplayPaint, Now() - hz.QuadPart / 500);
            Record(DrawUnits, Now() - hz.QuadPart / 1000);
            Record(DrawUnits, Now() - hz.QuadPart / 1000);
        }
        EndWork();
        Record(Sync, Now() - hz.QuadPart / 20);
        Record(FrameSpan, Now() - hz.QuadPart / 40);
    }
    Flush();
    RecordScene(sample, 9999); // stale query from an already published batch
    Flush();
    std::ifstream in(output);
    const std::string csv{std::istreambuf_iterator<char>(in), {}};
    in.close();
    CHECK(!active);
    CHECK(csv.find(",1,ordinary,frame,525,") != std::string::npos);
    CHECK(csv.find(",1,ordinary,work,525,") != std::string::npos);
    CHECK(csv.find(",2,interval120,work,15,") != std::string::npos);
    CHECK(csv.find(",3,interval120,work,2,") != std::string::npos);
    CHECK(csv.find(",3,interval120,draw_units,1,") != std::string::npos);
    const auto detail = output.parent_path() / (L"long-frames-" + output.filename().wstring().substr(11));
    std::ifstream slow(detail);
    std::string line;
    CHECK(std::getline(slow, line) && line.starts_with("pid,match,frame,work_us,render_us,"));
    CHECK(line.find(",replay_dependencies_us,replay_paint_us,") != std::string::npos);
    CHECK(line.find(",logic_triggers_us,logic_environment_us,logic_resources_us,logic_effects_us,logic_map_us,logic_factories_us,scene_raster_us,") != std::string::npos);
    CHECK(line.find(",queued_commands,client_launch,game_speed,process_cpus,ddraw_loaded,warp_presents,") != std::string::npos);
    CHECK(line.ends_with(",cpu_time_valid,events_executed,peak_event_type,peak_event_us,ai_calls,peak_ai_rtti,peak_ai_us,shadow_culls,terrain_budget_drops,terrain_reused,visible_compared_pixels,visible_fallbacks,peak_ai_anim_index_plus_one,spotlight_queued,spotlight_fallback,peak_draw_anim_index_plus_one,peak_draw_anim_us,audio_event_count,audio_hits,audio_misses,audio_evictions,audio_failures,peak_sample_id_plus_one,peak_sample_us,audio_channels,audio_preemptions,audio_rejected,overlay_resources,overlay_others,overlay_shadows,redraw_reasons,peak_ai_anim_name,peak_draw_anim_name"));
    CHECK(line.find(",work_thread_cpu_us,input_map_us,") != std::string::npos);
    CHECK(csv.find(",3,interval120,work_thread_cpu,2,") != std::string::npos);
    CHECK(csv.find(",3,interval120,ai_anims,1,") != std::string::npos);
    CHECK(csv.find(",3,interval120,gpu_scene_sample,1,1753,") != std::string::npos);
    CHECK(csv.find(",4,interval120,gpu_scene_sample,") == std::string::npos);
    CHECK(csv.find(",3,interval120,callback,1,") != std::string::npos);
    unsigned rows = 0;
    while (std::getline(slow, line)) {
        std::istringstream record(line);
        std::string field;
        std::vector<unsigned> values;
        while (values.size() < 3 + Count + MetricCount && std::getline(record, field, ','))
            values.push_back(std::stoul(field));
        CHECK(values.size() == 3 + Count + MetricCount);
        if (values[1] < 3) continue;
        CHECK(std::getline(record, field, ',') && field == (rows ? "-" : "TEST_AI"));
        CHECK(std::getline(record, field, ',') && field == (rows ? "-" : "TEST_DRAW"));
        CHECK(values[3 + Count + PeakDrawAnimIndexPlusOne] == (rows ? 0u : 74u));
        CHECK(rows ? !values[3 + SpotlightReplay] : values[3 + SpotlightReplay] >= 1999);
        CHECK(rows ? !values[3 + AnimReplay] : values[3 + AnimReplay] >= 999);
        CHECK(values[1] == 3 && values[2] == 2400 + rows);
        CHECK(values[3 + FrameSpan] >= 25000 && values[3 + Sync] >= 50000);
        CHECK(values[3 + GpuScene] == (rows ? 0u : 1753u));
        CHECK(values[3 + Count + AudioHits] == (rows ? 0u : 3u));
        CHECK(values[3 + Count + AudioMisses] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + PeakSampleIdPlusOne] == (rows ? 0u : 75u));
        CHECK(rows ? !values[3 + AudioCacheMiss] : values[3 + AudioCacheMiss] >= 4999);
        CHECK(rows ? values[3 + DrawUnits] == 0 : values[3 + DrawUnits] >= 1999);
        CHECK(rows ? values[3 + ReplayDependencies] == 0 : values[3 + ReplayDependencies] >= 999);
        CHECK(rows ? values[3 + ReplayPaint] == 0 : values[3 + ReplayPaint] >= 1999);
        CHECK(values[3 + Count + UnitDraws] == (rows ? 0u : 7u));
        CHECK(values[3 + Count + ReplayCommands] == (rows ? 0u : 4321u));
        CHECK(rows ? values[3 + SceneRaster] == 0 : values[3 + SceneRaster] >= 1999);
        CHECK(rows ? values[3 + LogicMap] == 0 : values[3 + LogicMap] >= 1999);
        CHECK(values[3 + Count + CpuTimeValid] == 1);
        CHECK(values[3 + Count + EventsExecuted] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + AiCalls] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + PeakEventType] == (rows ? 0u : 17u));
        CHECK(values[3 + Count + PeakAiRtti] == (rows ? 0u : 4u));
        CHECK(values[3 + Count + PeakAiAnimIndexPlusOne] == (rows ? 0u : 73u));
        CHECK(values[3 + Count + TerrainReused] == (rows ? 0u : 2601u));
        CHECK(rows ? !values[3 + BlitPublish] : values[3 + BlitPublish] >= 1999);
        CHECK(rows ? values[3 + Count + PeakEventUs] == 0 : values[3 + Count + PeakEventUs] >= 1999);
        CHECK(rows ? values[3 + Count + PeakAiUs] == 0 : values[3 + Count + PeakAiUs] >= 9999);
        CHECK(rows ? values[3 + ReplaySelect] == 0 : values[3 + ReplaySelect] >= 999);
        CHECK(values[3 + Count + ProcessCpus] == cpus);
        CHECK(values[3 + Count + DDrawLoaded] == ddraw);
        CHECK(values[3 + Count + ClientLaunch] == (rows ? 0u : 1u));
        CHECK(values[3 + Count + GameSpeed] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + WarpPresents] == (rows ? 0u : 1u));
        ++rows;
    }
    CHECK(rows == 129);
    slow.close();
    fs::remove(detail);
    fs::remove(output);
    fs::remove(root / "YR-Performance/capture.ini");
    fs::remove(root / "YR-Performance");
    fs::remove(root);
    return 0;
}
int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--local") return LocalCapture();
    using namespace FrameCost;
    CHECK(Group(0) == 2 && Group(8) == 1 && Group(119) == 0 && Group(120) == 2);
    Distribution d;
    for (unsigned i = 1; i <= 100; ++i) d.Record(i * 100);
    CHECK(d.Percentile(95) == 9500 && d.Percentile(99) == 9900);
    d.Record(123456);
    CHECK(d.worst == 123456 && d.Percentile(100) == 100000);
    Edges edges;
    for (unsigned edge : {5u,1u,8u,0xffffffffu,1u,0u,8u}) PathEdges::Ban(edges, edge);
    CHECK(edges.size() == 5 && std::is_sorted(edges.begin(), edges.end()));
    CHECK(PathEdges::Contains(edges, 0xffffffffu) && !PathEdges::Contains(edges, 7));
    edges.clear();
    CHECK(!PathEdges::Contains(edges, 0u));

    auto& s = ShroudChanges::state;
    s.BeginMap();
    for (int y = 0; y < 512; ++y)
        for (int x = 0; x < 512; ++x) s.Include(x,y,x == y);
    int count = 0;
    s.ForEach(s.pending,[&](int x, int y) { count += x == y; });
    CHECK(count == 512);
    std::vector<unsigned> actual;
    auto collect = [&](int x, int y) { actual.push_back(s.Key(x,y)); };
    s.ForEach(s.shadow,collect);
    CHECK(actual.size() == 512*512 && std::is_sorted(actual.begin(), actual.end()));
    actual.clear();
    s.ForEach(s.shadow,collect);
    CHECK(actual.empty());
    for (int i = 0; i < 10; ++i) s.Changed(XY{63,65});
    s.Changed(XY{511,511});
    s.Changed(XY{0,0});
    s.ForEach(s.shadow,collect);
    CHECK(actual.size() == 17 && std::is_sorted(actual.begin(), actual.end()));
    s.Pending(XY{63,65});
    actual.clear();
    s.ForEach(s.pending,[&](int x,int y) {
        collect(x,y);
        if (x == 63) {
            s.Pending(XY{62,66});
            s.Pending(XY{64,64});
            s.Pending(XY{511,511});
        }
    });
    CHECK(actual.size() == 3 && actual.back() == s.Key(511,511));
    actual.clear();
    s.ForEach(s.pending,collect);
    CHECK(actual.size() == 1 && actual.front() == s.Key(62,66));
    s.Pending(XY{63,65});
    s.Invalidate();
    s.BeginMap();
    s.Include(1,1,false);
    actual.clear();
    s.ForEach(s.pending,collect);
    s.Changed(XY{1,1});
    s.ForEach(s.shadow,collect);
    CHECK(actual.size() == 1 && actual[0] == s.Key(1,1));
    // Compare changing visibility with a complete eight-neighbour sweep.
    constexpr int side = 64;
    bool mapped[side][side]{};
    int last[side][side]{};
    auto frame = [&](int x, int y) {
        if (!mapped[x][y]) return -2;
        int result = 0;
        for (int i = x-1; i <= x+1; ++i) for (int j = y-1; j <= y+1; ++j)
            result = result * 2 + (unsigned(i) < side && unsigned(j) < side && mapped[i][j]);
        return result;
    };
    s.BeginMap();
    for (int x=0; x<side; ++x) for (int y=0; y<side; ++y) s.Include(x,y,false);
    unsigned seed = 371;
    auto next = [&] { seed = seed * 1664525u + 1013904223u; return int(seed >> 26); };
    unsigned visits = 0;
    for (int tick = 0; tick < 100; ++tick) {
        for (int change = 0; change < 20; ++change) {
            int x = next(), y = next();
            if (change % 3) { mapped[x][y] = true; s.Changed(XY{x,y}); }
            else s.Pending(XY{x,y});
        }
        s.ForEach(s.pending, [&](int x,int y) { mapped[x][y] = false; s.Changed(XY{x,y}); });
        s.ForEach(s.shadow, [&](int x,int y) { last[x][y] = frame(x,y); ++visits; });
        for (int x=0; x<side; ++x) for (int y=0; y<side; ++y) CHECK(last[x][y] == frame(x,y));
    }
    std::printf("shroud visits %u / %d, index %zu bytes\n", visits, 100*side*side, sizeof(s));
    CHECK(visits < 25000);
    // SOV01UMD reapplies shroud while moving between two disjoint areas.
    // A counter already at zero may stay zero even when the script unmaps it.
    s.Pending(XY{8, 12});
    s.Reshroud();
    s.Reshroud();
    CHECK(s.pending.Has(s.Key(8,12)));
    unsigned restored = 0;
    s.ForEach(s.shadow, [&](int, int) { ++restored; });
    CHECK(restored == side * side);
    s.ForEach(s.shadow, [&](int, int) { ++restored; });
    CHECK(restored == side * side);
    s.Invalidate();
    s.Reshroud();
    CHECK(!s.ready);
    wchar_t dir[MAX_PATH], file[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, dir) && GetTempFileNameW(dir, L"yrc", 0, file));
    CHECK(SetEnvironmentVariableW(L"YR_X64_FRAME_COST", file));
    const std::filesystem::path legacy(std::wstring(file) + L".slow.csv");
    const std::filesystem::path expanded(std::wstring(file) + L".slow-v5.csv");
    CHECK(!std::filesystem::exists(legacy) && !std::filesystem::exists(expanded));
    std::ofstream(legacy) << "pid,match,frame,work_us\n";
    const auto oldSize = std::filesystem::file_size(legacy);
    LARGE_INTEGER freq{};
    CHECK(QueryPerformanceFrequency(&freq));
    for (int n = 0; n < 2; ++n) {
        for (unsigned f = 0; f < 120; ++f) {
            Begin(f);
            { Timer logic(Logic); }
            if (!n && !f) Record(FrameSpan, Now() - freq.QuadPart / 20);
            Finish();
        }
        Flush();
        Flush();
    }
    FILE* in = nullptr;
    CHECK(!_wfopen_s(&in, file, L"r"));
    std::string report;
    char line[256];
    while (std::fgets(line, sizeof line, in)) report += line;
    std::fclose(in);
    CHECK(DeleteFileW(file));
    // Header plus two batches of three groups, each with frame, work, CPU and logic.
    CHECK(std::count(report.begin(), report.end(), '\n') == 1 + 2 * 3 * 4);
    CHECK(report.find(",1,ordinary,work_thread_cpu,105,") != std::string::npos);
    CHECK(std::filesystem::file_size(legacy) == oldSize);
    CHECK(std::filesystem::file_size(expanded) > oldSize);
    std::filesystem::remove(legacy);
    std::filesystem::remove(expanded);
    CHECK(report.find(",1,ordinary,work,105,") != std::string::npos);
    CHECK(report.find(",2,interval8,logic,14,") != std::string::npos);
    CHECK(report.find(",2,interval120,logic,1,") != std::string::npos);
    return 0;
}
