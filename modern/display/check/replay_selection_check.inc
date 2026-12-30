// SPDX-License-Identifier: GPL-3.0-or-later
// Original backwards dependency closure, retained only as an independent oracle.
std::size_t Reference_Predecessors(std::size_t selected)
{
    const auto count = batch.pending.size();
    for (auto i = count; selected < count && i-- > 0;) {
        const auto& draw = batch.pending[i];
        if (!draw.selection.selected) continue;
        const auto area = Coverage_On(draw, draw.target.surface);
        const auto copy = Coverage_On(draw, draw.mirror.surface);
        for (std::size_t j = 0; j < i; ++j) {
            auto& earlier = batch.pending[j];
            if (earlier.selection.selected) continue;
            if ((draw.target.depth && earlier.target.depth && Overlaps(area, Coverage_On(earlier, earlier.target.surface))) ||
                Overlaps(area, Coverage_On(earlier, draw.target.surface)) ||
                (draw.mirror.surface && Overlaps(copy, Coverage_On(earlier, draw.mirror.surface)))) {
                earlier.selection.selected = true;
                if (++selected == count) break;
            }
        }
    }
    return selected;
}

// Replay identical solid RGB565 draws, then compare both the partially
// materialized target and the result after flushing all surviving commands.
bool Check_Partial_Paint(Surface& first, Surface& second, bool benchmark)
{
    constexpr int width = 1920, height = 1080;
    const auto equal = [&] {
        const auto* a = static_cast<const unsigned char*>(first.Lock({0, 0}));
        const auto* b = static_cast<const unsigned char*>(second.Lock({0, 0}));
        bool same = a && b;
        for (int y = 0; same && y < height; ++y)
            same = !std::memcmp(a + y * first.Stride(), b + y * second.Stride(), width * 2);
        if (a) first.Unlock();
        if (b) second.Unlock();
        return same;
    };
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    for (int spacing : {32, 30}) {
        std::vector<PendingDraw> input(1920);
        for (int i = 0; i < 1920; ++i) {
            auto& draw = input[i];
            draw.command = {(i % 60) * spacing, (i / 60) * 32, 32, 32};
            draw.command.mode = SceneRasterMode::Solid;
            draw.command.tint = 1 + 31 * i;
            draw.command.shadeOffset = (i & 1) ? 128 : 0;
            draw.selection.selected = i == 959;
        }
        const auto run = [&](Surface& target, bool reference) {
            batch.pending = input;
            for (auto& draw : batch.pending) draw.target.surface = &target;
            LARGE_INTEGER start, end;
            QueryPerformanceCounter(&start);
            if (reference) {
                Reference_Predecessors(1);
                for (const auto& draw : batch.pending) if (draw.selection.selected) Replay(draw);
                std::erase_if(batch.pending, [](const auto& draw) { return draw.selection.selected; });
            } else Replay_Selected({1, 959, 959}, "fixture");
            QueryPerformanceCounter(&end);
            return (end.QuadPart - start.QuadPart) * 1e6 / freq.QuadPart;
        };
        batch.pending.clear();
        first.Fill(0);
        second.Fill(0);
        double before = 0, after = 0;
        const unsigned repeats = benchmark ? 64 : 1;
        for (unsigned trial = 0; trial < repeats; ++trial) {
            if (trial & 1) {
                after += run(second, false);
                before += run(first, true);
            } else {
                before += run(first, true);
                after += run(second, false);
            }
        }
        if (benchmark) std::printf("partial RGB565 n=1920 spacing=%d old=%.2fus new=%.2fus\n",
            spacing, before / repeats, after / repeats);
        // Check order and lifetime of survivors as well as selection membership.
        run(first, true);
        auto kept = batch.pending;
        run(second, false);
        if (kept.size() != batch.pending.size() || !equal()) return false;
        for (std::size_t i = 0; i < kept.size(); ++i) {
            if (kept[i].command.tint != batch.pending[i].command.tint || batch.pending[i].selection.selected) return false;
            Replay(kept[i]);
            Replay(batch.pending[i]);
        }
        batch.pending.clear();
        if (!equal()) return false;
    }
    return true;
}

