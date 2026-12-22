// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifdef YR_ZEP_BENCHMARK
#include "vxl_benchmark.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace VxlBench {
// Borrow the presenter's disjoint interval. Only the sampled scene emits
// timestamp pairs. Accumulate all its non-overlapping stage intervals or none.
// Mark the end of rendering, before DXGI Present. The two samples report
// GPU progress at entry, not scanout or the reason Present subsequently waits.
struct SubmissionProgress {
    Microsoft::WRL::ComPtr<ID3D11Query> marks[2];
    unsigned next{};
    bool disabled{};

    void Observe(ID3D11Device& device, ID3D11DeviceContext& context, bool battle) {
        auto* row = current;
        if (!row) return;
        if (!battle) { ++row->present_extra; return; }
        if (row->present_battle++ || disabled) return;
        auto probe = [&](unsigned slot, auto& pending, auto& ready) {
            if (!marks[slot]) return;
            const auto hr = context.GetData(marks[slot].Get(), nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH);
            if (hr == S_OK) ++ready;
            else if (hr == S_FALSE) ++pending;
        };
        probe(next ^ 1u, row->prev_pending, row->prev_ready);
        probe(next, row->older_pending, row->older_ready);
        if (!marks[next]) {
            const D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT, 0};
            if (FAILED(device.CreateQuery(&desc, marks[next].GetAddressOf()))) {
                disabled = true;
                return;
            }
        }
        context.End(marks[next].Get());
        next ^= 1u;
    }
};

enum class Stage { Projection, Raster, Bloom, Terrain, Vehicles, Sprites, Hud, Count };
struct ProjectionTiming {
    static constexpr unsigned MaxRanges = 256;
    Stage stages[MaxRanges]{};
    Microsoft::WRL::ComPtr<ID3D11Query> stamps[2*MaxRanges];
    ID3D11DeviceContext* owner{};
    Counters* row{};
    unsigned count{};
    bool failed{};
    static inline thread_local ProjectionTiming* active{};

    void Begin(ID3D11DeviceContext* context) {
        // A disjoint or failed presenter interval never reached Collect.
        if (row) ++row->gpu_incomplete;
        count = 0;
        failed = false;
        owner = context;
        row = current;
        if (row) active = this;
    }
    void End() {
        if (active == this) active = nullptr;
    }
    ~ProjectionTiming() { End(); }

    void Stamp(ID3D11Device& device, ID3D11DeviceContext& context, Stage stage) {
        if (failed || &context != owner) return;
        if (count == 2*MaxRanges) { failed = true; return; }
        auto& stamp = stamps[count];
        if (!stamp) {
            ++row->gpu_new_queries;
            const D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP,0};
            if (FAILED(device.CreateQuery(&desc,stamp.GetAddressOf()))) { failed = true; return; }
        }
        stages[count / 2] = stage;
        context.End(stamp.Get());
        ++count;
    }

    void Collect(UINT64 first, UINT64 last, UINT64 frequency) {
        if (!row) return;
        UINT64 previous = first, total[unsigned(Stage::Count)]{};
        // Ready check only. Discard the sample on partial or invalid timing.
        for (unsigned i=0; !failed && i<count; ++i) {
            UINT64 value{};
            if (owner->GetData(stamps[i].Get(),&value,sizeof(value),D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK ||
                value < previous || value > last) { failed = true; break; }
            if (i & 1) total[unsigned(stages[i / 2])] += value - previous;
            previous = value;
        }
        if (failed || (count & 1)) {
            ++row->gpu_incomplete;
            row = nullptr;
            return;
        }
        ++row->gpu_samples;
        row->gpu_scene_us += static_cast<UINT64>((last-first)*1.0e6/frequency + 0.5);
        const auto us = [&](Stage stage) {
            return static_cast<UINT64>(total[unsigned(stage)]*1.0e6/frequency + 0.5);
        };
        row->gpu_projection_us += us(Stage::Projection);
        row->gpu_terrain_us += us(Stage::Terrain);
        row->gpu_vehicle_us += us(Stage::Vehicles);
        row->gpu_sprite_us += us(Stage::Sprites);
        row->gpu_hud_us += us(Stage::Hud);
        row->gpu_raster_us += us(Stage::Hud) + us(Stage::Raster) + us(Stage::Terrain) + us(Stage::Vehicles) + us(Stage::Sprites);
        row->gpu_bloom_us += us(Stage::Bloom);
        row = nullptr;
    }
};
struct StageScope {
    ID3D11Device& device;
    ID3D11DeviceContext& context;
    Stage stage;
    StageScope(ID3D11Device& d, ID3D11DeviceContext& c, Stage s) : device(d), context(c), stage(s) {
        if (auto* active = ProjectionTiming::active) active->Stamp(device,context,stage);
    }
    ~StageScope() {
        if (auto* active = ProjectionTiming::active) active->Stamp(device,context,stage);
    }
};
}
#endif
