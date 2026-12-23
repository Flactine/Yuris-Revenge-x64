// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>

namespace YR::Navigation {
// Simulation thread only. No pointers into the map or a previous search.
// A changed off-route edge may open a shorter corridor, so invalidate all
// entries by generation even on an edit outside the chosen path.
struct Routes {
    static constexpr int Levels=3, Slots=32, Limit=256;
    struct Key {
        std::uint64_t generation;
        int movement;
        int from[Levels], to[Levels];
        bool operator==(const Key&) const = default;
    };
    struct Entry {
        Key key{};
        int lengths[Levels]{};
        int ids[Limit]{};
    };
    Entry entries[Slots]{};
    std::uint64_t generation=1;
    void Invalidate() { ++generation; }

    template<class Index>
    Key MakeKey(int movement, const Index (&from)[Levels], const Index (&to)[Levels]) const {
        return {generation,movement,{from[0],from[1],from[2]},{to[0],to[1],to[2]}};
    }
    Entry& Slot(const Key& key) {
        unsigned h=unsigned(key.from[0])*0x9e3779b1u ^ unsigned(key.to[0])*0x85ebca6bu ^ unsigned(key.movement);
        return entries[(h ^ (h>>16)) & (Slots-1)];
    }
    template<class Work>
    bool Read(const Key& key,Work& work) {
        const auto& entry=Slot(key);
        if (key.generation!=generation || entry.key!=key) return false;
        const auto* ids=entry.ids;
        for (int l=0;l<Levels;++l) {
            work.HierSubzonePathCount[l]=entry.lengths[l];
            for (int n=0;n<entry.lengths[l];++n) {
                const auto id=*ids++;
                work.HierSubzonePath[l][n]=id;
                work.HierOnPath[l][id]=work.UniqueID;
            }
        }
        return true;
    }
    template<class Work>
    void Save(const Key& key,const Work& work) {
        if (key.generation!=generation || work.HierSubzonePathCount[0]<4) return;
        int total=0;
        for (int l=0;l<Levels;++l) total+=work.HierSubzonePathCount[l];
        if (total>Limit) return;
        auto& entry=Slot(key);
        auto* ids=entry.ids;
        for (int l=0;l<Levels;++l) {
            entry.lengths[l]=work.HierSubzonePathCount[l];
            ids=std::copy_n(work.HierSubzonePath[l],entry.lengths[l],ids);
        }
        entry.key=key;
    }
};
inline Routes routes;
#ifdef YR_PATH_BENCHMARK
inline bool bypassRoutes=false, verifyHits=false;
inline unsigned checkedHits=0, routeErrors=0;
inline unsigned routeCalls=0, routeHits=0;
#endif
}
