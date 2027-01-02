// SPDX-License-Identifier: GPL-3.0-or-later
#include "performance_hud.h"
#include <algorithm>
#include <chrono>
#include <atomic>
#include <cwchar>
#include <functional>
#define NOMINMAX
#include <windows.h>
#include "debug_log.h"
#include <psapi.h>
#include <d3d11.h>
#include <d3dkmthk.h>
#include <wrl/client.h>
#include "display/game_display.h"
#include "display/render_budget.h"
#include "display/lighting_controls.h"

const char* Get_CPU_Type_Name();

namespace YR::PerfHud {
bool Frames::Sample(std::int64_t now)
{
    const auto delta = now - last;
    const bool valid = last >= 0 && delta > 0;
    last = now;
    if (!valid) return false;
    history[count % Capacity] = delta;
    ++count;
    ++recent;
    elapsed += delta;
    interval += delta;
    if (interval < 1000000) return false;
    fps = recent * 1000000.0 / interval;
    recent = 0;
    interval = 0;
    return true;
}

double Frames::Low() const
{
    if (count < 100) return -1;
    const auto n = unsigned(std::min<std::uint64_t>(count, Capacity));
    const auto tail = n / 100;
    // Once per refresh, select the slowest frame times without sorting the ring.
    std::int64_t work[Capacity];
    std::copy_n(history, n, work);
    std::nth_element(work, work + tail, work + n, std::greater<>{});
    std::int64_t sum = 0;
    for (unsigned i = 0; i < tail; ++i) sum += work[i];
    return tail * 1000000.0 / sum;
}

double Counter::Update(std::uint64_t work, std::uint64_t time)
{
    const double value = ready && work >= busy && time > total ?
        std::min(100.0, 100.0 * (work - busy) / (time - total)) : -1;
    busy = work;
    total = time;
    ready = true;
    return value;
}

void Line::Set(const wchar_t* name, double value, Level severity, bool percent)
{
    level = severity;
    if (value < 0) swprintf_s(text, L"%ls  --", name);
    else swprintf_s(text, percent ? L"%ls  %.1f%%" : L"%ls  %.1f", name, value);
}

void Panel::Format(Mode mode, double target, const Frames& frames)
{
    measured = 0;
    rows = Rows(mode);
    if (!rows) return;
    const auto rate = [&](int i, const wchar_t* name, double value) {
        lines[i].Set(name, value, RateLevel(value, target));
    };
    rate(0, L"FPS", frames.fps);
    rate(1, L"AVG FPS", frames.Average());
    if (rows >= 3) rate(2, L"1% Low", frames.Low());
}

void Panel::UpdateLoad(const Load& load, const wchar_t* adapter, bool useGPU)
{
    measured = 0;
    lines[3].Set(L"CPU", load.cpu, LoadLevel(load.cpu), true);
    lines[4].Set(L"RAM", load.memory, LoadLevel(load.memory), true);
    // CPUID brand is at most 48 ASCII characters. DXGI allows 128 wide characters.
    auto append = [](Line& line, const wchar_t* model) {
        if (!model || !*model) return;
        wcscat_s(line.text, L"   ");
        wcsncat_s(line.text, model, _TRUNCATE);
    };
    wchar_t processor[49]{};
    swprintf_s(processor, L"%.48hs", Get_CPU_Type_Name());
    append(lines[3], processor);
    if (load.workingSet) {
        wchar_t size[32]{};
        swprintf_s(size, L"%.1f MiB", load.workingSet / 1048576.0);
        append(lines[4], size);
    }
    if (useGPU) {
        lines[5].Set(L"GPU", load.gpu, LoadLevel(load.gpu), true);
        append(lines[5], adapter);
    } else {
        lines[5].level = Level::Unknown;
        wcscpy_s(lines[5].text, L"CPU \u7ed8\u5236");
    }
}

namespace {
struct Hardware {
    Counter cpu;
    LUID adapter{};
    Counter nodes[64]{};
    unsigned nodeCount = 0;

