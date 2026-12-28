// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "frame_cost.h"
#include "battle_pacing.h"
#include "performance_hud.h"
#include "performance_options.h"
#include "particle_cost.h"
#include "load_probe.h"
#include "save_cost.h"
#include "path_edges.h"
#include "shroud_changes.h"
#include <cstdio>
#include <bit>
#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>
#include <windows.h>
#include "debug_log.h"
#include <string>
#include <sstream>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "failed line %d: %s\n", __LINE__, #expr); return 1; } } while (false)
struct Edges : std::vector<unsigned> {
    int Count() const { return int(size()); }
    void Insert(int index, unsigned edge) { insert(begin() + index, edge); }
};
struct XY { int X, Y; };

static int PacingCheck() {
    using namespace YR::Timing;
    using enum PacingMode;
    BattleSchedule clock;
    constexpr auto hz = 1'000'000LL;
    for (unsigned speed = 1; speed <= 6; ++speed) {
        auto tick = clock.Begin(hz, hz, 1, 0, speed, Deadline);
        CHECK(tick.restarted && tick.due == hz + 16000 * speed);
    }
    CHECK(!clock.Begin(hz, hz, 1, 1, 0, Deadline).due);
    CHECK(!clock.Begin(hz, hz, 1, 1, 7, Deadline).due);
    CHECK(!clock.Begin(hz, 0, 1, 1, 1, Deadline).due);
    CHECK(!clock.Begin(hz, hz, 1, 1, 1, Inactive).due);
    CHECK(clock.Begin(hz, 1234567, 1, 1, 1, Deadline).due == hz + 19753);

    // Small changes in timer latency don't accumulate. A missed deadline
    // never buys extra ticks on the way back from a stall.
    auto start = hz;
    for (unsigned n = 0; n < 512; ++n) {
        auto tick = clock.Begin(start, hz, 1, n, 1, Deadline);
        CHECK(tick.due == hz + (n + 1) * 16000 && tick.restarted == (n == 0));
        start = tick.due + n % 777;
        clock.Complete(tick, tick.due - 100, start);
    }
    const auto previous = clock.Begin(start, hz, 1, 512, 1, Deadline);
    const auto next = previous.due + 400;
    const auto reset = [&](unsigned generation, unsigned frame, unsigned delay, long long offset) {
        clock.Complete(previous, previous.due - 1, next);
        auto tick = clock.Begin(next + offset, hz, generation, frame, delay, Deadline);
        return tick.restarted && tick.due == next + offset + delay * 16000;
    };
    CHECK(reset(2, 513, 1, 0) && reset(1, 514, 1, 0) && reset(1, 513, 2, 0));
    CHECK(reset(1, 513, 1, 2000) && reset(1, 513, 1, -500));
    clock.Complete(previous, previous.due, next);
    CHECK(clock.Begin(next, hz, 1, 513, 1, Deadline).restarted);
    clock.Complete(previous, previous.due - 1, next);
    CHECK(!clock.Begin(next, hz, 1, 513, 1, Deadline).restarted);
    CHECK(clock.Begin(next, hz, 1, 513, 1, Deadline).restarted); // Aborted frame.
    for (auto mode : {Original, Fallback}) {
        auto tick = clock.Begin(next, hz, 1, 513, 1, mode);
        CHECK(tick.due == next + 16000 && !tick.restarted);
        clock.Complete(tick, next, tick.due + 1);
        CHECK(clock.Begin(tick.due + 1, hz, 1, 514, 1, Deadline).restarted);
    }
    return 0;
}

