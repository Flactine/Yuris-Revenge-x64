// SPDX-License-Identifier: GPL-3.0-or-later
#include "beacon.h"
#include "queue.h"
#include "game/spawn_playback.h"
#include "game/spawn_replay_messages.h"


extern BeaconManagerClass BeaconManager;

static void SpawnReplayBeaconChecks()
{
    using namespace YR::Spawn::Replay;
    HouseTypeClass country("RPLBEACON");
    HouseClass owner(&country), enemy(&country);
    const int schemeIndex = ColorSchemes.Count();
    ColorScheme scheme;
    owner.Scheme = enemy.Scheme = schemeIndex;
    owner.IsDefeated = enemy.IsDefeated = false;
    auto* savedPlayer = PlayerPtr;
    const auto savedSession = Session.Type;
    const auto savedObserver = Session.MultiplayerObserver;
    const auto savedPlayback = playback;
    const auto savedSpectator = spectator;
    BeaconClass* savedBeacons[8][3];
    memcpy(savedBeacons, BeaconManager.Beacons, sizeof savedBeacons);
    const int savedCount = BeaconManager.AllocatedCount;
    const int savedPeriod = BeaconManager.RadarBeaconAnimPeriod;
    memset(BeaconManager.Beacons, 0, sizeof BeaconManager.Beacons);
    BeaconManager.AllocatedCount = 0;
    BeaconManager.RadarBeaconAnimPeriod = 0;
    PlayerPtr = &owner;
    Session.Type = GAME_INTERNET; // The live placement path would send and play audio.
    Session.MultiplayerObserver = 0;
    playback = Playback::Offline;
    spectator = false;
    const auto randomHash = Scen->RandomNumber.Diagnostic_State_Hash();
    const auto orderCount = DoList.Count;

    SideRecord record{};
    record.type = YR::Spawn::Replay::SideType::Place;
    record.house = owner.HeapID;
    record.aux = 0;
    record.x = 256;
    record.y = 512;
    PlayBeacon(record);
    auto*& beacon = BeaconManager.Beacons[owner.HeapID][0];
    Check(beacon && BeaconManager.AllocatedCount == 1 && beacon->VisibleToPlayer(),
        "replay places a local beacon without live multiplayer side effects");
    Check(!BeaconManager.RadarBeaconPulsing(), "absent radar animation does not pulse or divide by zero");
    BeaconManager.DrawRadar(nullptr, Rect(0, 0, 0, 0));
    record.type = YR::Spawn::Replay::SideType::Text;
    wchar_t text[128];
    wmemset(text, L'X', 128);
    memcpy(record.text, text, sizeof text);
    PlayBeacon(record);
    Check(beacon && beacon->Text[126] == L'X' && beacon->Text[127] == 0,
        "replay beacon text is bounded and terminated without a source terminator");

    record.type = YR::Spawn::Replay::SideType::Place;
    record.aux = -1;
    PlayBeacon(record);
    Check(BeaconManager.AllocatedCount == 2 && BeaconManager.Beacons[owner.HeapID][1],
        "legacy replay placement selects the next free beacon slot");
    record.aux = 0;
    record.house = enemy.HeapID;
    PlayBeacon(record);
    auto* enemyBeacon = BeaconManager.Beacons[enemy.HeapID][0];
    Check(enemyBeacon && !enemyBeacon->VisibleToPlayer(), "player replay hides enemy beacons");
    spectator = true;
    Check(enemyBeacon && enemyBeacon->VisibleToPlayer(), "replay spectator sees every active beacon");
    spectator = false;
    Session.MultiplayerObserver = 1;
    Check(enemyBeacon && enemyBeacon->VisibleToPlayer(), "live observer sees every active beacon");
    enemy.IsDefeated = true;
    Check(enemyBeacon && !enemyBeacon->VisibleToPlayer(), "observer hides defeated house beacons");
    Session.MultiplayerObserver = 0;

    const int count = BeaconManager.AllocatedCount;
    record.house = -1;
    PlayBeacon(record);
    record.house = 8;
    PlayBeacon(record);
    record.house = owner.HeapID;
    record.aux = 3;
    PlayBeacon(record);
    record.aux = 2;
    record.x = INT_MAX;
    PlayBeacon(record);
    record.x = -1;
    PlayBeacon(record);
    record.x = 256;
    record.z = INT_MIN;
    PlayBeacon(record);
    record.z = 0;
    record.y = MAP_CELL_H * CELL_LEPTON_H;
    PlayBeacon(record);
    Check(BeaconManager.AllocatedCount == count && !BeaconManager.Beacons[owner.HeapID][2],
        "replay rejects invalid beacon houses slots and coordinates before mutation");

    record.type = YR::Spawn::Replay::SideType::Delete;
    record.aux = -1;
    PlayBeacon(record);
    Check(BeaconManager.AllocatedCount == count, "replay deletion rejects an unresolved slot");
    record.aux = 0;
    PlayBeacon(record);
    PlayBeacon(record);
    Check(!beacon && BeaconManager.AllocatedCount == count - 1,
        "replay beacon deletion is safe when repeated");
    Check(Scen->RandomNumber.Diagnostic_State_Hash() == randomHash && DoList.Count == orderCount && !owner.IsToDie,
        "beacon playback preserves simulation RNG and deterministic event queue");

    BeaconManager.Reset();
    memcpy(BeaconManager.Beacons, savedBeacons, sizeof savedBeacons);
    BeaconManager.AllocatedCount = savedCount;
    BeaconManager.RadarBeaconAnimPeriod = savedPeriod;
    PlayerPtr = savedPlayer;
    Session.Type = savedSession;
    Session.MultiplayerObserver = savedObserver;
    playback = savedPlayback;
    spectator = savedSpectator;
}
