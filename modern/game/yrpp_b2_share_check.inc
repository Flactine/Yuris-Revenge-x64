// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace S25=GameExtensions::Battle::SharedOrders;
    CHECK(S25::Grant(&player,nullptr,771) && !S25::Grant(&player,nullptr,772));
    CHECK(!S25::Grant(&player,nullptr,-1) && !S25::Grant(&player,nullptr,770));
    CHECK(!S25::SameOwner(1,2) && S25::SameOwner(4,4) && !S25::SameOwner(0,0));
    EventClass wire25{};
    auto& m25=wire25.Data.MegaMission;
    m25.Target.RTTI=RTTI_NONE;
    m25.Destination.RTTI=RTTI_CELL;
    m25.Mission=MISSION_MOVE;
    S25::Stamp(m25,77);
    CHECK(S25::Format(m25));
    // Raw replay records carry the complete payload. The packed run
    // replaces only Whom on subsequent units.
    decltype(wire25.Data.MegaMission) decoded25{};
    std::memcpy(&decoded25,&m25,sizeof(m25));
    decoded25.Whom.ID=42;
    CHECK(S25::Format(decoded25) && decoded25.Follow.ID==77);
    CHECK(S25::Format(m25) && m25.Follow.ID==77);
    S25::ClearStamp(decoded25);
    CHECK(!S25::Format(decoded25) && m25.Follow.ID==77 && m25.IsPlanningEvent==6);
    m25.Mission=MISSION_UNLOAD;
    CHECK(!S25::Format(m25));
    m25.Mission=MISSION_GUARD;
    CHECK(!S25::Format(m25));
    m25.Destination.RTTI=RTTI_NONE;
    CHECK(S25::Format(m25));
    m25.Mission=MISSION_ATTACK;
    CHECK(!S25::Format(m25));
    m25.Target.RTTI=RTTI_ABSTRACT;
    CHECK(S25::Format(m25));
    m25.Mission=MISSION_GUARD_AREA;
    m25.Target.RTTI=RTTI_CELL;
    CHECK(S25::Format(m25));
    m25.Follow.ID=-1;
    CHECK(!S25::Format(m25));
}
