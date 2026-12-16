// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_combat.h"

namespace YR::Common::Combat::Engine {
// An unregistered legacy fixture has no identity to validate. Registered
// objects must still have the same registration after a mutating callback.
struct Identity {
    int id = 0;
    unsigned long long registration = 0;
    explicit Identity(const ObjectClass* object = nullptr) {
        if (!object || (id = object->Fetch_ID()) <= 0) return;
        const auto* node = TargetTracker.Find_Index(id);
        if (node && node->Data == object) registration = node->Registration;
    }
    bool Matches(const ObjectClass* object) const {
        if (!registration) return true;
        const auto* node = TargetTracker.Find_Index(id);
        return node && node->Registration == registration && node->Data == object;
    }
};
// Raw assignment preserves the caller's rounding, over-heal and death rules.
inline HealthChange SetHealth(ObjectClass& object, int value, Change reason = Change::Set) {
    const int previous = object.Strength;
    object.Strength = value;
    return {previous, value, reason};
}

inline HealthChange Heal(ObjectClass& object, unsigned amount, int maximum, Change reason = Change::Heal) {
    const auto value = static_cast<long long>(object.Strength) + amount;
    return SetHealth(object, value > maximum ? maximum : int(value), reason);
}

inline void CommitShot(TechnoClass& shooter, int cost) {
    if (cost == 1) shooter.Reduce_Ammunition();
    else if (shooter.Fetch_RTTI() != RTTI_AIRCRAFT) shooter.Spend_Ammo(cost);
}

// Capture deliberately runs the legacy loss statistics without consuming
// the victim's eventual death. Only the matching call can claim this scope.
inline TechnoClass* captureLoss = nullptr;
struct CaptureLoss {
    TechnoClass* previous = captureLoss;
    explicit CaptureLoss(TechnoClass& object) { captureLoss = &object; }
    ~CaptureLoss() { captureLoss = previous; }
};
inline bool BeginSettlement(TechnoClass& victim, bool uncredited) {
    if (uncredited && captureLoss == &victim) {
        captureLoss = nullptr;
        return true;
    }
    if (victim.DestructionSettled) return false;
    victim.DestructionSettled = true;
    return true;
}

inline void CreditDeath(ObjectClass& victim, TechnoClass* source, HouseClass* killer) {
    // A unit's virtual RegisterDestruction can fire a nested lethal trigger
    // before the capture call reaches TechnoClass. Never lend it capture credit.
    auto* pending = captureLoss;
    captureLoss = nullptr;
    if (killer && (!source || source->House != killer)) victim.Record_The_Kill(killer);
    else victim.RegisterDestruction(source);
    captureLoss = pending;
}
}
