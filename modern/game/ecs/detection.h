// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstddef>

namespace YR::ECS {
// Cell counters are keyed by live house slots, not by country type.
// Keep the legacy signed-positive range, including for restored counters.
struct Detection {
    static constexpr unsigned Mask(unsigned slot) {
        return slot<sizeof(unsigned)*CHAR_BIT ? 1u<<slot : 0u;
    }
    template<std::size_t N>
    static bool Sensed(const unsigned short (&cells)[N],unsigned slot) {
        return slot<N && cells[slot]>0 && cells[slot]<=SHRT_MAX;
    }
    template<std::size_t N>
    static void Enter(unsigned short (&cells)[N],unsigned slot) {
        if (slot>=N) return;
        auto& count=cells[slot];
        if (count>SHRT_MAX) count=0; // recover legacy underflow on first new source
        if (count<SHRT_MAX) ++count;
    }
    template<std::size_t N>
    static void Leave(unsigned short (&cells)[N],unsigned slot) {
        if (Sensed(cells,slot)) --cells[slot];
    }

    // The local player can be absent during an effect or offline simulation.
    // Only enemy viewers with a plausible disguise need a map lookup.
    template<class Subject,class House,class Sense>
    static bool Fooled(const Subject& unit,const House* viewer,Sense sensed) {
        if (!viewer || !unit.House || !unit.IsDisguised() || unit.House->Is_Ally(viewer)) return false;
        const auto* as=unit.DisguisedAsHouse;
        if (as && as!=viewer && !viewer->Is_Ally(as)) return false;
        return !sensed(viewer->HeapID);
    }
};
}
