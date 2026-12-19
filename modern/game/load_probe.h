// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "frame_cost.h"

namespace FrameCost::Local {
// Scenario display is configured after the assets load. Retain only this
// attempt's counts, never a borrowed INI, name, type or surface.
struct LoadProbe {
    enum Phase { Archives, Palettes, Lighting, Buildings, Tiles, TileFixup, Resources, Tint, Size };
    inline static thread_local LoadProbe* current{};
    LoadProbe* previous=current;
    struct Entry { long long ticks{}; unsigned calls{}; } phases[Size]{};
    explicit LoadProbe(bool enabled) { current=enabled ? this : nullptr; }
    ~LoadProbe() { current=previous; }
    LoadProbe(const LoadProbe&)=delete;
    void Publish() const;
    struct Scope {
        Phase phase;
        long long start=current ? Now() : 0;
        void Stop() {
            if (!start) return;
            auto& entry=current->phases[phase];
            entry.ticks+=Now()-start;
            ++entry.calls;
            start=0;
        }
        void Next(Phase p) { Stop(); phase=p; if (current) start=Now(); }
        ~Scope() { Stop(); }
    };
};
}
