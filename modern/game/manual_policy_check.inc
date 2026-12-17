// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/techno_policy.h"
#include "building.h"
#include "session.h"
#include "game/extensions/rules_session.h"
#include "game/recording_rules.h"
#include "persistence/policy_block.h"

static void CheckWoDPolicy(const std::filesystem::path& directory)
{
    using namespace GameExtensions;
    // Optional sibling INIs when the fixture uses the WoD install.
    const auto sample = [&](const char* file, const char* id, unsigned flag) {
        std::ifstream source(directory/file,std::ios::binary);
        if (!source) return;
        std::string text{std::istreambuf_iterator<char>(source),std::istreambuf_iterator<char>()};
        BufferStraw stream(text.data(),int(text.size()));
        CCINIClass ini;
        Verify(ini.Load(stream,false),file);
        auto* original = RuleINI;
        RuleINI = &ini;
        UnitTypeClass unit(id);
        ConfigureScenarioDisplay(nullptr);
        Verify(TechnoFlag(&unit,flag),id);
        ClearScenarioDisplay();
        RuleINI = original;
    };
    const auto prior = Session.Type;
    Session.Type = GAME_SKIRMISH;
    sample("soviet.ini","QLTKE",PH_NO_MANUAL_MOVE);
    sample("allies.ini","SHAD_Hover",PH_DEPLOY_SKIP_PASSENGER_UNLOAD);
    sample("yuri.ini","AV14_Hover",PH_DEPLOY_SKIP_PASSENGER_UNLOAD);
    Session.Type = prior;
}

