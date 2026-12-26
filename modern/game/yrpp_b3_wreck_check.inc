// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace W3=GameExtensions::Battle::Wreck;
    UnitTypeClass scrap("B_B3_HULK");
    scrap.MaxStrength=60;
    Actor lost;
    lost.Class=&scrap;
    lost.House=&player;
    lost.IsActive=true;
    lost.IsInLimbo=false;
    lost.Strength=0;
    lost.Set_Coord(Coord(origin.X+7,origin.Y-9,origin.Z));
    lost.PrimaryFacing.Set(DirType(0x7b00));
    auto event3=W3::EventFor(lost);
    YR_PlacementV1 request3{};
    int flags3=0;
    CHECK(!W3::Plan(event3,request3,flags3));
    W3::Prepare(lost,&wh,&actor,&computer);
    W3::Prepare(lost,&wh,&actor,&computer);
    auto stale3=event3;
    ++stale3.actor.generation;
    CHECK(!W3::Plan(stale3,request3,flags3));
    // Preparation now consumes the provider choice into a native persistent
    // snapshot. Delayed Limbo must never ask the provider to choose again.
    CHECK(lost.WreckPrepared && lost.WreckPlan[11] && lost.WreckPlan[4]==31 && lost.WreckPlan[5]==5);
    CHECK(lost.WreckPlan[0]==YR_TECHNO_UNIT && lost.WreckPlan[1]==scrap.Fetch_Heap_ID() &&
        lost.WreckPlan[3]==player.Fetch_ID() && lost.WreckPlan[9]==0x7b00 &&
        lost.WreckPlan[6]==origin.X+7 && lost.WreckPlan[7]==origin.Y-9 && lost.WreckPlan[8]==origin.Z);
    CHECK(!W3::Plan(event3,request3,flags3) && lost.WreckPlan[11]);
    CHECK(!W3::KeepInactive(lost));
    lost.Deactivated=true;
    CHECK(!W3::KeepInactive(lost));
    lost.IsWreckage=true;
    CHECK(W3::KeepInactive(lost));
    lost.IsInLimbo=true;
    CHECK(!W3::KeepInactive(lost));
    lost.Deactivated=false;
    YR_TechnoRefV1 empty3=event3.actor;
    request3.struct_size=0;
    CHECK(B::PlaceWreck(request3,&empty3)!=1 && !empty3.registration);
}
