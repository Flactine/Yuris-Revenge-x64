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
    CHECK(W3::Plan(event3,request3,flags3) && request3.strength==31 && flags3==5);
    CHECK(request3.owner.id==player.Fetch_ID() && request3.type.index==scrap.Fetch_Heap_ID() &&
        request3.facing==123 && request3.offset_x==7 && request3.offset_y==-9);
    CHECK(!W3::Plan(event3,request3,flags3));
    CHECK(!W3::KeepInactive(lost));
    lost.Deactivated=true;
    CHECK(W3::KeepInactive(lost));
    lost.IsInLimbo=true;
    CHECK(!W3::KeepInactive(lost));
    lost.Deactivated=false;
    YR_TechnoRefV1 empty3=event3.actor;
    request3.strength=0;
    CHECK(B::PlaceWreck(request3,&empty3)!=1 && !empty3.registration);
}