static void CheckManualPolicy(HouseClass& player)
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    const bool human = player.IsHuman;
    const bool controlled = player.IsPlayerControl;
    Session.Type = GAME_NORMAL;
    player.IsHuman = true;
    player.IsPlayerControl = false;

    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    UnitTypeClass type("P4CARRIER");
    BuildingTypeClass factory("P4FACTORY");
    factory.UndeploysInto = &type;
    type.MaxPassengers = 2;
    type.DistributedFire = true;
    UnitClass unit;
    unit.Class = &type;
    unit.House = &player;
    BuildingClass site;
    site.Class = &factory;
    site.House = &player;
    Verify(unit.Can_Player_Move() && site.Can_Player_Move(), "manual movement allowed before policy configuration");
    rules.Put_String(type.Name(), "NoManualMove", "yes");
    rules.Put_String(type.Name(), "NoManualEject", "yes");
    rules.Put_String(type.Name(), "NoAutoFire.AI", "yes");
    rules.Put_String(factory.Name(), "NoManualMove", "yes");
    ConfigureScenarioDisplay(&map);
    const auto base = TechnoRules();
    Verify(base.semantics == 1 && base.types >= 2 && base.digest &&
        (base.features & PH_NO_MANUAL_MOVE), "techno summary includes enabled features");
    ClearScenarioDisplay();
    map.Put_String(type.Name(),"NoManualMove","TRUE");
    map.Put_String(type.Name(),"CameoPriority","77");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoRules() == base, "same effective rules and changed display options keep the digest");
    NativeSave::PolicyBlock snapshot;
    Verify(NativeSave::CapturePolicy(snapshot) && snapshot.header.semantics == 1 &&
        NativeSave::MatchesPolicyTypes(snapshot) && snapshot.ValidEntries(), "save active type rules");
    {
        ILockBytesPtr memory;
        IStoragePtr file;
        NativeSave::PolicyBlock loaded;
        Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
            SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)),
            "create isolated save container");
        Verify(snapshot.Write(file) && !loaded.Read(file,0) && loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
            loaded.ValidEntries() && NativeSave::MatchesPolicyTypes(loaded),
            "configured Phobos policy round trips through structured storage");
        snapshot = std::move(loaded);
        const auto building = snapshot.Offset(YR_TECHNO_BUILDING) + factory.Fetch_Heap_ID();
        const auto flags = snapshot.data.at(building).flags;
        snapshot.data[building].flags |= PH_NO_MANUAL_EJECT;
        Verify(!snapshot.Write(file),"vehicle-only bit rejected on a building");
        snapshot.data[building].flags = flags;
        NativeSave::PolicyBlock plain;
        Verify(plain.Write(file) && loaded.Read(file,0) && !loaded.header.semantics && loaded.data.empty(),
            "plain saves round trip without Phobos");
    }
    if (!snapshot.data.empty()) {
        snapshot.data.front().name[0] ^= 1;
        Verify(!NativeSave::MatchesPolicyTypes(snapshot),"reject a changed type identity");
        snapshot.data.front().name[0] ^= 1;
    }
    ClearScenarioDisplay();
    {
        NativeSave::PolicyBlock plain;
        NativeSave::PolicyRestore restoring(plain);
        ConfigureScenarioDisplay(&map);
        Verify(!TechnoRules().semantics && unit.Can_Player_Move(),"plain saves do not acquire installed rules");
    }
    ClearScenarioDisplay();
    map.Put_String(type.Name(),"NoManualMove","no");
    if (NativeSave::MatchesPolicyTypes(snapshot)) {
        NativeSave::PolicyRestore restoring(snapshot);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == base && !unit.Can_Player_Move(), "restore policy despite edited map");
    map.Put_String(type.Name(),"NoManualMove","yes");
    Verify(!unit.Can_Player_Move() && !site.Can_Player_Move(), "NoManualMove blocks movement and packing");
    factory.ToBuild = RTTI_UNITTYPE;
    Verify(site.Can_Player_Move(), "NoManualMove leaves factory rally commands available");
    factory.ToBuild = RTTI_NONE;

    // An unarmed range scan needs no map. Its distributed list is reset only
    // after the automatic-acquisition filters, so this proves who reached it.
    unit.CurrentTargetThreatValues.Add(7);
    player.IsHuman = false;
    unit.Greatest_Threat(THREAT_RANGE, Coord(1024,1024,0), false);
    Verify(unit.CurrentTargetThreatValues.Count() == 1, "NoAutoFire.AI suppresses AI acquisition");
    player.IsHuman = true;
    unit.Greatest_Threat(THREAT_RANGE, Coord(1024,1024,0), false);
    Verify(!unit.CurrentTargetThreatValues.Count(), "NoAutoFire.AI leaves human acquisition enabled");

    // Both player and scripted unload enter this exact mission. Status 1
    // normally advances to 3 (unload) once the vehicle stops rotating.
    unit.CurrentMission = MISSION_UNLOAD;
    unit.Status = 1;
    unit.IsRotating = false;
    unit.Do_MISSION_UNLOAD();
    Verify(unit.Status == 1 && !unit.Manual_Unload_Blocked(),
        "NoManualEject bypasses the passenger branch without the Ares deploy ban");
    ClearScenarioDisplay();
    map.Put_String(type.Name(), "NoManualMove", "no");
    map.Put_String(type.Name(), "NoManualEject", "no");
    map.Put_String(type.Name(), "Deploy.SkipPassengerUnload", "yes");
    ConfigureScenarioDisplay(&map);
    unit.Do_MISSION_UNLOAD();
    Verify(TechnoRules().digest != base.digest, "effective map changes update the rules digest");
    Verify(unit.Status == 1 && unit.Can_Player_Move(), "map overrides movement and skips passenger unload independently");
    ClearScenarioDisplay();
    map.Put_String(type.Name(), "Deploy.SkipPassengerUnload", "no");
    map.Put_String(type.Name(), "Deploy.NoPassenger", "yes");
    ConfigureScenarioDisplay(&map);
    unit.Status = 0;
    unit.Do_MISSION_UNLOAD();
    Verify(unit.Status == 0, "Deploy.NoPassenger skips an empty transport at the start");
    unit.Status = 1;
    unit.Do_MISSION_UNLOAD();
    Verify(unit.Status == 3, "Deploy.NoPassenger preserves the in-progress unload state machine");
    ClearScenarioDisplay();
    Verify(site.Can_Player_Move() && !TechnoFlag(&type, PH_NO_AUTO_FIRE_AI), "clearing the scenario removes policy effects");

    const bool play = Session.Play, record = Session.Record;
    Session.Type = GAME_INTERNET;
    ConfigureScenarioDisplay(&map);
    Verify(TechnoRules() == TechnoRuleSummary{} && !TechnoFlag(&type,PH_NO_AUTO_FIRE_AI),
        "network rules stay disabled without negotiation");
    Session.Type = GAME_SKIRMISH;
    Session.Record = 1;
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoRules().semantics, "recording does not enable unsynchronized rules");
    Session.Record = 0;
    Session.Play = 1;
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoRules().semantics, "playback does not enable unsynchronized rules");
    Session.Play = 0;
    Session.Record = 1;
    YR::Recording::BeginCapture();
    ConfigureScenarioDisplay(&map);
    const auto stamp = YR::Recording::Encode(TechnoRules());
    Verify(stamp.semantics == 1 && TechnoFlag(&type,PH_NO_AUTO_FIRE_AI) && !RulesActive(),
        "native recording enables only negotiated rules");
    Session.Record = 0;
    Session.Play = 1;
    Verify(YR::Recording::PreparePlayback(stamp,true),"prepare native playback");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFlag(&type,PH_NO_AUTO_FIRE_AI) && !RulesActive() &&
        YR::Recording::FinishPlayback(TechnoRules()) && TechnoFlag(&type,PH_NO_AUTO_FIRE_AI),
        "playback activates policy only after map verification");
    Verify(YR::Recording::PreparePlayback(stamp,true),"prepare replay of changed map");
    ConfigureScenarioDisplay(nullptr);
    Verify(!YR::Recording::FinishPlayback(TechnoRules()) && !TechnoFlag(&type,PH_NO_AUTO_FIRE_AI),
        "different effective rules reject playback");
    YR::Recording::Reset();
    Session.Play = 0;
    RestoreScenarioDisplay(nullptr);
    Verify(TechnoRules() == base && !unit.Can_Player_Move(), "offline rule reload discards stale map overrides");
    ClearScenarioDisplay();
    Session.Play = play;
    Session.Record = record;
    unit.Class = nullptr;
    unit.House = nullptr;
    site.Class = nullptr;
    site.House = nullptr;
    factory.UndeploysInto = nullptr;
    RuleINI = original;
    Session.Type = mode;
    player.IsHuman = human;
    player.IsPlayerControl = controlled;
}
