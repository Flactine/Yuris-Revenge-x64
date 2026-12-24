// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace L25=GameExtensions::Battle::SharedOrders;
    auto senderStorage25=std::make_unique<HouseStorage>(country);
    auto ownerStorage25=std::make_unique<HouseStorage>(country);
    auto& sender25=senderStorage25->value;
    auto& owner25=ownerStorage25->value;
    sender25.IsStarted=owner25.IsStarted=sender25.IsHuman=true;
    sender25.Add_Starting_Allies(owner25.Spy_Mask());
    UnitTypeClass chassis25("B_SHARE25");
    chassis25.IsSelectable=true;
    Actor ally25;
    ally25.Class=&chassis25;
    ally25.House=&owner25;
    ally25.IsInLimbo=false;
    ally25.IsActive=true;
    ally25.Strength=100;
    auto grant25=[&](bool enable) {
        auto e=B::Native(YR_B_ECONOMY,0,&owner25,enable ? &ally25 : nullptr);
        e.kind=YR_B_ECON_SHARE;
        e.instance=-403;
        e.position.x=sender25.HeapID;
        B::Reduce(e,0,1);
    };
    const auto session25=Session.Type;
    auto* local25=PlayerPtr;
    PlayerPtr=&sender25;
    Session.Type=GAME_SKIRMISH;
    grant25(true);
    CHECK(!L25::Permitted(ally25,&sender25));
    owner25.Add_Starting_Allies(sender25.Spy_Mask());
    CHECK(L25::Permitted(ally25,&sender25) && !L25::Permitted(ally25,&owner25));
    CHECK(!L25::Allowed(ally25,&sender25,MISSION_UNLOAD,nullptr,nullptr));
    CHECK(L25::Allowed(ally25,&sender25,MISSION_GUARD,nullptr,nullptr));
    TargetClass empty25;
    CHECK(!OutList.Count && Queue_Mission(TargetClass(&ally25),MISSION_GUARD,empty25,empty25));
    const auto sent25=OutList.First();
    OutList.Next();
    CHECK(sent25.ID==sender25.HeapID && sent25.Type==EventClass::MEGAMISSION &&
          L25::Format(sent25.Data.MegaMission) && sent25.Data.MegaMission.Whom.As_Techno()==&ally25 &&
          L25::SameOwner(sent25.Data.MegaMission.Follow.ID,owner25.Fetch_ID()));
    ally25.EMPLockRemaining=3;
    CHECK(!L25::Allowed(ally25,&sender25,MISSION_GUARD,nullptr,nullptr));
    ally25.EMPLockRemaining=0;
    ally25.House=&player;
    CHECK(!L25::SameOwner(sent25.Data.MegaMission.Follow.ID,ally25.House->Fetch_ID()));
    ally25.House=&owner25;
    grant25(false);
    CHECK(!L25::Allowed(ally25,&sender25,MISSION_GUARD,nullptr,nullptr));
    CHECK(!Queue_Mission(TargetClass(&ally25),MISSION_GUARD,empty25,empty25) && !OutList.Count);
    PlayerPtr=local25;
    Session.Type=session25;
}
