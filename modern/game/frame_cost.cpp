// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "frame_cost.h"
#include <windows.h>
#include <cstdio>

namespace FrameCost {
namespace {
constexpr char Header[] = "pid,match,group,stage,n,mean_us,p95_bucket_us,p99_bucket_us,max_us\n";
struct Report {
    Distribution data[3][Count]{};
    unsigned group{};
    unsigned match{};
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
        }
        frequency = f.QuadPart;
    }
    ~Report() { Flush(); }
};
Report* report;
}
long long Now() {
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    return ticks.QuadPart;
}
void Begin(unsigned frame) {
    static Report stats;
    report = &stats;
    if (!stats.frequency) return;
    active = true;
    stats.group = Group(frame);
    stats.start = Now();
}
void Record(Stage stage, long long start) {
    const auto us = (Now() - start) * 1000000 / report->frequency;
    report->data[report->group][stage].Record(static_cast<unsigned>(us));
}
void Finish() {
    if (!active) return;
    Record(Work, report->start);
    active = false;
    // Bound data loss on a forced exit without doing file I/O on every frame.
    if (report->untilFlush && --report->untilFlush == 0) {
        report->untilFlush = 1800;
        Flush();
    }
}
void Flush() {
    if (!report || !report->frequency) return;
    active = false;
    FILE* file = nullptr;
    constexpr const char* names[] = {"work", "render", "logic", "shroud", "teams", "light_queue", "objects", "houses"};
    constexpr const char* groups[] = {"ordinary", "interval8", "interval120"};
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
