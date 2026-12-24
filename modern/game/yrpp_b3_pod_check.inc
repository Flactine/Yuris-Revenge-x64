// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Pod=GameExtensions::Battle::Pod;
    UnitTypeClass podType("B_B3_POD");
    Actor cargo;
    cargo.Class=&podType;
    cargo.House=&player;
    cargo.Strength=100;
    cargo.IsActive=true;
    cargo.IsInLimbo=true;
    CHECK(Pod::Value(cargo,2,500,1,32767)==1200 && Pod::Angle(cargo,0.5)==1.);
    cargo.IsInLimbo=false;
    cargo.Set_Coord(origin);
    CHECK(Pod::Value(cargo,3,15,1,32767)==15 && Pod::Value(cargo,4,6,0,65535)==0);
    CHECK(!Pod::Weapon(cargo,&airGun) && Pod::Value(cargo,11,0,0,1)==1);
    Pod::Effect(cargo,6,&fx,origin);
    CHECK(Anims.Count()==n);
    Pod::Effect(cargo,9,&fx,origin);
    CHECK(Anims.Count()==n+1 && Anims[n]->Type==&smallFx &&
        Anims[n]->AnimationInvoker==&cargo && Anims[n]->OwnerObject==&cargo);
    clearArt();
}
