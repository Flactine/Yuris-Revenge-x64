// SPDX-License-Identifier: GPL-3.0-or-later
// Ares 3.0p1 new/radarjammers. Jam individual receivers, never their power.
#include "always.h"
#include "geometry.h"
#include "ares_radar_jam.h"
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "globals.h"
#include <map>
#include <unordered_map>

namespace AresRadarJam {
namespace {
struct Receiver {
    HouseClass *Owner;
    Coord Position;
    unsigned Count = 0;
};
struct Source {
    HouseClass const *Owner;
    unsigned Allies;
    Coord Position;
    long long Range;

    bool Covers(Receiver const &r) const
    {
        const unsigned id = unsigned(r.Owner->HeapID);
        if (Owner == r.Owner || (id < 32 && (Allies & (1u << id)))) return false;
        // Use the engine's 3D lepton positions, including aircraft altitude.
        // Convert before subtraction and squaring even for huge INI radii.
        const double dx = double(Position.X) - r.Position.X;
        const double dy = double(Position.Y) - r.Position.Y;
        const double dz = double(Position.Z) - r.Position.Z;
        return dx*dx + dy*dy + dz*dz <= double(Range) * double(Range);
    }
};
using Columns = std::multimap<long long, Receiver>;
struct Grid {
    Columns ByX;
    std::unordered_map<TechnoClass const *, Columns::iterator> Receivers;
    std::unordered_map<TechnoClass const *, Source> Sources;
};
Grid &State() { static Grid grid; return grid; }

// Query just the old/new horizontal slices, even after a teleport. The
// overlap changes no counts. A stationary emitter does no range queries.
void Change(Source const &area, Source const *other, bool add)
{
    auto &sites = State().ByX;
    const auto end = area.Position.X + area.Range;
    for (auto i = sites.lower_bound(area.Position.X - area.Range); i != sites.end() && i->first <= end; ++i) {
        auto &r = i->second;
        if (!area.Covers(r) || (other && other->Covers(r))) continue;
        if (add ? ++r.Count == 1 : --r.Count == 0) r.Owner->RecalcRadar = true;
    }
}

void DropSource(TechnoClass const *object)
{
    auto &sources = State().Sources;
    if (auto i = sources.find(object); i != sources.end()) {
        Change(i->second, nullptr, false);
        sources.erase(i);
    }
}
void DropReceiver(TechnoClass const *object)
{
    auto &grid = State();
    if (auto i = grid.Receivers.find(object); i != grid.Receivers.end()) {
        auto &r = i->second->second;
        if (r.Count) r.Owner->RecalcRadar = true;
        grid.ByX.erase(i->second);
        grid.Receivers.erase(i);
    }
}
}

void Synchronize(TechnoClass const &object)
{
    const auto *type = object.Techno_Type_Class();
    if (!type || !object.House || object.IsInLimbo || !object.IsActive || object.Strength <= 0) {
        Remove(&object);
        return;
    }
    auto &grid = State();
    bool enabled = type->RadarJamRadius > 0 && !object.Deactivated && !object.EMPLockRemaining &&
        !object.IsBeingWarpedOut() && !object.IsWarpingIn();
    if (object.Fetch_RTTI() == RTTI_BUILDING) {
        const auto &site = static_cast<BuildingClass const &>(object);
        enabled = enabled && site.IsOn && site.IsPoweredOn && site.IsPowerOnline();
        if (site.Class->IsRadar || site.Class->SpySat) {
            auto i = grid.Receivers.find(&object);
            if (i == grid.Receivers.end() || i->second->second.Owner != site.House ||
                !(i->second->second.Position == site.Position)) {
                DropReceiver(&object);
                Receiver r{site.House, site.Position};
                // On installation only. Arbitrarily large radii mean that any
                // active emitter may cover a new site, regardless of origin.
                for (auto const &entry : grid.Sources) if (entry.second.Covers(r)) ++r.Count;
                if (r.Count) r.Owner->RecalcRadar = true;
                grid.Receivers.emplace(&object, grid.ByX.emplace(r.Position.X, r));
            }
        } else DropReceiver(&object);
    }
    if (!enabled) {
        DropSource(&object);
        return;
    }
    const Source next{object.House, object.House->Allied_House_Mask(), object.Position, 256LL * type->RadarJamRadius};
    auto [i, added] = grid.Sources.try_emplace(&object, next);
    auto &old = i->second;
    if (added) Change(next, nullptr, true);
    else if (old.Owner != next.Owner || old.Allies != next.Allies ||
             old.Range != next.Range || !(old.Position == next.Position)) {
        Change(old, &next, false);
        Change(next, &old, true);
        old = next;
    }
}

bool Jammed(TechnoClass const *receiver)
{
    auto &grid = State();
    if (grid.Sources.empty()) return false;
    auto i = grid.Receivers.find(receiver);
    return i != grid.Receivers.end() && i->second->second.Count;
}
void Remove(TechnoClass const *object)
{
    auto &grid = State();
    if (!grid.Receivers.empty()) DropReceiver(object);
    if (!grid.Sources.empty()) DropSource(object);
}
void Forget(HouseClass const *owner)
{
    // House destruction outside Clear_Scenario, which already drops all links.
    auto &grid = State();
    for (auto i = grid.Receivers.begin(); i != grid.Receivers.end();) {
        auto current = i++;
        if (current->second->second.Owner == owner) DropReceiver(current->first);
    }
    for (auto i = grid.Sources.begin(); i != grid.Sources.end();) {
        auto current = i++;
        if (current->second.Owner == owner) DropSource(current->first);
    }
}
void Clear()
{
    auto &grid = State();
    grid.Receivers.clear();
    grid.ByX.clear();
    grid.Sources.clear();
}
void Rebuild()
{
    Clear();
    // Derived state only. Mobile emitters can be any techno, so rebuild once
    // after all types and owners are swizzled, never during individual loads.
    for (int i = 0; i < Technos.Count(); ++i) {
        auto *object = Technos[i];
        if (object && !object->IsInLimbo && object->IsActive && object->Techno_Type_Class() &&
            (object->Fetch_RTTI() == RTTI_BUILDING || object->Techno_Type_Class()->RadarJamRadius > 0))
            Synchronize(*object);
    }
}
}
