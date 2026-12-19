// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "frame_cost.h"
#include "save_cost.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <bit>
#include <charconv>
#include <climits>
#include <iterator>

namespace FrameCost {
namespace {
constexpr char Header[] = "pid,match,group,stage,n,mean_us,p95_bucket_us,p99_bucket_us,max_us\n";
constexpr const char* names[] = {
    "work", "render", "logic", "shroud", "teams", "light_queue", "objects", "houses",
    "frame", "input", "sync", "pan", "background", "sidebar", "foreground", "overlay", "blit",
    "buildings", "draw_objects", "effects", "draw_units", "draw_anims", "draw_particles",
    "draw_buildings", "draw_other", "replay_selected", "replay_published", "replay_flush",
    "submit", "present", "cpu_voxel", "cpu_rle", "tiles", "draw_shroud", "replay_dependencies", "replay_paint",
    "logic_triggers", "logic_environment", "logic_resources", "logic_effects", "logic_map", "logic_factories", "scene_raster",
    "work_thread_cpu", "input_map", "input_keys", "input_fog", "input_hud",
    "playback", "layer_sort", "auto_save", "after_logic", "map_scroll", "planning_messages", "queue_ai", "planning_cleanup", "execute_list", "execute_event", "callback",
    "audio_update", "audio_events", "sound_service", "speak_ai", "theme_ai", "mouse_service",
    "ai_units", "ai_infantry", "ai_aircraft", "ai_buildings", "ai_anims", "ai_bullets", "ai_particles", "ai_other",
    "fx_spotlight", "fx_laser", "fx_bolt", "fx_trail", "fx_beam",
    "tile_base", "tile_fog", "tile_overlay", "tile_terrain", "tile_shadow", "replay_select",
    "blit_setup", "blit_copy", "blit_fallback", "blit_publish", "publish_planes", "publish_commands", "input_controls", "input_screen_ai",
    "audio_sort", "audio_service", "audio_cleanup", "audio_start", "audio_samples", "spotlight_replay", "anim_replay",
    "audio_channel_prepare", "audio_cache_miss", "overlay_resource", "overlay_other", "overlay_shadow", "overlay_replay", "gpu_scene_sample",
    "command_bins", "split_bins", "path_search", "threat_scan", "unit_base", "unit_techno", "unit_mission", "unit_move", "unit_fire",
    "cell_walk", "approach_target", "mouse_wait", "trace_capture", "trace_publish",
    "hud_interval", "present_interval", "capture_close", "raster_prepare", "raster_projection", "raster_planes",
    "raster_upload", "raster_dispatch", "save_capture", "save_policy", "save_objects", "save_checkpoint",
    "effect_disks", "effect_spotlights", "effect_lasers", "effect_nuke", "effect_dominator", "effect_chrono",
    "effect_storm", "effect_radiation", "tint_sources", "tint_tiles", "tint_schemes", "tint_hash", "tint_cells", "terrain_compact",
    "building_replay", "other_replay"
};
constexpr const char* counters[] = {
    "dirty_rects", "dirty_cells", "full_redraws", "unit_draws", "anim_draws", "particle_draws",
    "building_draws", "other_draws", "voxel_queued", "scene_commands", "terrain_cpu",
    "selected_replays", "published_replays", "flush_replays", "sidebar_replays", "replay_commands", "presents",
    "cpu_voxels", "rle_fallbacks", "queued_commands",
    "client_launch", "game_speed", "process_cpus", "ddraw_loaded", "warp_presents",
    "cpu_time_valid", "events_executed", "peak_event_type", "peak_event_us", "ai_calls", "peak_ai_rtti", "peak_ai_us", "shadow_culls",
    "terrain_budget_drops", "terrain_reused", "visible_compared_pixels", "visible_fallbacks", "peak_ai_anim_index_plus_one",
    "spotlight_queued", "spotlight_fallback", "peak_draw_anim_index_plus_one", "peak_draw_anim_us", "audio_event_count",
    "audio_hits", "audio_misses", "audio_evictions", "audio_failures", "peak_sample_id_plus_one", "peak_sample_us",
    "audio_channels", "audio_preemptions", "audio_rejected", "overlay_resources", "overlay_others", "overlay_shadows", "redraw_reasons",
    "bin_batches", "bin_commands", "bin_indices", "split_batches", "split_commands", "split_indices", "bin_failures",
    "path_calls", "path_failures", "path_retries", "path_nodes", "hier_nodes", "peak_path_us",
    "threat_calls", "threat_cells", "threat_candidates", "peak_threat_us", "peak_unit_type_plus_one", "peak_unit_mission_plus_one",
    "walk_calls", "walk_failures", "peak_walk_us", "approach_calls", "approach_target_checks", "approach_dest_checks",
    "approach_target_repeats", "approach_dest_repeats", "approach_walk_mismatches", "approach_walk_untracked",
    "work_thread_kcycles", "cycle_time_valid", "mouse_timeouts",
    "borrow_busy", "borrow_recovered", "borrow_timeout", "primary_busy", "source_failed", "draw_skipped", "shake_frames",
    "terrain_pressure", "terrain_compactions", "terrain_commands", "terrain_growth", "terrain_rows", "terrain_words",
    "terrain_tables", "terrain_lookups", "terrain_reclaimed_rows", "terrain_reclaimed_words",
    "peak_other_rtti", "peak_other_us", "indexed_depth_queued"
};
static_assert(std::size(names) == Count && std::size(counters) == MetricCount);
constexpr const char* groups[] = {"ordinary", "interval8", "interval120"};
constexpr const char* fileStages[] = {
    "prepare", "create_storage", "metadata", "link_stream", "serialize", "unlink", "commit", "release", "publish", "compress", "write",
    "preflight", "preflight_read", "preflight_decode", "restore", "read", "decode", "fixups", "activate"
};
static_assert(std::size(fileStages) == static_cast<unsigned>(FileStage::Count));
struct SlowFrame {
    unsigned batch;
    unsigned frame;
    unsigned us[Count];
    unsigned counts[MetricCount];
    char aiName[128], drawName[128];
};
struct Report {
    long long ticks[Count]{};
    unsigned long long measured[(Count + 63) / 64]{};
    long long cpuStart{};
    ULONG64 cycleStart{};
    bool cyclesAvailable{};
    long long peakAi{}, peakEvent{}, peakDraw{}, peakOther{};
    AnimLookup lookup{};

