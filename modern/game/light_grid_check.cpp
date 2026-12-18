// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "light_grid.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstdlib>

namespace {
struct Point { int X, Y; };
struct Light {
    Point Position;
    int Visibility;
    int Intensity = 500;
    int RedTint = 300;
    int GreenTint = 600;
    int BlueTint = 900;
    bool enabled = false;
};

void Require(bool ok, const char* message)
{
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

bool Covers(const Light& light, int x, int y)
{
    const long long dx = light.Position.X - x;
    const long long dy = light.Position.Y - y;
    const long long r = light.Visibility;
    return dx * dx + dy * dy <= r * r;
}
}

int main()
{
    // Compare clipped offsets with the existing signed-short conversion,
    // including off-map emitters, empty ranges and an oversized radius.
    for (int center : {-32768, -1, 0, 1, 255, 510, 511, 512, 32767}) {
        for (int radius : {-1, 0, 1, 33, 512, 32768}) {
            const auto range = LocalLighting::AffectedOffsets(center, radius, 512);
            Require(range.first >= -radius && range.last <= radius, "never expand a light footprint");
            for (int i = -radius; i <= radius; ++i) {
                const int cell = static_cast<short>(center + i);
                Require(cell < 0 || cell >= 512 || (i >= range.first && i <= range.last),
                    "edge clipping preserves each valid light coordinate");
            }
        }
    }
    static_assert(LocalLighting::AffectedOffsets(0, 8, 512).first == 0);
    static_assert(LocalLighting::AffectedOffsets(511, 8, 512).last == 0);
    {
        struct Drawer { int NormalRedTint, NormalGreenTint, NormalBlueTint; };
        struct List {
            Drawer *items[65]{};
            int size = 65;
            mutable int visits = 0;
            int Count() const { return size; }
            Drawer *operator[](int i) const { ++visits; return items[i]; }
        } list;
        LocalLighting::DrawerIndex index;
        Drawer colors[65];
        for (int i = 0; i < 65; ++i) {
            colors[i] = {32 * (i % 32), 64 * (i / 32), 128};
            list.items[i] = &colors[i];
        }
        Require(!index.Find(list, 0, 0, 128), "normal slot cannot satisfy quantized lookup");
        list.visits = 0;
        Require(index.Find(list, 0, 128, 128) == 64 && list.visits == 64, "cold palette lookup");
        list.visits = 0;
        for (int i = 0; i < 1024; ++i)
            Require(index.Find(list, 0, 128, 128) == 64, "overlapping light conversion");
        Require(list.visits == 1024, "one live comparison per repeated tint");
        list.items[64] = nullptr;
        list.items[2] = &colors[64];
        Require(index.Find(list, 0, 128, 128) == 2, "rebuild with empty old slot");
        list.size = 2;
        Require(!index.Find(list, 0, 128, 128), "load with shorter drawer list");
        list.items[1] = &colors[64];
        index.Remember(0, 128, 128, 1);
        Require(index.Find(list, 0, 128, 128) == 1, "new palette entry");
        list.items[1] = &colors[1];
        Require(!index.Find(list, 0, 128, 128), "same index different tint");
    }
    LocalLighting::Grid<Light> grid;
    Light example{{4096, 4096}, 256};
    Require(!LocalLighting::Changed(example, 500, 300, 600, 900), "false change for red != blue");
    Require(LocalLighting::Changed(example, 501, 300, 600, 900), "intensity");
    Require(LocalLighting::Changed(example, 500, 301, 600, 900), "red");
    Require(LocalLighting::Changed(example, 500, 300, 600, 300), "blue to red");
    example.BlueTint = 300;
    Require(LocalLighting::Changed(example, 500, 300, 601, 300), "green with red == blue");

    std::array<Light, 128> lights{};
    unsigned seed = 12345;
    auto next = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    for (auto& light : lights) {
        light.Position = {int(next() % 131072), int(next() % 131072)};
        light.Visibility = int(next() % 8192) + 1;
    }
    lights[0] = {{4095, 4096}, 1};
    lights[1] = {{8192, 8192}, 8192};
    lights[2] = {{-128, -128}, 1024};
    lights[3] = {{131200, 131200}, 1024};
    lights[4] = {{65536, 65536}, 10000};
    lights[5] = lights[0];

    std::uint64_t checked = 0, visited = 0;
    auto compare = [&](int x, int y) {
        std::array<bool, lights.size()> seen{};
        grid.ForEach(x, y, [&](Light* source) {
            ++visited;
            const auto index = source - lights.data();
            Require(source->enabled && !seen[index], "stale or duplicate light");
            seen[index] = true;
        });
        for (std::size_t i = 0; i < lights.size(); ++i) {
            ++checked;
            if (lights[i].enabled && Covers(lights[i], x, y))
                Require(seen[i], "missing contribution");
        }
    };

    for (auto& light : lights) {
        light.enabled = true;
        grid.Add(&light);
    }
    compare(4096, 4096);
    compare(0, 8192);
    compare(16384, 8192);
    compare(128, 128);
    compare(131071, 131071);
    for (int y = 128; y < 131072; y += 256)
        for (int x = 128; x < 131072; x += 256) compare(x, y);
    Require(visited < checked / 4, "local query degenerated to global scan");

    // Toggle, reload with new bounds, and simulate a failed read restoring
    // the original object. Each change shares buckets with other sources.
    for (int i = 0; i < 1000; ++i) {
        Light& light = lights[next() % lights.size()];
        const Point old = light.Position;
        if (light.enabled) grid.Remove(&light);
        light.enabled = i % 3 != 0;
        if (i % 5 == 0) {
            light.Position = {int(next() % 131072), int(next() % 131072)};
            light.Visibility = int(next() % 10000) + 1;
        }
        if (light.enabled) grid.Add(&light);
        compare(old.X, old.Y);
        compare(light.Position.X, light.Position.Y);
    }
    for (auto& light : lights) {
        if (light.enabled) grid.Remove(&light);
        light.enabled = false;
    }
    for (int y = 0; y < 131072; y += 4096)
        for (int x = 0; x < 131072; x += 4096) compare(x, y);

    std::printf("candidate visits %llu, baseline checks %llu, grid bytes %zu plus bucket storage\n",
                visited, checked, sizeof(grid));

    // Include registration, updates, lookup, removal and destruction in
    // the timing. Only equality is a pass condition, never machine speed.
    auto workload = [&](bool indexed) {
        using Clock = std::chrono::steady_clock;
        unsigned hits = 0;
        unsigned state = 311;
        auto pick = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
        const auto begin = Clock::now();
        {
            LocalLighting::Grid<Light> local;
            auto sources = lights;
            for (auto& light : sources) {
                light.enabled = true;
                if (indexed) local.Add(&light);
            }
            for (int update = 0; update < 1024; ++update) {
                Light& light = sources[pick() % sources.size()];
                if (indexed && light.enabled) local.Remove(&light);
                light.enabled = update % 3 != 0;
                light.Position = {int(pick() % 131072), int(pick() % 131072)};
                if (indexed && light.enabled) local.Add(&light);
                for (int n = 0; n < 64; ++n) {
                    const int x = int(pick() % 512) * 256 + 128;
                    const int y = int(pick() % 512) * 256 + 128;
                    if (indexed) local.ForEach(x,y,[&](Light* src) { hits += Covers(*src,x,y); });
                    else for (const auto& src : sources) hits += src.enabled && Covers(src,x,y);
                }
            }
            if (indexed) for (auto& light : sources) if (light.enabled) local.Remove(&light);
        }
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - begin);
        std::printf("light workload indexed=%d hits=%u total_us=%lld\n", indexed, hits,
                    static_cast<long long>(us.count()));
        return hits;
    };
    const auto baseline = workload(false);
    Require(baseline && baseline == workload(true), "maintenance changed coverage");
}
