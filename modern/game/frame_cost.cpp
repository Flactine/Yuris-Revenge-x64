// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "frame_cost.h"
#include "battle_pacing.h"
#include "performance_options.h"
#include "particle_cost.h"
#include "load_probe.h"
#include "draw_sampler.h"
#include <cwchar>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>
#include "save_cost.h"
#include <windows.h>
#include "debug_log.h"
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
    "building_replay", "other_replay", "raster_shroud", "raster_upload_commands", "raster_upload_rows",
    "raster_upload_art", "raster_upload_bins", "facade_bake", "shadow_project", "facade_warm", "shadow_warm",
    "present_probe", "present_retry", "present_overlap", "shadow_batch"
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
    "peak_other_rtti", "peak_other_us", "indexed_depth_queued", "raster_row_bytes",
    "foreground_bypassed", "shroud_checks", "shroud_culls", "ground_view_rebuilds", "ground_view_skipped",
    "bin_layout_hits", "bin_upload_bytes_saved", "present_deferred", "present_fallback",
    "shadow_jobs", "shadow_workers", "shadow_ready", "shadow_late"
};
static_assert(std::size(names) == Count && std::size(counters) == MetricCount);
// The optional extension log shares timestamps with the independent CSV capture.
// Emit only touched stages at the report boundary; no per-frame array clear.
constexpr const char* particleNames[] = {"Smoke","Gas","Fire","Spark","Railgun","Other",
    "DrawSystem","DrawShape","DrawPoint","NewSystem","FreeSystem","NewParticle","FreeParticle"};
static_assert(std::size(particleNames)==unsigned(Local::ParticleOp::End));
struct DiagnosticWindow {
    Local::DrawSampler sampler;
    struct Totals { unsigned long long calls{}, ticks{}, peak{}, slow{}, own{}; };
    Local::AudioSnapshot audio{};
    unsigned audioReports{};
    unsigned long long audioTick{};
    Totals entries[Count]{};
    Totals particles[std::size(particleNames)]{};
    struct Activity { unsigned updates{}, draws{}, peak{}; char label[32]{}; };
    std::map<std::string,Activity,std::less<>> types;
    std::vector<Activity*> sampledTypes;
    Stage touched[Count]{};
    unsigned used{}, frames{}, last{}, pid{};
    unsigned long long session{}, since{};
    long long threshold{}, frequency{};
    Local::Options options{};
    FILE* external{};
    bool unified{};
    bool Enabled() const { return external || unified; }
    FILE* Stream(YR::DebugLog::Section& block) const {
        return unified ? block.Open("diagnostics") : external;
    }
    bool owned{};

