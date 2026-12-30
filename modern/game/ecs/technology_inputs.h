// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

class HouseClass;
class RulesClass;
class TechnoTypeClass;

namespace AresRequirements {
// Derived from effective native groups, independent of offline extension hooks.
// The counters on the house remain authoritative, including during transfers.
void ForgetInputs(RulesClass const& rules);
void RestoreInputs(RulesClass const& rules);
void MobilePresenceChanged(HouseClass& owner, TechnoTypeClass const& type, int id);

// AircraftCounter also updates the active pad total. Preserve its concrete
// Increment/Decrement, including changes that do not affect technology.
template<class Counts, class Type>
inline void TrackMobile(HouseClass& owner, Counts& counts, Type const& type, bool add)
{
    const int id = type.Fetch_Heap_ID();
    const int before = counts.Peek(id);
    const int after = add ? counts.Increment(id) : counts.Decrement(id);
    if ((before > 0) != (after > 0)) MobilePresenceChanged(owner, type, id);
}
}
