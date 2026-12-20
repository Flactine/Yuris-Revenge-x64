// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "placing_candidates.h"
#include <algorithm>
#include <cstddef>
#include <vector>

class FootClass;
namespace GameExtensions::Placing::Selection {
static_assert(offsetof(PhobosSiteSelectionV1,select)==sizeof(PhobosSiteRulesV1));
static_assert(sizeof(PH_SiteOccupantV1)==12 && PH_SITE_BATCH==32);
using Selector = decltype(PhobosSiteSelectionV1::select);

// The original x64 rule: a destination alone does not mean a unit is moving.
inline bool Stationary(const PH_SiteOccupantV1& row) noexcept {
    constexpr uint32_t both=YR_FOOT_HAS_DESTINATION | YR_FOOT_MOVING;
    return (row.kind==YR_TECHNO_UNIT || row.kind==YR_TECHNO_INFANTRY) &&
        !row.excluded && (row.motion & both)!=both;
}

// The optional policy is an experiment. A failure or disagreement (including
// padding bits) must never omit a real blocker or add a movement order.
inline uint32_t Checked(Selector select, uint32_t count, const PH_SiteOccupantV1* rows,
                        uint32_t native) {
    uint32_t chosen=0;
    if (!select || select(count,rows,&chosen)!=1 || chosen!=native) return native;
    return chosen;
}

// Borrow only the occupants already visited by CanVacate. Retain no identity
// past this placement request. Both arrays are unused for the old DLL path.
class Batch {
    std::vector<FootClass*>* output;
    Selector select;
    PH_SiteOccupantV1 rows[PH_SITE_BATCH];
    FootClass* objects[PH_SITE_BATCH];
    uint32_t count{}, native{};
public:
    Batch(std::vector<FootClass*>* result,Selector policy) : output(result),select(policy) {}
    void Add(FootClass* object,PH_SiteOccupantV1 row) {
        if (!select) {
            if (Stationary(row)) output->push_back(object);
            return;
        }
        if (Stationary(row)) native|=uint32_t{1}<<count;
        rows[count]=row;
        objects[count++]=object;
        if (count==PH_SITE_BATCH) Flush();
    }
    void Flush() {
        if (!count) return;
        const uint32_t chosen=Checked(select,count,rows,native);
        for (uint32_t i=0;i<count;++i)
            if (chosen & (uint32_t{1}<<i)) output->push_back(objects[i]);
        count=native=0;
    }
};

// The plugin receives a graph, not authority to invent destinations.
// Validate all edges before the first order. Reuse the now-dead offsets
// storage for the uniqueness check, without allocating a second exit set.
inline bool ValidAssignment(std::vector<uint32_t>& offsets,const std::vector<uint32_t>& choices,
                            const std::vector<uint32_t>& destinations,size_t cells) {
    if (offsets.size()!=destinations.size()+1 || offsets.front()!=0 || offsets.back()!=choices.size())
        return false;
    for (size_t i=0;i<destinations.size();++i) {
        const auto dest=destinations[i];
        if (dest>=cells || offsets[i]>=offsets[i+1] || offsets[i+1]>choices.size()) return false;
        const auto end=choices.begin()+offsets[i+1];
        if (std::find(choices.begin()+offsets[i],end,dest)==end) return false;
    }
    if (destinations.size()<2) return true;
    std::copy(destinations.begin(),destinations.end(),offsets.begin());
    const auto end=offsets.end()-1;
    std::sort(offsets.begin(),end);
    return std::adjacent_find(offsets.begin(),end)==end;
}
} // namespace GameExtensions::Placing::Selection
