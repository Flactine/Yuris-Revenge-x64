// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay_orders.h"
#include "queue.h"

static void SpawnReplayOrderChecks()
{
    using YR::Spawn::Replay::Inject;
    HouseTypeClass country("RPLTEST");
    HouseClass owner(&country);
    owner.IsHuman = true;
    auto* savedPlayer = PlayerPtr;
    const auto savedSession = Session.Type;
    const auto savedSpeed = Options.GameSpeed;
    const auto savedAbort = PlayerAborts;
    PlayerPtr = &owner;
    Session.Type = GAME_SKIRMISH;
    EventClass order;
    memset(&order, 0, sizeof order);
    order.ID = static_cast<char>(owner.HeapID);
    order.Frame = Frame;
    order.Type = EventClass::DESTRUCT;
    OutList.Add(order);
    DoList.Add(order);
    Check(Inject({}) && !owner.IsToDie && !OutList.Count && !DoList.Count, "empty playback tick discards live orders");

    EventClass pair[] = {order, order};
    auto& bad = pair[1];
    auto rejected = [&] { return !Inject(pair) && !owner.IsToDie && !DoList.Count; };
    bad.Type = EventClass::ADDPLAYER;
    Check(rejected(), "reject pointer orders before any recorded commands execute");
    bad.Type = EventClass::TIMING;
    Check(rejected(), "reject network orders");
    bad.Type = EventClass::ALLY;
    bad.Data.General.Value = Houses.Count();
    Check(rejected(), "reject out-of-range ally");
    bad.Type = EventClass::PRODUCE;
    bad.Data.Specific.Type = RTTI_UNITTYPE;
    bad.Data.Specific.ID = UnitTypes.Count();
    Check(rejected(), "reject out-of-range production type");
    bad.Type = EventClass::SPECIAL_PLACE;
    bad.Data.Special.ID = owner.SuperWeapon.Count();
    Check(rejected(), "reject out-of-range superweapon");
    bad = order;
    bad.Type = EventClass::ANIMATION;
    bad.Data.Anim.What = static_cast<AnimType>(AnimTypes.Count());
    bad.Data.Anim.Owner = HOUSE_NONE;
    Check(rejected(), "reject nonexistent animation type");
    bad = order;
    bad.Type = EventClass::MEGAMISSION;
    bad.Data.MegaMission.Whom.RTTI = RTTI_ABSTRACT;
    bad.Data.MegaMission.Whom.ID = 0x123456;
    bad.Data.MegaMission.Mission = MISSION_MOVE;
    bad.Data.MegaMission.Destination.RTTI = RTTI_CELL;
    bad.Data.MegaMission.Destination.ID = MAP_CELL_H * 1000;
    Check(rejected(), "reject encoded off-map destinations");
    bad = order;
    bad.ID = -1;
    Check(rejected(), "reject missing command owner");
    bad = order;
    bad.Frame++;
    Check(rejected(), "reject commands for another tick");
    bad = order;
    bad.IsExecuted = true;
    Check(rejected(), "reject commands marked executed");

    EventClass local[] = {order, order, order, order};
    local[0].Type = EventClass::EXIT;
    local[1].Type = EventClass::SAVEGAME;
    local[2].Type = EventClass::OPTIONS;
    local[3].Type = EventClass::GAMESPEED;
    Options.GameSpeed = 4;
    PlayerAborts = false;
    Check(Inject(local) && !PlayerAborts && Options.GameSpeed == 4 && !owner.IsToDie, "ignore recorded UI and speed changes");
    Session.Type = GAME_IPX;
    Check(!Inject({&order, 1}) && !owner.IsToDie, "refuse injection into live network sessions");
    Session.Type = GAME_NORMAL;
    Check(Inject({&order, 1}) && owner.IsToDie && !DoList.Count, "dispatch valid campaign command via normal executor");
    Options.GameSpeed = savedSpeed;
    PlayerAborts = savedAbort;
    PlayerPtr = savedPlayer;
    Session.Type = savedSession;
}
