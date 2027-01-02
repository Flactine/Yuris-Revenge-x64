// SPDX-License-Identifier: GPL-3.0-or-later
#include "_weapon.h"
#include "_warhead.h"
#include "weapon.h"
#include "warhead.h"

void Read_Weapon_Layer(CCINIClass&);

static void CheckShieldWeapons(bool provider)
{
    CCINIClass base,map;
    auto* previous=RuleINI;
    RuleINI=&base;
    WarheadTypeClass impact("P6_AUTO_WH");
    WeaponTypeClass listed("P6_AUTO_KNOWN");
    const int weapons=Weapons.Count(),warheads=Warheads.Count();
    base.Put_String("ShieldTypes","1","P6_AUTO_S");
    base.Put_String("ShieldTypes","2","P6_AUTO_EXTRA");
    base.Put_String("P6_AUTO_S","Strength","100");
    base.Put_String("P6_AUTO_S","BreakWeapon","P6_AUTO_SHOT");
    base.Put_String("P6_AUTO_S","Respawn.Weapon","P6_AUTO_RECOVER");
    base.Put_String("P6_AUTO_EXTRA","Strength","100");
    base.Put_String("P6_AUTO_EXTRA","BreakWeapon","p6_auto_known");
    base.Put_String("P6_AUTO_KNOWN","Damage","3");
    base.Put_String("P6_AUTO_SHOT","Damage","13");
    base.Put_String("P6_AUTO_SHOT","Warhead","P6_AUTO_WH");
    base.Put_String("P6_AUTO_WH","Shield.BreakWeapon","P6_AUTO_OVERRIDE");
    base.Put_String("P6_AUTO_WH","Shield.Respawn.Weapon","P6_AUTO_RECOVER");
    base.Put_String("P6_AUTO_OVERRIDE","Damage","23");
    base.Put_String("P6_AUTO_OVERRIDE","Warhead","P6_AUTO_CHAIN");
    base.Put_String("P6_AUTO_CHAIN","CellSpread","2");
    base.Put_String("P6_AUTO_CHAIN","Shield.BreakWeapon","P6_AUTO_SHOT");
    base.Put_String("P6_AUTO_RECOVER","Damage","33");
    base.Put_String("P6_AUTO_MAP","Damage","43");
    base.Put_String("P6_AUTO_MAP","ROF","7");
    base.Put_String("P6_NOT_A_SHIELD","BreakWeapon","P6_AUTO_RECOVER");
    const auto mode=Session.Type;
    Session.Type=GAME_IPX;
    Read_Weapon_Layer(base);
    Session.Type=mode;
    Verify(Weapons.Count()==weapons && Warheads.Count()==warheads && listed.Attack==3,
        "offline-only shield registration leaves the network type registries unchanged");
    Read_Weapon_Layer(base);
    Verify(listed.Attack==3 && Weapons.Count()==weapons+(provider?2:0) &&
        Warheads.Count()==warheads+int(provider) &&
        WeaponTypeClass::From_Name("P6_AUTO_RECOVER")==WEAPON_NONE,
        "shield declarations deduplicate native weapons and leave respawn references lookup-only");
    if (provider) {
        auto* shot=Weapons[weapons];
        auto* reply=Weapons[weapons+1];
        Verify(shot->Attack==13 && shot->WarheadPtr==&impact && reply->Attack==23 &&
            reply->WarheadPtr==Warheads[warheads] && reply->WarheadPtr->SpreadFactor==2,
            "unlisted shield and warhead break weapons load their native dependencies once");
    }
    map.Put_String("P6_AUTO_S","BreakWeapon","P6_AUTO_MAP");
    map.Put_String("P6_AUTO_WH","Shield.BreakWeapon","P6_AUTO_LOCAL");
    map.Put_String("P6_AUTO_MAP","ROF","9");
    map.Put_String("P6_AUTO_LOCAL","Damage","53");
    Read_Weapon_Layer(map);
    Verify(Weapons.Count()==weapons+(provider?4:0) && (!provider ||
        (Weapons[weapons+2]->Attack==43 && Weapons[weapons+2]->ROF==9 && Weapons[weapons+3]->Attack==53)),
        "map-only break overrides use base definitions without repeating the shield list");
    while (Weapons.Count()>weapons) delete Weapons[Weapons.Count()-1];
    while (Warheads.Count()>warheads) delete Warheads[Warheads.Count()-1];
    RuleINI=previous;
}