static int LogCapture() {
    using namespace FrameCost;
    namespace fs = std::filesystem;
    namespace log = YR::DebugLog;
    const auto cwd = fs::current_path();
    const auto root = fs::temp_directory_path() / ("yr-log-" + std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(root));
    fs::current_path(root);
    auto read = [](const fs::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    log::Write("disabled");
    CHECK(!fs::exists("Debug"));
    CHECK(fs::create_directory("Debug"));
    const auto file = root / "Debug/debug.log";
    const auto archive = root / "Debug/debug-20260102-030405.log";
    const std::string old = "[YR x64 2026-01-02 03:04:05] pid=1\nfirst\n";
    std::ofstream(file,std::ios::binary) << old;
    std::ofstream(archive) << "existing";
    SetEnvironmentVariableW(L"YR_X64_FRAME_COST",L"unwanted.csv");
    const auto busy=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    CHECK(busy!=INVALID_HANDLE_VALUE);
    CHECK(!log::Start() && !log::enabled);
    CloseHandle(busy);
    CHECK(read(file)==old);
    CHECK(log::Start());
    CHECK(read(archive)=="existing");
    CHECK(read("Debug/debug-20260102-030405-001.log")==old);
    log::Write("started");
    log::BeginMatch("skirmish","one.map");
    Local::Options options;
    options.enabled=true;
    Local::Configure(options);
    { FileOperation load(true); CHECK(fileSample); }
    Begin(1);
    CHECK(active);
    RecordHud(45000);
    Finish();
    // Fill multiple detail arrays and both cadence checkpoints. Rotation
    // must see complete output even when the last task is still queued.
    for (unsigned i = 2; i <= 2400; ++i) {
        Begin(i);
        RecordHud(i <= 260 ? 45000 : 16000);
        Finish();
    }
    Flush();
    Flush();
    Local::Configure({});
    const auto first=read(file);
    std::istringstream captured(first);
    std::string row;
    unsigned frames = 0, slow = 0, summaries = 0;
    bool cadence = false, details = false;
    while (std::getline(captured, row)) {
        if (row.empty()) continue;
        if (row.front() == '[') {
            cadence = row == "[cadence]";
            details = row == "[long-frames]";
            summaries += row == "[frame-cost]";
        } else if (row.front() >= '0' && row.front() <= '9') {
            if (cadence) {
                ++frames;
                const auto comma = row.find(',');
                const auto expected = std::string(frames <= 600 ? ",1," : ",2,") + std::to_string(frames) + ",";
                CHECK(comma != std::string::npos && !row.compare(comma, expected.size(), expected));
            }
            if (details && slow < 260) {
                const auto expected = ",1," + std::to_string(++slow) + ",";
                CHECK(row.find(expected) == row.find(','));
            }
        }
    }
    CHECK(frames == 2400 && slow == 260 && summaries == 2);
    CHECK(first.find("[diagnostics]")!=std::string::npos);
    CHECK(first.find("state=active")!=std::string::npos);
    for (auto key : {"started","one.map","[save-cost]","[frame-cost]","[cadence]","[long-frames]"})
        CHECK(first.find(key)!=std::string::npos);
    CHECK(!fs::exists("unwanted.csv"));
    fs::current_path(cwd);
    log::BeginMatch("campaign","two.map");
    CHECK(read(file).find("two.map")!=std::string::npos);
    CHECK(read(file).find("one.map")==std::string::npos);
    unsigned copies=0;
    for (const auto& entry : fs::directory_iterator(root/"Debug"))
        copies += read(entry.path())==first;
    CHECK(copies==1);
    fs::remove_all(root);
    return 0;
}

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
    {
        FileOperation load(true);
        CHECK(fileSample && !active);
        FileTimer preflight(FileStage::Preflight);
        ++fileSample->checked;
    }
    CHECK(!fileSample && !active);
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
        if (i == 2401) {
            RecordScene(sample, 1753);
            RecordCall(AiUnits, 1, Now() - hz.QuadPart / 500, 0, {37, 12});
        }
        if (i == 2400) {
            sample = CaptureScene();
            Binned(false, 13, 72);
            Binned(false, 5, 11);
            Binned(true, 7, 21);
            Add(BinLayoutHits);
            Add(BinUploadBytesSaved, 384);
            RecordSearch(PathSearch, Now() - hz.QuadPart / 200);
            RecordSearch(PathSearch, Now() - hz.QuadPart / 500);
            RecordSearch(ThreatScan, Now() - hz.QuadPart / 500);
            RecordSearch(CellWalk, Now() - hz.QuadPart / 250);
            Add(ApproachTargetChecks, 8);
            Add(ApproachDestChecks, 7);
            Add(ApproachTargetRepeats, 1);
            Add(ApproachDestRepeats, 3);
            Add(ApproachWalkMismatches, 2);
            Add(ApproachWalkUntracked, 4);
            Record(MouseWait, Now() - hz.QuadPart / 500);
            Add(MouseTimeouts);
            Add(PathRetries);
            Add(PathFailures);
            Add(PathNodes, 33);
            Add(HierNodes, 8);
            Add(ThreatCells, 310);
            Add(ThreatCandidates, 5);
            {
                FileOperation save(false);
                CHECK(fileSample && fileSample->frame == i);
                FileTimer part(FileStage::Serialize);
                fileSample->CountWrite(0);
                fileSample->CountWrite(1);
                fileSample->CountWrite(3);
                part.Next(FileStage::Unlink);
                save.sample.success = true;
            }
            CHECK(!fileSample);
            RecordCall(ExecuteEvent, 17, Now() - hz.QuadPart / 500);
            RecordCall(ExecuteEvent, 8, Now());
            RecordCall(AiAnims, 4, Now() - hz.QuadPart / 100, 73);
            Record(BlitPublish, Now() - hz.QuadPart / 500);
            Add(TerrainReused, 2601);
            RecordCall(DrawAnims, 4, Now() - hz.QuadPart / 1000, 74);
            RecordCall(DrawOther, 19, Now() - hz.QuadPart / 250);
            RecordCall(DrawOther, 7, Now());
            Add(IndexedDepthQueued, 5);
            Add(RasterRowBytes, 3900224);
            Record(RasterUploadRows, Now() - hz.QuadPart / 1000);
            { ReplayScope body(BuildingReplay); Record(ReplaySelected, Now() - hz.QuadPart / 500); }
            { ReplayScope other(OtherReplay); Record(ReplaySelected, Now() - hz.QuadPart / 1000); }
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
    CHECK(csv.find(",3,interval120,path_search,1,") != std::string::npos);
    CHECK(csv.find(",3,interval120,threat_scan,1,") != std::string::npos);
    const auto saves = output.parent_path() / (L"save-cost-" + output.filename().wstring().substr(11));
    std::ifstream files(saves);
    std::string columns, load, save;
    CHECK(std::getline(files, columns) && std::getline(files, load) && std::getline(files, save));
    CHECK(load.find(",0,0,0,load,0,") != std::string::npos && load.ends_with(",0,0,0,0,0,0,1,0"));
    CHECK(save.find(",3,2400,1,save,1,") != std::string::npos && save.ends_with(",3,4,1,3,3,0,0,0"));
    CHECK(std::count(columns.begin(), columns.end(), ',') == std::count(save.begin(), save.end(), ','));
    CHECK(!std::getline(files, columns));
    files.close();
    fs::remove(saves);
    const auto detail = output.parent_path() / (L"long-frames-" + output.filename().wstring().substr(11));
    std::ifstream slow(detail);
    std::string line;
    CHECK(std::getline(slow, line) && line.starts_with("pid,match,frame,work_us,render_us,"));
    CHECK(line.find(",replay_dependencies_us,replay_paint_us,") != std::string::npos);
    CHECK(line.find(",logic_triggers_us,logic_environment_us,logic_resources_us,logic_effects_us,logic_map_us,logic_factories_us,scene_raster_us,") != std::string::npos);
    CHECK(line.find(",queued_commands,client_launch,game_speed,process_cpus,ddraw_loaded,warp_presents,") != std::string::npos);
    CHECK(line.find(",command_bins_us,split_bins_us,path_search_us,threat_scan_us,unit_base_us,unit_techno_us,unit_mission_us,unit_move_us,unit_fire_us,cell_walk_us,approach_target_us,mouse_wait_us,trace_capture_us,trace_publish_us,hud_interval_us,present_interval_us,capture_close_us,raster_prepare_us,raster_projection_us,raster_planes_us,raster_upload_us,raster_dispatch_us,save_capture_us,save_policy_us,save_objects_us,save_checkpoint_us,effect_disks_us,effect_spotlights_us,effect_lasers_us,effect_nuke_us,effect_dominator_us,effect_chrono_us,effect_storm_us,effect_radiation_us,tint_sources_us,tint_tiles_us,tint_schemes_us,tint_hash_us,tint_cells_us,terrain_compact_us,building_replay_us,other_replay_us,raster_shroud_us,raster_upload_commands_us,raster_upload_rows_us,raster_upload_art_us,raster_upload_bins_us,facade_bake_us,shadow_project_us,facade_warm_us,shadow_warm_us,present_probe_us,present_retry_us,present_overlap_us,shadow_batch_us,dirty_rects,") != std::string::npos);
    CHECK(line.ends_with(",redraw_reasons,bin_batches,bin_commands,bin_indices,split_batches,split_commands,split_indices,bin_failures,path_calls,path_failures,path_retries,path_nodes,hier_nodes,peak_path_us,threat_calls,threat_cells,threat_candidates,peak_threat_us,peak_unit_type_plus_one,peak_unit_mission_plus_one,walk_calls,walk_failures,peak_walk_us,approach_calls,approach_target_checks,approach_dest_checks,approach_target_repeats,approach_dest_repeats,approach_walk_mismatches,approach_walk_untracked,work_thread_kcycles,cycle_time_valid,mouse_timeouts,borrow_busy,borrow_recovered,borrow_timeout,primary_busy,source_failed,draw_skipped,shake_frames,terrain_pressure,terrain_compactions,terrain_commands,terrain_growth,terrain_rows,terrain_words,terrain_tables,terrain_lookups,terrain_reclaimed_rows,terrain_reclaimed_words,peak_other_rtti,peak_other_us,indexed_depth_queued,raster_row_bytes,foreground_bypassed,shroud_checks,shroud_culls,ground_view_rebuilds,ground_view_skipped,bin_layout_hits,bin_upload_bytes_saved,present_deferred,present_fallback,shadow_jobs,shadow_workers,shadow_ready,shadow_late,peak_ai_anim_name,peak_draw_anim_name"));
    CHECK(std::count(line.begin(), line.end(), ',') == 3 + Count + MetricCount + 1);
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
        CHECK(rows ? !values[3 + BuildingReplay] : values[3 + BuildingReplay] >= 1999);
        CHECK(rows ? !values[3 + OtherReplay] : values[3 + OtherReplay] >= 999);
        CHECK(values[3 + Count + PeakOtherRtti] == (rows ? 0u : 19u));
        CHECK(rows ? !values[3 + Count + PeakOtherUs] : values[3 + Count + PeakOtherUs] >= 3999);
        CHECK(values[3 + Count + IndexedDepthQueued] == (rows ? 0u : 5u));
        CHECK(values[3 + Count + RasterRowBytes] == (rows ? 0u : 3900224u));
        CHECK(rows ? !values[3 + RasterUploadRows] : values[3 + RasterUploadRows] >= 999);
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
        CHECK(values[3 + Count + CycleTimeValid] == 1);
        CHECK(rows ? values[3 + MouseWait] == 0 : values[3 + MouseWait] >= 1999);
        CHECK(values[3 + Count + MouseTimeouts] == (rows ? 0u : 1u));
        CHECK(values[3 + Count + EventsExecuted] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + AiCalls] == (!rows ? 2u : rows == 1 ? 1u : 0u));
        CHECK(values[3 + Count + PeakUnitTypePlusOne] == (rows == 1 ? 37u : 0u));
        CHECK(values[3 + Count + PeakUnitMissionPlusOne] == (rows == 1 ? 12u : 0u));
        CHECK(values[3 + Count + PeakEventType] == (rows ? 0u : 17u));
        CHECK(values[3 + Count + PeakAiRtti] == (!rows ? 4u : rows == 1 ? 1u : 0u));
        CHECK(values[3 + Count + PeakAiAnimIndexPlusOne] == (rows ? 0u : 73u));
        CHECK(values[3 + Count + TerrainReused] == (rows ? 0u : 2601u));
        CHECK(rows ? !values[3 + BlitPublish] : values[3 + BlitPublish] >= 1999);
        CHECK(rows ? values[3 + Count + PeakEventUs] == 0 : values[3 + Count + PeakEventUs] >= 1999);
        CHECK(!rows ? values[3 + Count + PeakAiUs] >= 9999 :
            rows == 1 ? values[3 + Count + PeakAiUs] >= 1999 : values[3 + Count + PeakAiUs] == 0);
        CHECK(rows ? values[3 + ReplaySelect] == 0 : values[3 + ReplaySelect] >= 999);
        CHECK(values[3 + Count + ProcessCpus] == cpus);
        CHECK(values[3 + Count + DDrawLoaded] == ddraw);
        CHECK(values[3 + Count + ClientLaunch] == (rows ? 0u : 1u));
        CHECK(values[3 + Count + GameSpeed] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + BinBatches] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + BinCommands] == (rows ? 0u : 18u));
        CHECK(values[3 + Count + BinIndices] == (rows ? 0u : 83u));
        CHECK(values[3 + Count + SplitIndices] == (rows ? 0u : 21u));
        CHECK(values[3 + Count + BinLayoutHits] == (rows ? 0u : 1u));
        CHECK(values[3 + Count + BinUploadBytesSaved] == (rows ? 0u : 384u));
        CHECK(values[3 + Count + PathCalls] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + PathNodes] == (rows ? 0u : 33u));
        CHECK(values[3 + Count + WalkCalls] == (rows ? 0u : 1u));
        CHECK(rows ? !values[3 + Count + PeakWalkUs] : values[3 + Count + PeakWalkUs] >= 3999);
        CHECK(values[3 + Count + ApproachTargetChecks] == (rows ? 0u : 8u));
        CHECK(values[3 + Count + ApproachDestChecks] == (rows ? 0u : 7u));
        CHECK(values[3 + Count + ApproachTargetRepeats] == (rows ? 0u : 1u));
        CHECK(values[3 + Count + ApproachDestRepeats] == (rows ? 0u : 3u));
        CHECK(values[3 + Count + ApproachWalkMismatches] == (rows ? 0u : 2u));
        CHECK(values[3 + Count + ApproachWalkUntracked] == (rows ? 0u : 4u));
        CHECK(values[3 + Count + ThreatCandidates] == (rows ? 0u : 5u));
        CHECK(rows ? !values[3 + PathSearch] : values[3 + PathSearch] >= 6998);
        CHECK(rows ? !values[3 + Count + PeakPathUs] : values[3 + Count + PeakPathUs] >= 4999);
        CHECK(rows ? !values[3 + Count + PeakThreatUs] : values[3 + Count + PeakThreatUs] >= 1999);
        CHECK(values[3 + Count + WarpPresents] == (rows ? 0u : 1u));
        ++rows;
    }
    CHECK(rows == 129);
    slow.close();

    // Simulate the HUD and swap-chain clocks independently from the frame span.
    // An unpresented tick must not lose the previous call. Multiple calls retain
    // the longest interval, and an explicit finish breaks the chain on pause.
    const auto base = Now() - hz.QuadPart;
    Begin(2600);
    RecordHud(0);
    RecordPresent(PresentCall::Sync, base, true, false);
    using YR::Timing::PacingMode;
    const auto due = base + hz.QuadPart / 10;
    const auto ms = hz.QuadPart / 1000;
    RecordPacing({{due, 1, 2600, 1, PacingMode::Deadline, true}, base, due + ms, 1});
    RecordPacing({{due, 1, 2601, 2, PacingMode::Original}, base, due - ms, 6}); // Wrong frame.
    Begin(2601);
    RecordHud(31567);
    Add(BorrowBusy);
    Add(BorrowRecovered);
    Add(ShakeFrames);
    Add(RedrawReasons, PreviousPan | LostTerrain);
    Add(TerrainPressure, 12);
    Add(TerrainCompactions);
    Add(TerrainReclaimedWords, 123456);
    Record(MouseWait, Now() - hz.QuadPart / 1000);
    Record(RasterUploadBins, Now() - hz.QuadPart / 500);
    Record(ShadowProject, Now() - hz.QuadPart / 500);
    Record(ShadowWarm, Now() - hz.QuadPart / 1000);
    Record(ShadowBatch, Now() - hz.QuadPart / 250);
    Add(ShadowJobs, 22);
    Add(ShadowWorkers, 4);
    Add(ShadowReady, 12);
    Add(ShadowLate, 2);
    RecordPresent(PresentCall::Probe, base + hz.QuadPart / 100, false, false);
    RecordHud(99999);
    RecordPacing({{due, 1, 2601, 2, PacingMode::Original}, base, due - ms, 6});
    Begin(2602);
    RecordHud(15500);
    // A busy probe is timed, but the display clock advances only on retry.
    RecordPresent(PresentCall::Busy, base + hz.QuadPart / 50, false, false);
    RecordPresent(PresentCall::Retry, base + hz.QuadPart / 25, true, false, base + hz.QuadPart * 3 / 100);
    RecordPresent(PresentCall::Sync, base + hz.QuadPart / 20, true, false);
    RecordPacing({{due, 1, 2602, 1, PacingMode::Deadline}, due + ms, due + ms, 0});
    Finish();
    Begin(2603);
    RecordHud(0);
    RecordPresent(PresentCall::Unsupported, Now(), false, false);
    RecordPresent(PresentCall::Sync, Now(), true, true);
    CHECK(metrics[WarpPresents] == 1);
    Flush();
    const auto cadence = output.parent_path() / (L"cadence-" + output.filename().wstring().substr(11));
    std::ifstream samples(cadence);
    CHECK(std::getline(samples, line) && line.starts_with("pid,match,frame,hud_interval_us,frame_us,capture_close_us,"));
    CHECK(std::count(line.begin(), line.end(), ',') == 60 && line.ends_with(",terrain_reclaimed_words,"
        "present_probe_us,present_deferred,present_overlap_us,present_retry_us,present_fallback,mouse_wait_us,raster_upload_bins_us,"
        "pacing_mode,pacing_budget_us,pacing_restart,pacing_waits,pacing_early_us,pacing_late_us,"
        "pacing_overrun_us,wake_to_input_us,input_to_present_us,"
        "shadow_project_us,shadow_warm_us,shadow_batch_us,shadow_jobs,shadow_workers,shadow_ready,shadow_late"));
    for (unsigned i = 0; i < 4; ++i) {
        CHECK(std::getline(samples, line));
        std::istringstream record(line);
        std::string field;
        std::vector<unsigned> values;
        while (std::getline(record, field, ',')) values.push_back(std::stoul(field));
        CHECK(values.size() == 61 && values[2] == 2600 + i);
        CHECK(values[45] == (i == 3 ? 0u : i == 1 ? 1u : 2u));
        CHECK(values[46] == (i == 3 ? 0u : i == 1 ? 32000u : 16000u));
        CHECK(values[47] == (i == 0) && values[48] == (i == 0 ? 1u : i == 1 ? 6u : 0u));
        CHECK(i == 1 ? values[49] >= 999 : !values[49]);
        CHECK(i == 0 ? values[50] >= 999 : !values[50]);
        CHECK(i == 2 ? values[51] >= 999 : !values[51]);
        CHECK(i == 1 || i == 2 ? values[52] > 500000 : !values[52]);
        CHECK(i != 1 || !values[53]);
        CHECK(i == 1 ? values[54] >= 1999 && values[55] >= 999 && values[56] >= 3999 :
            !values[54] && !values[55] && !values[56]);
        CHECK(values[57] == (i == 1 ? 22u : 0u) && values[58] == (i == 1 ? 4u : 0u));
        CHECK(values[59] == (i == 1 ? 12u : 0u) && values[60] == (i == 1 ? 2u : 0u));
        CHECK(i == 1 ? values[43] >= 999 && values[44] >= 1999 : !values[43] && !values[44]);
        CHECK(values[11] == (i == 1 ? 0u : i == 2 ? 2u : 1u));
        CHECK(values[39] == (i == 2) && values[42] == (i == 3));
        CHECK(values[13] >= values[38] + values[41]);
        if (i == 2) {
            CHECK(values[38] && values[41] && values[40] >= 9999 && values[40] <= 10001);
        } else CHECK(!values[40] && !values[41]);
        CHECK(values[25] == (i == 1 ? 12u : 0u) && values[28] == (i == 1 ? 12u : 0u));
        CHECK(values[29] == (i == 1) && values[37] == (i == 1 ? 123456u : 0u));
        CHECK(values[17] == (i == 1) && values[18] == (i == 1) && values[23] == (i == 1));
        CHECK(values[3] == (i == 1 ? 31567u : i == 2 ? 15500u : 0u));
        CHECK(i == 2 ? values[12] >= 39999 && values[12] <= 40000 : !values[12]);
    }
    CHECK(!std::getline(samples, line));
    samples.close();
    std::ifstream extra(detail);
    const std::string slowRows{std::istreambuf_iterator<char>(extra), {}};
    CHECK(slowRows.find(",4,2601,") != std::string::npos && slowRows.find(",4,2602,") != std::string::npos);
    extra.close();
    fs::remove(cadence);
    fs::remove(detail);
    fs::remove(output);
    fs::remove(root / "YR-Performance/capture.ini");
    fs::remove(root / "YR-Performance");
    fs::remove(root);
    return 0;
}
static int CheckDiagnostics() {
    using namespace FrameCost;
    struct Settings {
        const char* recording = "no";
        const char* standalone = "no";
        const char* sample = "";
        const char* timing = "";
        const char* enabled = "";
        const char* names = "no";
        const char* detail = "";
        const char* interval = "";
    } s;
    const YR_SidebarConfigV2 cfg{"",&s,[](void* ctx,uint32_t src,const char* section,
        const char* key,char* buffer,uint32_t size)->int32_t {
        const auto& values=*static_cast<Settings*>(ctx);
        const char* value="";
        if (!strcmp(section,"General") && !strcmp(key,"Debug.Recording")) value=values.recording;
        if (!strcmp(section,"General") && !strcmp(key,"Debug.Recording.PlainNames")) value=values.names;
        if (!strcmp(section,"GlobalControls")) {
            if (!strcmp(key,"Performance.Diagnostics")) value=src==YR_INI_MAP ? values.enabled : "yes";
            if (!strcmp(key,"Performance.Diagnostics.Standalone")) value=values.standalone;
            if (!strcmp(key,"Performance.Diagnostics.SampleFrames")) value=values.sample;
            if (!strcmp(key,"Performance.Diagnostics.RenderTiming")) value=values.timing;
            if (!strcmp(key,"Performance.Diagnostics.RenderDetail")) value=values.detail;
            if (!strcmp(key,"Performance.Diagnostics.RenderSampleMS")) value=values.interval;
            if (!strcmp(key,"Performance.Diagnostics.ReportSeconds")) value=src==YR_INI_MAP ? "NaN" : "1.25";
            if (!strcmp(key,"Performance.Diagnostics.SlowCallMS")) value="0.1";
        }
        strcpy_s(buffer,size,value);
        return int32_t(strlen(buffer));
    },nullptr};
    CHECK(!Local::Read(nullptr).enabled && !Local::Read(&cfg).enabled);
    s.standalone="yes";
    auto opts=Local::Read(&cfg);
    CHECK(opts.enabled && opts.standalone && !opts.native && opts.sampleFrames==30 && opts.reportMs==1250);
    s.enabled="no";
    CHECK(!Local::Read(&cfg).enabled);
    s={"yes","no","999","yes","bad"};
    opts=Local::Read(&cfg);
    CHECK(opts.sampleFrames==120 && opts.native && opts.render && opts.enabled && !opts.standalone);
    s.sample="-9";
    CHECK(Local::Read(&cfg).sampleFrames==1);
    s.sample="2";
    s.detail="yes";
    s.interval="999";
    CHECK(Local::Read(&cfg).sampleMs==20 && Local::Read(&cfg).detail);
    s.interval="0";
    CHECK(Local::Read(&cfg).sampleMs==1);
    wchar_t root[MAX_PATH], path[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH,root) && GetTempFileNameW(root,L"yrd",0,path));
    FILE* stream=nullptr;
    CHECK(!_wfopen_s(&stream,path,L"w+bD") && stream);
    Local::Configure(Local::Read(&cfg),stream);
    CHECK(Local::sampleDraw);
    {
        Local::LoadProbe failed(true);
        Local::LoadProbe::Scope abandoned{Local::LoadProbe::Tiles};
    }
    CHECK(!Local::LoadProbe::current);
    {
        Local::LoadProbe loading(true);
        Local::LoadProbe::Scope load{Local::LoadProbe::Archives};
        load.Next(Local::LoadProbe::Palettes);
        load.Stop();
        { Local::LoadProbe::Scope tint{Local::LoadProbe::Tint}; }
        loading.Publish();
    }
    Begin(1);
    CHECK(!Local::level && Local::audioDue);
    Local::AudioSnapshot sound;
    sound.track=3;
    Local::Audio(sound);
    Local::audioDue=true;
    Local::Audio(sound);
    sound.available=7;
    sound.track=4;
    Local::audioDue=true;
    Local::Audio(sound);
    { Local::DrawWindow window; Sleep(65); }
    Begin(2);
    Local::RecordParticle(Local::ParticleOp::Smoke,1,"PrivateID",0);
    Finish();
    CHECK(!Local::level);
    s.names="yes";
    s.detail="no";
    Local::Configure(Local::Read(&cfg),stream);
    CHECK(!Local::sampleDraw);
    Begin(1);
    CHECK(!active && !Local::level && !Timer(Sidebar).start);
    using Local::ParticleOp;
    CHECK(!Local::ParticleTimer{ParticleOp::NewSystem}.start);
    Begin(2);
    CHECK(!active && Local::level==3 && !Timer(AutoSave).start);
    CHECK(Local::Charge(10,0)==10 && Local::Charge(30,0)==20 && Local::accounted==30);
    const auto offset=Local::accounted;
    CHECK(Local::Charge(3,offset)==3 && Local::Charge(4,Local::accounted)==4 &&
        Local::Charge(12,offset)==5);
    { Timer parent(Logic); Timer child(Houses); }
    char label[]="SmokeSys";
    Local::RecordParticle(ParticleOp::Smoke,1,label,7);
    Local::RecordParticle(ParticleOp::Smoke,1,label,3);
    Local::RecordParticle(ParticleOp::Gas,1,"bad/path",0);
    { Local::ParticleTimer attempt{ParticleOp::DrawSystem}; attempt.name=label; }
    label[0]='X';
    { Local::ParticleTimer point{ParticleOp::DrawPoint}; }
    LARGE_INTEGER hz{};
    CHECK(QueryPerformanceFrequency(&hz));
    RecordCall(AiParticles,0,Now()-hz.QuadPart/200);
    RecordCall(AiParticles,0,Now()-hz.QuadPart/200);
    { Timer t(InputMap); t.Next(InputHud); CHECK(t.start); t.Next(InputKeys); CHECK(!t.start); }
    { Timer t(DrawUnits); CHECK(t.start); }
    EndWork();
    CHECK(!Local::level);
    Flush();
    Flush();
    s.timing="no";
    Local::Configure(Local::Read(&cfg),stream);
    Begin(4);
    CHECK(!Timer(DrawUnits).start && Timer(Sidebar).start && !CallTimer(AiParticles,0).start);
    Local::Configure({});
    CHECK(!Local::level);
    std::rewind(stream);
    std::string data;
    char line[512];
    while (std::fgets(line,sizeof line,stream)) data+=line;
    std::fclose(stream);
    CHECK(data.find("self_ms=")!=data.npos && data.find("name=logic calls=1")!=data.npos);
    CHECK(data.find("load-stage name=tiles")==data.npos && data.find("tint-writes=1")!=data.npos &&
        data.find("load-stage name=palette calls=1")!=data.npos);
    CHECK(data.find("theme=3 ")!=data.npos && data.find("theme=3 ")==data.rfind("theme=3 ") &&
        data.find("theme=4 ")!=data.npos && data.find("available=7")!=data.npos);
    CHECK(data.find("performance-render: state=active samples=")!=data.npos);
    CHECK(data.find("name=ai_particles calls=2")!=data.npos && data.find("slow=2")!=data.npos);
    CHECK(data.find("name=sidebar calls=1")!=data.npos && data.find("name=input_hud calls=1")!=data.npos);
    CHECK(data.find("name=ai_particles")==data.rfind("name=ai_particles"));
    CHECK(data.find("particle-probe name=Smoke calls=2")!=data.npos);
    CHECK(data.find("particle-type name=P-")!=data.npos && data.find("PrivateID")==data.npos &&
        data.find("bad/path")==data.npos);
    CHECK(data.find("particle-probe name=DrawPoint calls=1")!=data.npos);
    CHECK(data.find("name=SmokeSys updates=2 sampled_draw_attempts=1 peak_particles=7")!=data.npos);
    CHECK(data.find("name=SmokeSys")==data.rfind("name=SmokeSys"));
    CHECK(data.find("name=draw_units calls=1")!=data.npos && data.find("name=auto_save")==data.npos);
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 1) CHECK(!PacingCheck());
    {
        using namespace YR::PerfHud;
        presentation.Submitted(100, true); // menu
        CHECK(presentation.Take() == -1);
        {
            BattleDraw draw;
            presentation.Submitted(200, false); // occluded or failed
            CHECK(presentation.Take() == -1);
            presentation.Submitted(300, true);
            presentation.Submitted(400, true);
        }
        presentation.Submitted(500, true); // a redraw outside the game tick
        CHECK(presentation.Take() == 300 && presentation.Take() == -1);
        presentation.Submitted(600, false, true);
        presentation.Submitted(700, true, true);
        presentation.Submitted(800, true, true);
        CHECK(presentation.Take() == 700 && !presentation.drawing);
    }
    if (argc == 2 && std::string(argv[1]) == "--log") return LogCapture();
    if (argc == 2 && std::string(argv[1]) == "--local") return LocalCapture();
    using namespace FrameCost;
    if (argc == 2 && std::string(argv[1]) == "--disabled") {
        SetEnvironmentVariableW(L"YR_X64_FRAME_COST", nullptr);
        Begin(1);
        FileOperation load(true);
        FileTimer timer(FileStage::Preflight);
        SearchTimer search(PathSearch);
        Binned(false, 8, 11);
        CHECK(!active && !fileSample && !timer.start && !search.start && !metrics[BinCommands]);
        Finish();
        return CheckDiagnostics();
    }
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

    {
        struct TinyMap {
            int tile = 7, missing = -1;
            int* Array[4]{&tile, nullptr, &tile, nullptr};
            int& operator[](XY pos) { missing = pos.X + 2 * pos.Y; return missing; }
        } map;
        auto at = [&](int x, int y) -> int& { return ShroudChanges::ShadowTile<2, 4>(map, XY{x,y}); };
        CHECK(&at(0, 0) == &map.tile && &at(2, 0) == &map.tile && map.missing == -1);
        CHECK(&at(1, 0) == &map.missing && map.missing == 1);
        CHECK(&at(-2, 0) == &map.missing && map.missing == -2);
        CHECK(&at(0, 2) == &map.missing && map.missing == 4);
    }
    auto& s = ShroudChanges::state;
    s.BeginMap();
    s.Include(63,64,false);
    {
        struct Tile { bool IsMapped = true, IsFogMapped = true; } tile;
        struct Grid { std::vector<Tile*> Array; } grid{std::vector<Tile*>(MapLimits::Pitch * MapLimits::Pitch, &tile)};
        const XY c{64,65}, adjacent{63,64}, distant{200,200};
        auto seed = [&](XY pos) { return s.open.FullyMapped(grid, pos, &tile, 12); };
        CHECK(seed(c) && seed(distant));
        s.Changed(adjacent);
        CHECK(!s.open.Known(c,12) && s.open.Known(distant,12));
        CHECK(seed(adjacent));
        s.open.ForgetAround(c);
        CHECK(!s.open.Known(adjacent,12) && seed(c));
        s.Reshroud();
        CHECK(!s.open.Known(c,12) && seed(c));
        s.Invalidate();
        CHECK(!s.open.Known(c,12) && seed(c));
        s.BeginMap();
        CHECK(!s.open.Known(c,12));
    }
    for (int y = 0; y < MapLimits::Pitch; ++y)
        for (int x = 0; x < MapLimits::Pitch; ++x) s.Include(x,y,x == y);
    int count = 0;
    s.ForEach(s.pending,[&](int x, int y) { count += x == y; });
    CHECK(count == MapLimits::Pitch);
    std::vector<unsigned> actual;
    auto collect = [&](int x, int y) { actual.push_back(s.Key(x,y)); };
    s.ForEach(s.shadow,collect);
    CHECK(actual.size() == MapLimits::Pitch*MapLimits::Pitch && std::is_sorted(actual.begin(), actual.end()));
    actual.clear();
    s.ForEach(s.shadow,collect);
    CHECK(actual.empty());
    for (int i = 0; i < 10; ++i) s.Changed(XY{63,65});
    s.Changed(XY{MapLimits::Pitch-1,MapLimits::Pitch-1});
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
            s.Pending(XY{MapLimits::Pitch-1,MapLimits::Pitch-1});
        }
    });
    CHECK(actual.size() == 3 && actual.back() == s.Key(MapLimits::Pitch-1,MapLimits::Pitch-1));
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
    const std::filesystem::path expanded(std::wstring(file) + L".slow-v18.csv");
    CHECK(!std::filesystem::exists(legacy) && !std::filesystem::exists(expanded));
    std::ofstream(legacy) << "pid,match,frame,work_us,shadow_warm_us,dirty_rects,bin_upload_bytes_saved,peak_ai_anim_name,peak_draw_anim_name\n";
    const auto oldSize = std::filesystem::file_size(legacy);
    const std::filesystem::path oldCadence(std::wstring(file) + L".cadence.csv");
    const std::filesystem::path newCadence(std::wstring(file) + L".cadence-v6.csv");
    std::ofstream(oldCadence) << "pid,match,frame,auto_save_us,terrain_reclaimed_rows,terrain_reclaimed_words,"
        "mouse_wait_us,raster_upload_bins_us\n";
    const auto oldCadenceSize = std::filesystem::file_size(oldCadence);
    LARGE_INTEGER freq{};
    CHECK(QueryPerformanceFrequency(&freq));
    for (int n = 0; n < 2; ++n) {
        for (unsigned f = 0; f < 120; ++f) {
            Begin(f);
            { Timer logic(Logic); }
            if (!n && !f) {
                RecordHud(0);
                Record(FrameSpan, Now() - freq.QuadPart / 20);
            }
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
    CHECK(std::filesystem::file_size(oldCadence) == oldCadenceSize);
    CHECK(std::filesystem::file_size(newCadence) > oldCadenceSize);
    std::filesystem::remove(oldCadence);
    std::filesystem::remove(newCadence);
    std::filesystem::remove(legacy);
    std::filesystem::remove(expanded);
    CHECK(report.find(",1,ordinary,work,105,") != std::string::npos);
    CHECK(report.find(",2,interval8,logic,14,") != std::string::npos);
    CHECK(report.find(",2,interval120,logic,1,") != std::string::npos);
    return 0;
}
