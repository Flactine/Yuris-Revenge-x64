// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include "geometry.h"
#include "game/extensions/yrpp_b_api.h"

namespace YR::ECS {
// One synchronous detonation. Independent field recipients are not the
// capped hit list. Even an empty field suppresses the per-hit ammo policy.
struct AreaEntry {
    int oreLevels;
    bool ordinary, fieldHit, areaAmmo, fracture, onlyBreak, dispatched;

    bool Collect() const { return !onlyBreak || fracture; }
    int EarlyResult() const { return fieldHit ? 0 : 1; }

    template<class Warhead>
    static bool Ordinary(const Warhead& wh, int damage, bool research) {
        return damage || wh.AllowZeroDamage || wh.EMPDuration || wh.CurtainDuration || research;
    }

    // A projectile can bring a completed detonation into DamageArea. A
    // combined dispatch already owns fracture and critical recipients.
    struct Pulse {
        bool dispatched, hit;
        bool criticalPending=false;
    };

    template<class Runtime, class Detonate>
    static AreaEntry Begin(Runtime& runtime, Detonate detonate) {
        AreaEntry entry{};
        entry.oreLevels = runtime.MapEffects();
        entry.ordinary = runtime.Ordinary();
        const auto pulse = detonate();
        entry.dispatched = pulse.dispatched;
        entry.fieldHit = pulse.hit;
        entry.areaAmmo = !entry.dispatched && runtime.SpreadAmmo();
        entry.onlyBreak = !entry.ordinary && !entry.areaAmmo && !pulse.criticalPending;
        return entry;
    }

    // A split field leaves critical and fracture delivery on native hits.
    template<class Runtime>
    static AreaEntry Begin(Runtime& runtime) {
        auto entry = Begin(runtime, [&] {
            const int field = runtime.FieldMode();
            const bool hit = field && runtime.ApplyField(field);
            return Pulse{field!=0, hit, runtime.Critical()};
        });
        entry.fracture = runtime.BreakShield();
        return entry;
    }
};

// Ammo uses squared distances, one height level of building tolerance and
// double aircraft reach. Native damage has a different metric and height.
struct AmmoVolume {
    Coord center;
    double radius;
    bool flat;

    double SquaredDistance(const Coord& point, bool centerBuilding, bool trackedAircraft) const {
        const double dx=double(point.X)-center.X, dy=double(point.Y)-center.Y;
        const double dz=flat ? 0. : double(point.Z)-center.Z;
        double squared=dx*dx+dy*dy+dz*dz;
        double reach=radius;
        if (centerBuilding) {
            if (-dz<=LEVEL_LEPTON_H) squared=0.;
            else reach+=LEVEL_LEPTON_H;
        }
        if (trackedAircraft) squared*=.25;
        return squared>reach*reach ? -1. : squared;
    }
};

struct AreaShape {
    Coord center;
    int flags;

    bool Flat() const { return (flags & YR_B_BLAST_CYLINDER)!=0; }
    Coord Project(Coord point) const {
        if (Flat()) point.Z=center.Z;
        return point;
    }
    int GroundDistance(const Coord& point, bool centerBuilding) const {
        if (!centerBuilding) return (center-point).Length();
        const int height=LEVEL_LEPTON_H*2;
        return center.Z-point.Z>height ? (center-point).Length()-height : 0;
    }
    template<class Airborne>
    bool Affects(bool underground, Airborne airborne) const {
        return underground || !(flags & (YR_B_BLAST_SKIP_AIR|YR_B_BLAST_SKIP_GROUND)) ||
            !(flags & (airborne() ? YR_B_BLAST_SKIP_AIR : YR_B_BLAST_SKIP_GROUND));
    }
};

// Row-major visits only inside the overlapping tracker rectangle. The
// shared tracker scratch vector may be in use by an outer explosion.
template<class Tracker, class Visit>
void VisitBlastAir(Tracker& tracker, Cell origin, int rings, Visit visit) {
    const int extent=rings>0 ? rings : 1;
    const int lo=tracker.GetVectorIndex(Cell(origin.X-extent,origin.Y-extent));
    const int hi=tracker.GetVectorIndex(Cell(origin.X+extent,origin.Y+extent));
    for (int y=lo/20;y<=hi/20;++y) {
        for (int x=lo%20;x<=hi%20;++x) {
            auto& bin=tracker.TrackerVectors[x+y*20];
            for (int i=0;i<bin.Count();++i) if (auto* unit=bin[i]) visit(unit);
        }
    }
}

// Capture the two cell chains at visit time. Virtual hull cells are
// singletons: following Next from a hull would revisit its origin chain.
template<class Object>
struct BlastOccupiers {
    Object* ground;
    Object* deck;
    Object* groundHull=nullptr;
    Object* deckHull=nullptr;

    Object* Next() {
        if (current) current=current->Next;
        while (!current) {
            switch (layer++) {
                case 0: current=ground; break;
                case 1: current=deck; break;
                case 2: if (groundHull) return groundHull; break;
                case 3: if (deckHull) return deckHull; break;
                default: return nullptr;
            }
        }
        return current;
    }
    int layer=0;
    Object* current=nullptr;
};
}