    double Gpu(LUID id)
    {
        static auto query = reinterpret_cast<decltype(&D3DKMTQueryStatistics)>(
            GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "D3DKMTQueryStatistics"));
        if (!query) {
            nodeCount = 0;
            return -1;
        }
        D3DKMT_QUERYSTATISTICS stat{};
        stat.AdapterLuid = id;
        if (!nodeCount || adapter.HighPart != id.HighPart || adapter.LowPart != id.LowPart) {
            nodeCount = 0;
            stat.Type = D3DKMT_QUERYSTATISTICS_ADAPTER;
            if (query(&stat) < 0) return -1;
            const auto n = stat.QueryResult.AdapterInformation.NodeCount;
            if (!n || n > std::size(nodes)) return -1;
            adapter = id;
            nodeCount = n;
            std::fill_n(nodes, n, Counter{});
        }
        // Read only the active adapter's engines. Concurrent engines overlap in time.
        stat.Type = D3DKMT_QUERYSTATISTICS_PROCESS_NODE;
        stat.hProcess = GetCurrentProcess();
        // WDDM engine running times are in 100 ns ticks. SystemInformation
        // counts system-thread work, not elapsed time, and can stay at zero.
        using namespace std::chrono;
        const auto now = duration_cast<duration<std::uint64_t, std::ratio<1, 10000000>>>(
            steady_clock::now().time_since_epoch()).count();
        double busiest = -1;
        for (unsigned i = 0; i < nodeCount; ++i) {
            stat.QueryProcessNode.NodeId = i;
            if (query(&stat) < 0) {
                nodes[i] = {};
                continue;
            }
            const auto& node = stat.QueryResult.ProcessNodeInformation;
            busiest = std::max(busiest, nodes[i].Update(node.RunningTime.QuadPart, now));
        }
        return busiest;
    }

    Load Sample(LUID id)
    {
        Load result;
        const auto process = GetCurrentProcess();
        FILETIME created{}, exited{}, kernel{}, user{};
        const auto cores = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
        if (cores && GetProcessTimes(process, &created, &exited, &kernel, &user)) {
            auto ticks = [](FILETIME t) { return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
            using namespace std::chrono;
            const auto now = duration_cast<duration<std::uint64_t, std::ratio<1, 10000000>>>(
                steady_clock::now().time_since_epoch()).count();
            result.cpu = cpu.Update(ticks(kernel) + ticks(user), now * cores);
        } else cpu = {};
        PROCESS_MEMORY_COUNTERS usage{};
        if (GetProcessMemoryInfo(process, &usage, sizeof usage)) {
            result.workingSet = usage.WorkingSetSize;
            MEMORYSTATUSEX memory{};
            memory.dwLength = sizeof memory;
            if (GlobalMemoryStatusEx(&memory) && memory.ullTotalPhys)
                result.memory = 100.0 * result.workingSet / memory.ullTotalPhys;
        }
        if (id.HighPart || id.LowPart) result.gpu = Gpu(id);
        else nodeCount = 0;
        return result;
    }
};
DXGI_ADAPTER_DESC ActiveAdapter()
{
    using Microsoft::WRL::ComPtr;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> card;
    DXGI_ADAPTER_DESC desc{};
    if (Display::Get_Game_D3D11_Device(device, context) &&
        SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi))) && SUCCEEDED(dxgi->GetAdapter(&card)) &&
        SUCCEEDED(card->GetDesc(&desc))) return desc;
    return {};
}

// Only the game thread touches the presenter. The worker owns its counters
// until it publishes the result. Never wait for a driver inside a game frame.
struct Sampler {
    Hardware hardware;
    Load result;
    DXGI_ADAPTER_DESC adapter{};
    bool reset = true, pending = false, useGPU = true;
    std::atomic<bool> ready{false};
    PTP_WORK work = nullptr;

    static void CALLBACK Run(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK)
    {
        auto& self = *static_cast<Sampler*>(context);
        self.result = self.hardware.Sample(self.adapter.AdapterLuid);
        self.ready.store(true, std::memory_order_release);
    }
    ~Sampler()
    {
        if (work) {
            WaitForThreadpoolWorkCallbacks(work, TRUE);
            CloseThreadpoolWork(work);
        }
    }
    bool Poll(Panel& output)
    {
        if (!pending || !ready.load(std::memory_order_acquire)) return false;
        pending = false;
        if (reset) return false;
        output.UpdateLoad(result, adapter.Description, useGPU);
        return true;
    }
    void Submit()
    {
        if (pending) return;
        if (!work) work = CreateThreadpoolWork(Run, this, nullptr);
        if (!work) return;
        if (reset) hardware = {};
        reset = false;
        adapter = useGPU ? ActiveAdapter() : DXGI_ADAPTER_DESC{};
        pending = true;
        ready.store(false, std::memory_order_relaxed);
        SubmitThreadpoolWork(work);
    }
};
Mode mode = Mode::Hidden;
Frames frames;
std::int64_t lastInput = -1;
Sampler sampler;
std::int64_t nextSample = 0;
Panel panel;
bool changed = false;
}

