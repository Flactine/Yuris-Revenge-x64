// SPDX-License-Identifier: GPL-3.0-or-later

// Original Replace_Span traversal. Compare every requested copy, including
// equal pixels coalesced between close edits, not just the final image.
template<class Visit>
void ReferenceChanges(const unsigned short* dest, const unsigned short* src,
    unsigned count, bool split, Visit visit)
{
    if (!count || !std::memcmp(dest, src, count * sizeof(*dest))) return;
    constexpr unsigned block = 64 / sizeof(*dest);
    unsigned left = 0;
    while (count - left >= block && !std::memcmp(dest + left, src + left, sizeof(*dest) * block)) left += block;
    while (count - left >= block && !std::memcmp(dest + count - block, src + count - block, sizeof(*dest) * block)) count -= block;
    while (dest[left] == src[left]) ++left;
    while (dest[count - 1] == src[count - 1]) --count;
    const auto replace = [&](unsigned end) { visit(left, end); };
    if (split) {
        // A row can have two distant CPU edits. Inspect only the interior
        // that would otherwise be copied, skipping equal cache lines in bulk.
        for (unsigned i = left + 1; count - i >= block; ) {
            if (std::memcmp(dest + i, src + i, block * sizeof(*dest))) {
                i += block;
                continue;
            }
            unsigned end = i;
            while (dest[end - 1] == src[end - 1]) --end;
            replace(end);
            i += block;
            left = static_cast<unsigned>(std::mismatch(src + i, src + count, dest + i).first - src);
            i = left + 1;
        }
    }
    replace(count);
}

void CheckChanges(unsigned short* destEnd, unsigned short* srcEnd)
{
    using Span = std::pair<unsigned, unsigned>;
    std::vector<Span> expected, actual;
    unsigned state = 17;
    for (unsigned n = 0; n <= 136; ++n) {
        constexpr unsigned wide[]{511, 1023, 1919, 1920, 1921, 2048};
        const unsigned count = n <= 130 ? n : wide[n - 131];
        for (unsigned pattern = 0; pattern < 32; ++pattern) {
            auto* dest = destEnd - count;
            auto* src = srcEnd - count - (pattern % 3 == 2 ? 3 : 0);
            for (unsigned i = 0; i < count; ++i) {
                state = state * 1664525u + 1013904223u;
                bool changed;
                if (pattern == 0) changed = false;
                else if (pattern == 1) changed = true;
                else if (pattern == 2) changed = i == 0;
                else if (pattern == 3) changed = i == count - 1;
                else if (pattern < 10) {
                    constexpr unsigned gaps[]{31, 32, 33, 63, 64, 65};
                    changed = i == 0 || i == gaps[pattern - 4] + 1;
                } else changed = (state >> 24) < (1u << (pattern % 8));
                dest[i] = static_cast<unsigned short>(state);
                src[i] = static_cast<unsigned short>(dest[i] ^ (changed ? 1u << ((i + pattern) % 16) : 0));
            }
            for (bool split : {false, true}) {
                expected.clear();
                ReferenceChanges(dest, src, count, split,
                    [&](unsigned x, unsigned y) { expected.emplace_back(x, y); });
                for (bool known : {false, true}) {
                    actual.clear();
                    const unsigned skip = !known ? 0 : expected.empty() ? count : expected.front().first;
                    VisitChanges(dest + skip, src + skip, count - skip, known, split,
                        [&](unsigned x, unsigned y) { actual.emplace_back(skip + x, skip + y); });
                    CHECK(expected == actual);
                }
            }
        }
    }
}

inline std::size_t PreviousPrefix(const unsigned short* a, const unsigned short* b, std::size_t n) noexcept
{
    return std::size_t(std::mismatch(a, a + n, b).first - a);
}

enum class Traversal { Original, Previous, Current };

__declspec(noinline) unsigned ProbeChanges(Traversal mode, unsigned short* dest, const unsigned short* src,
    unsigned width, bool world, bool split, YR::Display::ScenePlanePatches& patches)
{
    using namespace YR::Display;
    ScenePlaneDamage damage;
    if (!split) damage = {0, 0, 1, 1};
    unsigned offset = 0;
    if (world) {
        offset = static_cast<unsigned>(mode == Traversal::Current ? EqualPrefix(src, dest, width)
                                                                 : PreviousPrefix(src, dest, width));
        if (offset == width) return 0;
    }
    const auto copy = [&](unsigned left, unsigned end) {
        std::memcpy(dest + offset + left, src + offset + left, (end - left) * sizeof(*dest));
        patches.Add(damage, {offset + left, 0, offset + end, 1});
    };
    if (mode == Traversal::Original)
        ReferenceChanges(dest + offset, src + offset, width - offset, split, copy);
    else if (mode == Traversal::Previous)
        VisitChanges<PreviousPrefix>(dest + offset, src + offset, width - offset, world, split, copy);
    else
        VisitChanges(dest + offset, src + offset, width - offset, world, split, copy);
    return damage.Area();
}

void BenchmarkChanges(const char* name)
{
    constexpr unsigned width = 1920, pairs = 8192;
    YR::Display::ScenePlanePatches patches;
    patches.SetSize(width, 1080);
    unsigned short dest[width]{}, clear[width]{};
    std::printf("Changes Auto=%s, ns/row  reference  previous  auto\n", name);
    for (bool world : {false, true}) {
        for (auto pattern : {"equal", "local", "sparse", "dense", "box"}) {
            unsigned short src[width]{};
            if (*pattern == 'l' || *pattern == 'b') std::fill_n(src + 900, 17, 1);
            if (*pattern == 's') {
                for (unsigned i = 40; i < width; i += 480) std::fill_n(src + i, 17, 1);
            }
            if (*pattern == 'd') std::fill_n(src, width, 1);
            double samples[3][9]{};
            unsigned sums[3]{};
            for (unsigned round = 0; round < 10; ++round) {
                for (unsigned j = 0; j < 3; ++j) {
                    const unsigned id = (j + round) % 3;
                    const auto mode = static_cast<Traversal>(id);
                    const bool split = *pattern != 'b';
                    const auto start = std::chrono::steady_clock::now();
                    unsigned sum = 0;
                    for (unsigned i = 0; i < pairs; ++i) {
                        sum += ProbeChanges(mode, dest, src, width, world, split, patches);
                        sum += ProbeChanges(mode, dest, clear, width, world, split, patches);
                    }
                    const auto duration = std::chrono::steady_clock::now() - start;
                    sums[id] = sum;
                    if (round) samples[id][round - 1] = std::chrono::duration<double, std::nano>(duration).count() / (2 * pairs);
                    CHECK(!std::memcmp(dest, clear, sizeof(dest)));
                }
                CHECK(sums[0] == sums[1] && sums[1] == sums[2]);
            }
            for (auto& sample : samples) std::sort(sample, sample + 9);
            std::printf("%s %-6s %8.1f %8.1f %8.1f\n", world ? "world" : "plane", pattern,
                samples[0][4], samples[1][4], samples[2][4]);
        }
    }
}
