// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_contract.h"
#include <climits>
#include "objtype.h"

namespace YR::Common::Combat {
struct Health {
    int current, maximum;
    double Ratio() const { return maximum ? double(current) / maximum : 0.; }
};

inline Health ReadHealth(const ObjectClass& object) {
    if (!YR::Common::Detail::OnThread()) return {};
    const auto* type = object.Class_Of();
    return {object.Strength, type ? type->MaxStrength : 0};
}

enum class Change { Set, Repair, Heal, Damage };
struct HealthChange {
    int before, after;
    Change reason;
    long long Delta() const { return static_cast<long long>(after) - before; }
    bool Lost() const { return after < before; }
    bool Fatal() const { return before > 0 && after == 0 && reason == Change::Damage; }
};

[[nodiscard]] inline CommandResult SetHealth(TechnoRef subject, int value, HealthChange& change) {
    if (!YR::Common::Detail::WriteAccess() || !CommandsAllowed()) return CommandResult::WrongPhase;
    const auto target = Resolve(subject);
    if (!target.object) return CommandResult::InvalidReference;
    const auto hp = ReadHealth(*target.object);
    if (!target.object->IsActive || hp.current <= 0 || value <= 0 || value > hp.maximum ||
        target.object->DestructionSettled)
        return CommandResult::ConditionFailed;
    change = {hp.current, value, Change::Set};
    const_cast<TechnoClass*>(target.object)->Strength = value;
    return CommandResult::Executed;
}

enum Disable : unsigned { Emp = 1, Driver = 2, Operator = 4, Power = 8, Inactive = 16 };
namespace Detail {
inline unsigned DisableFlags(const TechnoClass& object) {
    return (object.EMPLockRemaining ? Emp : 0u) | (object.DriverKilled ? Driver : 0u) |
        (object.OperatorDeactivated ? Operator : 0u) | (object.PowerDeactivated ? Power : 0u) |
        (object.Deactivated ? Inactive : 0u);
}

}

inline unsigned DisabledBy(const TechnoClass& object) {
    return YR::Common::Detail::OnThread() ? Detail::DisableFlags(object) : 0u;
}

struct Status {
    int remainingLevels;
    float experience;
    CloakType cloak;
    unsigned disabledBy;
    bool HiddenOrCloaking() const { return cloak == CLOAKED || cloak == CLOAKING; }
};
inline Status ReadStatus(const TechnoClass& object) {
    if (!YR::Common::Detail::OnThread()) return {};
    return {object.Veterancy.Remaining_Levels(), object.Veterancy.Experience, object.Cloak, Detail::DisableFlags(object)};
}

struct Impact {
    ResultType result;
    HealthChange health;
    bool DealtDamage() const { return result != RESULT_NONE && health.Lost(); }
    bool Survived() const { return result != RESULT_ALREADY_DESTROYED && result != RESULT_DESTROYED && health.after > 0; }
};

}
