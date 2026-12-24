// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace M3=GameExtensions::Battle::Mount;
    UnitTypeClass config("B_B3_TURRET");
    Actor chassis;
    chassis.Class=&config;
    chassis.House=&player;
    chassis.IsActive=true;
    chassis.IsInLimbo=false;
    chassis.Strength=100;
    chassis.CurrentWeaponNumber=2;
    CHECK(M3::Group(chassis,"other")==config.Selection_Group());
    chassis.CurrentWeaponNumber=1;
    CHECK(!std::strcmp(M3::Group(chassis,"other"),"other"));
    CHECK(M3::Choice(chassis,true,1,0,0,1)==1);
    CHECK(M3::Direction(chassis,DirType(200),1).As_Int()==16384);
    CHECK(M3::Direction(chassis,DirType(200),4).As_Int()==200);
    CHECK(!M3::Choice(chassis,false,2,1,0,1) && M3::Choice(chassis,false,3,0,0,1));
    chassis.IsInLimbo=true;
    CHECK(M3::Choice(chassis,false,3,0,0,1)==0);
}
