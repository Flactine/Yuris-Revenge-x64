// SPDX-License-Identifier: GPL-3.0-or-later
// Included only by the uninstrumented, game-linked CPU fixture. Iteration
// counts below bound test inputs and sampling, never the live renderer.
namespace {
using namespace YR::Display;
using CostClock = std::chrono::steady_clock;
double ElapsedUs(CostClock::time_point start)
{
    return std::chrono::duration<double, std::micro>(CostClock::now() - start).count();
}

bool PublishedCost()
{
    DSurface dest(128, 8);
    // Route both cases through the ordinary visible-surface access path.
    // The fixture starts without a mouse mutex or another visible surface.
    if (VisibleSurface || DAT_00B78168) return false;
    VisibleSurface = &dest;
    published.surface = &dest;
    published.width = 128;
    published.height = 8;
    published.rows.emplace_back();
    published.hudStart = 15215;
    published.commands.assign(published.hudStart, {1, 0, 1, 1, 0, 0, 0, 0, 7, SceneRasterMode::Solid, 0});
    published.commands.push_back({90, 0, 1, 1, 0, 0, 0, 0, 9, SceneRasterMode::Solid, 0});
    const Rect miss(85, 0, 1, 1);
    for (int width : {128, 64}) {
        published.worldCopy = {0, 0, width, 8};
        const auto start = CostClock::now();
        for (int i = 0; i < 512; ++i)
            if (!Materialize(&dest, &miss, "cost.read") || published.commands.empty()) return false;
        std::printf("C2 world=%d miss_us=%.3f\n", width, ElapsedUs(start) / 512);
    }
    const Rect hit(90, 0, 1, 1);
    if (!Materialize(&dest, &hit, "cost.hud") || !published.commands.empty()) return false;
    published.surface = nullptr;
    VisibleSurface = nullptr;
    return dest.Get_Pixel({1, 0}) == 7 && dest.Get_Pixel({90, 0}) == 9;
}

bool TerrainCost()
{
    const Rect view(0, 0, 64, 32);
    DSurface tile(64, 32), composite(64, 32);
    ZBuffer depth(view);
    ABuffer alpha(view);
    TileSurface = &tile;
    CompositeSurface = &composite;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    batch.frameActive = true;
    batch.rows.emplace_back();
    for (int i = 0; i < 15215; ++i)
        batch.Queue({{i % 64, 0, 1, 1, 0, 0, 0, 0, 0, SceneRasterMode::Terrain}, {&tile}});
    {
        SpriteCopyScope copy(&composite, view, &tile, view);
        copy.Commit();
    }
    // Same commands, no CPU blit or GPU work. Invalidate just the mapping
    // proof in the last case, keeping destination hints and pixels identical.
    enum class Case { Stale, Clean, Revalidate };
    for (auto kind : {Case::Stale, Case::Clean, Case::Revalidate}) {
        const bool stale = kind == Case::Stale;
        const bool revalidate = kind == Case::Revalidate;
        double detach = 0, prepare = 0, attach = 0;
        for (int i = 0; i < 128; ++i) {
            auto start = CostClock::now();
            if (Begin_Terrain_Frame(view, false)) return false;
            detach += ElapsedUs(start);
            if (batch.MayTouch(&composite) || batch.terrain.detachedTiles != 15215 ||
                batch.Mirror(batch.pending.back()).surface) return false;
            if (stale) batch.targets.Add(&composite);
            if (revalidate) batch.terrain.Changed_From(0);
            start = CostClock::now();
            SpriteCopyScope copy(&composite, view, &tile, view);
            prepare += ElapsedUs(start);
            start = CostClock::now();
            copy.Commit();
            attach += ElapsedUs(start);
            if (!batch.MayTouch(&composite) || batch.pending.size() != 15215 || batch.terrain.forwarded != 15215 ||
                batch.Mirror(batch.pending.back()).surface != &composite) return false;
        }
        std::printf("C3 stale=%d detach/prepare/attach_us=%.3f/%.3f/%.3f revalidate=%d\n",
            int(stale), detach / 128, prepare / 128, attach / 128, int(revalidate));
    }
    batch.frameActive = false;
    Clear_Batch();
    TileSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return true;
}

// Original lookup and snapshot insertion, compiled with the same flags.
unsigned LinearTable(const unsigned short* values, int size)
{
    const auto key = reinterpret_cast<std::uintptr_t>(values);
    for (const auto& entry : batch.lookups)
        if (entry.key == key && entry.size == size &&
            !std::memcmp(entry.values.data(), values, size * sizeof(*values))) return entry.offset;
    const auto offset = static_cast<unsigned>(batch.tables.size());
    batch.lookups.push_back({key, offset, size, {values, values + size}});
    batch.tables.insert(batch.tables.end(), values, values + size);
    return offset;
}

bool TableCost()
{
    batch.lookups.reserve(512);
    batch.tables.reserve(512 * 256);
    // Same lookup workload with packed tables and with a 64 KiB stride.
    // The latter repeats the low address bits used by the candidate hint.
    struct Layout { unsigned n, stride; };
    for (auto [n, stride] : {Layout{2, 1}, Layout{64, 1}, Layout{512, 1}, Layout{64, 128}}) {
        std::vector<std::array<unsigned short, 256>> data(n * stride);
        for (bool linear : {true, false}) {
            Clear_Batch();
            const auto lookup = linear ? LinearTable :
                +[](const unsigned short* values, int size) { return Store_Table(values, size); };
            const auto start = CostClock::now();
            // Includes first insertion of each table and all hint updates.
            for (unsigned i = 0; i < 65536; ++i) {
                const unsigned index = i % n;
                if (lookup(data[index * stride].data(), 256) != index * 256) return false;
            }
            if (batch.lookups.size() != n) return false;
            std::printf("C4 n=%u stride_bytes=%zu linear=%d ns=%.2f snapshots=%zu\n",
                n, stride * sizeof(data[0]), int(linear), ElapsedUs(start) * 1000 / 65536, batch.lookups.size());
        }
        data[0][255] = 7;
        if (Store_Table(data[0].data(), 256) != n * 256) return false;
        data[0][255] = 0;
        if (Store_Table(data[0].data(), 256) != 0) return false;
        batch.lookups.resize(1);
        batch.tables.resize(256);
        if (Store_Table(data[(n - 1) * stride].data(), 256) != 256) return false;
    }
    Clear_Batch();
    return true;
}

bool BorrowCost()
{
    PixelBorrows registry;
    // Synthetic identities only, never dereferenced. Exercise every bucket
    // twice and force saturation with a third simultaneous owner.
    const Surface* owners[512][3]{};
    unsigned filled[512]{};
    for (std::uintptr_t key = 16; key < 16 * 8192; key += 16) {
        const auto id = &registry.Slot(key) - registry.slots;
        if (filled[id] < 3) owners[id][filled[id]++] = reinterpret_cast<const Surface*>(key);
    }
    for (const auto& group : owners) {
        if (!group[2]) return false;
        registry.Expose(group[0]);
        registry.Expose(group[1]);
        registry.Forget(group[0]);
        if (registry.Exposed(group[0]) || !registry.Exposed(group[1])) return false;
        registry.Expose(group[1]);
        registry.Forget(group[1]);
        if (registry.Exposed(group[1])) return false;
        registry.Expose(group[0]);
        if (!registry.Exposed(group[0])) return false;
        registry.Forget(group[0]);
        if (registry.Exposed(group[0])) return false;
        for (auto p : group) registry.Expose(p);
        for (auto p : group) if (!registry.Exposed(p)) return false;
        for (auto p : group) registry.Forget(p);
        if (!registry.Exposed(group[2])) return false;
    }
    std::printf("C5 bytes=%zu recovered_pairs=512 saturated_triples=512\n", sizeof(registry));
    return true;
}

bool MutexCost()
{
    const auto old = DAT_00B78168;
    auto mutex = CreateMutexW(nullptr, TRUE, nullptr);
    if (!mutex) return false;
    DAT_00B78168 = mutex;
    bool refused = false, timeout = false;
    double poll = 0, wait = 0;
    const auto held = CostClock::now();
    std::thread window([&] {
        auto start = CostClock::now();
        refused = !WindowPresentation::FrameMutex(mutex);
        poll = ElapsedUs(start);
        start = CostClock::now();
        void* lock{};
        timeout = !Acquire_Mouse_Mutex(lock, 100);
        wait = ElapsedUs(start);
        if (lock) ReleaseMutex(lock);
    });
    window.join();
    ReleaseMutex(mutex);
    const auto hold = ElapsedUs(held);
    bool retry = false;
    std::thread redraw([&] { retry = bool(WindowPresentation::FrameMutex(mutex)); });
    redraw.join();
    DAT_00B78168 = old;
    CloseHandle(mutex);
    std::printf("C6 synthetic poll/wait/hold_us=%.2f/%.2f/%.2f refused=%d retry=%d\n",
        poll, wait, hold, int(refused), int(retry));
    return refused && timeout && retry;
}

bool OtherCosts()
{
    RleHeaders headers;
    headers.Add(0);
    headers.Add(4);
    headers.Add(4);
    if (headers.count != 2 || headers.extra.capacity() || headers.bits.capacity()) return false;
    headers.Add(128);
    headers.Add(128);
    if (headers.count != 3 || headers.extra.front() != 128) return false;
    std::puts("C7 inline=2 heap_buffers=0 fork_dedup=ok");
    return PublishedCost() && TerrainCost() && TableCost() && BorrowCost() && MutexCost();
}

bool TraceCost(const char* mode, const char* file)
{
    const bool enabled = std::strcmp(mode, "off") != 0;
    SetEnvironmentVariableA("YR_X64_GPU_PATH_TRACE", enabled ? file : nullptr);
    SetEnvironmentVariableA("YR_X64_GPU_TRACE_FAST", std::strcmp(mode, "fast") ? "0" : "1");
    if (bool(Gpu_Path_Output()) != enabled) return false;
    const GpuReplayAccess access{"cost.lock", 1, 2, 3, 4};
    const auto start = CostClock::now();
    for (int i = 0; i < 4096; ++i) Trace_Gpu_Path("cost", "region", i, 1, 0, &access);
    if (enabled && std::fflush(Gpu_Path_Output())) return false;
    std::printf("C8 %s us/event=%.4f\n", mode, ElapsedUs(start) / 4096);
    // Exercise both production access origins outside the timing loop. The
    // second draw hits the point and needs the first one at another pixel.
    DSurface target(12, 6);
    Append_Solid(target, {1, 2, 2, 1}, 1);
    Append_Solid(target, {2, 2, 3, 1}, 7);
    if (target.Get_Pixel({4, 2}) != 7 || !batch.pending.empty()) return false;
    Append_Solid(target, {0, 1, 1, 1}, 3);
    if (!Flush_Before_Surface_Access(&target) || !batch.pending.empty()) return false;
    Clear_Batch();
    return true;
}
}
