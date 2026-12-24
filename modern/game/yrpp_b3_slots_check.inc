// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Slots3=GameExtensions::Battle::Slots;
    CCINIClass config3;
    InfantryTypeClass carrier3("B_B3_SLOTS");
    CHECK(config3.Put_String("B_B3_SLOTS","WeaponCount","4"));
    CHECK(config3.Put_String("B_B3_SLOTS","MultiWeapon","yes"));
    carrier3.Read_Gunner_Modes(config3);
    CHECK(carrier3.WeaponCount==4 && !carrier3.HasMultipleTurrets() && carrier3.GunnerModes);
    Trooper rifle3;
    rifle3.Class=&carrier3;
    rifle3.House=&player;
    rifle3.IsActive=true;
    rifle3.IsInLimbo=false;
    rifle3.Strength=100;
    CHECK(!rifle3.Is_Valid_Weapon_Index(3));
    carrier3.Weapons[2].Weapon=&airGun;
    carrier3.Weapons[3].Weapon=&airGun;
    CHECK(rifle3.Is_Valid_Weapon_Index(3) && !rifle3.Is_Valid_Weapon_Index(4));
    CHECK(!Slots3::UsesSecondary(rifle3,2) && Slots3::UsesSecondary(rifle3,3));
    rifle3.IsInLimbo=true;
    CHECK(Slots3::UsesSecondary(rifle3,2));
    CHECK(config3.Put_String("B_B3_SLOTS","WeaponCount","2"));
    carrier3.Read_Gunner_Modes(config3);
    CHECK(!rifle3.Is_Valid_Weapon_Index(2) && rifle3.Is_Valid_Weapon_Index(1));
    CHECK(!carrier3.Weapons[2].Weapon && !carrier3.Weapons[3].Weapon);
    CCINIClass overlay3;
    carrier3.Read_Gunner_Modes(overlay3);
    CHECK(carrier3.NumberedWeapons);
    carrier3.Weapons[0].Weapon=&airGun;
    carrier3.EliteWeapons[1].Weapon=&airGun;
    CHECK(overlay3.Put_String("B_B3_SLOTS","MultiWeapon","no"));
    carrier3.Read_Gunner_Modes(overlay3);
    CHECK(!carrier3.NumberedWeapons && !carrier3.Weapons[0].Weapon && !carrier3.EliteWeapons[1].Weapon);
}
