// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifdef YR_ZEP_BENCHMARK
#include "vxl_benchmark.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace VxlBench {
// Borrow the presenter's disjoint interval. Only the sampled scene emits
// timestamp pairs. Accumulate all its disjoint projection windows or none.
struct ProjectionTiming {
    static constexpr unsigned MaxRanges = 128;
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

    void Stamp(ID3D11Device& device, ID3D11DeviceContext& context) {
        if (failed || &context != owner) return;
        if (count == 2*MaxRanges) { failed = true; return; }
        auto& stamp = stamps[count];
        if (!stamp) {
            ++row->gpu_new_queries;
            const D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP,0};
            if (FAILED(device.CreateQuery(&desc,stamp.GetAddressOf()))) { failed = true; return; }
        }
        context.End(stamp.Get());
        ++count;
    }

    void Collect(UINT64 first, UINT64 last, UINT64 frequency) {
        if (!row) return;
        UINT64 previous = first, total = 0;
        // Ready check only. Discard the sample on partial or invalid timing.
        for (unsigned i=0; !failed && i<count; ++i) {
            UINT64 value{};
            if (owner->GetData(stamps[i].Get(),&value,sizeof(value),D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK ||
                value < previous || value > last) { failed = true; break; }
            if (i & 1) total += value - previous;
            previous = value;
        }
        if (failed || (count & 1)) {
            ++row->gpu_incomplete;
            row = nullptr;
            return;
        }
        ++row->gpu_samples;
        row->gpu_scene_us += static_cast<UINT64>((last-first)*1.0e6/frequency + 0.5);
        row->gpu_projection_us += static_cast<UINT64>(total*1.0e6/frequency + 0.5);
        row = nullptr;
    }
};
struct ProjectionScope {
    ID3D11Device& device;
    ID3D11DeviceContext& context;
    ProjectionScope(ID3D11Device& d, ID3D11DeviceContext& c) : device(d), context(c) {
        if (auto* active = ProjectionTiming::active) active->Stamp(device,context);
    }
    ~ProjectionScope() {
        if (auto* active = ProjectionTiming::active) active->Stamp(device,context);
    }
};
}
#endif