    void Accumulate(Stage stage, long long elapsed) {
        ticks[stage] += elapsed;
        measured[stage / 64] |= 1ull << (stage % 64);
    }
    unsigned frame{};
    SlowFrame slow[128]{};
    unsigned used{};
    wchar_t details[MAX_PATH + 16]{};
    wchar_t files[MAX_PATH + 16]{};
    wchar_t cadence[MAX_PATH + 16]{};
    // Keep individual HUD intervals, including those below the slow-frame cutoff.
    // Encode a fixed number of fields at frame close, then issue one block write.
    static constexpr unsigned RowBytes = 38 * 11;
    char intervals[1800 * RowBytes];
    size_t intervalBytes{};
    long long lastPresent{};
    bool hudTick{};

    unsigned Micros(Stage s) const {
        // Preserve the HUD's integer microseconds without a round trip through QPC.
        const auto us = s == HudInterval ? ticks[s] : ticks[s] * 1000000 / frequency;
        return static_cast<unsigned>((std::min)(us, static_cast<long long>(UINT_MAX)));
    }
    void WriteCadence() {
        if (!intervalBytes) return;
        FILE* out = nullptr;
        if (_wfopen_s(&out, cadence, L"ab") == 0) {
            std::fseek(out, 0, SEEK_END);
            if (std::ftell(out) == 0)
                std::fputs("pid,match,frame,hud_interval_us,frame_us,capture_close_us,input_us,render_us,logic_us,"
                    "work_us,sync_us,presents,present_interval_us,present_us,submit_us,scene_raster_us,auto_save_us,"
                    "borrow_busy,borrow_recovered,borrow_timeout,primary_busy,source_failed,draw_skipped,shake_frames,"
                    "full_redraws,redraw_reasons,terrain_budget_drops,terrain_compact_us,terrain_pressure,terrain_compactions,"
                    "terrain_commands,terrain_growth,terrain_rows,terrain_words,terrain_tables,terrain_lookups,"
                    "terrain_reclaimed_rows,terrain_reclaimed_words\n", out);
            const bool wrote = std::fwrite(intervals, 1, intervalBytes, out) == intervalBytes;
            if (std::fclose(out) == 0 && wrote) {
                intervalBytes = 0;
                return;
            }
        }
        intervalBytes = 0;
        OutputDebugStringA("YR_X64_FRAME_COST: cannot append cadence report\n");
    }
    void AppendCadence() {
        if (intervalBytes + RowBytes > sizeof(intervals)) WriteCadence();
        char* next = intervals + intervalBytes;
        const auto append = [&](unsigned value) {
            next = std::to_chars(next, std::end(intervals), value).ptr;
            *next++ = ',';
        };
        append(GetCurrentProcessId());
        append(match + 1);
        append(frame);
        append(Micros(HudInterval));
        append(Micros(FrameSpan));
        append(Micros(CaptureClose));
        append(Micros(Input));
        append(Micros(Render));
        append(Micros(Logic));
        append(Micros(Work));
        append(Micros(Sync));
        append(metrics[Presents]);
        append(Micros(PresentInterval));
        append(Micros(Present));
        append(Micros(Submit));
        append(Micros(SceneRaster));
        append(Micros(AutoSave));
        append(metrics[BorrowBusy]);
        append(metrics[BorrowRecovered]);
        append(metrics[BorrowTimeout]);
        append(metrics[PrimaryBusy]);
        append(metrics[SourceFailed]);
        append(metrics[DrawSkipped]);
        append(metrics[ShakeFrames]);
        append(metrics[FullRedraws]);
        append(metrics[RedrawReasons]);
        append(metrics[TerrainBudgetDrops]);
        append(Micros(TerrainCompact));
        for (unsigned i = TerrainPressure; i <= TerrainReclaimedWords; ++i) append(metrics[i]);
        static_assert(28 + TerrainReclaimedWords - TerrainPressure + 1 == RowBytes / 11);
        next[-1] = '\n';
        intervalBytes = size_t(next - intervals);
    }
    FileSample pending[8]{};
    unsigned fileCount{};
    Distribution data[3][Count]{};
    unsigned group{};
    unsigned match{};
    unsigned sampledBatch = ~0u;
    unsigned processCpus{};
    bool ddrawLoaded{};
    long long start{};
    long long frequency{};
    wchar_t path[MAX_PATH]{};
    unsigned untilFlush{};

