// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace Sale14 {
template<class Site,class House>
int Submit(Site& site,House& owner,int expected,int type) {
    if (site.House!=&owner || !site.Class || site.Fetch_ID()!=expected ||
        site.Class->Fetch_Heap_ID()!=type) return YR_SIM_EXPIRED;
    if (!site.IsActive || site.IsInLimbo || site.Strength<=0 || !site.ActuallyPlacedOnMap ||
        site.Class->BuildCat!=5 || site.Class->IsWall || site.Class->IsFirestormWall ||
        site.Class->ToOverlay || site.Class->Naval || site.Class->PowersUpBuilding[0] ||
        !site.IsAllowedToSell || site.IsGoingToBlow || site.IsBeingWarpedOut() || site.IsMindControlled() ||
        site.MissionQueue==MISSION_DECONSTRUCTION || !site.Can_Demolish()) return YR_SIM_REJECTED;
    site.Sell_Back(1);
    // Never dereference the site after a native mission change.
    return 1;
}
}