bool Check_Replay_Selection()
{
    auto first = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(4096, 1280));
    auto second = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(4096, 1280));
    if (!first || !second) return false;
    unsigned short depth{};
    unsigned seed = 7;
    auto random = [&](unsigned limit) {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) % limit;
    };
    batch.rows.resize(32);
    for (unsigned y = 0; y < 32; ++y) {
        auto& row = batch.rows[y];
        row.firstColumn = y ? random(16) : 3;
        row.pixelCount = random(17);
    }
    const auto verify = [&](unsigned stride, unsigned skipTail = 0) {
        auto& queue = batch.pending;
        const auto reset = [&] {
            std::size_t n = 0;
            for (auto i = queue.size(); i-- > 0;) {
                const auto reverse = queue.size() - 1 - i;
                queue[i].selection.selected = reverse >= skipTail && (reverse - skipTail) % stride == 0;
                n += queue[i].selection.selected;
            }
            return n;
        };
        const auto expected = Reference_Predecessors(reset());
        std::vector<bool> flags;
        for (const auto& draw : queue) flags.push_back(draw.selection.selected);
        const auto selected = reset();
        auto first = queue.size();
        auto last = std::size_t{};
        for (std::size_t i = 0; i < queue.size(); ++i) {
            if (!queue[i].selection.selected) continue;
            first = (std::min)(first, i);
            last = i;
        }
        const auto actual = Select_Predecessors(selected, first, last);
        if (actual && (first >= flags.size() || !flags[first] ||
            std::find(flags.begin(), flags.begin() + first, true) != flags.begin() + first)) return false;
        if (expected != actual) return false;
        for (std::size_t i = 0; i < queue.size(); ++i)
            if (queue[i].selection.selected != flags[i]) return false;
        return true;
    };
    // Long transitive chains cross multiple generations of 64 buckets.
    for (int i = 0; i < 240; ++i) {
        PendingDraw draw{};
        draw.target.surface = first.get();
        draw.command = {i * 15 - 30, 12, 16, 4};
        batch.pending.push_back(draw);
    }
    if (!verify(240) || !batch.pending.front().selection.selected || !verify(240, 239) || !verify(1, 240)) return false;

    // More than 1024 selected commands share index bits. The earliest
    // draw must still match the older member of a collision chain.
    batch.pending.clear();
    for (int i = 0; i <= 2050; ++i) {
        PendingDraw draw{};
        draw.target.surface = first.get();
        draw.command = {i == 1 ? 2050 : i, 0, 1, 1};
        batch.pending.push_back(draw);
    }
    if (!verify(2) || !batch.pending[1].selection.selected) return false;

    // Both surfaces, shared Z, terrain holes, Warp row wrap, and coordinates
    // separated by the width of the folded index. Repeat with fresh queues.
    for (int sample = 0; sample < 120; ++sample) {
        batch.pending.clear();
        const int count = 2 + random(400);
        const unsigned width = sample % 2 ? 256 : 4096;
        for (int i = 0; i < count; ++i) {
            PendingDraw draw{};
            draw.target.surface = random(2) ? first.get() : second.get();
            draw.target.depth = random(2) ? &depth : nullptr;
            draw.command = {int(random(width - 31)), int(random(1248)), 32, 32};
            if (!random(4)) {
                draw.mirror.surface = draw.target.surface == first.get() ? second.get() : first.get();
                draw.mirror.x = random(width - 31);
                draw.mirror.y = random(1248);
            }
            if (!random(4)) draw.command.mode = SceneRasterMode::Terrain;
            else if (!random(8)) {
                draw.command.mode = SceneRasterMode::Warp50;
                draw.command.x = 4064;
            } else if (!random(16)) draw.command.width = 4096 - draw.command.x;
            batch.pending.push_back(draw);
        }
        if (!verify(1 + random(12), random(count)) || !verify(count) || !verify(1, random(count))) return false;
    }

    const bool benchmark = std::getenv("YR_BENCH_REPLAY") != nullptr;
    if (!Check_Partial_Paint(*first, *second, benchmark)) return false;
    if (benchmark) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        for (const unsigned stride : {2501u, 2500u, 800u, 50u, 10u, 2u}) {
            batch.pending.clear();
            for (int i = 0; i < 2500; ++i) {
                PendingDraw draw{};
                draw.target.surface = first.get();
                draw.target.depth = &depth;
                const int spacing = stride == 2501 ? 32 : 30;
                draw.command = {(i % 64) * spacing, (i / 64) * spacing, 32, 32};
                draw.command.mode = SceneRasterMode::Terrain;
                batch.pending.push_back(draw);
            }
            if (!verify(stride)) return false;
            const auto measure = [&](auto select) {
                LARGE_INTEGER start, end;
                const unsigned repeats = stride > 100 ? 100 : 3;
                unsigned total = 0;
                QueryPerformanceCounter(&start);
                for (unsigned repeat = 0; repeat < repeats; ++repeat) {
                    for (auto& draw : batch.pending) draw.selection.selected = false;
                    for (int i = 2499; i >= 0; i -= int(stride)) batch.pending[i].selection.selected = true;
                    total += unsigned(select((2499 / stride) + 1));
                }
                QueryPerformanceCounter(&end);
                return std::pair{(end.QuadPart - start.QuadPart) * 1e6 / freq.QuadPart / repeats, total / repeats};
            };
            auto before = measure(Reference_Predecessors);
            auto after = measure([&](std::size_t n) {
                std::size_t first = 2499 % stride;
                return Select_Predecessors(n, first, 2499);
            });
            std::printf("replay n=2500 stride=%u closure=%u/%u old=%.2fus new=%.2fus\n",
                stride, before.second, after.second, before.first, after.first);
        }
    }
    batch.pending.clear();
    batch.rows.clear();
    std::puts("PASS: partial replay matches reference command membership");
    return true;
}