    void Add(Stage stage, long long ticks,long long before) {
        if (!entries[stage].calls) touched[used++] = stage;
        Add(entries[stage],ticks,before);
    }
    void Add(Totals& e, long long ticks,long long before) {
        e.own+=Local::Charge(ticks,before);
        ++e.calls;
        const auto n = static_cast<unsigned long long>((std::max)(ticks,0LL));
        e.ticks += n;
        e.peak = (std::max)(n,e.peak);
        e.slow += ticks >= threshold;
    }
    void Emit(unsigned long long now) {
        if (!Enabled() || !frames) return;
        YR::DebugLog::Section block;
        auto* output=Stream(block);
        if (!output) return;
        std::fprintf(output,"performance: revision=1 pid=%u start_tick=%llu state=active window_ms=%llu sampled_frames=%u scopes=%u\n",
            pid,session,now-since,frames,used);
        for (unsigned i=0; i<used; ++i) {
            const auto stage=touched[i];
            auto& e=entries[stage];
            std::fprintf(output,"performance-stage: name=%s calls=%llu total_ms=%.4f peak_ms=%.4f slow=%llu self_ms=%.4f\n",
                names[stage],e.calls,1000.0*e.ticks/frequency,1000.0*e.peak/frequency,e.slow,1000.0*e.own/frequency);
            e={};
        }
        if (options.native) {
            std::fprintf(output,"particle-performance state=active sampled_frames=%u types=%zu\n",frames,sampledTypes.size());
            for (unsigned i=0; i<std::size(particles); ++i) {
                auto& e=particles[i];
                if (!e.calls) continue;
                std::fprintf(output,"particle-probe name=%s calls=%llu total_ms=%.4f peak_ms=%.4f slow=%llu self_ms=%.4f\n",
                    particleNames[i],e.calls,1000.0*e.ticks/frequency,1000.0*e.peak/frequency,e.slow,1000.0*e.own/frequency);
                e={};
            }
            for (auto* a : sampledTypes) {
                std::fprintf(output,"particle-type name=%s updates=%u sampled_draw_attempts=%u peak_particles=%u\n",
                    a->label,a->updates,a->draws,a->peak);
                a->updates=a->draws=a->peak=0;
            }
            sampledTypes.clear();
        }
        sampler.Report(output,frequency);
        std::fflush(output);
        since=now;
        frames=used=0;
    }
    void Close() {
        Local::level=0;
        Local::audioDue=false;
        audioReports=0;
        audioTick=0;
        if (!Enabled()) return;
        Emit(GetTickCount64());
        Local::sampleDraw=false;
        sampler.Stop();
        sampledTypes.clear();
        types.clear();
        if (owned) std::fclose(external);
        external=nullptr;
        unified=false;
        owned=false;
    }
    void Begin(unsigned frame) {
        Local::level=0;
        Local::accounted=0;
        const auto now=GetTickCount64();
        Local::audioDue=audioReports<96 && (!audioReports || now-audioTick>=100);
        if (Local::audioDue) audioTick=now;
        if (frame%options.sampleFrames) return;
        if (now-since>=options.reportMs) Emit(now);
        if (!frames || last!=frame) ++frames;
        last=frame;
        Local::level=options.render ? 3 : options.native ? 2 : 1;
    }
    ~DiagnosticWindow() { Close(); }
};
DiagnosticWindow diagnostics;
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
    wchar_t details[MAX_PATH + 16]{};
    wchar_t files[MAX_PATH + 16]{};
    wchar_t cadence[MAX_PATH + 16]{};
    // Keep individual HUD intervals, including those below the slow-frame cutoff.
    // Encode a fixed number of fields at frame close, then issue one block write.
    static constexpr unsigned RowBytes = 61 * 11;
    // Only the capture thread owns live. The worker sees a sealed batch
    // with copied names and counters, never pointers into the scenario.
    struct Batch {
        SlowFrame slow[128]{};
        unsigned used{};
        char intervals[1800 * RowBytes];
        size_t intervalBytes{};
        Distribution data[3][Count]{};
        unsigned number{};
    };
    Batch initial;
    std::unique_ptr<Batch> extra;
    Batch* live = &initial;
    Batch* pendingBatch{};
    PTP_WORK writer{};
    bool writing{};
    void Drain() {
        if (writing) {
            WaitForThreadpoolWorkCallbacks(writer, FALSE);
            writing = false;
        }
    }
    static void CALLBACK WritePending(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) {
        auto& self = *static_cast<Report*>(context);
        auto& batch = *self.pendingBatch;
        self.WriteDetails(batch);
        if (batch.number) {
            self.WriteCadence(batch);
            self.WriteSummary(batch);
            batch.number = 0;
        }
    }
    void Dispatch(bool checkpoint) {
        Drain(); // one outstanding work item, never an unbounded IO queue
        if (!writer) {
            WriteDetails(*live);
            if (checkpoint) {
                WriteCadence(*live);
                WriteSummary(*live);
            }
            return;
        }
        if (checkpoint) {
            std::swap(live, pendingBatch);
        } else {
            // The slow-frame array can fill before the 1800-frame checkpoint.
            // Leave timing distributions and cadence in the current batch.
            std::copy_n(live->slow, live->used, pendingBatch->slow);
            pendingBatch->used = live->used;
            live->used = 0;
        }
        writing = true;
        SubmitThreadpoolWork(writer);
    }
    long long lastPresent{};
    bool hudTick{};
    YR::Timing::PacingSample pacing{};
    unsigned wakeToInput{}, inputToPresent{};

    unsigned DeltaUs(long long end, long long begin) const {
        if (!begin || end <= begin) return 0;
        const auto delta = end - begin;
        if (delta > LLONG_MAX / 1000000) return UINT_MAX;
        return static_cast<unsigned>((std::min)(delta * 1000000 / frequency, static_cast<long long>(UINT_MAX)));
    }

    unsigned Micros(Stage s) const {
        // Preserve the HUD's integer microseconds without a round trip through QPC.
        const auto us = s == HudInterval ? ticks[s] : ticks[s] * 1000000 / frequency;
        return static_cast<unsigned>((std::min)(us, static_cast<long long>(UINT_MAX)));
    }
    void WriteCadence(Batch& batch) const {
        auto& intervals = batch.intervals;
        auto& intervalBytes = batch.intervalBytes;
        if (!intervalBytes) return;
        FILE* out = nullptr;
        YR::DebugLog::Section block;
        if (unified ? (out=block.Open("cadence"))!=nullptr : _wfopen_s(&out, cadence, L"ab") == 0) {
            std::fseek(out, 0, SEEK_END);
            if (unified || std::ftell(out) == 0)
                std::fputs("pid,match,frame,hud_interval_us,frame_us,capture_close_us,input_us,render_us,logic_us,"
                    "work_us,sync_us,presents,present_interval_us,present_us,submit_us,scene_raster_us,auto_save_us,"
                    "borrow_busy,borrow_recovered,borrow_timeout,primary_busy,source_failed,draw_skipped,shake_frames,"
                    "full_redraws,redraw_reasons,terrain_budget_drops,terrain_compact_us,terrain_pressure,terrain_compactions,"
                    "terrain_commands,terrain_growth,terrain_rows,terrain_words,terrain_tables,terrain_lookups,"
                    "terrain_reclaimed_rows,terrain_reclaimed_words,present_probe_us,present_deferred,"
                    "present_overlap_us,present_retry_us,present_fallback,mouse_wait_us,raster_upload_bins_us,"
                    "pacing_mode,pacing_budget_us,pacing_restart,pacing_waits,pacing_early_us,pacing_late_us,"
                    "pacing_overrun_us,wake_to_input_us,input_to_present_us,"
                    "shadow_project_us,shadow_warm_us,shadow_batch_us,shadow_jobs,shadow_workers,shadow_ready,shadow_late\n", out);
            const bool wrote = std::fwrite(intervals, 1, intervalBytes, out) == intervalBytes;
            if ((unified ? block.Close() : std::fclose(out) == 0) && wrote) {
                intervalBytes = 0;
                return;
            }
        }
        intervalBytes = 0;
        OutputDebugStringA("YR_X64_FRAME_COST: cannot append cadence report\n");
    }
    void AppendCadence() {
        auto& intervals = live->intervals;
        auto& intervalBytes = live->intervalBytes;
        if (intervalBytes + RowBytes > sizeof(intervals)) {
            Drain();
            WriteCadence(*live);
        }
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
        append(Micros(PresentProbe));
        append(metrics[PresentDeferred]);
        append(Micros(PresentOverlap));
        append(Micros(PresentRetry));
        append(metrics[PresentFallback]);
        append(Micros(MouseWait));
        append(Micros(RasterUploadBins));
        append(static_cast<unsigned>(pacing.tick.mode));
        append(pacing.tick.delay * 16000u);
        append(pacing.tick.restarted);
        append(pacing.waits);
        append(DeltaUs(pacing.tick.due, pacing.wake));
        // Already late before waiting is distinct from a late wake-up.
        append(pacing.before < pacing.tick.due ? DeltaUs(pacing.wake, pacing.tick.due) : 0u);
        append(DeltaUs(pacing.before, pacing.tick.due));
        append(wakeToInput);
        append(inputToPresent);
        append(Micros(ShadowProject));
        append(Micros(ShadowWarm));
        append(Micros(ShadowBatch));
        append(metrics[ShadowJobs]);
        append(metrics[ShadowWorkers]);
        append(metrics[ShadowReady]);
        append(metrics[ShadowLate]);
        static_assert(28 + TerrainReclaimedWords - TerrainPressure + 1 + 7 + 9 + 7 == RowBytes / 11);
        next[-1] = '\n';
        intervalBytes = size_t(next - intervals);
    }
    FileSample pending[8]{};
    unsigned fileCount{};
    unsigned group{};
    unsigned match{};
    unsigned sampledBatch = ~0u;
    unsigned processCpus{};
    bool ddrawLoaded{};
    long long start{};
    long long frequency{};
    wchar_t path[MAX_PATH]{};
    unsigned untilFlush{};

    bool unified{};
    Report() {
        if (YR::DebugLog::enabled) {
            LARGE_INTEGER hz{};
            if (QueryPerformanceFrequency(&hz)) {
                frequency=hz.QuadPart;
                unified=true;
                untilFlush=600;
                extra.reset(new (std::nothrow) Batch);
                if (extra) {
                    pendingBatch = extra.get();
                    writer = CreateThreadpoolWork(WritePending, this, nullptr);
                }
            }
            return;
        }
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
                if (std::fgets(header, sizeof header, old) && !std::strstr(header, ",shadow_ready,shadow_late,peak_ai_anim_name,"))
                    swprintf_s(details, L"%ls.slow-v18.csv", path);
                std::fclose(old);
            }
            if (_wfopen_s(&old, cadence, L"r") == 0) {
                char header[2048];
                if (std::fgets(header, sizeof header, old) && !std::strstr(header, ",shadow_jobs,shadow_workers,shadow_ready,shadow_late"))
                    swprintf_s(cadence, L"%ls.cadence-v6.csv", path);
                std::fclose(old);
            }
        }
        frequency = f.QuadPart;
    }
    void WriteFiles() {
        if (!fileCount) return;
        FILE* out = nullptr;
        YR::DebugLog::Section block;
        if (unified ? !(out=block.Open("save-cost")) : _wfopen_s(&out, files, L"a") != 0) {
            OutputDebugStringA("YR_X64_FRAME_COST: cannot append save timings\n");
            return;
        }
        fseek(out, 0, SEEK_END);
        if (unified || ftell(out) == 0) {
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
        if (!unified) std::fclose(out);
        fileCount = 0;
    }
    void WriteDetails(Batch& batch) const {
        auto& slow = batch.slow;
        auto& used = batch.used;
        if (!used) return;
        FILE* out = nullptr;
        YR::DebugLog::Section block;
        if (unified ? !(out=block.Open("long-frames")) : _wfopen_s(&out, details, L"a") != 0) {
            used = 0;
            OutputDebugStringA("YR_X64_FRAME_COST: cannot append long frames\n");
            return;
        }
        fseek(out, 0, SEEK_END);
        if (unified || ftell(out) == 0) {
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
        if (!unified) std::fclose(out);
        used = 0;
    }
    void WriteSummary(Batch& batch) const;
    ~Report() {
        Flush();
        if (writer) CloseThreadpoolWork(writer);
    }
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
void Local::LoadProbe::Publish() const {
    const auto& d=diagnostics;
    if (current!=this || !d.Enabled()) return;
    constexpr const char* labels[]={"mix","palette","light-converters","building-art","tiles","building-tile-fixup","resources","tint"};
    static_assert(std::size(labels)==Size);
    YR::DebugLog::Section block;
    auto* output=d.Stream(block);
    if (!output) return;
    std::fprintf(output,"performance-load: revision=1 pid=%u start_tick=%llu state=ready tint-writes=%u\n",
        d.pid,d.session,phases[Tint].calls);
    for (unsigned i=0;i<Size;++i) if (phases[i].calls)
        std::fprintf(output,"load-stage name=%s calls=%u total_ms=%.4f\n",labels[i],phases[i].calls,
            1000.0*phases[i].ticks/d.frequency);
    std::fflush(output);
}
void Local::Audio(const AudioSnapshot& sample) {
    auto& d=diagnostics;
    if (!audioDue || !d.Enabled()) return;
    audioDue=false;
    if (d.audioReports && sample==d.audio) return;
    d.audio=sample;
    ++d.audioReports;
    YR::DebugLog::Section block;
    auto* output=d.Stream(block);
    if (!output) return;
    std::fprintf(output,"performance-audio: revision=1 pid=%u start_tick=%llu tick=%llu state=%s settings-sfx=%d theme=%d theme-volume=%d sfx-current=%d sfx-target=%d score-current=%d score-target=%d voice-current=%d voice-target=%d available=%u output-level=unmeasured\n",
        d.pid,d.session,d.audioTick,sample.available==7 ? "ready" : "partial",sample.setting,sample.track,sample.volume,
        sample.gain[0],sample.gain[1],sample.gain[2],sample.gain[3],sample.gain[4],sample.gain[5],sample.available);
    if (d.options.standalone) std::fflush(output);
}
void Local::RecordParticle(ParticleOp op, long long elapsed, const char* name, unsigned count,long long before) {
    auto& d=diagnostics;
    if (level < 2 || op >= ParticleOp::End) return;
    d.Add(d.particles[unsigned(op)],elapsed,before);
    if (!name || op > ParticleOp::DrawSystem) return;
    // One stable node per registered system encountered in this scenario.
    // Only touched nodes are emitted. Never retain game pointers or use game RNG.
    auto pos=d.types.find(name);
    if (pos==d.types.end()) {
        pos=d.types.try_emplace(name).first;
        auto& label=pos->second.label;
        const auto n=pos->first.size();
        if (d.options.plainNames && n && n<sizeof label &&
            std::strspn(name,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.")==n)
            std::memcpy(label,name,n+1);
        else std::snprintf(label,sizeof label,"P-%llX-%zu",d.session,d.types.size());
    }
    auto& a=pos->second;
    if (!a.updates && !a.draws) d.sampledTypes.push_back(&a);
    if (op==ParticleOp::DrawSystem) ++a.draws;
    else {
        ++a.updates;
        a.peak=(std::max)(a.peak,count);
    }
}
void Local::Drawing(bool running) {
    if (running) diagnostics.sampler.Enter();
    else diagnostics.sampler.Leave();
}
void Local::Configure(Local::Options options, FILE* stream,const void* displayEntry,const void* policyEntry) {
    auto& d=diagnostics;
    d.Close();
    if (!options.enabled || !options.sampleFrames) return;
    LARGE_INTEGER hz{};
    if (!QueryPerformanceFrequency(&hz) || hz.QuadPart<=0) return;
    YR::DebugLog::Section block;
    if (!stream && YR::DebugLog::enabled) {
        stream=block.Open("diagnostics");
        if (!stream) return;
        d.unified=true;
    }
    if (!stream) {
        wchar_t path[MAX_PATH]{};
        const auto n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if (!n || n>=MAX_PATH) return;
        auto* leaf=std::wcsrchr(path,L'\\');
        if (!leaf) return;
        const auto capacity=std::size(path)-(++leaf-path);
        const auto* name=options.standalone ? L"Kaleidoscope-performance.log" : L"Kaleidoscope.log";
        if (std::wcslen(name)>=capacity || wcscpy_s(leaf,capacity,name) ||
            _wfopen_s(&stream,path,L"a")!=0) {
            OutputDebugStringA("performance: state=blocked reason=log-open\n");
            return;
        }
        d.owned=true;
    }
    d.external=d.unified ? nullptr : stream;
    d.options=options;
    d.frequency=hz.QuadPart;
    d.threshold=(std::max)(1LL,static_cast<long long>(options.slowMs*d.frequency/1000.0));
    d.session=d.since=GetTickCount64();
    d.pid=GetCurrentProcessId();
    if (options.detail) {
        sampleDraw=d.sampler.Start(options.sampleMs,displayEntry,policyEntry);
        std::fprintf(stream,"performance-render: revision=2 pid=%u start_tick=%llu state=%s sample_ms=%u scope=objects\n",
            d.pid,d.session,sampleDraw ? "ready" : "blocked",options.sampleMs);
    }
    std::fprintf(stream,"performance: revision=1 pid=%u start_tick=%llu state=pending sample_every=%u interval_ms=%u native=%d render_timing=%d gpu_time=unmeasured\n",
        d.pid,d.session,options.sampleFrames,options.reportMs,int(options.native),int(options.render));
    std::fflush(stream);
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
    // Keep the sample open through the message pump and frame pacing. Close it
    // before taking the next timestamp, so checkpoint I/O isn't a render spike.
    const auto closeStart = active ? Now() : 0;
    if (active) Finish();
    else stats.lastPresent = 0; // Pause, menu or a new match.
    stats.hudTick = false;
    if (diagnostics.Enabled()) diagnostics.Begin(frame);
    if (!stats.frequency) return;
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
    stats.wakeToInput = closeStart && stats.pacing.tick.frame + 1 == frame
        ? stats.DeltaUs(stats.start, stats.pacing.wake) : 0u;
    stats.inputToPresent = 0;
    stats.pacing = {};
    if (closeStart) stats.Accumulate(CaptureClose, stats.start - closeStart);
}
void RecordPacing(const YR::Timing::PacingSample& sample) noexcept {
    if (active && sample.tick.frame == report->frame) report->pacing = sample;
}
void RecordHud(long long intervalUs) {
    if (!active || report->hudTick) return;
    report->hudTick = true;
    if (intervalUs > 0) report->Accumulate(HudInterval, intervalUs);
}
long long Record(Stage stage, long long start,long long before) {
    if (!active && !Local::level) return 0;
    const auto end = Now();
    if (Local::Wants(stage)) diagnostics.Add(stage,end-start,before);
    if (!active) return end;
    report->Accumulate(stage, end - start);
    if (stage == Present) {
        // Reuse the timestamp at entry to Present. A frame can submit multiple
        // times or skip submission entirely. Keep the longest gap, never their sum.
        auto& r = *report;
        if (!r.inputToPresent) r.inputToPresent = r.DeltaUs(start, r.start);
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
long long RecordPresent(PresentCall call, long long start, bool accepted, bool warp, long long queuedAt) {
    if (!active || !start) return 0;
    const auto end = accepted ? Record(Present, start, 0) : Now();
    if (accepted) {
        Add(Presents);
        if (warp) Add(WarpPresents);
    } else {
        report->Accumulate(Present, end - start);
    }
    if (call == PresentCall::Retry) {
        report->Accumulate(PresentRetry, end - start);
        if (queuedAt && start > queuedAt) report->Accumulate(PresentOverlap, start - queuedAt);
    } else if (call != PresentCall::Sync) {
        report->Accumulate(PresentProbe, end - start);
        if (call == PresentCall::Busy) Add(PresentDeferred);
        if (call == PresentCall::Unsupported) Add(PresentFallback);
    }
    return end;
}
void RecordCall(Stage stage, unsigned kind, long long start, unsigned animIndexPlusOne, UnitSnapshot unit,long long before) {
    if (!active && !Local::level) return;
    const auto elapsed = Now() - start;
    if (Local::Wants(stage)) diagnostics.Add(stage,elapsed,before);
    if (!active) return;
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
    return {report->match, report->frame, report->live->used};
}
void RecordScene(SceneSample sample, unsigned us) {
    // The query finishes later. Never charge the receiving frame or the next match.
    if (!report || sample.batch != report->match) return;
    report->live->data[Group(sample.frame)][GpuScene].Record(us);
    if (sample.slot < report->live->used && report->live->slow[sample.slot].frame == sample.frame)
        report->live->slow[sample.slot].us[GpuScene] = us;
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
    Local::level=0;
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
    if (!active) {
        Local::level=0;
        return;
    }
    auto& r = *report;
    EndWork();
    Record(FrameSpan, r.start);
    active = false;
    if (r.hudTick) r.AppendCadence();
    SlowFrame* detail = nullptr;
    if ((r.Micros(FrameSpan) > SlowUs || r.Micros(HudInterval) > SlowUs ||
        r.Micros(PresentInterval) > SlowUs) && r.live->used < std::size(r.live->slow)) {
        detail = &r.live->slow[r.live->used++];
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
            r.live->data[r.group][s].Record(us);
            if (detail) detail->us[s] = us;
            r.ticks[s] = 0;
            bits &= bits - 1;
        }
    }
    std::fill_n(metrics, MetricCount, 0u);
    if (r.fileCount) r.WriteFiles();
    if (detail && r.live->used == std::size(r.live->slow) && r.untilFlush != 1) r.Dispatch(false);
    if (r.untilFlush && --r.untilFlush == 0) {
        r.untilFlush = 1800;
        if (diagnostics.Enabled()) diagnostics.Emit(GetTickCount64());
        if (YR::DebugLog::flushAudio) YR::DebugLog::flushAudio();
        r.live->number = ++r.match;
        r.Dispatch(true);
    }
}
void Flush() {
    if (diagnostics.Enabled()) diagnostics.Emit(GetTickCount64());
    if (!report || !report->frequency) return;
    if (active) Finish();
    if (YR::DebugLog::flushAudio) YR::DebugLog::flushAudio();
    // Explicit flush is a barrier before rotation, result publication or exit.
    report->Drain();
    report->WriteFiles();
    auto& batch = *report->live;
    report->WriteDetails(batch);
    report->WriteCadence(batch);
    batch.number = report->match + 1;
    report->WriteSummary(batch);
    if (batch.number) ++report->match;
}

void Report::WriteSummary(Batch& batch) const {
    YR::DebugLog::Section block;
    FILE* file = nullptr;
    for (unsigned g = 0; g < 3; ++g) {
        for (int i = 0; i < Count; ++i) {
            auto& d = batch.data[g][i];
            if (!d.samples) continue;
            if (!file) {
                if (unified ? !(file=block.Open("frame-cost")) : _wfopen_s(&file, path, L"a") != 0) {
                    OutputDebugStringA("YR_X64_FRAME_COST: cannot append report\n");
                    for (auto& groupData : batch.data) for (auto& item : groupData) item = {};
                    return;
                }
                fseek(file, 0, SEEK_END);
                if (unified || ftell(file) == 0) std::fputs(Header, file);
            }
            fprintf(file, "%lu,%u,%s,%s,%u,%llu,%u,%u,%u\n", GetCurrentProcessId(), batch.number, groups[g], names[i], d.samples,
                    d.total / d.samples, d.Percentile(95), d.Percentile(99), d.worst);
            d = {};
        }
    }
    if (!file) batch.number = 0;
    if (file && !unified) fclose(file);
}
}
