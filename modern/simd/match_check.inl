// SPDX-License-Identifier: GPL-3.0-or-later

void CheckMatch(unsigned short* aEnd, unsigned short* bEnd, Match* kernel)
{
    // The last word is immediately followed by an inaccessible page.
    for (unsigned n = 0; n <= 260; ++n) {
        for (unsigned skew : {0u, 1u, 17u}) {
            auto* a = aEnd - n - skew;
            auto* b = bEnd - n;
            for (unsigned i = 0; i < n; ++i) a[i] = b[i] = static_cast<unsigned short>(i * 0x143u);
            CHECK(kernel(a, b, n) == n);
            for (unsigned i = 0; i < n; ++i) {
                b[i] ^= 1u << (i & 15);
                CHECK(kernel(a, b, n) == i);
                b[i] = a[i];
            }
        }
    }
    for (unsigned n : {1919u, 1920u, 1921u, 16383u, 16384u, 16385u, 32768u}) {
        auto* a = aEnd - n;
        auto* b = bEnd - n;
        std::fill_n(a, n, 0x8989);
        std::fill_n(b, n, 0x8989);
        CHECK(EqualPrefix(a, b, n) == n);
        for (unsigned i : {n - 1, n - 32, n / 2, 129u, 3u, 0u}) {
            a[i] ^= 0x8000;
            CHECK(EqualPrefix(a, b, n) == i);
        }
    }
}

void BenchmarkMatch(std::size_t n, std::size_t edit, unsigned skew = 0)
{
    using Clock = std::chrono::steady_clock;
    std::vector<unsigned short> left(n + 32), right(n + 64);
    const auto align = [](auto* p) { return p + ((64 - (reinterpret_cast<std::uintptr_t>(p) & 63)) & 63) / 2; };
    auto* a = align(left.data());
    auto* b = align(right.data()) + skew;
    if (edit < n) b[edit] = 1;
    const std::size_t repeat = (std::max)(std::size_t{24}, 2097152 / (edit + 64));
    constexpr unsigned variants = BackendCount + 2;
    Match* functions[variants] = {PreviousPrefix, EqualPrefix};
    const unsigned mask = HostMask();
    for (unsigned i = 0; i < BackendCount; ++i) {
        if (mask & (1u << i)) functions[i + 2] = implementations[i].match;
    }
    double elapsed[variants][9]{};
    for (unsigned round = 0; round < 10; ++round) {
        for (unsigned i = 0; i < variants; ++i) {
            const unsigned id = (round + i) % variants;
            auto fn = functions[id];
            if (!fn) continue;
            std::size_t sum = 0;
            const auto start = Clock::now();
            for (std::size_t j = 0; j < repeat; ++j) sum += fn(a, b, n);
            const auto duration = Clock::now() - start;
            CHECK(sum == repeat * edit);
            if (round) elapsed[id][round - 1] = std::chrono::duration<double, std::nano>(duration).count() / repeat;
        }
    }
    std::printf("match n=%zu edit=%zu skew=%u", n, edit, skew);
    for (unsigned i = 0; i < variants; ++i) {
        if (!functions[i]) continue;
        std::sort(elapsed[i], elapsed[i] + 9);
        std::printf(" %s=%.2f", !i ? "STL" : i == 1 ? "Auto" : implementations[i - 2].name, elapsed[i][4]);
    }
    std::puts("");
}
