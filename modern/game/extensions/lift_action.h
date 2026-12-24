// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace GameExtensions::LiftAction {
enum class Result { Done, Pending, Invalidated };

// Run only on script actions 20000/20001. Occupancy and permission vary by
// member, so a common winner or a cached answer cannot represent this order.
// A member invalidated by a commit no longer owns a readable Member link.
template<class Foot,class Try>
bool Complete(Foot* member,Try attempt) {
    bool done=true;
    for (;member;member=member->Member) {
        const auto result=attempt(member);
        if (result==Result::Invalidated) return false;
        if (result==Result::Pending) done=false;
    }
    return done;
}

// Preserve the native virtual hull preference, then the original ground
// cell order. Each eligible carrier can have different size/alliance rules.
// No materialized list, no map traversal or repeated query of the hull.
template<class Object,class Accept>
Object* First(Object* hull,Object* occupant,Accept accept) {
    if (hull && accept(hull)) return hull;
    for (;occupant;occupant=occupant->Next)
        if (occupant!=hull && accept(occupant)) return occupant;
    return nullptr;
}
}
