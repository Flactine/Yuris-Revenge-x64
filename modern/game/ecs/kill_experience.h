// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno.h"
#include "techtype.h"
#include "house.h"
#include "airstrike.h"
#include "building.h"
#include "infantry.h"
#include <climits>

namespace YR::ECS {
// A borrowed award plan for one native kill. Applying the three grants in
// order keeps passenger promotion and attached-effect XP modifiers local to
// their own recipients. This is never retained in a component pool or save.
struct KillExperience {
    struct Grant {
        TechnoClass* recipient=nullptr;
        int base=0;

        static constexpr int Whole(double points) {
            // This also rejects NaN before converting a mod-provided value.
            return !(points>=1.) ? 0 : points>=INT_MAX ? INT_MAX : int(points);
        }
        int Weighted(double multiplier) const { return Whole(base*multiplier); }
    };
    Grant controller;
    Grant launcher;
    Grant shooter;
    bool immediate=false;

    static KillExperience Resolve(TechnoClass& killer,const HouseClass* victim,int points) {
        if (points<=0 || !killer.TClass || !killer.House) return {};
        TechnoClass* actor=&killer;
        double factor=1.;
        if (killer.Fetch_RTTI()==RTTI_AIRCRAFT && killer.Airstrike) {
            auto* director=killer.Airstrike->Owner;
            if (director && director->TClass && director->TClass->Experience.FromAirstrike) {
                if (!director->House) return {};
                actor=director;
                factor=director->TClass->Experience.Airstrike;
            }
        }

        auto* recipient=actor;
        const auto& type=*actor->TClass;
        bool immediate=false;
        if (actor->InOpenToppedTransport && actor->Transporter) {
            auto* carrier=actor->Transporter;
            if (!carrier->TClass || !carrier->House) return {};
            const auto& vehicle=*carrier->TClass;
            const bool allied=carrier->House->Is_Ally(actor->House);
            if ((!vehicle.IsTrainable || vehicle.Experience.PromotePassengers) &&
                (carrier->Veterancy.Is_Elite() || !allied) && type.IsTrainable)
                factor*=vehicle.Experience.Passenger;
            else if (allied && vehicle.Experience.FromPassengers && vehicle.IsTrainable)
                recipient=carrier;
            else return {};
        } else if (type.Gunner) {
            auto* gunner=actor->Cargo.Attached_Object();
            if (gunner && (actor->Veterancy.Is_Elite() || !type.Experience.FromPassengers)) {
                if (!type.Experience.PromotePassengers) return {};
                recipient=gunner;
                factor*=type.Experience.Passenger;
                immediate=true;
            }
        } else if (!type.IsTrainable) {
            if (type.MissileSpawn) recipient=actor->SpawnOwner;
            else if (actor->Fetch_RTTI()==RTTI_BUILDING && actor->CanOccupyFire()) {
                auto& building=static_cast<BuildingClass&>(*actor);
                const int seat=building.FiringOccupantIndex;
                if (seat<0 || seat>=building.Occupants.Count()) return {};
                recipient=building.Occupants[seat];
                immediate=true;
            }
        }
        if (!recipient || !recipient->TClass || !recipient->TClass->IsTrainable || !recipient->House ||
            !recipient->House->Is_Ally(actor->House) || recipient->House->Is_Ally(victim)) return {};

        KillExperience plan;
        // Mind control applies to the launcher when the shot is shared.
        // Apply each multiplier to the original points before truncating.
        auto* owner=recipient->SpawnOwner;
        const bool split=owner && owner->TClass && owner->House &&
            !recipient->TClass->MissileSpawn && owner->TClass->IsTrainable;
        auto* controlled=split ? owner : recipient;
        auto* mind=controlled->MindControlledBy;
        if (mind && mind->TClass && mind->House && !mind->House->Is_Ally(victim)) {
            const auto& rules=mind->TClass->Experience;
            if (rules.MindControlSelf>0 && (!mind->CaptureManager ||
                !mind->House->Is_Ally(controlled->GetOriginalOwner())))
                plan.controller={mind,Grant::Whole(points*(factor*rules.MindControlSelf))};
            factor*=rules.MindControlVictim;
        }
        if (split) {
            const auto& rules=owner->TClass->Experience;
            if (!owner->House->Is_Ally(victim))
                plan.launcher={owner,Grant::Whole(points*(factor*rules.SpawnOwner))};
            factor*=rules.Spawn;
        }
        plan.shooter={recipient,Grant::Whole(points*factor)};
        plan.immediate=immediate;
        return plan;
    }

    template<class Award,class Promote>
    void Apply(Award award,Promote promote) const {
        if (controller.base) award(*controller.recipient,controller);
        if (launcher.base) award(*launcher.recipient,launcher);
        if (shooter.base) award(*shooter.recipient,shooter);
        // Even a sub-point share refreshes an occupant's previous promotion.
        if (immediate) promote(*shooter.recipient);
    }
};
}
