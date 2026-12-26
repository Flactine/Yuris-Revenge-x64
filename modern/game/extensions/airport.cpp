// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "airport.h"
#include "airport_exit.h"
#include "production_dispatch.h"
#include "rules_session.h"
#include "service_lookup.h"
#include "builtype.h"
#include "airctype.h"
#include "building.h"
#include "house.h"
#include "globals.h"
#include "_map.h"
#include "mouse.h"
#include "game/ares_factories.h"
#include <vector>
#include "ilocos.h"
#include <set>

namespace GameExtensions::Airport {
namespace {
std::set<const TechnoTypeClass*> products;
std::vector<const TechnoTypeClass*> ordered;
std::set<const BuildingTypeClass*> nativeSites, localSites;
bool exitReady{};
}
void Clear() {
    products.clear();
    ordered.clear();
    nativeSites.clear();
    localSites.clear();
    exitReady=false;
}
void Configure(const TechnoTypeClass& type) {
    const auto* d=Lookup<YR_DispatchV1>(YR_DISPATCH_SERVICE,1);
    if (!d || !d->airport || !d->from_airport || !d->airport_allows || type.Naval) return;
    if (type.Fetch_RTTI()==RTTI_UNITTYPE && IsEqualCLSID(type.Locomotor,CLSID_JumpjetLocomotion)
        && d->from_airport(d->state,type.Name()) && products.insert(&type).second) ordered.push_back(&type);
    if (type.Fetch_RTTI()!=RTTI_BUILDINGTYPE) return;
    const auto& b=static_cast<const BuildingTypeClass&>(type);
    if (b.ToBuild!=RTTI_AIRCRAFTTYPE || b.IsWeaponsFactory) return;
    const int mode=d->airport(d->state,b.Name());
    if (!mode) return;
    exitReady=AirportExit::Available();
    (mode==2 ? nativeSites : localSites).insert(&b);
}
bool Restricted(const TechnoTypeClass& p) {
    return !products.empty() && products.contains(&p) && RulesActive();
}
bool Native(const TechnoTypeClass& p) {
    return exitReady && !nativeSites.empty() && Restricted(p);
}
RTTIType Kind(const TechnoTypeClass& p) {
    return Native(p) ? RTTI_AIRCRAFTTYPE : p.Fetch_RTTI();
}
bool NativeSite(const BuildingTypeClass& site) {
    return exitReady && nativeSites.contains(&site) && RulesActive();
}
// The stock aircraft pass cannot see UnitTypes. Visit just the opted-in
// products, in registry order, on the existing buildables invalidation.
void AddIcons(BuildingClass& b) {
    if (!b.ActuallyPlacedOnMap || !NativeSite(*b.Class)) return;
    for (auto* p:ordered)
        if (Allows(*b.Class,*p) && AresFactories::Allows(*b.Class,*p) && b.House->Can_Build(p,false,true))
            Map.Add(RTTI_UNITTYPE,p->Fetch_Heap_ID());
}
// A placed foundation may already be indexed and powered. Grand_Opening
// publishes the usable airport. Check the actual candidate rather than a
// house-wide count, which may include an entirely different airport.
bool Allows(const BuildingClass& site,const TechnoTypeClass& p) {
    if (p.Fetch_RTTI()==RTTI_UNITTYPE && site.Class->ToBuild==RTTI_AIRCRAFTTYPE &&
        !site.ActuallyPlacedOnMap) return false;
    return Allows(*site.Class,p);
}
bool Allows(const BuildingTypeClass& site,const TechnoTypeClass& p) {
    if (Restricted(p)) {
        if (!exitReady || !(nativeSites.empty() ? localSites : nativeSites).contains(&site)) return false;
    } else if (p.Fetch_RTTI()==RTTI_UNITTYPE) {
        return !(exitReady && (nativeSites.contains(&site) || localSites.contains(&site)) && RulesActive());
    } else {
        if (p.Fetch_RTTI()!=RTTI_AIRCRAFTTYPE || !NativeSite(site)) return true;
        const auto& plane=static_cast<const AircraftTypeClass&>(p);
        if (plane.Dock.Count() && !plane.Dock.Is_In_List(&site)) return false;
    }
    const auto* d=Lookup<YR_DispatchV1>(YR_DISPATCH_SERVICE,1);
    return d && d->airport_allows && d->airport_allows(d->state,site.Name(),p.Name());
}
}
