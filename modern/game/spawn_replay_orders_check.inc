// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay_orders.h"
#include "game/common_sync_report.h"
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
    // Start with identical state and compare one normal network sample with
    // both the sampled and unsampled paths. No network or map assets required.
    using YR::Spawn::Replay::AdvanceNetwork;
    const auto initialRandom = Scen->RandomNumber;
    const auto savedCRC = DAT_00AC51FC;
    const auto savedRandomWord = DAT_00AFA26C;
    const auto savedDebug = Game::EnableMPSyncDebug;
    const int savedFrame = Frame;
    Game::EnableMPSyncDebug = 0;
    Frame = 0;
    Compute_Game_CRC();
    const auto crc = DAT_00AC51FC;
    const auto advancedHash = Scen->RandomNumber.Diagnostic_State_Hash();
    namespace Report = YR::Common::SyncReport;
    const auto ordinary = Report::latest;
    const auto generation = YR::Common::Scenario().generation;
    char line[192];
    Check(ordinary.Format(line, sizeof(line), generation, 0) && ordinary.crc == crc &&
        ordinary.random == DAT_00AFA26C && std::strstr(line, " modules=") && std::strstr(line, " variables="),
        "ordinary sync report retains the exact sampled CRC and random word");
    Check(!ordinary.Format(line, 8, generation, 0) && !line[0] &&
        !ordinary.Format(line, sizeof(line), generation + 1, 0) &&
        !ordinary.Format(line, sizeof(line), generation, 256) &&
        Scen->RandomNumber.Diagnostic_State_Hash() == advancedHash && DAT_00AC51FC == crc,
        "truncated, stale and cross-game diagnostics leave CRC and random stream intact");
    Scen->RandomNumber = initialRandom;
    Game::EnableMPSyncDebug = 1;
    Compute_Game_CRC();
    const auto& history = Report::history[0];
    Check(history.Format(line, sizeof(line), generation, 0) && history.crc == crc &&
        history.random == ordinary.random && DAT_00AC51FC == crc &&
        Scen->RandomNumber.Diagnostic_State_Hash() == advancedHash,
        "debug history and ordinary network sampling have identical CRC and random consumption");
    Game::EnableMPSyncDebug = 0;
    Scen->RandomNumber = initialRandom;
    Check(AdvanceNetwork(crc) && Scen->RandomNumber.Diagnostic_State_Hash() == advancedHash,
        "IPX replay checks frame zero with normal network random draws");
    Scen->RandomNumber = initialRandom;
    Frame = 255;
    DAT_00AC51FC = crc ^ 1;
    Check(AdvanceNetwork(crc) && Scen->RandomNumber.Diagnostic_State_Hash() == advancedHash &&
        DAT_00AC51FC == (crc ^ 1), "non-sample ticks advance random twice without rebuilding CRC");
    Frame = 256;
    Scen->RandomNumber = initialRandom;
    Check(!AdvanceNetwork(crc ^ 1) && DAT_00AC51FC == crc, "IPX replay rejects mismatched periodic CRC");
    Frame = savedFrame;
    Scen->RandomNumber = initialRandom;
    DAT_00AC51FC = savedCRC;
    DAT_00AFA26C = savedRandomWord;
    Game::EnableMPSyncDebug = savedDebug;

    const int players = Session.NumPlayers;
    Session.NumPlayers = 3;
    HouseClass peer(&country), dropped(&country);
    peer.IsHuman = dropped.IsHuman = true;
    const auto oldRate = Session.FrameSendRate;
    const auto oldAhead = Session.MaxAhead;
    const auto oldDesired = Session.DesiredFrameRate;
    EventClass timing = order;
    timing.Type = EventClass::TIMING;
    timing.Data.Timing = {60, 15, 5};
    Check(!Inject({&timing, 1}) && Inject({&timing, 1}, true) && Session.MaxAhead == 15 &&
        Session.FrameSendRate == 5 && Session.DesiredFrameRate == 60,
        "restore effective network timing only for multiplayer recordings");
    timing.Data.Timing.FrameSendRate = 0;
    Check(!Inject({&timing, 1}, true) && Session.FrameSendRate == 5,
        "reject unsafe network timing before changing the session");
    Session.MaxAhead = oldAhead;
    Session.FrameSendRate = oldRate;
    Session.DesiredFrameRate = oldDesired;
    EventClass remote = order;
    remote.ID = static_cast<char>(peer.HeapID);
    EventClass leave = remote;
    leave.Type = EventClass::EXIT;
    EventClass remove = order;
    remove.Type = EventClass::REMOVEPLAYER;
    remove.Data.General.Value = dropped.HeapID;
    Check(!Inject({&remove, 1}) && !dropped.IsToDie, "campaign and skirmish recordings cannot remove players");
    EventClass corrupt[] = {leave, remove};
    corrupt[1].Data.General.Value = Houses.Count();
    Check(!Inject(corrupt, true) && !peer.IsGiverUpper && Session.NumPlayers == 3 && !DoList.Count,
        "invalid remote removal rejects the whole tick before a quit");
    EventClass transport[] = {remote, order, remote, order};
    transport[0].Type = EventClass::ABOUT_TO_EXIT;
    transport[1].Type = EventClass::FALLBACK_HOST;
    transport[2].Type = EventClass::LATENCYFUDGE;
    transport[3].Type = EventClass::MESSAGE;
    Check(Inject(transport, true) && !PlayerAborts && !OutList.Count && !DoList.Count &&
        !owner.IsToDie && !peer.IsToDie, "IPX playback ignores migration, routing and chat control events");
    EventClass tick[] = {remote, remove, remove};
    Check(Inject(tick, true) && peer.IsToDie && !owner.IsToDie && dropped.IsToDie &&
        dropped.LostConnection && Session.NumPlayers == 2, "replay concurrent player commands and deduplicate disconnects");
    EventClass quits[] = {leave, local[0]};
    Check(Inject(quits, true) && peer.IsGiverUpper && owner.IsGiverUpper && !PlayerAborts &&
        peer.IsHuman && Session.NumPlayers == 1 && !OutList.Count, "IPX exits neither abort the viewer nor create an AI");
    Session.NumPlayers = players;
    Session.Type = GAME_IPX;
    Check(!Inject({&order, 1}) && !Inject({&order, 1}, true) && !AdvanceNetwork(crc) && !owner.IsToDie,
        "refuse injection into live network sessions");
    Session.Type = GAME_NORMAL;
    Check(Inject({&order, 1}) && owner.IsToDie && !DoList.Count, "dispatch valid campaign command via normal executor");
    Options.GameSpeed = savedSpeed;
    PlayerAborts = savedAbort;
    PlayerPtr = savedPlayer;
    Session.Type = savedSession;
}