    Report() {
        DWORD length = GetEnvironmentVariableW(L"YR_X64_FRAME_COST", path, MAX_PATH);
        LARGE_INTEGER f{};
        if (length >= MAX_PATH || !QueryPerformanceFrequency(&f)) return;
        if (!length) {
            // An elevated launcher may not inherit the profiling shell's environment.
            // Resolve the opt-in once, before timing the first frame.
            constexpr wchar_t config[] = L".\\YR-Performance\\capture.ini";
            if (GetPrivateProfileIntW(L"Performance", L"FrameCost", 0, config) != 1) return;
            SYSTEMTIME t{};
            GetLocalTime(&t);
            wchar_t output[128];
            swprintf_s(output, L"YR-Performance\\frame-cost-%04u%02u%02u-%02u%02u%02u-%03u-%lu.csv",
                t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, GetCurrentProcessId());
            const DWORD size = GetFullPathNameW(output, MAX_PATH, path, nullptr);
            FILE* file = nullptr;
            if (!size || size >= MAX_PATH || _wfopen_s(&file, path, L"wx") != 0) {
                MessageBoxW(nullptr, L"Cannot create the frame cost report in YR-Performance.",
                    L"Yuri's Revenge x64", MB_OK | MB_ICONWARNING);
                return;
            }
            std::fputs(Header, file);
            std::fclose(file);
            untilFlush = 600;
            // Keep the summary wildcard frame-cost-*.csv unambiguous.
            const auto prefix = int(wcsrchr(path, L'\\') + 1 - path);
            swprintf_s(details, L"%.*lslong-frames-%ls", prefix, path, path + prefix + std::size(L"frame-cost-") - 1);
            swprintf_s(cadence, L"%.*lscadence-%ls", prefix, path, path + prefix + std::size(L"frame-cost-") - 1);
            swprintf_s(files, L"%.*lssave-cost-%ls", prefix, path, path + prefix + std::size(L"frame-cost-") - 1);
        }
        if (!details[0]) {
            swprintf_s(details, L"%ls.slow.csv", path);
            swprintf_s(files, L"%ls.save.csv", path);
            swprintf_s(cadence, L"%ls.cadence.csv", path);
            // Explicit paths can span upgrades. Do not append a wider row under
            // a previous build's header. Local captures already have unique names.
            FILE* old = nullptr;
            if (_wfopen_s(&old, details, L"r") == 0) {
                char header[8192];
                if (std::fgets(header, sizeof header, old) && !std::strstr(header, ",other_replay_us,dirty_rects,"))
                    swprintf_s(details, L"%ls.slow-v13.csv", path);
                std::fclose(old);
            }
            if (_wfopen_s(&old, cadence, L"r") == 0) {
                char header[1024];
                if (std::fgets(header, sizeof header, old) && !std::strstr(header, ",terrain_reclaimed_words"))
                    swprintf_s(cadence, L"%ls.cadence-v3.csv", path);
                std::fclose(old);
            }
        }
        frequency = f.QuadPart;
    }
    void WriteFiles() {
        if (!fileCount) return;
        FILE* out = nullptr;
        if (_wfopen_s(&out, files, L"a") != 0) {
            OutputDebugStringA("YR_X64_FRAME_COST: cannot append save timings\n");
            return;
        }
        fseek(out, 0, SEEK_END);
        if (ftell(out) == 0) {
            std::fputs("pid,match,frame,in_frame,operation,success,total_us", out);
            for (const char* name : fileStages) fprintf(out, ",%s_us", name);
            std::fputs(",writes,full_blocks,multi_writes,multi_blocks,max_blocks,compressed,checked,decoded\n", out);
        }
        for (unsigned i = 0; i < fileCount; ++i) {
            const auto& s = pending[i];
            // 13 unsigned fields, operation, and a signed 64-bit duration
            // for the total and each stage, including delimiters.
            char row[11 * 13 + 5 + 21 * (1 + std::size(fileStages))];
            char* next = row;
            const auto append = [&](auto value) {
                next = std::to_chars(next, std::end(row), value).ptr;
                *next++ = ',';
            };
            append(GetCurrentProcessId());
            append(s.batch);
            append(s.frame);
            append(unsigned(s.inFrame));
            std::memcpy(next, s.load ? "load," : "save,", 5);
            next += 5;
            append(unsigned(s.success));
            append(s.elapsed * 1000000 / frequency);
            for (auto ticks : s.ticks) append(ticks * 1000000 / frequency);
            append(s.writes);
            append(s.fullBlocks);
            append(s.multiWrites);
            append(s.multiBlocks);
            append(s.maxBlocks);
            append(s.compressed);
            append(s.checked);
            append(s.decoded);
            next[-1] = '\n';
            std::fwrite(row, 1, size_t(next - row), out);
        }
        std::fclose(out);
        fileCount = 0;
    }
    void WriteDetails() {
        if (!used) return;
        FILE* out = nullptr;
        if (_wfopen_s(&out, details, L"a") != 0) {
            OutputDebugStringA("YR_X64_FRAME_COST: cannot append long frames\n");
            return;
        }
        fseek(out, 0, SEEK_END);
        if (ftell(out) == 0) {
            std::fputs("pid,match,frame", out);
            for (auto name : names) fprintf(out, ",%s_us", name);
            for (auto name : counters) fprintf(out, ",%s", name);
            std::fputs(",peak_ai_anim_name,peak_draw_anim_name\n", out);
        }
        for (unsigned i = 0; i < used; ++i) {
            // One buffered write per row. Ten decimal digits plus delimiter per field.
            char row[11 * (3 + Count + MetricCount) + 2 * sizeof(slow[i].aiName) + 2];
            char* next = row;
            const auto append = [&](unsigned value) {
                next = std::to_chars(next, std::end(row), value).ptr;
                *next++ = ',';
            };
            append(GetCurrentProcessId());
            append(slow[i].batch);
            append(slow[i].frame);
            for (auto us : slow[i].us) append(us);
            for (auto n : slow[i].counts) append(n);
            for (const char* field : {slow[i].aiName, slow[i].drawName}) {
                for (; *field; ++field) *next++ = std::strchr(",\"\r\n", *field) ? '_' : *field;
                *next++ = ',';
            }
            next[-1] = '\n';
            std::fwrite(row, 1, next - row, out);
        }
        std::fclose(out);
        used = 0;
    }
    ~Report() { Flush(); }
};
Report* report;
Report& Stats() {
    static Report stats;
    return stats;
}

// Kernel and user time for this thread only, in 100 ns units. Windows can
// account in coarse increments, so do not infer exact waits on short frames.
long long ThreadTime() {
    FILETIME created, exited, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user)) return -1;
    const auto ticks = [](FILETIME time) {
        return (static_cast<long long>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    };
    return ticks(kernel) + ticks(user);
}
}
long long Now() {
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    return ticks.QuadPart;
}
FileOperation::FileOperation(bool load) {
    auto& stats = Stats();
    if (!stats.frequency || fileSample) return;
    report = &stats;
    sample.inFrame = active;
    sample.batch = active ? stats.match + 1 : 0;
    sample.frame = active ? stats.frame : 0;
    sample.load = load;
    fileSample = &sample;
    start = Now();
}
FileOperation::~FileOperation() {
    if (fileSample != &sample) return;
    sample.elapsed = Now() - start;
    fileSample = nullptr;
    RecordFile(sample);
}
void RecordFile(const FileSample& sample) {
    if (report->fileCount < std::size(report->pending))
        report->pending[report->fileCount++] = sample;
    if (!active) report->WriteFiles();
}
void Begin(unsigned frame, AnimLookup lookup) {
    auto& stats = Stats();
    if (!stats.frequency) return;
    // Keep the sample open through the message pump and frame pacing. Close it
    // before taking the next timestamp, so checkpoint I/O isn't a render spike.
    const auto closeStart = active ? Now() : 0;
    if (active) Finish();
    else stats.lastPresent = 0; // Pause, menu or a new match.
    stats.hudTick = false;
    report = &stats;
    active = true;
    stats.lookup = lookup;
    stats.frame = frame;
    stats.group = Group(frame);
    // Sample after the client has applied its renderer policy. Never query
    // process or loader state on every frame or include it in the frame time.
    if (stats.sampledBatch != stats.match) {
        DWORD_PTR allowed{}, system{};
        stats.processCpus = GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system)
            ? std::popcount(allowed) : 0;
        stats.ddrawLoaded = GetModuleHandleW(L"ddraw.dll") != nullptr;
        stats.sampledBatch = stats.match;
    }
    metrics[ProcessCpus] = stats.processCpus;
    metrics[DDrawLoaded] = stats.ddrawLoaded;
    stats.cyclesAvailable = QueryThreadCycleTime(GetCurrentThread(), &stats.cycleStart) != FALSE;
    stats.cpuStart = ThreadTime();
    stats.start = Now();
    if (closeStart) stats.Accumulate(CaptureClose, stats.start - closeStart);
}
void RecordHud(long long intervalUs) {
    if (!active || report->hudTick) return;
    report->hudTick = true;
    if (intervalUs > 0) report->Accumulate(HudInterval, intervalUs);
}
long long Record(Stage stage, long long start) {
    if (!active) return 0;
    const auto end = Now();
    report->Accumulate(stage, end - start);
    if (stage == Present) {
        // Reuse the timestamp at entry to Present. A frame can submit multiple
        // times or skip submission entirely. Keep the longest gap, never their sum.
        auto& r = *report;
        if (r.lastPresent && start > r.lastPresent) {
            const auto gap = start - r.lastPresent;
            if (gap > r.ticks[PresentInterval]) r.Accumulate(PresentInterval, gap - r.ticks[PresentInterval]);
        }
        r.lastPresent = start;
    }
    if (stage == ReplaySelected && replayParent != Count)
        report->Accumulate(replayParent, end - start);
    return end;
}
void RecordCall(Stage stage, unsigned kind, long long start, unsigned animIndexPlusOne, UnitSnapshot unit) {
    if (!active) return;
    const auto elapsed = Now() - start;
    auto& r = *report;
    r.Accumulate(stage, elapsed);
    if (stage == DrawOther) {
        if (elapsed > r.peakOther) {
            r.peakOther = elapsed;
            metrics[PeakOtherRtti] = kind;
        }
        return;
    }
    if (stage == DrawAnims) {
        if (elapsed > r.peakDraw) {
            r.peakDraw = elapsed;
            metrics[PeakDrawAnimIndexPlusOne] = animIndexPlusOne;
        }
        return;
    }
    const bool event = stage == ExecuteEvent;
    auto& peak = event ? r.peakEvent : r.peakAi;
    auto& calls = metrics[event ? EventsExecuted : AiCalls];
    if (++calls == 1 || elapsed > peak) {
        peak = elapsed;
        metrics[event ? PeakEventType : PeakAiRtti] = kind;
        if (!event) {
            metrics[PeakAiAnimIndexPlusOne] = animIndexPlusOne;
            metrics[PeakUnitTypePlusOne] = unit.typePlusOne;
            metrics[PeakUnitMissionPlusOne] = unit.missionPlusOne;
        }
    }
}
SceneSample CaptureScene() {
    return {report->match, report->frame, report->used};
}
void RecordScene(SceneSample sample, unsigned us) {
    // The query finishes later. Never charge the receiving frame or the next match.
    if (!report || sample.batch != report->match) return;
    report->data[Group(sample.frame)][GpuScene].Record(us);
    if (sample.slot < report->used && report->slow[sample.slot].frame == sample.frame)
        report->slow[sample.slot].us[GpuScene] = us;
}
void RecordAudioMiss(int id, long long start) {
    if (!start || !active) return;
    const auto elapsed = Record(AudioCacheMiss, start) - start;
    const auto us = static_cast<unsigned>(elapsed * 1000000 / report->frequency);
    if (++metrics[AudioMisses] == 1 || us > metrics[PeakSampleUs]) {
        metrics[PeakSampleUs] = us;
        metrics[PeakSampleIdPlusOne] = id >= 0 ? static_cast<unsigned>(id) + 1 : 0;
    }
}
void RecordSearch(Stage stage, long long start) {
    if (!active) return;
    const auto elapsed = Record(stage, start) - start;
    ++metrics[stage == PathSearch ? PathCalls : stage == CellWalk ? WalkCalls : ThreatCalls];
    auto& peak = metrics[stage == PathSearch ? PeakPathUs : stage == CellWalk ? PeakWalkUs : PeakThreatUs];
    const auto us = static_cast<unsigned>(elapsed * 1000000 / report->frequency);
    if (us > peak) peak = us;
}
void EndWork() {
    if (!active || (report->measured[0] & (1ull << Work))) return;
    auto& r = *report;
    r.Accumulate(Work, Now() - r.start);
    const auto end = ThreadTime();
    // GetThreadTimes can read zero even on a busy frame. Keep raw kilocycles
    // independent of clock frequency and never infer sleep duration from them.
    ULONG64 cycles{};
    if (r.cyclesAvailable && QueryThreadCycleTime(GetCurrentThread(), &cycles) && cycles >= r.cycleStart) {
        const auto thousands = (cycles - r.cycleStart) / 1000;
        metrics[WorkThreadKCycles] = thousands > UINT_MAX ? UINT_MAX : unsigned(thousands);
        metrics[CycleTimeValid] = 1;
    }
    if (r.cpuStart >= 0 && end >= r.cpuStart) {
        const auto cpu = end - r.cpuStart;
        r.Accumulate(WorkThreadCpu, cpu / 10000000 * r.frequency + cpu % 10000000 * r.frequency / 10000000);
        metrics[CpuTimeValid] = 1;
    }
}
void Finish() {
    if (!active) return;
    auto& r = *report;
    EndWork();
    Record(FrameSpan, r.start);
    active = false;
    if (r.hudTick) r.AppendCadence();
    SlowFrame* detail = nullptr;
    if ((r.Micros(FrameSpan) > SlowUs || r.Micros(HudInterval) > SlowUs ||
        r.Micros(PresentInterval) > SlowUs) && r.used < std::size(r.slow)) {
        detail = &r.slow[r.used++];
        *detail = {};
        detail->batch = r.match + 1;
        detail->frame = r.frame;
        std::copy_n(metrics, MetricCount, detail->counts);
        detail->counts[PeakAiUs] = static_cast<unsigned>(r.peakAi * 1000000 / r.frequency);
        detail->counts[PeakEventUs] = static_cast<unsigned>(r.peakEvent * 1000000 / r.frequency);
        detail->counts[PeakDrawAnimUs] = static_cast<unsigned>(r.peakDraw * 1000000 / r.frequency);
        detail->counts[PeakOtherUs] = static_cast<unsigned>(r.peakOther * 1000000 / r.frequency);
        // Resolve only on slow frames, while the scenario still owns the types.
        const auto name = [&](unsigned id, auto& dest) {
            const char* value = id && r.lookup ? r.lookup(id - 1) : nullptr;
            strncpy_s(dest, value ? value : "-", _TRUNCATE);
        };
        name(metrics[PeakAiAnimIndexPlusOne], detail->aiName);
        name(metrics[PeakDrawAnimIndexPlusOne], detail->drawName);
    }
    // Each visited stage contributes one sample, even for many draws per frame.
    r.peakAi = r.peakEvent = r.peakDraw = r.peakOther = 0;
    for (unsigned word = 0; word < std::size(r.measured); ++word) {
        auto& bits = r.measured[word];
        while (bits) {
            const auto s = static_cast<Stage>(word * 64 + std::countr_zero(bits));
            const unsigned us = r.Micros(s);
            r.data[r.group][s].Record(us);
            if (detail) detail->us[s] = us;
            r.ticks[s] = 0;
            bits &= bits - 1;
        }
    }
    std::fill_n(metrics, MetricCount, 0u);
    if (r.fileCount) r.WriteFiles();
    if (detail && r.used == std::size(r.slow)) r.WriteDetails();
    if (r.untilFlush && --r.untilFlush == 0) {
        r.untilFlush = 1800;
        Flush();
    }
}
void Flush() {
    if (!report || !report->frequency) return;
    if (active) Finish();
    report->WriteDetails();
    report->WriteFiles();
    report->WriteCadence();
    FILE* file = nullptr;
    for (unsigned g = 0; g < 3; ++g) {
        for (int i = 0; i < Count; ++i) {
            auto& d = report->data[g][i];
            if (!d.samples) continue;
            if (!file) {
                if (_wfopen_s(&file, report->path, L"a") != 0) {
                    OutputDebugStringA("YR_X64_FRAME_COST: cannot append report\n");
                    return;
                }
                fseek(file, 0, SEEK_END);
                if (ftell(file) == 0) std::fputs(Header, file);
                ++report->match;
            }
            fprintf(file, "%lu,%u,%s,%s,%u,%llu,%u,%u,%u\n", GetCurrentProcessId(), report->match, groups[g], names[i], d.samples,
                    d.total / d.samples, d.Percentile(95), d.Percentile(99), d.worst);
            d = {};
        }
    }
    if (file) fclose(file);
}
}
