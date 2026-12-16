// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "frame_cost.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <bit>
#include <charconv>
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
    "audio_channel_prepare", "audio_cache_miss", "overlay_resource", "overlay_other", "overlay_shadow", "overlay_replay", "gpu_scene_sample"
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
    "audio_channels", "audio_preemptions", "audio_rejected", "overlay_resources", "overlay_others", "overlay_shadows", "redraw_reasons"
};
static_assert(std::size(names) == Count && std::size(counters) == MetricCount);
constexpr const char* groups[] = {"ordinary", "interval8", "interval120"};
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
    long long peakAi{}, peakEvent{}, peakDraw{};
    AnimLookup lookup{};

    void Accumulate(Stage stage, long long elapsed) {
        ticks[stage] += elapsed;
        measured[stage / 64] |= 1ull << (stage % 64);
    }
    unsigned frame{};
    SlowFrame slow[128]{};
    unsigned used{};
    wchar_t details[MAX_PATH + 16]{};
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
        }
        if (!details[0]) {
            swprintf_s(details, L"%ls.slow.csv", path);
            // Explicit paths can span upgrades. Do not append a wider row under
            // a previous build's header. Local captures already have unique names.
            FILE* old = nullptr;
            if (_wfopen_s(&old, details, L"r") == 0) {
                char header[4096];
                if (std::fgets(header, sizeof header, old) && !std::strstr(header, ",redraw_reasons,peak_ai_anim_name,peak_draw_anim_name"))
                    swprintf_s(details, L"%ls.slow-v5.csv", path);
                std::fclose(old);
            }
        }
        frequency = f.QuadPart;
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
void Begin(unsigned frame, AnimLookup lookup) {
    static Report stats;
    if (!stats.frequency) return;
    // Keep the sample open through the message pump and frame pacing. Close it
    // before taking the next timestamp, so checkpoint I/O isn't a render spike.
    if (active) Finish();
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
    stats.cpuStart = ThreadTime();
    stats.start = Now();
}
long long Record(Stage stage, long long start) {
    if (!active) return 0;
    const auto end = Now();
    report->Accumulate(stage, end - start);
    if (stage == ReplaySelected && replayParent != Count)
        report->Accumulate(replayParent, end - start);
    return end;
}
void RecordCall(Stage stage, unsigned kind, long long start, unsigned animIndexPlusOne) {
    if (!active) return;
    const auto elapsed = Now() - start;
    auto& r = *report;
    r.Accumulate(stage, elapsed);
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
        if (!event) metrics[PeakAiAnimIndexPlusOne] = animIndexPlusOne;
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
void EndWork() {
    if (!active || (report->measured[0] & (1ull << Work))) return;
    auto& r = *report;
    r.Accumulate(Work, Now() - r.start);
    const auto end = ThreadTime();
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
    const auto micros = [&](Stage s) { return static_cast<unsigned>(r.ticks[s] * 1000000 / r.frequency); };
    SlowFrame* detail = nullptr;
    if (micros(FrameSpan) > SlowUs && r.used < std::size(r.slow)) {
        detail = &r.slow[r.used++];
        *detail = {};
        detail->batch = r.match + 1;
        detail->frame = r.frame;
        std::copy_n(metrics, MetricCount, detail->counts);
        detail->counts[PeakAiUs] = static_cast<unsigned>(r.peakAi * 1000000 / r.frequency);
        detail->counts[PeakEventUs] = static_cast<unsigned>(r.peakEvent * 1000000 / r.frequency);
        detail->counts[PeakDrawAnimUs] = static_cast<unsigned>(r.peakDraw * 1000000 / r.frequency);
        // Resolve only on slow frames, while the scenario still owns the types.
        const auto name = [&](unsigned id, auto& dest) {
            const char* value = id && r.lookup ? r.lookup(id - 1) : nullptr;
            strncpy_s(dest, value ? value : "-", _TRUNCATE);
        };
        name(metrics[PeakAiAnimIndexPlusOne], detail->aiName);
        name(metrics[PeakDrawAnimIndexPlusOne], detail->drawName);
    }
    // Each visited stage contributes one sample, even for many draws per frame.
    r.peakAi = r.peakEvent = r.peakDraw = 0;
    for (unsigned word = 0; word < std::size(r.measured); ++word) {
        auto& bits = r.measured[word];
        while (bits) {
            const auto s = static_cast<Stage>(word * 64 + std::countr_zero(bits));
            const unsigned us = micros(s);
            r.data[r.group][s].Record(us);
            if (detail) detail->us[s] = us;
            r.ticks[s] = 0;
            bits &= bits - 1;
        }
    }
    std::fill_n(metrics, MetricCount, 0u);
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
