// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once

namespace FrameCost {
enum Stage {
    Work, Render, Logic, Shroud, Teams, Lighting, Objects, Houses,
    FrameSpan, Input, Sync, Pan, Background, Sidebar, Foreground, Overlay, Blit,
    Buildings, DrawObjects, Effects, DrawUnits, DrawAnims, DrawParticles,
    DrawBuildings, DrawOther, ReplaySelected, ReplayPublished, ReplayFlush,
    Submit, Present, CpuVoxel, CpuRle, Tiles, DrawShroud, ReplayDependencies, ReplayPaint,
    LogicTriggers, LogicEnvironment, LogicResources, LogicEffects, LogicMap, LogicFactories, SceneRaster, Count
};
enum Metric {
    DirtyRects, DirtyCells, FullRedraws, UnitDraws, AnimDraws, ParticleDraws, BuildingDraws,
    OtherDraws, VoxelQueued, SceneCommands, TerrainCpu, SelectedReplays, PublishedReplays,
    FlushReplays, SidebarReplays, ReplayCommands, Presents, CpuVoxels, RleFallbacks, QueuedCommands,
    ClientLaunch, GameSpeed, ProcessCpus, DDrawLoaded, WarpPresents, MetricCount
};
constexpr unsigned SlowUs = 33000;
struct Distribution {
    // 0.1 ms buckets through 100 ms. Keep the true maximum even for overflow.
    unsigned bins[1001]{};
    unsigned samples{};
    unsigned worst{};
    unsigned long long total{};

    void Record(unsigned us) {
        ++bins[us >= 100000 ? 1000 : us / 100];
        ++samples;
        if (us > worst) worst = us;
        total += us;
    }
    unsigned Percentile(unsigned percent) const {
        auto rank = (static_cast<unsigned long long>(samples) * percent + 99) / 100;
        for (unsigned i = 0; i < 1001; ++i) {
            if (bins[i] >= rank) return i * 100;
            rank -= bins[i];
        }
        return 0;
    }
};
constexpr unsigned Group(unsigned frame) {
    return frame % 120 == 0 ? 2 : frame % 8 == 0 ? 1 : 0;
}

// Paint callbacks on other threads must never write into the game loop's sample.
inline thread_local bool active = false;
inline thread_local unsigned metrics[MetricCount]{};
inline void Add(Metric metric, unsigned n = 1) {
    if (active) metrics[metric] += n;
}
void Begin(unsigned frame);
void EndWork();
void Finish();
void Flush();
long long Now();
void Record(Stage stage, long long start);
struct Timer {
    Stage stage;
    long long start;
    explicit Timer(Stage s, bool enabled = true) : stage(s), start(active && enabled ? Now() : 0) {}
    void Stop() {
        if (start) {
            Record(stage, start);
            start = 0;
        }
    }
    ~Timer() { Stop(); }
};
}
