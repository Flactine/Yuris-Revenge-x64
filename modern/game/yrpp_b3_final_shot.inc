// SPDX-License-Identifier: GPL-3.0-or-later
{
    Shot sampled;
    projectile.IsFueled=false;
    sampled.Construct(&projectile,&tile,&actor,174,&wh,20,false);
    sampled.IsActive=true;
    probe->pulse(44045,2,nullptr);
    const auto beforeLaunch=Scen->RandomNumber.Diagnostic_State_Hash();
    CHECK(sampled.Unlimbo(origin,TVelocity3D<double>(20.,0.,0.)));
    const auto beforeMove=Scen->RandomNumber.Diagnostic_State_Hash();
    CHECK(beforeLaunch!=beforeMove && sampled.Velocity.X>=0. && sampled.Velocity.X<=1.);
    sampled.AI();
    CHECK(!sampled.retired && sampled.PositionCoord.X==origin.X+19);
    CHECK(Scen->RandomNumber.Diagnostic_State_Hash()!=beforeMove);
    probe->pulse(0,0,nullptr);
    projectile.IsFueled=true;
    sampled.Range=5;
    sampled.AI();
    CHECK(sampled.retired==1 && sampled.Range==0);
    Map.Remove(&sampled);
    std::puts("B3 sampled launch, segment and native fuel OK");
}
