// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <memory>

namespace YR::Display {

inline thread_local bool suppressGpuPathTrace{};

struct GpuReplayAccess {
    const char* caller;
    int x = 0, y = 0, width = 0, height = 0;
};

inline FILE* Gpu_Path_Output() noexcept
{
    static const auto stream = [] {
        wchar_t path[1024]{};
        const auto size = GetEnvironmentVariableW(L"YR_X64_GPU_PATH_TRACE", path, 1024);
        FILE* file = nullptr;
        if (size && size < 1024 && !_wfopen_s(&file, path, L"wt"))
            std::fputs("operation,reason,commands,pixels,hresult,caller,x,y,width,height,caller_rvas\n", file);
        return std::unique_ptr<FILE, decltype(&std::fclose)>{file, &std::fclose};
    }();
    return stream.get();
}

// Optional throughput mode keeps caller/rectangle fields but omits stack walks
// and lets the CRT flush at buffer boundaries or normal shutdown. Default
// diagnostics must survive an abrupt exit as far as possible.
inline bool Fast_Gpu_Trace() noexcept
{
    static const bool enabled = [] {
        wchar_t value[2]{};
        return GetEnvironmentVariableW(L"YR_X64_GPU_TRACE_FAST", value, 2) == 1 && value[0] == L'1';
    }();
    return enabled;
}

// Opt-in event log. A single fprintf keeps game and paint thread events intact.
// Count commands at the operation itself, including work between presentations.
inline void Trace_Gpu_Path(const char* operation, const char* reason, std::size_t commands = 0,
    std::size_t pixels = 0, long result = 0, const GpuReplayAccess* access = nullptr) noexcept
{
    if (suppressGpuPathTrace) return;
    if (auto* stream = Gpu_Path_Output()) {
        const bool fast = Fast_Gpu_Trace();
        if (access && fast) {
            std::fprintf(stream, "%s,%s,%zu,%zu,%08lx,%s,%d,%d,%d,%d,\n", operation, reason,
                commands, pixels, static_cast<unsigned long>(result), access->caller,
                access->x, access->y, access->width, access->height);
        } else if (access) {
            // Only a traced access with caller details unwinds the stack. Limit the
            // diagnostic to 12 frames so a PDB can locate an indirect Lock.
            void* frames[12]{};
            const auto count = CaptureStackBackTrace(1, 12, frames, nullptr);
            const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            char offsets[12 * 9 + 1]{};
            unsigned used = 0;
            for (unsigned i = 0; i < count; ++i) {
                const auto rva = reinterpret_cast<std::uintptr_t>(frames[i]) - base;
                if (rva > UINT32_MAX) continue;
                used += std::snprintf(offsets + used, sizeof(offsets) - used, "%08x ", unsigned(rva));
            }
            std::fprintf(stream, "%s,%s,%zu,%zu,%08lx,%s,%d,%d,%d,%d,%s\n", operation, reason,
                commands, pixels, static_cast<unsigned long>(result), access->caller,
                access->x, access->y, access->width, access->height, offsets);
        } else {
            std::fprintf(stream, "%s,%s,%zu,%zu,%08lx,,,,,,\n", operation, reason, commands, pixels,
                static_cast<unsigned long>(result));
        }
        if (!fast) std::fflush(stream);
    }
}

} // namespace YR::Display
