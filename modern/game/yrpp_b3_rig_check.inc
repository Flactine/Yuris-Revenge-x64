// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace R3=GameExtensions::Battle::Rig;
    UnitTypeClass cruiser("B_B3_RIG");
    cruiser.IsTurretEquipped=true;
    Actor hull;
    hull.Class=&cruiser;
    hull.House=&player;
    hull.IsActive=true;
    hull.IsInLimbo=false;
    hull.Strength=100;
    CHECK(R3::Picture(hull)==514);
    const auto offset3=R3::Muzzle(hull,0);
    CHECK(offset3.x==24 && !offset3.y && offset3.z==9 && offset3.lateral==7);
    Matrix3D base3;
    base3.Make_Identity();
    int parts3=0;
    R3::Draw(hull,514,true,true,base3,1.f,[&](bool barrel,const Matrix3D&) {
        parts3=parts3*10+(barrel ? 2 : 1);
    });
    CHECK(parts3==122122);
    CHECK((R3::Direction(hull,nullptr,DirType(200),17).As_Int()&65535)==32768);
    CHECK(R3::Direction(hull,nullptr,DirType(200),18).As_Int()==200);
    hull.BurstIndex=3;
    CHECK(!R3::Muzzle(hull,0).z);
    hull.BurstIndex=4;
    CHECK(!R3::Picture(hull));
    hull.IsInLimbo=true;
    CHECK(!R3::Muzzle(hull,0).lateral);
}