Mode Current() { return mode; }
const Panel& Read() { return panel; }

void Pause()
{
    lastInput = -1;
    presentation.Take();
    frames.last = -1;
    sampler.reset = true;
    changed = true;
}

void Reset()
{
    frames = {};
    panel = {};
    Pause();
}

void Cycle()
{
    mode = Next(mode);
    changed = true;
    if (mode == Mode::Hidden) panel.rows = 0;
    if (mode == Mode::Hardware) sampler.reset = true;
}

std::int64_t Tick(double target)
{
    using namespace std::chrono;
    const auto now = duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
    const auto interval = lastInput >= 0 && now > lastInput ? now - lastInput : 0;
    lastInput = now;
#if defined(YR_X64_DX11)
    // A missed submission leaves the previous baseline intact. The next
    // successful present includes that gap, even if logic kept advancing.
    const auto stamp = presentation.Take();
    constexpr const char* clockName = "present";
#else
    const auto stamp = now;
    constexpr const char* clockName = "input";
#endif
    const bool refresh = stamp >= 0 && frames.Sample(stamp);
    if (mode == Mode::Hardware || DebugLog::enabled) {
        // Auto may draw on the CPU while a DX11 device still presents the window.
        // Discard an in-flight reading from the previous path before relabeling.
        const bool useGPU = Display::renderBudget.actualGPU;
        if (changed || sampler.useGPU != useGPU) {
            if (sampler.useGPU != useGPU) {
                sampler.useGPU = useGPU;
                sampler.reset = true;
            }
            nextSample = frames.elapsed;
            panel.UpdateLoad({}, L"", useGPU);
        }
        if (sampler.Poll(panel) && DebugLog::enabled) {
            char gpu[512]{};
            WideCharToMultiByte(CP_UTF8,0,sampler.adapter.Description,-1,gpu,sizeof gpu,nullptr,nullptr);
            const auto& load = sampler.result;
            DebugLog::Write("process: fps=%.2f avg_fps=%.2f low_1pct=%.2f target=%.2f cpu_pct=%.2f "
                "working_set_mib=%.2f gpu_pct=%.2f fps_clock=%s renderer=%s cpu=\"%s\" gpu=\"%s\" "
                "bloom=%d water=%d reflections=%.2f local_lights=%d daylight=%d shadows=%d time_min=%d "
                "relief=%.2f terrain_ao=%.2f clouds=%.2f cloud_speed=%.2f voxel_gloss=%.2f smaa=%d",
                frames.fps, frames.Average(), frames.Low(), target, load.cpu,
                load.workingSet / 1048576.0, load.gpu, clockName, useGPU ? "GPU" : "CPU", Get_CPU_Type_Name(), gpu,
                int(Display::bloomSettings.enabled.load()), int(Display::waterSettings.enabled.load()),
                Display::waterSettings.reflection.load(), int(Display::lightingPanel.local),
                int(Display::sunLight.enabled), int(Display::sunLight.shadows), Display::sunLight.minutes,
                Display::surfaceSettings.relief, Display::surfaceSettings.ao, Display::surfaceSettings.Clouds(),
                Display::surfaceSettings.cloudSpeed,
                Display::surfaceSettings.metal, int(Display::surfaceSettings.smaa));
        }
        if (!sampler.pending && frames.elapsed >= nextSample) {
            sampler.Submit();
            nextSample = frames.elapsed + 1000000;
        }
    }
    if (mode != Mode::Hidden && (refresh || changed || frames.count == 100)) panel.Format(mode, target, frames);
    changed = false;
    return interval;
}
} // namespace YR::PerfHud
