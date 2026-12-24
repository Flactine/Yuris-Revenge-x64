// SPDX-License-Identifier: GPL-3.0-or-later
{
    for (int draw : {0,1}) {
        Shot ended;
        probe->pulse(53001,draw,nullptr);
        projectile.IsFueled=!draw;
        ended.Construct(&projectile,&tile,&actor,177,&wh,20,false);
        ended.IsActive=true;
        CHECK(ended.Unlimbo(origin,TVelocity3D<double>(20.,0.,0.)));
        ended.Range=5;
        const auto oldSeed=Scen->RandomNumber.Diagnostic_State_Hash();
        ended.AI();
        CHECK(ended.retired==1 && ended.PositionCoord.X==origin.X+(draw ? 27 : 5));
        CHECK(ended.ImpactClipped==!draw);
        CHECK((oldSeed!=Scen->RandomNumber.Diagnostic_State_Hash())==bool(draw));
        CHECK(B::UnitRule(YR_B_RULE_PURSUIT,actor,nullptr,0,0,1)==1);
        Map.Remove(&ended);
    }
    projectile.IsFueled=true;
    probe->pulse(53002,1,nullptr);
    CHECK(B::Scene(YR_B_PROJECTILE_PALETTE,YR_B_PROJECTILE,0,0,{},{},0,0,1)==1);
    probe->pulse(53002,2,nullptr);
    CHECK(!B::Scene(YR_B_PROJECTILE_PALETTE,YR_B_PROJECTILE,0,0,{},{},0,0,1));
    probe->pulse(0,0,nullptr);
    std::puts("B3 accepted endpoints, sampled terminal, clipping and palette bounds OK");
}
