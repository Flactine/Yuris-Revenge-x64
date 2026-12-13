// SPDX-License-Identifier: GPL-3.0-or-later
#include "performance_hud.h"
#include <algorithm>
#include <chrono>
#include <atomic>
#include <cwchar>
#include <functional>
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3dkmthk.h>
#include <wrl/client.h>
#include "display/game_display.h"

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
    rows = Rows(mode);
    if (!rows) return;
    const auto rate = [&](int i, const wchar_t* name, double value) {
        lines[i].Set(name, value, RateLevel(value, target));
    };
    rate(0, L"FPS", frames.fps);
    rate(1, L"AVG FPS", frames.Average());
    if (rows >= 3) rate(2, L"1% Low", frames.Low());
}

void Panel::UpdateLoad(const Load& load)
{
    lines[3].Set(L"CPU", load.cpu, LoadLevel(load.cpu), true);
    lines[4].Set(L"RAM", load.memory, LoadLevel(load.memory), true);
    lines[5].Set(L"GPU", load.gpu, LoadLevel(load.gpu), true);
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
        if (!query || (!id.HighPart && !id.LowPart)) {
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
        stat.Type = D3DKMT_QUERYSTATISTICS_NODE;
        // WDDM engine running times are in 100 ns ticks. SystemInformation
        // counts system-thread work, not elapsed time, and can stay at zero.
        using namespace std::chrono;
        const auto now = duration_cast<duration<std::uint64_t, std::ratio<1, 10000000>>>(
            steady_clock::now().time_since_epoch()).count();
        double busiest = -1;
        for (unsigned i = 0; i < nodeCount; ++i) {
            stat.QueryNode.NodeId = i;
            if (query(&stat) < 0) {
                nodes[i] = {};
                continue;
            }
            const auto& node = stat.QueryResult.NodeInformation;
            busiest = std::max(busiest, nodes[i].Update(node.GlobalInformation.RunningTime.QuadPart,
                                                        now));
        }
        return busiest;
    }

    Load Sample(LUID id)
    {
        Load result;
        FILETIME idle{}, kernel{}, user{};
        if (GetSystemTimes(&idle, &kernel, &user)) {
            auto ticks = [](FILETIME t) { return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
            auto total = ticks(kernel) + ticks(user);
            result.cpu = cpu.Update(total - ticks(idle), total);
        } else cpu = {};
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof memory;
        if (GlobalMemoryStatusEx(&memory) && memory.ullTotalPhys)
            result.memory = 100.0 * (memory.ullTotalPhys - memory.ullAvailPhys) / memory.ullTotalPhys;
        result.gpu = Gpu(id);
        return result;
    }
};
LUID ActiveAdapter()
{
    using Microsoft::WRL::ComPtr;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> card;
    DXGI_ADAPTER_DESC desc{};
    if (Display::Get_Game_D3D11_Device(device, context) &&
        SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi))) && SUCCEEDED(dxgi->GetAdapter(&card)) &&
        SUCCEEDED(card->GetDesc(&desc))) return desc.AdapterLuid;
    return {};
}

// Only the game thread touches the presenter. The worker owns its counters
// until it publishes the result. Never wait for a driver inside a game frame.
struct Sampler {
    Hardware hardware;
    Load result;
    LUID id{};
    bool reset = true, pending = false;
    std::atomic<bool> ready{false};
    PTP_WORK work = nullptr;

    static void CALLBACK Run(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK)
    {
        auto& self = *static_cast<Sampler*>(context);
        self.result = self.hardware.Sample(self.id);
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
        output.UpdateLoad(result);
        return true;
    }
    void Submit()
    {
        if (pending) return;
        if (!work) work = CreateThreadpoolWork(Run, this, nullptr);
        if (!work) return;
        if (reset) hardware = {};
        reset = false;
        id = ActiveAdapter();
        pending = true;
        ready.store(false, std::memory_order_relaxed);
        SubmitThreadpoolWork(work);
    }
};
Mode mode = Mode::Hidden;
Frames frames;
Sampler sampler;
std::int64_t nextSample = 0;
Panel panel;
bool changed = false;
}

Mode Current() { return mode; }
const Panel& Read() { return panel; }

void Pause()
{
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

void Tick(double target)
{
    using namespace std::chrono;
    const bool refresh = frames.Sample(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
    if (mode == Mode::Hidden) return;
    if (mode == Mode::Hardware) {
        if (changed) {
            nextSample = frames.elapsed;
            panel.UpdateLoad({});
        }
        sampler.Poll(panel);
        if (!sampler.pending && frames.elapsed >= nextSample) {
            sampler.Submit();
            nextSample = frames.elapsed + 1000000;
        }
    }
    if (refresh || changed || frames.count == 100) panel.Format(mode, target, frames);
    changed = false;
}
} // namespace YR::PerfHud
