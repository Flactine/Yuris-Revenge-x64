// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_combat.h"
#include "game/engine_lifetime.h"
#include "foot.h"

// Both native and special unloading need Next for map placement. Borrow
// the caller's validated splice rather than searching the roster again.
// Until the placement commits, the old seat and passenger grants stand.
template<class Place,class Finish>
bool CargoClass::TryPlace(TechnoClass& host,FootClass& rider,FootClass* previous,
                          bool originalBridge,Place place,Finish finish) {
    using YR::Common::Combat::Engine::Identity;
    if (this!=&host.Cargo || !Quantity || (previous ? previous->Next!=&rider : CargoHold!=&rider)) {
        rider.IsOnBridge=originalBridge;
        return false;
    }
    const Identity carrier(&host),member(&rider),prior(previous);
    const bool falling=rider.IsFalling;
    if (previous) previous->Next=rider.Next;
    else CargoHold=static_cast<FootClass*>(rider.Next);
    rider.Next=nullptr;
    --Quantity;
    const YR::Common::Engine::UnloadScope unloading(&rider);
    const bool placed=place();
    // A spawn effect may retire a participant. Never put a stale member
    // back on the native chain or finalize a replacement at its address.
    if (!carrier.Matches(&host)) return placed;
    if (!member.Matches(&rider) || !rider.IsActive || rider.DestructionSettled) {
        RosterChanged();
        return placed;
    }
    if (!placed) {
        rider.IsOnBridge=originalBridge;
        rider.IsFalling=falling;
        if (previous && prior.Matches(previous)) {
            rider.Next=previous->Next;
            previous->Next=&rider;
        } else {
            rider.Next=CargoHold;
            CargoHold=&rider;
        }
        ++Quantity;
        return false;
    }
    finish();
    if (carrier.Matches(&host)) RosterChanged(member.Matches(&rider) ? &rider : nullptr);
    // Custom unlimbo implementations can bypass TechnoClass::Unlimbo.
    if (member.Matches(&rider) && rider.PassengerOriginalHouse) rider.Restore_Passenger_Owner();
    return true;
}
