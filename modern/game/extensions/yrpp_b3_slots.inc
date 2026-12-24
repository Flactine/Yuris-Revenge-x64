// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_special.inc"
namespace GameExtensions::Battle::Slots {
// Never infer a turret from an extra weapon. Read the actual equipped
// slot, including the elite fallback, only after checking its storage.
inline bool Extra(const TechnoClass& t,int slot) {
    if (slot<2 || slot>=TechnoTypeClass::MAX_WEAPONS || !t.TClass ||
        !t.TClass->NumberedWeapons || slot>=t.TClass->WeaponCount || !t.TClass->GunnerModes) return false;
    const auto* data=t.Get_Class_Weapon_Data(slot);
    return data && data->Weapon;
}
inline bool UsesSecondary(const TechnoClass& t,int slot) {
    const bool original=slot!=0;
    if (!Enabled(YR_B_SPECIAL_RULE) || !t.TClass || !t.TClass->NumberedWeapons || !t.TClass->GunnerModes ||
        unsigned(slot)>=unsigned(t.TClass->WeaponCount) || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS)
        return original;
    const auto* data=t.Get_Class_Weapon_Data(slot);
    return data && data->Weapon ?
        Special::RuleValue(t,21,original,0,1,t.TarCom,data->Weapon,slot)!=0 : original;
}
}
