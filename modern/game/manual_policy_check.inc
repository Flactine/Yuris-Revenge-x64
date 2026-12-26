// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/techno_policy.h"
#include "game/crate_choice.h"
#include "building.h"
#include "building_index.h"
#include "airctype.h"
#include "infatype.h"
#include "planning.h"
#include "session.h"
#include "game/extensions/rules_session.h"
#include "game/recording_rules.h"
#include "persistence/policy_block.h"
#include "warhead.h"
#include "weapon.h"
#include "_weapon.h"
#include "laser.h"
#include "bsurface.h"
#include "_surface.h"
#include "game/extensions/yrpp_b3_air.inc"
#include "scheme.h"
extern CCINIClass ArtINI;
#include "event.h"
#include "queue.h"

static constexpr uint32_t policyDefaults = PH_CRATE_OPTIONS | PH_FREE_MCV | PH_ADJACENT_WALL_DAMAGE;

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
    Verify(CrateHealDamage(100,100,true) == -1 && CrateHealDamage(120,100,true) == -1 &&
        CrateHealDamage(40,100,true) == -60 && CrateHealDamage(100,100,false) == 0 &&
        CrateHealDamage(120,100,false) == 20, "scatter-free base healing preserves health delta");
    Session.Type = GAME_NORMAL;
    player.IsHuman = true;
    player.IsPlayerControl = false;

    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    UnitTypeClass type("P4CARRIER");
    type.MaxSpeed=MPHType(24); // A movable carrier isolates the NoManualMove policy.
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
    type.MaxSpeed=MPHType(0);
    Verify(!unit.Can_Player_Move(), "F133 zero-speed type has no manual move before policy configuration");
    type.MaxSpeed=MPHType(24);
    Verify(!type.CanAttackMove(), "unarmed types normally cannot attack-move");
    rules.Put_String(type.Name(), "NoManualMove", "yes");
    rules.Put_String(type.Name(), "NoManualEject", "yes");
    rules.Put_String(type.Name(), "NoAutoFire.AI", "yes");
    rules.Put_String(factory.Name(), "NoManualMove", "yes");
    rules.Put_String("General", "AllowDeployControlledMCV", "yes");
    rules.Put_String("General", "AttackMove.IgnoreWeaponCheck", "yes");
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    ConfigureScenarioDisplay(&map);
    const auto base = TechnoRules();
    Verify(base.semantics == 1 && base.types >= 2 && base.digest &&
        (base.features & (PH_NO_MANUAL_MOVE | PH_ALLOW_DEPLOY_CONTROLLED_MCV |
            PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK)) ==
            (PH_NO_MANUAL_MOVE | PH_ALLOW_DEPLOY_CONTROLLED_MCV | PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK) &&
        type.CanAttackMove(),
        "techno summary includes enabled type and global features");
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
            loaded.ValidEntries() && NativeSave::MatchesPolicyTypes(loaded) &&
            loaded.header.globalFeatures == (policyDefaults | PH_ALLOW_DEPLOY_CONTROLLED_MCV |
                PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK),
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
    Verify(site.Can_Player_Move() && !TechnoFlag(&type, PH_NO_AUTO_FIRE_AI) && !type.CanAttackMove(),
        "clearing the scenario removes policy effects");

    const bool yard = factory.IsConstructionYard;
    const bool redeploy = Session.Options.MCVRedeploy;
    factory.IsConstructionYard = true;
    factory.ToBuild = RTTI_NONE;
    site.ArchiveTarget = &site;
    site.MindControlledBy = reinterpret_cast<TechnoClass*>(&unit);
    Session.Type = GAME_SKIRMISH;
    Session.Options.MCVRedeploy = true;
    CCINIClass deployMap;
    deployMap.Put_String(factory.Name(), "NoManualMove", "no");
    deployMap.Put_String("General", "AllowDeployControlledMCV", "no");
    deployMap.Put_String("General", "AttackMove.IgnoreWeaponCheck", "no");
    ConfigureScenarioDisplay(&deployMap);
    Verify(!TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV) &&
        !TechnoFeatures(PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK) && !site.Can_Player_Move() &&
        !site.Can_Be_Undeployed() && !type.CanAttackMove(),
        "controlled construction yards stay blocked when deployment is disabled");
    deployMap.Put_String("General", "AllowDeployControlledMCV", "yes");
    deployMap.Put_String("General", "AttackMove.IgnoreWeaponCheck", "yes");
    ConfigureScenarioDisplay(&deployMap);
    type.PreventAttackMove = true;
    Verify(TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV) &&
        TechnoFeatures(PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK) &&
        site.Can_Player_Move() && site.Can_Be_Undeployed() && !type.CanAttackMove(),
        "enabled controlled MCV deployment allows movement and undeployment while PreventAttackMove wins");
    type.PreventAttackMove = false;
    Verify(type.CanAttackMove(), "enabled global rule bypasses only the weapon-presence check");
    ClearScenarioDisplay();
    factory.IsConstructionYard = yard;
    site.ArchiveTarget = nullptr;
    site.MindControlledBy = nullptr;
    Session.Options.MCVRedeploy = redeploy;
    Session.Type = GAME_NORMAL;

    {
        CCINIClass approachRules, approachMap;
        RuleINI = &approachRules;
        approachRules.Put_String("CrateRules", "HealBaseNoScatter", "no");
        approachRules.Put_String(type.Name(), "ApproachTarget.StopWhenInRange", "yes");
        ConfigureScenarioDisplay(&approachMap);
        NativeSave::PolicyBlock perType;
        const bool captured = NativeSave::CapturePolicy(perType);
        const auto offset = perType.Offset(YR_TECHNO_UNIT) + type.Fetch_Heap_ID();
        Verify(TechnoPolicy::StopWhenInRange(&type) && !TechnoPolicy::StopWhenInRange(&factory) &&
            captured && perType.header.globalFeatures == policyDefaults &&
            perType.data.size() > size_t(offset) &&
            perType.data[offset].flags == (PH_APPROACH_STOP_IN_RANGE | PH_APPROACH_STOP_IN_RANGE_SET) &&
            perType.ValidEntries(), "a type-only approach stop stays type-local when saved");
        ClearScenarioDisplay();
        approachRules.Clear();
        approachRules.Put_String("CrateRules", "HealBaseNoScatter", "no");
        approachRules.Put_String("General", "AttackMove.StopWhenTargetAcquired", "yes");
        ConfigureScenarioDisplay(&approachMap);
        Verify(TechnoPolicy::StopWhenInRange(&type) && TechnoPolicy::StopWhenInRange(&factory) &&
            !TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE_SET),
            "global approach stop applies to types without an override");
        approachRules.Put_String(type.Name(), "ApproachTarget.StopWhenInRange", "no");
        ConfigureScenarioDisplay(&approachMap);
        Verify(!TechnoPolicy::StopWhenInRange(&type) && TechnoPolicy::StopWhenInRange(&factory) &&
            TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE_SET) &&
            !TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE),
            "type approach stop false overrides global true");

        NativeSave::PolicyBlock snapshot;
        Verify(NativeSave::CapturePolicy(snapshot) &&
            snapshot.header.globalFeatures == (policyDefaults | PH_APPROACH_STOP_IN_RANGE) &&
            snapshot.data[offset].flags == PH_APPROACH_STOP_IN_RANGE_SET &&
            snapshot.ValidEntries(), "save global and explicit false approach rules");
        ILockBytesPtr memory;
        IStoragePtr file;
        NativeSave::PolicyBlock loaded;
        Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
            SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
            snapshot.Write(file) &&
            loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
            loaded.header.globalFeatures == (policyDefaults | PH_APPROACH_STOP_IN_RANGE) &&
            loaded.data[offset].flags == PH_APPROACH_STOP_IN_RANGE_SET &&
            loaded.ValidEntries(), "approach target policy round trips through structured storage");
        NativeSave::PolicyBlock stale = loaded;
        --stale.header.schema;
        Verify(!stale.Write(file), "earlier policy schema rejects approach target rules");

        approachMap.Put_String(type.Name(), "AttackMove.StopWhenTargetAcquired", "yes");
        ConfigureScenarioDisplay(&approachMap);
        Verify(TechnoPolicy::StopWhenInRange(&type) &&
            TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE_SET),
            "map alias overrides the type-layer approach value");
        approachMap.Put_String(type.Name(), "ApproachTarget.StopWhenInRange", "<default>");
        ConfigureScenarioDisplay(&approachMap);
        Verify(TechnoPolicy::StopWhenInRange(&type) &&
            !TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE_SET),
            "map reset removes the type override and inherits global true");
        approachMap.Put_String(type.Name(), "ApproachTarget.StopWhenInRange", "no");
        ConfigureScenarioDisplay(&approachMap);
        Verify(!TechnoPolicy::StopWhenInRange(&type) &&
            !TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE),
            "map canonical false overrides the alias");

        ClearScenarioDisplay();
        {
            NativeSave::PolicyRestore restoring(loaded);
            ConfigureScenarioDisplay(&approachMap);
        }
        Verify(!TechnoPolicy::StopWhenInRange(&type) && TechnoPolicy::StopWhenInRange(&factory) &&
            TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE_SET) &&
            !TechnoFlag(&type, PH_APPROACH_STOP_IN_RANGE),
            "restored approach policy keeps global and type overrides");
        ClearScenarioDisplay();
        RuleINI = &rules;
    }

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
    Verify(YR::Recording::PreparePlayback(stamp,69),"prepare native playback");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFlag(&type,PH_NO_AUTO_FIRE_AI) && !RulesActive() &&
        YR::Recording::FinishPlayback(TechnoRules()) && TechnoFlag(&type,PH_NO_AUTO_FIRE_AI),
        "playback activates policy only after map verification");
    Verify(YR::Recording::PreparePlayback(stamp,69),"prepare replay of changed map");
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

static void CheckCrateOptionsPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    UnitTypeClass type("P4CRATEOPT");
    ClearScenarioDisplay();
    Verify(!TechnoPolicy::CrateFreeMCVEnabled(false) && TechnoPolicy::CrateFreeMCVEnabled(true) &&
        TechnoPolicy::CrateVehicleCap(50) == 50 &&
        TechnoPolicy::FreeMCVCreditsThreshold(1500) == 1500,
        "crate options fall back to native values before configuration");

    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    rules.Put_String("CrateRules", "UnitCrateVehicleCap", "80h");
    rules.Put_String("CrateRules", "FreeMCV.CreditsThreshold", "$2000");
    rules.Put_String("CrateRules", "FreeMCV", "no");
    ConfigureScenarioDisplay(&map);
    const auto optionsOff = TechnoRules();
    Verify(optionsOff.types && (optionsOff.features & (PH_CRATE_OPTIONS | PH_FREE_MCV)) == PH_CRATE_OPTIONS &&
        !TechnoPolicy::CrateFreeMCVEnabled(false) && !TechnoPolicy::CrateFreeMCVEnabled(true) &&
        TechnoPolicy::CrateVehicleCap(0) == 128 && TechnoPolicy::FreeMCVCreditsThreshold(0) == 2000,
        "crate options disable free MCVs and override numeric defaults");

    rules.Put_String("CrateRules", "FreeMCV", "yes");
    map.Put_String("CrateRules", "FreeMCV.CreditsThreshold", "$2500");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    Verify(active.digest != optionsOff.digest &&
        (active.features & (PH_CRATE_OPTIONS | PH_FREE_MCV)) == (PH_CRATE_OPTIONS | PH_FREE_MCV) &&
        TechnoPolicy::CrateFreeMCVEnabled(false) && TechnoPolicy::CrateFreeMCVEnabled(true) &&
        TechnoPolicy::CrateVehicleCap(0) == 128 && TechnoPolicy::FreeMCVCreditsThreshold(0) == 2500,
        "map credit threshold and enabled free MCV participate in the policy digest");

    NativeSave::PolicyBlock saved;
    const bool captured = NativeSave::CapturePolicy(saved);
    Verify(captured, "capture configured crate option policy");
    Verify(saved.header.globalFeatures == policyDefaults,
        "saved crate options keep only their feature bits");
    Verify(saved.header.unitCrateVehicleCap == 128 && saved.header.freeMcvCreditsThreshold == 2500,
        "save configured crate option values");
    Verify(saved.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        saved.ValidEntries(),
        "saved crate option policy validates");
    NativeSave::PolicyBlock invalid = saved;
    invalid.header.globalFeatures = 0;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "crate option values require their enabling feature bit");
    invalid = saved;
        invalid.header.globalFeatures = PH_FREE_MCV;
        invalid.header.unitCrateVehicleCap = 0;
        invalid.header.freeMcvCreditsThreshold = 0;
        invalid.header.adjacentWallDamage = 0;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "free MCVs require crate option parsing in saved policy");
    invalid = saved;
    --invalid.header.schema;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "older policy schema rejects saved crate option values");
    Verify(saved.ValidHeader(69, NativeSave::VariableVersion()) &&
        !saved.ValidHeader(65, NativeSave::VariableVersion()),
        "saved crate options require the crate capability");

    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            0, &file)) &&
        saved.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.globalFeatures == saved.header.globalFeatures &&
        loaded.header.unitCrateVehicleCap == 128 && loaded.header.freeMcvCreditsThreshold == 2500 &&
        loaded.ValidEntries(), "crate option values round trip through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file, 1, NativeSave::VariableVersion()),
            "older policy capability rejects saved crate option values");
    }

    map.Put_String("CrateRules", "UnitCrateVehicleCap", "-1");
    map.Put_String("CrateRules", "FreeMCV.CreditsThreshold", "$2200");
    ConfigureScenarioDisplay(&map);
    const auto unlimited = TechnoRules();
    Verify(TechnoPolicy::CrateVehicleCap(0) == -1 && TechnoPolicy::FreeMCVCreditsThreshold(0) == 2200 &&
        (unlimited.features & (PH_CRATE_OPTIONS | PH_FREE_MCV)) == (PH_CRATE_OPTIONS | PH_FREE_MCV) &&
        unlimited.digest != active.digest, "crate limits participate in the policy digest including unlimited vehicles");
    map.Put_String("CrateRules", "UnitCrateVehicleCap", "invalid");
    map.Put_String("CrateRules", "FreeMCV.CreditsThreshold", "invalid");
    ConfigureScenarioDisplay(&map);
    const auto fallback = TechnoRules();
    Verify(TechnoPolicy::CrateVehicleCap(0) == 128 && TechnoPolicy::FreeMCVCreditsThreshold(0) == 2000 &&
        fallback.digest != active.digest && fallback.digest != unlimited.digest,
        "invalid map crate values fall back to their rules values");

    ClearScenarioDisplay();
    Verify(!TechnoPolicy::CrateFreeMCVEnabled(false) && TechnoPolicy::CrateVehicleCap(50) == 50 &&
        TechnoPolicy::FreeMCVCreditsThreshold(1500) == 1500,
        "clearing crate options restores native fallback values");
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == active && TechnoPolicy::CrateFreeMCVEnabled(false) &&
        TechnoPolicy::CrateVehicleCap(0) == 128 && TechnoPolicy::FreeMCVCreditsThreshold(0) == 2500,
        "restoring crate options keeps their values and policy digest");

    const auto stamp = YR::Recording::Encode(active);
    Verify((stamp.features & (PH_CRATE_OPTIONS | PH_FREE_MCV)) == (PH_CRATE_OPTIONS | PH_FREE_MCV) &&
        !YR::Recording::PreparePlayback(stamp, 65) && !YR::Recording::Preparing(),
        "playback requires the crate option policy capability");
    Verify(YR::Recording::PreparePlayback(stamp, 69) &&
        YR::Recording::FinishPlayback(TechnoRules()) && YR::Recording::Accept(TechnoRules()),
        "native playback carries configured crate option values");
    YR::Recording::Reset();
    auto malformed = stamp;
    malformed.features &= ~PH_CRATE_OPTIONS;
    Verify(!YR::Recording::PreparePlayback(malformed, 69) && !YR::Recording::Preparing(),
        "playback rejects free MCVs without crate option support");
    auto unknown = stamp;
    unknown.features |= 1u << 10;
    Verify(!YR::Recording::PreparePlayback(unknown, 69) && !YR::Recording::Preparing(),
        "playback rejects unknown crate option policy bits");
    YR::Recording::Reset();
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckTargetingOptionsPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    AircraftTypeClass plane("P4TARGETJET");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    const auto baseline = TechnoRules();
    Verify(!TechnoPolicy::DisableOveroptimizationInTargeting() &&
        TechnoPolicy::AircraftIsALoaner(&plane) < 0,
        "targeting options retain native behavior before configuration");
    rules.Put_String("General", "DisableOveroptimizationInTargeting", "yes");
    ConfigureScenarioDisplay(&map);
    const auto disableOnly = TechnoRules();
    Verify(TechnoPolicy::DisableOveroptimizationInTargeting() &&
        disableOnly.digest != baseline.digest &&
        !(disableOnly.features & PH_DISABLE_OVEROPTIMIZATION),
        "full-range targeting is a separate global policy bit");

    map.Put_String("General", "DisableOveroptimizationInTargeting", "no");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoPolicy::DisableOveroptimizationInTargeting() && TechnoRules() == baseline,
        "map false clears the global targeting option");
    Verify(rules.Put_String(plane.Name(), "IsALoaner", "no"), "write aircraft loaner override");
    map.Clear();
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    Verify(TechnoPolicy::DisableOveroptimizationInTargeting() &&
        TechnoPolicy::AircraftIsALoaner(&plane) == 0 &&
        TechnoFlag(&plane, PH_AIRCRAFT_IS_A_LOANER_SET) &&
        !TechnoFlag(&plane, PH_AIRCRAFT_IS_A_LOANER) &&
        active.digest != disableOnly.digest,
        "aircraft loaner override is explicit and participates in the policy digest");
    Verify(map.Put_String(plane.Name(), "IsALoaner", "yes"), "write map aircraft loaner override");
    ConfigureScenarioDisplay(&map);
    const auto loaner = TechnoRules();
    Verify(TechnoPolicy::AircraftIsALoaner(&plane) == 1 &&
        TechnoFlag(&plane, PH_AIRCRAFT_IS_A_LOANER_SET) &&
        TechnoFlag(&plane, PH_AIRCRAFT_IS_A_LOANER) &&
        loaner.digest != active.digest,
        "map true enables the explicit aircraft loaner value");

    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved), "capture targeting and aircraft loaner policy");
    const auto offset = saved.Offset(YR_TECHNO_AIRCRAFT) + plane.Fetch_Heap_ID();
    constexpr uint32_t loanerFlags = PH_AIRCRAFT_IS_A_LOANER_SET | PH_AIRCRAFT_IS_A_LOANER;
    Verify((saved.header.globalFeatures & PH_DISABLE_OVEROPTIMIZATION) &&
        !(saved.header.globalFeatures & PH_AIRCRAFT_IS_A_LOANER_SET) &&
        (saved.data.at(offset).flags & loanerFlags) == loanerFlags &&
        saved.ValidHeader(NativeSave::PolicyVersion(), saved.header.mapVersion) &&
        saved.ValidEntries(),
        "targeting options and explicit loaner values are saved");
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify(!saved.ValidHeader(capabilities & ~2048u, saved.header.mapVersion) &&
        !saved.ValidEntries(capabilities & ~2048u),
        "saved targeting options require their policy capability");
    auto invalid = saved;
    --invalid.header.schema;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), saved.header.mapVersion),
        "earlier policy schema rejects targeting and loaner policies");
    invalid = saved;
    invalid.data.at(offset).flags = PH_AIRCRAFT_IS_A_LOANER;
    Verify(!invalid.ValidEntries(), "aircraft loaner value requires an explicit override");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &file)) &&
        saved.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.globalFeatures == saved.header.globalFeatures &&
        loaded.data.at(offset).flags == loanerFlags && loaded.ValidEntries(),
        "targeting and aircraft loaner policy round trips through structured storage");

    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == loaner && TechnoPolicy::DisableOveroptimizationInTargeting() &&
        TechnoPolicy::AircraftIsALoaner(&plane) == 1,
        "restoring targeting options retains the global and aircraft values");
    const auto stamp = YR::Recording::Encode(loaner);
    Verify(YR::Recording::PreparePlayback(stamp, capabilities) &&
        YR::Recording::FinishPlayback(loaner) && YR::Recording::Accept(loaner),
        "native playback carries targeting options and explicit aircraft loaner values");
    YR::Recording::Reset();
    map.Put_String("General", "DisableOveroptimizationInTargeting", "no");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoPolicy::DisableOveroptimizationInTargeting() &&
        TechnoPolicy::AircraftIsALoaner(&plane) == 1 &&
        TechnoRules().digest != loaner.digest,
        "map false disables targeting optimization independently of aircraft loaner values");
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckCombatTargetingPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules","HealBaseNoScatter","no");
    UnitTypeClass unit("P4_COMBAT_TARGET"), gattling("P4_COMBAT_GUN");
    gattling.IsGattling = true;
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoPolicy::AutoTargetOwnPosition(&unit) &&
        !TechnoPolicy::AutoTargetOwnPositionSelf(&unit) &&
        !TechnoFlag(&gattling,PH_RATE_DOWN_RESET),
        "combat targeting policies retain native behavior before configuration");
    const auto baseline = TechnoRules();
    rules.Put_String(unit.Name(),"AutoTargetOwnPosition","yes");
    rules.Put_String(gattling.Name(),"RateDown.Reset","yes");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    Verify(TechnoPolicy::AutoTargetOwnPosition(&unit) &&
        !TechnoPolicy::AutoTargetOwnPositionSelf(&unit) &&
        TechnoFlag(&unit,PH_AUTO_TARGET_OWN_POSITION) &&
        !TechnoFlag(&unit,PH_AUTO_TARGET_OWN_POSITION_SELF) &&
        TechnoFlag(&gattling,PH_RATE_DOWN_RESET) && active.digest != baseline.digest,
        "own-position targeting and gattling resets enter the policy digest");
    const auto capabilities = TechnoPolicy::Capabilities();
    const auto stamp = YR::Recording::Encode(active);
    Verify(YR::Recording::PreparePlayback(stamp,capabilities) &&
        YR::Recording::FinishPlayback(active) && YR::Recording::Accept(active),
        "native playback carries own-position targeting and gattling resets");
    YR::Recording::Reset();

    map.Put_String(unit.Name(),"AutoTargetOwnPosition.Self","yes");
    ConfigureScenarioDisplay(&map);
    const auto self = TechnoRules();
    Verify(TechnoPolicy::AutoTargetOwnPosition(&unit) &&
        TechnoPolicy::AutoTargetOwnPositionSelf(&unit) &&
        TechnoFlag(&unit,PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF) &&
        self.digest != active.digest, "map own-position self targeting overrides the rules value");

    NativeSave::PolicyBlock saved;
    const auto offset = saved.Offset(YR_TECHNO_UNIT) + unit.Fetch_Heap_ID();
    const auto gattlingOffset = saved.Offset(YR_TECHNO_UNIT) + gattling.Fetch_Heap_ID();
    Verify(NativeSave::CapturePolicy(saved) && saved.ValidEntries() &&
        (saved.data.at(offset).flags & (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF)) ==
            (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF) &&
        (saved.data.at(gattlingOffset).flags & PH_RATE_DOWN_RESET),
        "combat targeting type flags are saved");
    Verify(!saved.ValidEntries(capabilities & ~PH_TECHNO_CAP_COMBAT_TARGETING),
        "saved combat targeting flags require their policy capability");
    auto invalid = saved;
    invalid.data.at(offset).flags = PH_AUTO_TARGET_OWN_POSITION_SELF;
    Verify(!invalid.ValidEntries(), "own-position self targeting requires own-position targeting");
    auto previous = saved;
    --previous.header.schema;
    Verify(!previous.ValidHeader(NativeSave::PolicyVersion(),saved.header.mapVersion),
        "earlier policy schema rejects combat targeting flags");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        saved.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.header.schema == saved.header.schema &&
        loaded.data.at(offset).flags == saved.data.at(offset).flags &&
        loaded.data.at(gattlingOffset).flags == saved.data.at(gattlingOffset).flags,
        "combat targeting policies round trip through structured storage");

    struct Gun final : UnitClass {
        ~Gun() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } gun;
    gun.Class = &gattling;
    gun.GattlingValue = 7;
    gun.CurrentGattlingStage = 1;
    gun.IsGattlingSoundPlaying = true;
    TechnoPolicy::ResetGattlingOnRetarget(gun);
    Verify(!gun.GattlingValue && !gun.CurrentGattlingStage && !gun.IsGattlingSoundPlaying,
        "gattling reset clears charge and sound on retargeting");
    gun.Class = &unit;
    gun.GattlingValue = 7;
    gun.CurrentGattlingStage = 1;
    TechnoPolicy::ResetGattlingOnRetarget(gun);
    Verify(gun.GattlingValue == 7 && gun.CurrentGattlingStage == 1,
        "gattling reset ignores types without the policy");

    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == self && TechnoPolicy::AutoTargetOwnPosition(&unit) &&
        TechnoPolicy::AutoTargetOwnPositionSelf(&unit) &&
        TechnoFlag(&gattling,PH_RATE_DOWN_RESET),
        "restoring combat targeting retains flags and policy digest");
    map.Put_String(gattling.Name(),"RateDown.Reset","no");
    ConfigureScenarioDisplay(&map);
    gun.Class = &gattling;
    gun.GattlingValue = 7;
    gun.CurrentGattlingStage = 1;
    TechnoPolicy::ResetGattlingOnRetarget(gun);
    Verify(gun.GattlingValue == 7 && gun.CurrentGattlingStage == 1 &&
        TechnoRules().digest != self.digest,
        "map false disables gattling reset independently");
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckFacilityPowerPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules","HealBaseNoScatter","no");
    BuildingTypeClass plant("P9_FACTORY_PLANT"), plain("P9_PLAIN_PLANT"), refinery("P9_ORE_PURIFIER");
    plant.FactoryPlant = plain.FactoryPlant = refinery.OrePurifier = true;
    plant.InfantryCostBonus = 0.5f;
    plant.UnitsCostBonus = 0.25f;
    plant.AircraftCostBonus = 0.75f;
    plant.BuildingsCostBonus = 0.5f;
    plant.DefensesCostBonus = 0.5f;
    plain.InfantryCostBonus = 0.25f;
    plain.UnitsCostBonus = 0.5f;
    plain.AircraftCostBonus = 0.25f;
    plain.BuildingsCostBonus = 0.5f;
    plain.DefensesCostBonus = 0.25f;
    InfantryTypeClass infantry("P9_POWER_INF");
    UnitTypeClass unit("P9_POWER_UNIT");
    AircraftTypeClass aircraft("P9_POWER_AIR");
    BuildingTypeClass structure("P9_POWER_BUILDING"), defense("P9_POWER_DEFENSE");
    defense.BuildCat = 5;
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    const auto baseline = TechnoRules();
    Verify(!TechnoFlag(&plant,PH_FACTORY_PLANT_POWERED) &&
        !TechnoFlag(&refinery,PH_ORE_PURIFIER_POWERED),
        "facility power policies retain native behavior before configuration");
    rules.Put_String(plant.Name(),"FactoryPlant.Powered","yes");
    rules.Put_String(refinery.Name(),"OrePurifier.Powered","yes");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    Verify(TechnoFlag(&plant,PH_FACTORY_PLANT_POWERED) &&
        TechnoFlag(&refinery,PH_ORE_PURIFIER_POWERED) &&
        !TechnoFlag(&plain,PH_FACTORY_PLANT_POWERED) &&
        !(active.features & (PH_CRATE_ONLY_ON_LAND | PH_HEAL_BASE_NO_SCATTER)) &&
        active.digest != baseline.digest,
        "powered facility policies enter the policy digest");
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify(capabilities & PH_TECHNO_CAP_FACILITY_POWER,
        "facility power capability is advertised");
    const auto stamp = YR::Recording::Encode(active);
    Verify(YR::Recording::PreparePlayback(stamp,capabilities) &&
        YR::Recording::FinishPlayback(active) && YR::Recording::Accept(active),
        "native playback carries powered facility policies");
    YR::Recording::Reset();

    struct Site final : BuildingClass {
        using BuildingClass::BuildingClass;
        ~Site() override {
            if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
        }
    };
    HouseTypeClass country("P9_POWER_HOUSE");
    HouseClass owner(&country);
    Site factory(&plant,&owner), ordinary(&plain,&owner);
    Site purifier(&refinery,&owner), second(&refinery,&owner);
    owner.FactoryPlants.Add(&factory);
    owner.FactoryPlants.Add(&ordinary);
    owner.Buildings.Add(&factory);
    owner.Buildings.Add(&ordinary);
    owner.Buildings.Add(&purifier);
    owner.Buildings.Add(&second);
    for (Site* site : {&factory, &ordinary, &purifier, &second}) {
        site->BatteryOnline = true;
        site->Strength = 100;
        site->HasEngineer = true;
    }
    owner.Power = 100;
    owner.Drain = 100;
    owner.PowerBlackoutTimer = 0;
    owner.CalculateCostMultipliers();
    Verify(owner.FUN_0050BEB0(&infantry) == 0.125f &&
        owner.FUN_0050BEB0(&unit) == 0.125f &&
        owner.FUN_0050BEB0(&aircraft) == 0.1875f &&
        owner.FUN_0050BEB0(&structure) == 0.25f &&
        owner.FUN_0050BEB0(&defense) == 0.125f &&
        owner.CostInfantryMult == 0.125f && owner.CostUnitsMult == 0.125f &&
        owner.CostAircraftMult == 0.1875f && owner.CostBuildingsMult == 0.25f &&
        owner.CostDefensesMult == 0.125f,
        "powered factory plants retain all native production bonuses");
    Verify(TechnoPolicy::OrePurifierCount(owner,3) == 3,
        "powered ore purifiers keep their full income bonus");

    owner.Power = 50;
    Verify(owner.FUN_0050BEB0(&infantry) == 0.25f &&
        owner.FUN_0050BEB0(&unit) == 0.5f &&
        owner.FUN_0050BEB0(&aircraft) == 0.25f &&
        owner.FUN_0050BEB0(&structure) == 0.5f &&
        owner.FUN_0050BEB0(&defense) == 0.25f,
        "unpowered factory plant is excluded while native plants still apply");
    Verify(TechnoPolicy::OrePurifierCount(owner,3) == 1 &&
        TechnoPolicy::OrePurifierCount(owner,1) == 0 &&
        TechnoPolicy::OrePurifierCount(owner,0) == 0,
        "unpowered ore purifiers are deducted without counting below zero");

    owner.Power = 100;
    factory.IsPoweredOn = false;
    Verify(owner.FUN_0050BEB0(&unit) == 0.5f &&
        owner.FUN_0050BEB0(&defense) == 0.25f,
        "a switched-off powered factory plant no longer grants a bonus");
    factory.IsPoweredOn = true;
    owner.PowerBlackoutTimer = 1;
    Verify(owner.FUN_0050BEB0(&unit) == 0.5f &&
        TechnoPolicy::OrePurifierCount(owner,3) == 1,
        "a power blackout disables both facility bonuses");
    owner.PowerBlackoutTimer = 0;
    second.IsPoweredOn = false;
    Verify(TechnoPolicy::OrePurifierCount(owner,3) == 2,
        "each offline powered ore purifier removes one income bonus");
    second.IsPoweredOn = true;
    Verify(TechnoPolicy::OrePurifierCount(owner,3) == 3,
        "restoring an ore purifier restores its income bonus immediately");

    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved),"capture powered facility policy");
    const auto plantOffset = saved.Offset(YR_TECHNO_BUILDING) + plant.Fetch_Heap_ID();
    const auto refineryOffset = saved.Offset(YR_TECHNO_BUILDING) + refinery.Fetch_Heap_ID();
    const auto unitOffset = saved.Offset(YR_TECHNO_UNIT) + unit.Fetch_Heap_ID();
    Verify(saved.ValidEntries() &&
        (saved.data.at(plantOffset).flags & PH_FACTORY_PLANT_POWERED) &&
        (saved.data.at(refineryOffset).flags & PH_ORE_PURIFIER_POWERED),
        "powered facility type flags are saved");
    Verify(!saved.ValidEntries(capabilities & ~PH_TECHNO_CAP_FACILITY_POWER),
        "saved facility power flags require their policy capability");
    auto wrongKind = saved;
    wrongKind.data.at(unitOffset).flags |= PH_FACTORY_PLANT_POWERED;
    Verify(!wrongKind.ValidEntries(),"factory power flags are restricted to buildings");
    auto previous = saved;
    --previous.header.schema;
    Verify(!previous.ValidHeader(NativeSave::PolicyVersion(),saved.header.mapVersion),
        "earlier policy schema rejects powered facility flags");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        saved.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.header.schema == saved.header.schema &&
        loaded.data.at(plantOffset).flags == saved.data.at(plantOffset).flags &&
        loaded.data.at(refineryOffset).flags == saved.data.at(refineryOffset).flags,
        "powered facility policies round trip through structured storage");

    map.Put_String(plant.Name(),"FactoryPlant.Powered","no");
    ConfigureScenarioDisplay(&map);
    owner.Power = 50;
    Verify(!TechnoFlag(&plant,PH_FACTORY_PLANT_POWERED) &&
        TechnoFlag(&refinery,PH_ORE_PURIFIER_POWERED) &&
        owner.FUN_0050BEB0(&unit) == owner.CostUnitsMult &&
        TechnoPolicy::OrePurifierCount(owner,3) == 1,
        "map false disables one facility power policy independently");
    map.Put_String(refinery.Name(),"OrePurifier.Powered","no");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFlag(&refinery,PH_ORE_PURIFIER_POWERED) &&
        TechnoPolicy::OrePurifierCount(owner,3) == 3,
        "disabling ore purifier power restores native income bonuses");

    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    owner.Power = 100;
    Verify(TechnoRules() == active && TechnoFlag(&plant,PH_FACTORY_PLANT_POWERED) &&
        TechnoFlag(&refinery,PH_ORE_PURIFIER_POWERED) &&
        owner.FUN_0050BEB0(&unit) == 0.125f &&
        TechnoPolicy::OrePurifierCount(owner,3) == 3,
        "restoring powered facility policies keeps flags and native bonuses");
    owner.Power = 50;
    Verify(owner.FUN_0050BEB0(&unit) == 0.5f &&
        TechnoPolicy::OrePurifierCount(owner,3) == 1,
        "restored powered facility policies apply to the current power state");
    owner.Buildings.Clear();
    owner.FactoryPlants.Clear();
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

class CloningPolicyProduct final : public TechnoClass {
public:
    CloningPolicyProduct(TechnoTypeClass const& type, HouseClass& owner)
        : TechnoClass(&owner), type_(&type)
    {
        owner.Tracking_Add(this);
    }
    ~CloningPolicyProduct() override { if (CountedAsOwned && House) House->Tracking_Remove(this); }
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID*) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return RTTI_UNIT; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const* Class_Of() const override { return type_; }
    void Death_Announcement(TechnoClass const*) const override {}
    bool ForceCreate(Coord&, unsigned) override { return false; }
private:
    TechnoTypeClass const* type_;
};

class CloningPolicyOrder final : public UnitTypeClass {
public:
    explicit CloningPolicyOrder(char const* name) : UnitTypeClass(name) { Cost = 100; }
    ObjectClass* Create_One_Of(HouseClass* owner) const override
    {
        return new CloningPolicyProduct(*this, *owner);
    }
};

static void CheckCloningPowerPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    auto* original = RuleINI;
    CCINIClass rules, map;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    struct Site final : BuildingClass {
        using BuildingClass::BuildingClass;
        int Calls = 0;
        ~Site() override {
            if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
        }
        int Exit_Object(TechnoClass*, Cell) override {
            ++Calls;
            return 0;
        }
    };
    HouseTypeClass country("P10_CLONE_HOUSE");
    HouseClass owner(&country);
    CloningPolicyOrder car("P10_CLONE_CAR"), copy("P10_CLONE_COPY");
    BuildingTypeClass vat("P10_CLONE_VAT");
    vat.FactoryRules.VehicleCloning = true;
    rules.Put_String(car.Name(), "ClonedAt", vat.Name());
    rules.Put_String(car.Name(), "ClonedAs", copy.Name());
    car.ProductionRules.Read(rules, car);
    Site source(&vat, &owner);
    source.IsActive = true;
    source.IsOn = true;
    source.IsInLimbo = false;
    source.Strength = 100;
    source.CurrentMission = MISSION_GUARD;
    source.MissionQueue = MISSION_NONE;
    BuildingIndex::Synchronize(&source);
    owner.Power = 100;
    owner.Drain = 0;
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    const auto baseline = TechnoRules();
    Verify(!TechnoFlag(&vat, PH_CLONING_POWERED_OFF) &&
        TechnoPolicy::CloningPowerRequired(&vat),
        "cloning facilities require power before policy configuration");
    source.IsOn = false;
    AresFactories::Clone(owner, car);
    Verify(source.Calls == 0, "an unpowered cloning facility creates no native clone");
    source.IsOn = true;
    AresFactories::Clone(owner, car);
    Verify(source.Calls == 1, "a powered cloning facility creates a native clone");

    rules.Put_String(vat.Name(), "Cloning.Powered", "no");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify(TechnoFlag(&vat, PH_CLONING_POWERED_OFF) &&
        !TechnoPolicy::CloningPowerRequired(&vat) && active.digest != baseline.digest &&
        (capabilities & PH_TECHNO_CAP_CLONING_POWER),
        "Cloning.Powered=false removes the power gate and enters the policy digest");
    const auto stamp = YR::Recording::Encode(active);
    Verify(YR::Recording::PreparePlayback(stamp, capabilities) &&
        YR::Recording::FinishPlayback(active) && YR::Recording::Accept(active),
        "native playback carries the cloning power policy");
    YR::Recording::Reset();
    source.IsOn = false;
    AresFactories::Clone(owner, car);
    Verify(source.Calls == 2, "Cloning.Powered=false allows cloning without power");

    map.Put_String(vat.Name(), "Cloning.Powered", "yes");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFlag(&vat, PH_CLONING_POWERED_OFF) &&
        TechnoPolicy::CloningPowerRequired(&vat),
        "map Cloning.Powered=yes overrides rules false");
    AresFactories::Clone(owner, car);
    Verify(source.Calls == 2, "map power override restores the cloning power gate");
    source.IsOn = true;
    AresFactories::Clone(owner, car);
    Verify(source.Calls == 3, "a powered facility still clones with the map power override");

    map.Put_String(vat.Name(), "Cloning.Powered", "bad");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFlag(&vat, PH_CLONING_POWERED_OFF) &&
        TechnoRules() == active,
        "an invalid map cloning power value retains the rules policy");

    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved), "capture the cloning power policy");
    const auto vatOffset = saved.Offset(YR_TECHNO_BUILDING) + vat.Fetch_Heap_ID();
    const auto unitOffset = saved.Offset(YR_TECHNO_UNIT) + car.Fetch_Heap_ID();
    Verify(saved.ValidEntries() &&
        (saved.data.at(vatOffset).flags & PH_CLONING_POWERED_OFF),
        "cloning power policy is saved on building types");
    Verify(!saved.ValidEntries(capabilities & ~PH_TECHNO_CAP_CLONING_POWER),
        "saved cloning power flags require their policy capability");
    auto wrongKind = saved;
    wrongKind.data.at(unitOffset).flags |= PH_CLONING_POWERED_OFF;
    Verify(!wrongKind.ValidEntries(), "cloning power overrides are restricted to buildings");
    auto previous = saved;
    --previous.header.schema;
    Verify(!previous.ValidHeader(NativeSave::PolicyVersion(), saved.header.mapVersion),
        "the previous policy schema rejects cloning power overrides");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            0, &file)) &&
        saved.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.schema == saved.header.schema &&
        loaded.data.at(vatOffset).flags == saved.data.at(vatOffset).flags,
        "cloning power policy round trips through structured storage");

    map.Put_String(vat.Name(), "Cloning.Powered", "yes");
    ConfigureScenarioDisplay(&map);
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == active && TechnoFlag(&vat, PH_CLONING_POWERED_OFF) &&
        !TechnoPolicy::CloningPowerRequired(&vat),
        "restoring the saved policy retains the cloning power override");
    source.IsInLimbo = true;
    BuildingIndex::Synchronize(&source);
    car.ProductionRules.ClonedAt.Detach(vat.HeapID);
    owner.Buildings.Clear();
    owner.FactoryPlants.Clear();
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckPowerPlantDamagePolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    auto* original = RuleINI;
    CCINIClass rules, map;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    BuildingTypeClass station("P11_POWER_STATION"), plain("P11_POWER_PLAIN");
    station.Power = plain.Power = 100;
    station.MaxStrength = plain.MaxStrength = 1000;
    UnitTypeClass unit("P11_POWER_UNIT");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    const auto baseline = TechnoRules();
    const auto bitsOf = [](float value) {
        uint32_t bits = 0;
        memcpy(&bits, &value, sizeof(bits));
        return bits;
    };
    Verify(TechnoPolicy::PowerPlantDamageOutput(100, 0.5, bitsOf(0.25f)) == 87 &&
        TechnoPolicy::PowerPlantDamageOutput(100, 0.5, bitsOf(0.0f)) == 100 &&
        TechnoPolicy::PowerPlantDamageOutput(100, 0.5, bitsOf(-1.0f)) == 150 &&
        TechnoPolicy::PowerPlantDamageOutput(100, 0.0, bitsOf(2.0f)) == 0,
        "power plant damage scaling preserves rounding, zero-factor and negative-factor behavior");

    struct Site final : BuildingClass {
        using BuildingClass::BuildingClass;
        ~Site() override {
            if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
        }
    };
    HouseTypeClass country("P11_POWER_HOUSE");
    HouseClass owner(&country);
    Site site(&station, &owner), ordinary(&plain, &owner);
    for (Site* building : {&site, &ordinary}) {
        building->IsActive = true;
        building->IsOn = true;
        building->IsInLimbo = false;
        building->Strength = 500;
        building->CurrentMission = MISSION_GUARD;
        building->MissionQueue = MISSION_NONE;
        BuildingIndex::Synchronize(building);
    }
    uint32_t bits = 0;
    Verify(!TechnoPolicy::PowerPlantDamageFactor(&station, bits) &&
        site.Power_Output() == 50,
        "power plants use native damage scaling before policy configuration");
    rules.Put_String(station.Name(), "PowerPlant.DamageFactor", "0.25");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify(TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        !TechnoFlag(&plain, PH_POWER_PLANT_DAMAGE_FACTOR),
        "PowerPlant.DamageFactor is stored on the configured building type only");
    Verify(TechnoPolicy::PowerPlantDamageFactor(&station, bits) && bits == bitsOf(0.25f) &&
        !TechnoPolicy::PowerPlantDamageFactor(&plain, bits),
        "PowerPlant.DamageFactor publishes its configured binary32 factor");
    Verify(active.digest != baseline.digest &&
        (capabilities & PH_TECHNO_CAP_POWER_PLANT_DAMAGE),
        "PowerPlant.DamageFactor enters the building policy digest and capabilities");
    Verify(site.Power_Output() == 87 && ordinary.Power_Output() == 50,
        "a damaged power plant scales its output while unconfigured plants stay native");
    const auto stamp = YR::Recording::Encode(active);
    Verify(YR::Recording::PreparePlayback(stamp, capabilities) &&
        YR::Recording::FinishPlayback(active) && YR::Recording::Accept(active),
        "native playback carries the power plant damage policy");
    YR::Recording::Reset();

    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved), "capture the power plant damage policy");
    const auto stationOffset = station.Fetch_Heap_ID();
    const auto plainOffset = plain.Fetch_Heap_ID();
    Verify(saved.ValidEntries() && saved.header.powerPlantDamageFactors == saved.header.counts[3] &&
        saved.powerPlantDamageFactors.at(stationOffset) == bitsOf(0.25f) &&
        saved.powerPlantDamageFactors.at(plainOffset) == bitsOf(1.0f) &&
        (saved.data.at(saved.Offset(YR_TECHNO_BUILDING) + stationOffset).flags &
            PH_POWER_PLANT_DAMAGE_FACTOR) &&
        !(saved.data.at(saved.Offset(YR_TECHNO_BUILDING) + plainOffset).flags &
            PH_POWER_PLANT_DAMAGE_FACTOR),
        "power plant damage factors are saved per building type");
    Verify(!saved.ValidHeader(NativeSave::PolicyVersion() & ~32768u, saved.header.mapVersion) &&
        !saved.ValidEntries(capabilities & ~PH_TECHNO_CAP_POWER_PLANT_DAMAGE),
        "saved power plant damage fields require their policy capability");
    auto wrongKind = saved;
    wrongKind.data.at(saved.Offset(YR_TECHNO_UNIT) + unit.Fetch_Heap_ID()).flags |=
        PH_POWER_PLANT_DAMAGE_FACTOR;
    Verify(!wrongKind.ValidEntries(), "power plant damage factors are restricted to buildings");
    auto missingValues = saved;
    missingValues.powerPlantDamageFactors.clear();
    Verify(!missingValues.ValidEntries(), "power plant damage flags require their value vector");
    auto nonCanonical = saved;
    nonCanonical.powerPlantDamageFactors.at(stationOffset) = 0x7fc00000u;
    Verify(!nonCanonical.ValidEntries(), "NaN power plant damage factors are rejected");
    nonCanonical.powerPlantDamageFactors.at(stationOffset) = 0x3f800000u;
    Verify(!nonCanonical.ValidEntries(), "a full factor cannot coexist with its policy flag");
    auto previous = saved;
    --previous.header.schema;
    Verify(!previous.ValidHeader(NativeSave::PolicyVersion(), saved.header.mapVersion),
        "the previous policy schema rejects power plant damage factors");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            0, &file)) &&
        saved.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.schema == saved.header.schema &&
        loaded.powerPlantDamageFactors == saved.powerPlantDamageFactors &&
        loaded.data.at(saved.Offset(YR_TECHNO_BUILDING) + stationOffset).flags ==
            saved.data.at(saved.Offset(YR_TECHNO_BUILDING) + stationOffset).flags,
        "power plant damage factors round trip through structured storage");

    map.Put_String(station.Name(), "PowerPlant.DamageFactor", "25%");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::PowerPlantDamageFactor(&station, bits) &&
        bits == bitsOf(0.25f) && site.Power_Output() == 87,
        "a percent map override parses to the same binary32 factor");
    map.Put_String(station.Name(), "PowerPlant.DamageFactor", "0");
    ConfigureScenarioDisplay(&map);
    const auto zeroed = TechnoRules();
    Verify(TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        TechnoPolicy::PowerPlantDamageFactor(&station, bits) && bits == 0 &&
        site.Power_Output() == 100 && zeroed.digest != active.digest,
        "a zero map factor removes power plant damage loss and changes the digest");
    map.Put_String(station.Name(), "PowerPlant.DamageFactor", "1");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        !TechnoPolicy::PowerPlantDamageFactor(&station, bits) &&
        site.Power_Output() == 50 && TechnoRules() == baseline,
        "a map factor of one overrides and disables the rules policy");
    NativeSave::PolicyBlock disabled;
    Verify(NativeSave::CapturePolicy(disabled), "capture an explicit native power factor");
    map.Put_String(station.Name(), "PowerPlant.DamageFactor", "bad");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        site.Power_Output() == 87 && TechnoRules() == active,
        "an invalid map factor retains the rules policy");
    map.Put_String(station.Name(), "PowerPlant.DamageFactor", "-1");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        TechnoPolicy::PowerPlantDamageFactor(&station, bits) && bits == bitsOf(-1.0f) &&
        site.Power_Output() == 150,
        "a negative map factor increases damaged power plant output");

    {
        NativeSave::PolicyRestore restoring(loaded);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        TechnoPolicy::PowerPlantDamageFactor(&station,bits) && bits==bitsOf(0.25f),
        "restore the saved power plant type flag and exact binary32 damage factor");
    Verify(site.Power_Output() == 87, "restoring the saved policy applies the saved power plant factor");
    Verify(TechnoRules() == active,"restoring power plant configuration reproduces the saved rule digest");
    {
        NativeSave::PolicyRestore restoring(disabled);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == baseline && !TechnoFlag(&station, PH_POWER_PLANT_DAMAGE_FACTOR) &&
        site.Power_Output() == 50, "saved default cannot be re-enabled by the current facility view");
    site.IsInLimbo = true;
    ordinary.IsInLimbo = true;
    BuildingIndex::Synchronize(&site);
    BuildingIndex::Synchronize(&ordinary);
    owner.Buildings.Clear();
    owner.FactoryPlants.Clear();
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckRoundOnePolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    constexpr uint32_t roundOneCapabilities = PH_TECHNO_CAP_ENGINEER_REPAIR |
        PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS | PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF |
        PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER | PH_TECHNO_CAP_TARGETING_OPTIONS |
        PH_TECHNO_CAP_COMBAT_TARGETING | PH_TECHNO_CAP_FACILITY_POWER |
        PH_TECHNO_CAP_CLONING_POWER | PH_TECHNO_CAP_POWER_PLANT_DAMAGE;
    Verify(sizeof(PhobosTechnoPolicyV1) == 96 &&
        !TechnoPolicy::CapabilityMask(80,~0u) &&
        TechnoPolicy::CapabilityMask(88,~0u) ==
            (roundOneCapabilities & ~PH_TECHNO_CAP_POWER_PLANT_DAMAGE) &&
        TechnoPolicy::CapabilityMask(sizeof(PhobosTechnoPolicyV1),~0u) == roundOneCapabilities &&
        (TechnoPolicy::Capabilities() & roundOneCapabilities) == roundOneCapabilities,
        "optional capabilities require the extended policy table and ignore unknown bits");
    Verify(!AreaDamageAllowsSelf(false,false,false) &&
        AreaDamageAllowsSelf(false,true,false) && AreaDamageAllowsSelf(true,false,false) &&
        AreaDamageAllowsSelf(false,false,true),
        "only a self-damaging type, a permitting warhead or crush damage admits the explosion source");

    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules","HealBaseNoScatter","no");
    WarheadTypeClass friendly("P4_SELF_DAMAGE");
    rules.Put_String(friendly.Name(),"AllowDamageOnSelf","yes");
    ConfigureScenarioDisplay(nullptr);
    Verify(WarheadPolicy::AllowDamageOnSelf(&friendly) &&
        (TechnoRules().features & PH_ALLOW_DAMAGE_ON_SELF),
        "AllowDamageOnSelf enables self damage and enters the rule summary");
    map.Put_String(friendly.Name(),"AllowDamageOnSelf","no");
    ConfigureScenarioDisplay(&map);
    Verify(!WarheadPolicy::AllowDamageOnSelf(&friendly) &&
        !(TechnoRules().features & PH_ALLOW_DAMAGE_ON_SELF),
        "a map AllowDamageOnSelf override removes self damage");
    map.Clear();

    WeaponTypeClass gun("P4_KICK");
    rules.Put_String(gun.Name(),"KickOutPassengers","no");
    ConfigureScenarioDisplay(nullptr);
    Verify(!WeaponPolicy::KickOutPassengers(&gun) &&
        (TechnoRules().features & PH_NO_KICK_OUT_PASSENGERS),
        "KickOutPassengers=false disables passenger ejection and enters the rule summary");
    map.Put_String(gun.Name(),"KickOutPassengers","yes");
    ConfigureScenarioDisplay(&map);
    Verify(WeaponPolicy::KickOutPassengers(&gun) &&
        !(TechnoRules().features & PH_NO_KICK_OUT_PASSENGERS),
        "a map KickOutPassengers override restores passenger ejection");
    map.Clear();
    rules.Clear();
    rules.Put_String("CrateRules","HealBaseNoScatter","no");
    rules.Put_String("General","AircraftWeapon.KickOutPassengers","no");
    ConfigureScenarioDisplay(nullptr);
    Verify(!WeaponPolicy::KickOutPassengers(&gun),"KickOutPassengers inherits the General setting");
    rules.Put_String(gun.Name(),"KickOutPassengers","yes");
    ConfigureScenarioDisplay(nullptr);
    Verify(WeaponPolicy::KickOutPassengers(&gun),
        "a per-weapon KickOutPassengers setting overrides the General setting");

    UnitTypeClass ignoredUnit("P4_IGNORE_UNIT");
    BuildingTypeClass ignoredBuilding("P4_IGNORE_BLD");
    rules.Put_String(ignoredUnit.Name(),"IgnoreForBaseCenter","yes");
    rules.Put_String(ignoredBuilding.Name(),"IgnoreForBaseCenter","yes");
    ConfigureScenarioDisplay(nullptr);
    Verify(TechnoPolicy::IgnoreForBaseCenter(&ignoredUnit) &&
        TechnoPolicy::IgnoreForBaseCenter(&ignoredBuilding) &&
        TechnoFlag(&ignoredUnit,PH_IGNORE_FOR_BASE_CENTER) &&
        (TechnoRules().features & PH_HAS_IGNORE_FOR_BASE_CENTER),
        "IgnoreForBaseCenter indexes eligible types and enters the rule summary");
    map.Put_String(ignoredUnit.Name(),"IgnoreForBaseCenter","no");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoPolicy::IgnoreForBaseCenter(&ignoredUnit) &&
        TechnoPolicy::IgnoreForBaseCenter(&ignoredBuilding),
        "a map IgnoreForBaseCenter override applies per type");
    rules.Put_String(friendly.Name(),"AllowDamageOnSelf","yes");
    rules.Put_String(gun.Name(),"KickOutPassengers","no");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved) && saved.ValidEntries() &&
        saved.header.warheads > 0 && saved.header.weapons > 0,
        "new policy features validate in the structured save block");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        saved.Write(file) && loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.ValidEntries(),
        "new policy features round trip through structured storage");
    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(loaded);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == active && !TechnoPolicy::IgnoreForBaseCenter(&ignoredUnit) &&
        TechnoPolicy::IgnoreForBaseCenter(&ignoredBuilding) &&
        WarheadPolicy::AllowDamageOnSelf(&friendly) && !WeaponPolicy::KickOutPassengers(&gun),
        "restoring new policy features retains their lookups and digest");
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckWarheadPolicy()
{
    using namespace GameExtensions;
    CCINIClass rules;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    WarheadTypeClass lethal("P4_NO_KILL"), ordinary("P4_ORDINARY");
    UnitTypeClass type("P4_TARGET");
    type.MaxStrength = 100;
    rules.Put_String(lethal.Name(), "CanKill", "no");
    struct Target final : UnitClass {
        void Detach_All(bool) override {}
        ~Target() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } unit;
    unit.Class = &type;
    HouseTypeClass country("P4_COUNTRY");
    HouseClass owner(&country);
    unit.House = &owner;
    unit.IsActive = true;
    unit.Strength = 20;
    Verify(WarheadPolicy::Available() && !WarheadPolicy::SuppressKill(&lethal),
        "warhead policy waits for active rules");
    ConfigureScenarioDisplay(nullptr);
    Verify(TechnoFeatures(PH_NO_KILL) && WarheadPolicy::SuppressKill(&lethal) &&
        !WarheadPolicy::SuppressKill(&ordinary), "configured warheads index CanKill=false");
    const auto stamp = YR::Recording::Encode(TechnoRules());
    Verify(!YR::Recording::PreparePlayback(stamp,69) && !YR::Recording::Preparing(),
        "playback requires the warhead policy capability");
    Verify(YR::Recording::PreparePlayback(stamp,71),"prepare playback with the warhead policy capability");
    YR::Recording::Reset();
    int damage = 30;
    unit.ObjectClass::Take_Damage(damage, 0, &lethal);
    Verify(unit.Strength == 1, "lethal damage leaves one health when CanKill is false");
    damage = 30;
    unit.ObjectClass::Take_Damage(damage, 0, &lethal);
    Verify(unit.Strength == 1, "a protected target cannot be killed after reaching one health");
    unit.Strength = 20;
    damage = 10;
    unit.ObjectClass::Take_Damage(damage, 0, &ordinary);
    Verify(unit.Strength == 10, "ordinary warheads keep their native damage");

    NativeSave::PolicyBlock snapshot;
    const auto active = TechnoRules();
    Verify(NativeSave::CapturePolicy(snapshot) &&
        snapshot.header.warheads > 0 && snapshot.ValidEntries(),
        "save warhead policy entries in registry order");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        snapshot.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.header.warheads == snapshot.header.warheads, "warhead policy round trips through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file,5,NativeSave::VariableVersion()),
            "older policy capability rejects saved warhead rules");
    }
    ClearScenarioDisplay();
    Verify(!WarheadPolicy::SuppressKill(&lethal), "clearing rules releases warhead suppression");
    {
        NativeSave::PolicyRestore restoring(loaded);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == active && WarheadPolicy::SuppressKill(&lethal) &&
        !WarheadPolicy::SuppressKill(&ordinary), "restored warhead policy retains its lookup and digest");
    ClearScenarioDisplay();

    rules.Clear();
    rules.Put_String(lethal.Name(),"CanKill","yes");
    ConfigureScenarioDisplay(nullptr);
    const auto ordinaryRules = TechnoRules();
    NativeSave::PolicyBlock plain;
    Verify(!TechnoFeatures(PH_NO_KILL) && ordinaryRules.types, "ordinary warheads leave the policy feature clear");
    Verify(NativeSave::CapturePolicy(plain), "capture rules without warhead policy");
    Verify(!plain.header.warheads, "save omits unused warhead entries");
    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(plain);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == ordinaryRules && !TechnoFeatures(PH_NO_KILL) &&
        !WarheadPolicy::SuppressKill(&lethal), "restoring unused warhead entries preserves the rule digest");
    ClearScenarioDisplay();

    Target forced;
    forced.Class = &type;
    forced.House = &owner;
    forced.IsActive = true;
    forced.Strength = 20;
    rules.Put_String(lethal.Name(), "CanKill", "no");
    ConfigureScenarioDisplay(nullptr);
    damage = 30;
    forced.ObjectClass::Take_Damage(damage, 0, &lethal, nullptr, true);
    Verify(forced.Strength == 0, "forced damage bypasses CanKill=false");
    ClearScenarioDisplay();
    RuleINI = original;
}

static void CheckGatherPalette()
{
    using GameExtensions::Battle::AirArt::GatherPalette;
    AnimTypeClass ore("P6_ORE");
    BSurface surface(1,1,2);
    auto* saved=VisibleSurface;
    VisibleSurface=&surface;
    Verify(!GatherPalette(ore,nullptr),"gather without palette retains native drawer");
    char temp[MAX_PATH]{};
    const auto n=GetTempPathA(MAX_PATH,temp);
    Verify(n && n<MAX_PATH && _snprintf_s(ore.CustomPalette,sizeof(ore.CustomPalette),_TRUNCATE,
        "%syr-ore-%lu-%llu.pal",temp,GetCurrentProcessId(),GetTickCount64())>0,"ore test path");
    const auto file=CreateFileA(ore.CustomPalette,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    Verify(file!=INVALID_HANDLE_VALUE,"create temporary gathering palette");
    unsigned char colors[768]{};
    colors[3]=63;
    DWORD written{};
    const bool ok=WriteFile(file,colors,sizeof(colors),&written,nullptr) && written==sizeof(colors);
    CloseHandle(file);
    auto* custom=GatherPalette(ore,nullptr);
    const bool removed=DeleteFileA(ore.CustomPalette);
    Verify(ok && removed && custom && GatherPalette(ore,nullptr)==custom,"gather uses animation palette cache");
    AnimTypeClass missing("P6_ORE_MISSING");
    strcpy_s(missing.CustomPalette,"P6_MISSING_ORE_TEST.PAL");
    Verify(GatherPalette(missing,custom)==custom,"missing gathering palette keeps caller's drawer");
    AresUI::RebindTheaterPalettes();
    Verify(!GatherPalette(ore,nullptr),"gather retains no borrowed drawer across theater reset");
    VisibleSurface=saved;
}

static void CheckAnimRemap(HouseClass& player)
{
    using namespace GameExtensions;
    CCINIClass rules,map;
    auto* saved=RuleINI;
    RuleINI=&rules;
    const int base=ColorSchemes.Count(), previous=player.Scheme;
    ColorScheme a,b,c,d;
    a.Name=_strdup("P6_A"); b.Name=_strdup("P6_A"); b.IntensityLevels=53;
    c.Name=_strdup("P6_B"); d.Name=_strdup("P6_B"); d.IntensityLevels=53;
    player.Scheme=base+1;
    AnimTypeClass lit("P6_LIT"),plain("P6_PLAIN");
    lit.AltPalette=plain.AltPalette=true;
    rules.Put_String("AudioVisual","AnimRemapDefaultColorScheme","P6_A");
    rules.Put_String("AudioVisual","AnimRemapUseInvokerFallback","yes");
    map.Put_String("AudioVisual","AnimRemapDefaultColorScheme","P6_B");
    ArtINI.Put_String(lit.Name(),"AltPalette.ApplyLighting","yes");
    ArtINI.Put_String(plain.Name(),"AltPalette.UseInvokerFallback","no");
    ConfigureScenarioDisplay(&map);
    Verify(Phase3Rules::DefaultAnimScheme()==base+2 &&
        Phase3Rules::UnownedAnimScheme(&lit,nullptr)==base+3 &&
        Phase3Rules::UnownedAnimScheme(&lit,&player)==base+1 &&
        Phase3Rules::UnownedAnimScheme(&plain,&player)==base+2,
        "unowned animation uses map scheme, invoker opt-out and lit pair");
    ClearScenarioDisplay();
    Verify(Phase3Rules::DefaultAnimScheme()==-1 &&
        Phase3Rules::UnownedAnimScheme(&lit,&player)==-1,"clearing releases animation scheme rules");
    ConfigureScenarioDisplay(nullptr);
    Verify(Phase3Rules::DefaultAnimScheme()==base,"map scheme does not leak into next scenario");
    ClearScenarioDisplay();
    ArtINI.Clear(lit.Name());
    ArtINI.Clear(plain.Name());
    player.Scheme=previous;
    RuleINI=saved;
}

static void CheckWeaponPolicy()
{
    using namespace GameExtensions;
    CheckGatherPalette();
    CCINIClass rules;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    WeaponTypeClass noDelay("P4_BURST_NO_DELAY"), ordinary("P4_BURST_ORDINARY");
    UnitTypeClass carrier("P4_WEAPON_CARRIER");
    noDelay.Burst = 3;
    rules.Put_String(noDelay.Name(), "Burst.NoDelay", "yes");
    rules.Put_String("AudioVisual","LaserZAdjust","-36");
    rules.Put_String(noDelay.Name(),"LaserZAdjust","0");
    WeaponTypeClass positive("P6_POS"),extreme("P6_EXTREME");
    rules.Put_String(positive.Name(),"LaserZAdjust","4096");
    rules.Put_String(extreme.Name(),"LaserZAdjust","-2147483648");
    ConfigureScenarioDisplay(nullptr);
    Verify(Phase3Rules::LaserDepth(&ordinary,-12)==-48 &&
        Phase3Rules::LaserDepth(&ordinary,12)==-36 &&
        Phase3Rules::LaserDepth(&noDelay,-12)==-12 &&
        Phase3Rules::LaserDepth(&positive,-12)==4084 &&
        Phase3Rules::LaserDepth(&extreme,-12)==-12 &&
        Phase3Rules::LaserDepth(nullptr,-12)==-12,
        "laser applies global depth after building clamp with explicit zero override");
    Verify(WeaponPolicy::Available(), "weapon policy capability is published");
    Verify(WeaponPolicy::BurstNoDelay(&noDelay) &&
        !WeaponPolicy::BurstNoDelay(&ordinary),
        "configured weapons index Burst.NoDelay");
    Verify((TechnoRules().features & PH_BURST_NO_DELAY),
        "configured weapons enter the rule summary");

    struct Shooter final : UnitClass {
        WeaponDataStruct data{};
        mutable int fires = 0;
        mutable int allowed = 2;
        bool failFire = false;
        bool detach = false;
        WeaponDataStruct const* Get_Class_Weapon_Data(int) const override { return &data; }
        FireErrorType Can_Fire(AbstractClass*, int, bool) const override
        {
            return allowed-- > 0 ? FIRE_OK : FIRE_CANT;
        }
        BulletClass* Fire_At(AbstractClass*, int) override
        {
            if (failFire) return nullptr;
            if (detach) TarCom = nullptr;
            ++fires;
            BurstIndex = (BurstIndex + 1) % data.Weapon->Burst;
            Arm = 20 + fires;
            return reinterpret_cast<BulletClass*>(this);
        }
        ~Shooter() override { Class = nullptr; House = nullptr; }
    };
    Shooter full;
    full.data.Weapon = &noDelay;
    ordinary.IsHouseColor=false;
    {
        const Coord start(64,80,32);
        auto* beam=full.CreateLaser(&full,0,&ordinary,start);
        Verify(beam && beam->ZAdjust==-36 && beam->Start==start,
            "stationary laser receives depth once without moving the muzzle");
        delete beam;
    }
    full.BurstIndex = 1;
    TechnoPolicy::FireBurstNoDelay(full, nullptr, 0);
    Verify(full.fires == 2 && full.BurstIndex == 0 && full.Arm.Value() == 22,
        "no-delay burst stops on the weapon cycle and keeps the final arm delay");
    Shooter detached;
    detached.data.Weapon = &noDelay;
    detached.TarCom = &full;
    detached.detach = true;
    detached.BurstIndex = 0;
    TechnoPolicy::FireBurstNoDelay(detached, &full, 0);
    Verify(detached.fires == 1 && detached.allowed == 2 && detached.Arm.Value() == 21,
        "target detachment stops a burst before the next targeting query");
    Shooter normal;
    normal.data.Weapon = &ordinary;
    ordinary.Burst = 3;
    TechnoPolicy::FireBurstNoDelay(normal, nullptr, 0);
    Verify(normal.fires == 1 && normal.Arm.Value() == 21, "ordinary weapons fire once through the same entry");
    Shooter wraps;
    wraps.data.Weapon = &noDelay;
    wraps.BurstIndex = 2;
    TechnoPolicy::FireBurstNoDelay(wraps, nullptr, 0);
    Verify(wraps.fires == 1 && wraps.BurstIndex == 0 && wraps.Arm.Value() == 21,
        "a wrapping burst issues no extra shot after the counter returns to zero");
    Shooter limited;
    limited.data.Weapon = &noDelay;
    limited.BurstIndex = 1;
    limited.allowed = 0;
    TechnoPolicy::FireBurstNoDelay(limited, nullptr, 0);
    Verify(limited.fires == 1 && limited.BurstIndex == 2 && limited.Arm.Value() == 21,
        "no-delay burst stops issuing shots when the native can-fire result changes");
    Shooter failed;
    failed.data.Weapon = &noDelay;
    failed.BurstIndex = 1;
    failed.failFire = true;
    TechnoPolicy::FireBurstNoDelay(failed, nullptr, 0);
    Verify(failed.fires == 0 && failed.BurstIndex == 1, "a failed first shot starts no burst");

    NativeSave::PolicyBlock snapshot;
    const auto active = TechnoRules();
    Verify(NativeSave::CapturePolicy(snapshot) && snapshot.header.weapons > 0 &&
        snapshot.ValidEntries(), "save weapon policy entries in registry order");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE |
            STGM_SHARE_EXCLUSIVE, 0, &file)) &&
        snapshot.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.weapons == snapshot.header.weapons &&
        loaded.ValidEntries(), "weapon policy round trips through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file, 7, NativeSave::VariableVersion()),
            "older policy capability rejects saved weapon rules");
    }
    NativeSave::PolicyBlock missing = snapshot;
    missing.header.weapons = 0;
    Verify(!missing.ValidHeader(NativeSave::PolicyVersion()),
        "saved weapon flags require the weapon count");

    const auto stamp = YR::Recording::Encode(TechnoRules());
    Verify((stamp.features & PH_BURST_NO_DELAY) &&
        !YR::Recording::PreparePlayback(stamp, 71) && !YR::Recording::Preparing(),
        "playback requires the no-delay burst capability");
    Verify(YR::Recording::PreparePlayback(stamp, 79),
        "prepare playback with the no-delay burst capability");
    Verify(YR::Recording::FinishPlayback(TechnoRules()) &&
        YR::Recording::Accept(TechnoRules()),
        "native playback carries no-delay burst weapons");
    YR::Recording::Reset();
    ClearScenarioDisplay();
    Verify(!WeaponPolicy::BurstNoDelay(&noDelay), "clearing rules releases weapon policy lookup");
    Verify(Phase3Rules::LaserDepth(&ordinary,-12)==-12,"clearing rules drops laser depth");
    {
        NativeSave::PolicyRestore restoring(loaded);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == active && WeaponPolicy::BurstNoDelay(&noDelay) &&
        !WeaponPolicy::BurstNoDelay(&ordinary),
        "restored weapon policy retains its lookup and digest");
    ClearScenarioDisplay();

    rules.Clear();
    ConfigureScenarioDisplay(nullptr);
    const auto plain = TechnoRules();
    Verify(Phase3Rules::LaserDepth(&ordinary,-12)==-12,"laser adjustment does not leak into the next scenario");
    Verify(!WeaponPolicy::BurstNoDelay(&noDelay) &&
        !(plain.features & PH_BURST_NO_DELAY), "ordinary weapons leave the policy feature clear");
    NativeSave::PolicyBlock savedPlain;
    Verify(NativeSave::CapturePolicy(savedPlain) && !savedPlain.header.weapons,
        "save omits unused weapon entries");
    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(savedPlain);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == plain && !TechnoFeatures(PH_BURST_NO_DELAY),
        "restoring unused weapon entries preserves the rule digest");
    ClearScenarioDisplay();
    RuleINI = original;
}

static void CheckTimerPolicy()
{
    using namespace GameExtensions;
    constexpr uint32_t pauses = PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL |
        PH_NO_RELOAD_UNDER_EMP | PH_NO_RELOAD_TEMPORAL;
    constexpr uint32_t timerSetters = PH_NO_REARM_UNDER_EMP_SET | PH_NO_REARM_TEMPORAL_SET |
        PH_NO_RELOAD_UNDER_EMP_SET | PH_NO_RELOAD_TEMPORAL_SET;
    CCINIClass rules;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    rules.Put_String("General", "NoRearm.UnderEMP", "yes");
    rules.Put_String("General", "NoRearm.Temporal", "no");
    rules.Put_String("General", "NoReload.UnderEMP", "no");
    rules.Put_String("General", "NoReload.Temporal", "yes");
    UnitTypeClass inherited("P4_TIMER_INHERITED"), overridden("P4_TIMER_OVERRIDDEN"),
        both("P4_TIMER_BOTH");
    rules.Put_String(overridden.Name(), "NoRearm.UnderEMP", "no");
    rules.Put_String(overridden.Name(), "NoRearm.Temporal", "yes");
    rules.Put_String(overridden.Name(), "NoReload.UnderEMP", "yes");
    rules.Put_String(overridden.Name(), "NoReload.Temporal", "no");
    rules.Put_String(both.Name(), "NoRearm.UnderEMP", "yes");
    rules.Put_String(both.Name(), "NoRearm.Temporal", "yes");
    rules.Put_String(both.Name(), "NoReload.UnderEMP", "yes");
    rules.Put_String(both.Name(), "NoReload.Temporal", "yes");
    ConfigureScenarioDisplay(nullptr);
    Verify((TechnoPolicy::Capabilities() & 16u) &&
        (TechnoRules().features & pauses) == pauses,
        "timer policy publishes its capability and General rules");
    Verify(!TechnoFlag(&inherited, pauses | timerSetters) &&
        TechnoFlag(&overridden, timerSetters) &&
        TechnoFlag(&overridden, PH_NO_REARM_TEMPORAL | PH_NO_RELOAD_UNDER_EMP) &&
        !TechnoFlag(&overridden, PH_NO_REARM_UNDER_EMP | PH_NO_RELOAD_TEMPORAL),
        "type timer settings inherit or override each General flag");

    UnitClass vehicle;
    vehicle.Class = &inherited;
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, true, false);
    Verify(vehicle.Arm.Value() == 21 && vehicle.ReloadTimer.Value() == 30,
        "EMP pauses only the inherited rearm countdown");
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, false, true);
    Verify(vehicle.Arm.Value() == 20 && vehicle.ReloadTimer.Value() == 31,
        "temporal pause affects only the inherited reload countdown");
    vehicle.Class = &overridden;
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, true, false);
    Verify(vehicle.Arm.Value() == 20 && vehicle.ReloadTimer.Value() == 31,
        "explicit type timer overrides invert both EMP settings");
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, false, true);
    Verify(vehicle.Arm.Value() == 21 && vehicle.ReloadTimer.Value() == 30,
        "explicit type timer overrides invert both temporal settings");
    vehicle.Class = &both;
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, true, true);
    Verify(vehicle.Arm.Value() == 21 && vehicle.ReloadTimer.Value() == 31,
        "simultaneous EMP and temporal pause advances each timer once");
    vehicle.Arm.Stop();
    const int stopped = vehicle.Arm.Value();
    TechnoPolicy::FreezeTimers(vehicle, false, true);
    Verify(!vehicle.Arm.Is_Active() && vehicle.Arm.Value() == stopped,
        "an inactive timer remains stopped while its policy is paused");
    vehicle.Arm = 0;
    TechnoPolicy::FreezeTimers(vehicle, false, true);
    Verify(vehicle.Arm.Is_Active() && vehicle.Arm.Value() == 0,
        "a completed timer remains completed while its policy is paused");
    vehicle.Class = nullptr;

    NativeSave::PolicyBlock snapshot;
    const auto active = TechnoRules();
    Verify(NativeSave::CapturePolicy(snapshot) && snapshot.Count() > 0 &&
        snapshot.ValidEntries(), "save timer policy entries with the enabled type flags");
    Verify(!snapshot.ValidEntries(NativeSave::PolicyVersion() & ~16u),
        "timer policy entries require the timer capability");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE |
            STGM_SHARE_EXCLUSIVE, 0, &file)) &&
        snapshot.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.ValidEntries(), "timer policy round trips through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file, NativeSave::PolicyVersion() & ~16u,
            NativeSave::VariableVersion()), "older policy capability rejects saved timer rules");
    }

    const auto stamp = YR::Recording::Encode(active);
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify((stamp.features & pauses) &&
        !YR::Recording::PreparePlayback(stamp, capabilities & ~16u) &&
        !YR::Recording::Preparing(), "playback requires the timer pause capability");
    Verify(YR::Recording::PreparePlayback(stamp, capabilities),
        "prepare playback with the timer pause capability");
    Verify(YR::Recording::FinishPlayback(active) && YR::Recording::Accept(active),
        "native playback carries the timer pause rules");
    YR::Recording::Reset();

    ClearScenarioDisplay();
    vehicle.Class = &overridden;
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, false, true);
    Verify(vehicle.Arm.Value() == 20 && vehicle.ReloadTimer.Value() == 30,
        "clearing rules releases the timer pause lookup");
    {
        NativeSave::PolicyRestore restoring(loaded);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == active, "restored timer policy retains its digest");
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, false, true);
    Verify(vehicle.Arm.Value() == 21 && vehicle.ReloadTimer.Value() == 30,
        "restored timer policy retains its type override");
    ClearScenarioDisplay();
    vehicle.Class = nullptr;

    rules.Clear();
    ConfigureScenarioDisplay(nullptr);
    const auto plain = TechnoRules();
    vehicle.Class = &inherited;
    vehicle.Arm = 20;
    vehicle.ReloadTimer = 30;
    TechnoPolicy::FreezeTimers(vehicle, true, false);
    Verify(vehicle.Arm.Value() == 20 && vehicle.ReloadTimer.Value() == 30 &&
        !(plain.features & pauses), "ordinary rules leave both timers running");
    vehicle.Class = nullptr;
    ClearScenarioDisplay();
    RuleINI = original;
}

static void CheckBuildingWaypointsPolicy(HouseClass& player)
{
    using namespace GameExtensions;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    BuildingTypeClass buildingType("P4BW_BUILDING");
    Verify(!TechnoFeatures(PH_BUILDING_WAYPOINTS) && !buildingType.CanUseWaypoint(),
        "building waypoints default off");

    rules.Put_String("General", "BuildingWaypoints", "yes");
    ConfigureScenarioDisplay(nullptr);
    Verify(TechnoFeatures(PH_BUILDING_WAYPOINTS) && buildingType.CanUseWaypoint(),
        "building waypoints policy reaches building types");

    struct Site final : BuildingClass {
        Site(BuildingTypeClass& type, HouseClass& house) : BuildingClass(&type, &house) {
            IsDown = IsDiscoveredByPlayer = IsActive = true;
            Strength = 100;
            IsInLimbo = false;
            CurrentMission = MISSION_GUARD;
            MissionQueue = MISSION_NONE;
        }
        ~Site() override {
            IsDown = false;
            IsInLimbo = true;
            if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
        }
    } site(buildingType, player);
    CellClass tile;
    tile.CellID = Cell(0, 0);
    const int length = Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto* savedTile = length ? Map.Array[0] : nullptr;
    Map.Array[0] = &tile;
    const bool planning = PlanningNodeClass::PlanningModeActive;
    PlanningNodeClass::PlanningModeActive = true;
    const int before = OutList.Count;
    site.Active_Click_With(ACTION_MOVE, Cell(0, 0), Cell(0, 0), false);
    Verify(OutList.Count == before,
        "building waypoints suppress non-attack cell commands while planning");
    PlanningNodeClass::PlanningModeActive = false;
    Verify(site.Active_Click_With(ACTION_MOVE, Cell(0, 0), Cell(0, 0), false),
        "ordinary building cell commands remain active outside planning");
    const auto toBuild = buildingType.ToBuild;
    buildingType.ToBuild = RTTI_UNITTYPE;
    PlanningNodeClass::PlanningModeActive = true;
    const int beforeObject = OutList.Count;
    Verify(site.Active_Click_With(ACTION_SELF, &site, false) &&
        OutList.Count == beforeObject,
        "building waypoints suppress non-attack object commands while planning");
    PlanningNodeClass::PlanningModeActive = false;
    Verify(site.Active_Click_With(ACTION_SELF, &site, false) &&
        OutList.Count > beforeObject,
        "ordinary building object commands remain active outside planning");
    buildingType.ToBuild = toBuild;
    if (!before) OutList.Init();
    PlanningNodeClass::PlanningModeActive = planning;
    Map.Array[0] = savedTile;
    if (!length) Map.Array.Resize(0);

    NativeSave::PolicyBlock snapshot;
    const auto active = TechnoRules();
    Verify(NativeSave::CapturePolicy(snapshot) &&
        (snapshot.header.globalFeatures & PH_BUILDING_WAYPOINTS) &&
        snapshot.ValidEntries(), "save building waypoint policy");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE |
            STGM_SHARE_EXCLUSIVE, 0, &file)) &&
        snapshot.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        (loaded.header.globalFeatures & PH_BUILDING_WAYPOINTS) && loaded.ValidEntries(),
        "building waypoint policy round trips through structured storage");
    auto invalid = snapshot;
    invalid.header.schema = 19;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "building waypoint policy rejects the previous policy schema");
    invalid = snapshot;
    invalid.header.globalFeatures |= 1u << 31;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "building waypoint policy rejects unknown global feature bits");

    const auto stamp = YR::Recording::Encode(active);
    auto waypointStamp = stamp;
    waypointStamp.features &= ~uint32_t(PH_ADJACENT_WALL_DAMAGE);
    auto waypointRules = active;
    waypointRules.features &= ~uint32_t(PH_ADJACENT_WALL_DAMAGE);
    Verify((waypointStamp.features & PH_BUILDING_WAYPOINTS) &&
        YR::Recording::PreparePlayback(waypointStamp, 5u) &&
        YR::Recording::FinishPlayback(waypointRules) && YR::Recording::Accept(waypointRules),
        "building waypoint playback needs only existing policy capabilities");
    YR::Recording::Reset();

    rules.Put_String("General", "BuildingWaypoints", "no");
    ConfigureScenarioDisplay(nullptr);
    Verify(!TechnoFeatures(PH_BUILDING_WAYPOINTS),
        "explicit rules false disables building waypoints");
    map.Put_String("General", "BuildingWaypoints", "yes");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFeatures(PH_BUILDING_WAYPOINTS) && buildingType.CanUseWaypoint(),
        "map building waypoint rules override the rules layer");
    {
        NativeSave::PolicyRestore restoring(snapshot);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoFeatures(PH_BUILDING_WAYPOINTS) && TechnoRules() == active,
        "restoring saved building waypoint policy retains its digest");
    ClearScenarioDisplay();
    Verify(!TechnoFeatures(PH_BUILDING_WAYPOINTS) && !buildingType.CanUseWaypoint(),
        "clearing rules releases building waypoint policy");
    RuleINI = original;
}

static void CheckAdjacentWallPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    UnitTypeClass type("P4ADJWALL");
    ClearScenarioDisplay();
    Verify(TechnoPolicy::AdjacentWallDamage(77) == 77,
        "adjacent wall damage falls back to the supplied native value before configuration");
    Verify((TechnoPolicy::Capabilities() & 64u) != 0,
        "configured adjacent wall damage publishes its capability");

    rules.Put_String("CombatDamage", "AdjacentWallDamage", "300");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    Verify((active.features & PH_ADJACENT_WALL_DAMAGE) != 0,
        "configured adjacent wall damage publishes its policy flag");
    Verify(TechnoPolicy::AdjacentWallDamage(200) == 300,
        "configured adjacent wall damage replaces the native recursion value");

    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved) &&
        (saved.header.globalFeatures & PH_ADJACENT_WALL_DAMAGE) &&
        saved.header.adjacentWallDamage == 300 &&
        saved.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        saved.ValidEntries(), "capture configured adjacent wall damage policy");
    auto invalid = saved;
    invalid.header.globalFeatures &= ~unsigned(PH_ADJACENT_WALL_DAMAGE);
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "adjacent wall damage requires its global policy flag");
    invalid = saved;
    --invalid.header.schema;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "older policy schema rejects saved adjacent wall damage");
    invalid = saved;
    invalid.header.globalFeatures |= PH_CRATE_REROLL;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "unknown global feature rejects saved adjacent wall damage");
    Verify(saved.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        !saved.ValidHeader(NativeSave::PolicyVersion() & ~64u, NativeSave::VariableVersion()),
        "saved adjacent wall damage requires the wall damage capability");

    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            0, &file)) && saved.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.adjacentWallDamage == 300 && loaded.header.globalFeatures == saved.header.globalFeatures &&
        loaded.ValidEntries(), "adjacent wall damage round trips through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file, NativeSave::PolicyVersion() & ~64u, NativeSave::VariableVersion()),
            "older policy capability rejects saved adjacent wall damage");
    }

    map.Put_String("CombatDamage", "AdjacentWallDamage", "0");
    ConfigureScenarioDisplay(&map);
    NativeSave::PolicyBlock zero;
    Verify(TechnoPolicy::AdjacentWallDamage(200) == 0 && TechnoRules().digest != active.digest &&
        NativeSave::CapturePolicy(zero) && zero.header.adjacentWallDamage == 0 &&
        zero.ValidHeader(NativeSave::PolicyVersion(), NativeSave::VariableVersion()),
        "zero adjacent wall damage is stored rather than treated as the native default");
    map.Put_String("CombatDamage", "AdjacentWallDamage", "-1");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::AdjacentWallDamage(200) == -1 && TechnoRules().digest != active.digest,
        "negative adjacent wall damage is preserved without clamping");
    map.Put_String("CombatDamage", "AdjacentWallDamage", "invalid");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::AdjacentWallDamage(200) == 300 && TechnoRules() == active,
        "invalid map adjacent wall damage falls back to the rules value");

    ClearScenarioDisplay();
    Verify(TechnoPolicy::AdjacentWallDamage(77) == 77 && !TechnoFeatures(PH_ADJACENT_WALL_DAMAGE),
        "clearing adjacent wall damage restores the supplied native value");
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == active && TechnoPolicy::AdjacentWallDamage(200) == 300,
        "restoring adjacent wall damage keeps the value and policy digest");

    const auto stamp = YR::Recording::Encode(active);
    Verify((stamp.features & PH_ADJACENT_WALL_DAMAGE) &&
        !YR::Recording::PreparePlayback(stamp, NativeSave::PolicyVersion() & ~64u) &&
        !YR::Recording::Preparing(), "playback requires the wall damage policy capability");
    Verify(YR::Recording::PreparePlayback(stamp, NativeSave::PolicyVersion()) &&
        YR::Recording::FinishPlayback(TechnoRules()) && YR::Recording::Accept(TechnoRules()),
        "native playback carries configured adjacent wall damage");
    YR::Recording::Reset();
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckEngineerPolicy(HouseClass& player)
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    InfantryTypeClass engineerType("P4ENGINEER");
    BuildingTypeClass buildingType("P4REPAIRBASE");
    buildingType.MaxStrength = 1000;
    BuildingClass site;
    site.Class = &buildingType;
    site.House = &player;

    Verify(EngineerRepairHealth(400,1000,0) == 1000 &&
        EngineerRepairHealth(400,1000,250) == 650 &&
        EngineerRepairHealth(950,1000,250) == 1000 &&
        EngineerRepairHealth(400,1000,-20) == 600 &&
        EngineerRepairHealth(900,1000,-100) == 1000 &&
        EngineerRepairHealth(0,0,50) == 0,
        "engineer repair amounts respect full, bounded and percentage modes");
    ClearScenarioDisplay();
    Verify((TechnoPolicy::Capabilities() & PH_TECHNO_CAP_ENGINEER_REPAIR) != 0,
        "engineer repair publishes its capability");
    Verify(!TechnoPolicy::EngineerRenovate(site,&engineerType),
        "unconfigured engineer repair retains the native renovation path");

    const auto originalSound = Rule->BuildingRepairedSound;
    Rule->BuildingRepairedSound = -1;
    rules.Put_String(engineerType.Name(),"EngineerRepairAmount","250");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    Verify((active.features & PH_ENGINEER_REPAIR) != 0,
        "configured engineer repair publishes its summary feature");
    site.Strength = 400;
    site.EstimatedHealth = 400;
    site.IsDamagedAnims = true;
    Verify(TechnoPolicy::EngineerRenovate(site,&engineerType) &&
        site.Strength == 650 && site.EstimatedHealth == 650 && !site.IsDamagedAnims,
        "engineer repair applies its positive amount and updates the damaged animation state");

    NativeSave::PolicyBlock saved;
    Verify(NativeSave::CapturePolicy(saved), "capture the configured engineer repair policy");
    const auto offset = saved.Offset(YR_TECHNO_INFANTRY) + engineerType.Fetch_Heap_ID();
    Verify(saved.ValidEntries(), "saved engineer repair policy entries validate");
    Verify(saved.data.at(offset).engineerRepairAmount == 250,
        "save the configured engineer repair amount");
    Verify(saved.header.globalFeatures == policyDefaults,
        "engineer repair adds no global feature to the saved header");
    Verify((saved.header.globalFeatures & PH_ENGINEER_REPAIR) == 0,
        "engineer repair summary bit is excluded from global policy features");
    Verify((saved.data.at(offset).flags & PH_ENGINEER_REPAIR) == 0,
        "engineer repair summary bit is not stored in type policy flags");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        saved.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.ValidEntries() && loaded.data.at(offset).engineerRepairAmount == 250,
        "engineer repair amount round trips through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file,NativeSave::PolicyVersion() & ~128u,NativeSave::VariableVersion()),
            "older policy capability rejects saved engineer repair amounts");
    }
    auto invalid = saved;
    --invalid.header.schema;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(),NativeSave::VariableVersion()),
        "previous policy schema rejects saved engineer repair amounts");
    invalid = saved;
    invalid.header.globalFeatures |= PH_ENGINEER_REPAIR;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion(),NativeSave::VariableVersion()),
        "engineer repair summary bit is not a global feature");

    map.Put_String(buildingType.Name(),"EngineerRepairAmount","-20");
    ConfigureScenarioDisplay(&map);
    site.Strength = 400;
    site.EstimatedHealth = 400;
    site.IsDamagedAnims = true;
    Verify(TechnoPolicy::EngineerRenovate(site,&engineerType) &&
        site.Strength == 600 && site.EstimatedHealth == 600 && !site.IsDamagedAnims,
        "map engineer repair amount overrides the engineer and uses the smaller result");
    map.Put_String(buildingType.Name(),"EngineerRepairAmount","invalid");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoRules() == active,
        "invalid map engineer repair amount retains the rules value");

    ClearScenarioDisplay();
    rules.Clear();
    map.Clear();
    rules.Put_String(buildingType.Name(),"BuildingRepairedSound","none");
    ConfigureScenarioDisplay(nullptr);
    const auto soundOnly = TechnoRules();
    Verify(!(soundOnly.features & PH_ENGINEER_REPAIR),
        "repair sound override does not enable repair-amount simulation");
    site.Strength = 400;
    site.EstimatedHealth = 400;
    site.IsDamagedAnims = true;
    Verify(TechnoPolicy::EngineerRenovate(site,&engineerType) &&
        site.Strength == 1000 && site.EstimatedHealth == 1000 && !site.IsDamagedAnims,
        "repair sound override selects the custom renovation path with a full repair");
    ClearScenarioDisplay();
    rules.Clear();
    rules.Put_String(buildingType.Name(),"EngineerRepairAmount","0");
    ConfigureScenarioDisplay(nullptr);
    Verify(!TechnoPolicy::EngineerRenovate(site,&engineerType) &&
        !(TechnoRules().features & PH_ENGINEER_REPAIR),
        "zero engineer repair amount retains the native renovation path");

    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(saved);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoRules() == active, "restoring engineer repair policy retains its digest");
    site.Strength = 400;
    site.EstimatedHealth = 400;
    site.IsDamagedAnims = true;
    Verify(TechnoPolicy::EngineerRenovate(site,&engineerType) && site.Strength == 650,
        "restoring engineer repair policy retains its amount");
    const auto stamp = YR::Recording::Encode(active);
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify((stamp.features & PH_ENGINEER_REPAIR) &&
        !YR::Recording::PreparePlayback(stamp,capabilities & ~128u) && !YR::Recording::Preparing(),
        "playback requires the engineer repair policy capability");
    Verify(YR::Recording::PreparePlayback(stamp,capabilities) &&
        YR::Recording::FinishPlayback(active) && YR::Recording::Accept(active),
        "native playback carries configured engineer repair amounts");
    YR::Recording::Reset();
    ClearScenarioDisplay();
    Rule->BuildingRepairedSound = originalSound;
    site.Class = nullptr;
    site.House = nullptr;
    RuleINI = original;
    Session.Type = mode;
}

static void CheckCrateRerollPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    UnitTypeClass active("P4CRATEREROLL"), ordinary("P4CRATEREROLLOFF");
    {
        int draws=0,probes=0;
        auto never=[&](int,bool sample) {
            if (!sample) ++probes;
            return CrateRerollKeeps(1.f,INT_MAX);
        };
        auto first=[&] { ++draws; return 0; };
        Verify(CrateChoice(0,0,first,never)==-1 && !draws,"F151 empty pool consumes no random draw");
        Verify(CrateChoice(0,3,first,never)==-1 && draws==3 && probes==3,
            "F151 all mandatory rerolls terminate in the money fallback");
        draws=probes=0;
        const int pick=CrateChoice(0,2,[&]{return ++draws==4 ? 1 : 0;},[&](int i,bool roll){
            if (!roll) ++probes;
            return i==1;
        });
        Verify(pick==1 && draws==4 && probes==2,"F151 sparse legal pool preserves original draw order");
        draws=0;
        Verify(CrateChoice(0,3,first,[](int,bool roll){return roll;})==0 && draws==1,
            "F151 ordinary reward does not need a probe");
    }
    ClearScenarioDisplay();
    Verify(!TechnoPolicy::CrateGoodieRerollChance(&active) &&
        !TechnoPolicy::CrateGoodieRerollChance(&ordinary) &&
        !TechnoFeatures(PH_CRATE_REROLL),
        "random crate reroll defaults to off");

    rules.Put_String(active.Name(), "CrateGoodie.RerollChance", "0.25");
    ConfigureScenarioDisplay(nullptr);
    Verify(TechnoPolicy::CrateGoodieRerollChance(&active) == 0.25f &&
        !TechnoPolicy::CrateGoodieRerollChance(&ordinary) &&
        (TechnoPolicy::Capabilities() & 32u) &&
        (TechnoRules().features & PH_CRATE_REROLL),
        "rules configure CrateGoodie.RerollChance and publish its capability");
    Verify(!CrateRerollKeeps(0.25f, 536870912) && CrateRerollKeeps(0.25f, 536870913) &&
        !CrateRerollKeeps(1.0f, 2147483647),
        "a random roll above the chance keeps the candidate");

    map.Put_String(active.Name(), "CrateGoodie.RerollChance", "0");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoPolicy::CrateGoodieRerollChance(&active) &&
        !TechnoFeatures(PH_CRATE_REROLL),
        "a zero map reroll chance overrides rules and removes the feature");
    map.Put_String(active.Name(), "CrateGoodie.RerollChance", "bad");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::CrateGoodieRerollChance(&active) == 0.25f,
        "an invalid map reroll chance retains the rules value");
    map.Put_String(active.Name(), "CrateGoodie.RerollChance", "2");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::CrateGoodieRerollChance(&active) == 1.0f,
        "a map reroll chance above one is clamped to one");
    const auto activeRules = TechnoRules();

    NativeSave::PolicyBlock snapshot;
    Verify(NativeSave::CapturePolicy(snapshot) &&
        snapshot.header.unitCrateRerolls == snapshot.header.counts[YR_TECHNO_UNIT] &&
        snapshot.unitCrateRerollValues.size() == snapshot.header.unitCrateRerolls &&
        snapshot.ValidEntries(), "save every unit's random crate reroll chance");
    bool savedOne = false;
    for (const auto bits : snapshot.unitCrateRerollValues) savedOne |= bits == 0x3f800000u;
    Verify(savedOne, "a one-valued reroll chance stores its binary32 representation");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory, STGM_CREATE | STGM_READWRITE |
            STGM_SHARE_EXCLUSIVE, 0, &file)) &&
        snapshot.Write(file) &&
        loaded.Read(file, NativeSave::PolicyVersion(), NativeSave::VariableVersion()) &&
        loaded.header.unitCrateRerolls == snapshot.header.unitCrateRerolls &&
        loaded.unitCrateRerollValues == snapshot.unitCrateRerollValues &&
        loaded.ValidEntries(), "random crate reroll chances round trip through structured storage");
    {
        NativeSave::PolicyBlock incompatible;
        Verify(!incompatible.Read(file, NativeSave::PolicyVersion() & ~32u,
            NativeSave::VariableVersion()), "older policy capability rejects saved reroll chances");
    }
    NativeSave::PolicyBlock invalid = snapshot;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion() & ~32u),
        "saved reroll chances require their policy capability");
    invalid = snapshot;
    invalid.header.unitCrateRerolls = 0;
    Verify(!invalid.ValidEntries(), "reroll chance values require their saved count");
    invalid = snapshot;
    invalid.header.unitCrateRerolls = snapshot.header.counts[YR_TECHNO_UNIT] + 1;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "reroll chance counts must match the saved units");
    invalid = snapshot;
    invalid.unitCrateRerollValues[0] = 0x3f800001u;
    Verify(!invalid.ValidEntries(), "saved reroll chances must be binary32 values in zero to one");
    invalid = snapshot;
    for (auto& bits : invalid.unitCrateRerollValues) bits = 0;
    Verify(!invalid.ValidEntries(), "saved reroll chances must include an enabled value");

    const auto stamp = YR::Recording::Encode(activeRules);
    const auto capabilities = TechnoPolicy::Capabilities();
    Verify((stamp.features & PH_CRATE_REROLL) &&
        !YR::Recording::PreparePlayback(stamp, capabilities & ~32u) &&
        !YR::Recording::Preparing(), "playback requires the crate reroll capability");
    Verify(YR::Recording::PreparePlayback(stamp, capabilities) &&
        YR::Recording::FinishPlayback(activeRules) &&
        YR::Recording::Accept(activeRules), "native playback carries random crate reroll chances");
    YR::Recording::Reset();

    ClearScenarioDisplay();
    Verify(!TechnoPolicy::CrateGoodieRerollChance(&active) &&
        !TechnoFeatures(PH_CRATE_REROLL), "clearing rules releases random crate reroll policy");
    {
        NativeSave::PolicyRestore restoring(snapshot);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == activeRules && TechnoPolicy::CrateGoodieRerollChance(&active) == 1.0f &&
        !TechnoPolicy::CrateGoodieRerollChance(&ordinary),
        "restoring random crate reroll chances keeps their lookup and digest");
    ClearScenarioDisplay();

    rules.Clear();
    map.Clear();
    ConfigureScenarioDisplay(nullptr);
    const auto plain = TechnoRules();
    Verify(!(plain.features & PH_CRATE_REROLL) &&
        !TechnoPolicy::CrateGoodieRerollChance(&active),
        "unconfigured units leave random crate reroll policy clear");
    NativeSave::PolicyBlock savedPlain;
    Verify(NativeSave::CapturePolicy(savedPlain) && !savedPlain.header.unitCrateRerolls &&
        savedPlain.unitCrateRerollValues.empty(),
        "save omits unused reroll chance entries");
    ClearScenarioDisplay();
    {
        NativeSave::PolicyRestore restoring(savedPlain);
        ConfigureScenarioDisplay(nullptr);
    }
    Verify(TechnoRules() == plain && !TechnoFeatures(PH_CRATE_REROLL),
        "restoring unused reroll chance entries preserves the rule digest");
    ClearScenarioDisplay();
    RuleINI = original;
    Session.Type = mode;
}

static void CheckBerzerkPolicy()
{
    using namespace GameExtensions;
    const auto mode = Session.Type;
    Session.Type = GAME_NORMAL;
    CCINIClass rules, map;
    auto* original = RuleINI;
    RuleINI = &rules;
    rules.Put_String("CrateRules", "HealBaseNoScatter", "no");
    HouseTypeClass mine("P4B_MINE"), allied("P4B_ALLY"), enemy("P4B_ENEMY"), neutral("P4B_NEUTRAL");
    mine.IsMultiplayPassive = allied.IsMultiplayPassive = enemy.IsMultiplayPassive = false;
    neutral.IsMultiplayPassive = true;
    HouseClass owner(&mine), ally(&allied), rival(&enemy), civilian(&neutral);
    owner.Add_Starting_Allies(ally.Spy_Mask());
    Verify(owner.Is_Ally(&ally) && !owner.Is_Ally(&rival) && !owner.Is_Ally(&civilian),
        "Berzerk fixture distinguishes owner, ally, enemy and neutral houses");
    Verify(TechnoPolicy::BerzerkTargeting() == 15 &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&rival) &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&civilian),
        "Berzerk target house filtering defaults to all");

    UnitTypeClass attackerType("P4B_ATTACKER"), targetType("P4B_TARGET");
    attackerType.BerserkFriendly = targetType.BerserkFriendly = false;
    UnitClass attacker, target;
    attacker.Class = &attackerType;
    attacker.House = &owner;
    static_cast<TechnoClass&>(attacker).Berzerk = true;
    target.Class = &targetType;
    target.House = &rival;
    target.IsInLimbo = false;
    target.IsActive = true;
    target.Strength = 20;
    CellClass tile;
    tile.CellID = Cell(0,0);
    const int length = Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto* saved = length ? Map.Array[0] : nullptr;
    Map.Array[0] = &tile;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_CANT,
        "unfiltered Berzerk targeting preserves the native weapon check");

    rules.Put_String("CombatDamage","BerzerkTargeting","owner");
    ConfigureScenarioDisplay(nullptr);
    Verify(TechnoPolicy::BerzerkTargeting() == 1 &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&owner) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&ally) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&rival) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&civilian),
        "owner-only Berzerk targeting permits only the firing house");
    target.House = &owner;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_CANT,
        "owner-only Berzerk targeting allows a weaponless self-house target to reach the weapon check");
    target.House = &ally;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_ILLEGAL,
        "owner-only Berzerk targeting rejects an allied target before firing");
    target.House = &rival;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_ILLEGAL,
        "owner-only Berzerk targeting rejects an enemy target before firing");

    map.Put_String("CombatDamage","BerzerkTargeting","allies,neutral");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::BerzerkTargeting() == 10 &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&ally) &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&civilian) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&owner) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&rival),
        "map Berzerk targeting overrides rules for allies and neutral houses");
    target.House = &ally;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_CANT,
        "map Berzerk targeting allows an allied target to reach the weapon check");
    target.House = &civilian;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_CANT,
        "map Berzerk targeting allows a neutral target to reach the weapon check");
    target.House = &owner;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_ILLEGAL,
        "map Berzerk targeting rejects an own-house target when owner is excluded");

    rules.Put_String("CombatDamage","BerzerkTargeting","team");
    map.Put_String("CombatDamage","BerzerkTargeting","bad");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::BerzerkTargeting() == 3 &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&ally) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&rival),
        "invalid map Berzerk targeting retains the team rules value");

    map.Put_String("CombatDamage","BerzerkTargeting","none");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoPolicy::BerzerkTargeting() == 0 &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&owner) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&ally) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&rival) &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&civilian),
        "explicit none keeps Berzerk targeting active with no eligible houses");
    target.House = &owner;
    Verify(attacker.Can_Fire(&target,0,false) == FIRE_ILLEGAL,
        "explicit none rejects every Berzerk target before firing");
    NativeSave::PolicyBlock savedPolicy;
    Verify((TechnoRules().features & (PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK)) ==
        PH_BERZERK_TARGETING && NativeSave::CapturePolicy(savedPolicy) &&
        savedPolicy.header.globalFeatures == (policyDefaults | PH_BERZERK_TARGETING) && savedPolicy.ValidEntries(),
        "save an active empty Berzerk target mask");
    ILockBytesPtr memory;
    IStoragePtr file;
    NativeSave::PolicyBlock loaded;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        savedPolicy.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.header.globalFeatures == (policyDefaults | PH_BERZERK_TARGETING) && loaded.ValidEntries(),
        "Berzerk targeting policy round trips through structured storage");
    NativeSave::PolicyBlock stale = loaded;
    --stale.header.schema;
    Verify(!stale.Write(file), "earlier policy schema rejects Berzerk targeting rules");
    NativeSave::PolicyBlock invalid = savedPolicy;
    invalid.header.globalFeatures = PH_BERZERK_TARGETING_MASK;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "Berzerk targeting rejects a mask without the active feature");
    invalid.header.globalFeatures = PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK;
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "Berzerk targeting stores all houses as the default without a mask");

    target.House = &owner;
    ClearScenarioDisplay();
    Verify(TechnoPolicy::BerzerkTargeting() == 15 &&
        TechnoPolicy::BerzerkTargetAllowed(&owner,&rival) &&
        attacker.Can_Fire(&target,0,false) == FIRE_CANT,
        "clearing Berzerk policy restores unrestricted native targeting");
    {
        NativeSave::PolicyRestore restoring(loaded);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoPolicy::BerzerkTargeting() == 0 &&
        !TechnoPolicy::BerzerkTargetAllowed(&owner,&owner) &&
        attacker.Can_Fire(&target,0,false) == FIRE_ILLEGAL,
        "restoring Berzerk policy retains the active empty target mask");
    ClearScenarioDisplay();

    rules.Put_String("CombatDamage","BerzerkTargeting","team");
    map.Put_String("CombatDamage","BerzerkTargeting","enemy");
    ConfigureScenarioDisplay(&map);
    const auto active = TechnoRules();
    const auto stamp = YR::Recording::Encode(active);
    Verify((stamp.features & (PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK)) ==
        (PH_BERZERK_TARGETING | (4u << PH_BERZERK_TARGETING_SHIFT)) &&
        YR::Recording::PreparePlayback(stamp,69) && YR::Recording::FinishPlayback(active) &&
        YR::Recording::Accept(active), "native playback carries canonical Berzerk targeting");
    auto noncanonical = stamp;
    noncanonical.features = (noncanonical.features & ~uint32_t(PH_BERZERK_TARGETING_MASK)) |
        PH_BERZERK_TARGETING_MASK;
    Verify(!YR::Recording::PreparePlayback(noncanonical,69) && !YR::Recording::Preparing(),
        "playback rejects explicit all Berzerk target houses");
    noncanonical = stamp;
    noncanonical.features &= ~uint32_t(PH_BERZERK_TARGETING);
    Verify(!YR::Recording::PreparePlayback(noncanonical,69) && !YR::Recording::Preparing(),
        "playback rejects Berzerk target bits without the active feature");
    YR::Recording::Reset();

    map.Put_String("CombatDamage","BerzerkTargeting","all");
    ConfigureScenarioDisplay(&map);
    target.House = &rival;
    Verify(TechnoPolicy::BerzerkTargeting() == 15 &&
        !(TechnoRules().features & (PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK)) &&
        attacker.Can_Fire(&target,0,false) == FIRE_CANT,
        "explicit map all removes the Berzerk targeting feature");
    ClearScenarioDisplay();

    rules.Put_String("CrateRules","CrateOnlyOnLand","yes");
    ConfigureScenarioDisplay(nullptr);
    Verify(TechnoFeatures(PH_CRATE_ONLY_ON_LAND) &&
        (TechnoRules().features & PH_CRATE_ONLY_ON_LAND),
        "rules enable random crate placement on land only");
    map.Put_String("CrateRules","CrateOnlyOnLand","no");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFeatures(PH_CRATE_ONLY_ON_LAND) &&
        !(TechnoRules().features & PH_CRATE_ONLY_ON_LAND),
        "explicit map false disables land-only random crate placement");
    map.Put_String("CrateRules","CrateOnlyOnLand","bad");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFeatures(PH_CRATE_ONLY_ON_LAND),
        "invalid map crate placement retains the rules value");
    rules.Put_String("CrateRules","CrateOnlyOnLand","no");
    map.Put_String("CrateRules","CrateOnlyOnLand","TRUE");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFeatures(PH_CRATE_ONLY_ON_LAND),
        "map true enables land-only random crate placement independently");
    const auto crateActive = TechnoRules();
    savedPolicy = {};
    Verify(NativeSave::CapturePolicy(savedPolicy) &&
        savedPolicy.header.globalFeatures == (policyDefaults | PH_CRATE_ONLY_ON_LAND) &&
        savedPolicy.ValidEntries(), "save land-only random crate placement policy");
    loaded = {};
    Verify(SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        savedPolicy.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.header.globalFeatures == (policyDefaults | PH_CRATE_ONLY_ON_LAND) && loaded.ValidEntries(),
        "land-only crate placement policy round trips through structured storage");
    invalid = savedPolicy;
    invalid.header.globalFeatures = PH_CRATE_ONLY_ON_LAND | (1u << 31);
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "crate placement policy rejects unknown global feature bits");
    rules.Put_String("CrateRules","CrateOnlyOnLand","no");
    ConfigureScenarioDisplay(nullptr);
    Verify(!TechnoFeatures(PH_CRATE_ONLY_ON_LAND),
        "explicit rules false disables land-only random crate placement");
    {
        NativeSave::PolicyRestore restoring(savedPolicy);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoFeatures(PH_CRATE_ONLY_ON_LAND) &&
        TechnoRules() == crateActive,
        "restoring saved crate placement keeps its policy summary");
    const auto crateStamp = YR::Recording::Encode(TechnoRules());
    Verify((crateStamp.features & PH_CRATE_ONLY_ON_LAND) &&
        YR::Recording::PreparePlayback(crateStamp,69) &&
        YR::Recording::FinishPlayback(TechnoRules()) && YR::Recording::Accept(TechnoRules()),
        "native playback carries land-only random crate placement");
    auto unknownCrateStamp = crateStamp;
    unknownCrateStamp.features |= 1u << 10;
    Verify(!YR::Recording::PreparePlayback(unknownCrateStamp,69) && !YR::Recording::Preparing(),
        "playback rejects unknown crate policy feature bits");
    YR::Recording::Reset();
    ClearScenarioDisplay();

    rules.Put_String("CrateRules","HealBaseNoScatter","yes");
    map.Put_String("CrateRules","HealBaseNoScatter","");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFeatures(PH_HEAL_BASE_NO_SCATTER) &&
        (TechnoRules().features & PH_HEAL_BASE_NO_SCATTER),
        "rules enable scatter-free base healing");
    map.Put_String("CrateRules","HealBaseNoScatter","no");
    ConfigureScenarioDisplay(&map);
    Verify(!TechnoFeatures(PH_HEAL_BASE_NO_SCATTER) &&
        !(TechnoRules().features & PH_HEAL_BASE_NO_SCATTER),
        "explicit map false disables scatter-free base healing");
    map.Put_String("CrateRules","HealBaseNoScatter","bad");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFeatures(PH_HEAL_BASE_NO_SCATTER),
        "invalid map scattering option retains the rules value");
    rules.Put_String("CrateRules","HealBaseNoScatter","no");
    map.Put_String("CrateRules","HealBaseNoScatter","TRUE");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoFeatures(PH_HEAL_BASE_NO_SCATTER),
        "map true enables scatter-free base healing independently");
    const auto healActive = TechnoRules();
    savedPolicy = {};
    Verify(NativeSave::CapturePolicy(savedPolicy) &&
        (savedPolicy.header.globalFeatures & PH_HEAL_BASE_NO_SCATTER) &&
        savedPolicy.ValidEntries(), "save scatter-free base healing policy");
    loaded = {};
    Verify(SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        savedPolicy.Write(file) &&
        loaded.Read(file,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        loaded.header.globalFeatures == savedPolicy.header.globalFeatures && loaded.ValidEntries(),
        "scatter-free base healing policy round trips through structured storage");
    invalid = savedPolicy;
    invalid.header.globalFeatures = PH_HEAL_BASE_NO_SCATTER | (1u << 31);
    Verify(!invalid.ValidHeader(NativeSave::PolicyVersion()),
        "base healing policy rejects unknown global feature bits");
    rules.Put_String("CrateRules","HealBaseNoScatter","no");
    ConfigureScenarioDisplay(nullptr);
    Verify(!TechnoFeatures(PH_HEAL_BASE_NO_SCATTER),
        "explicit rules false disables scatter-free base healing");
    {
        NativeSave::PolicyRestore restoring(savedPolicy);
        ConfigureScenarioDisplay(&map);
    }
    Verify(TechnoFeatures(PH_HEAL_BASE_NO_SCATTER) &&
        TechnoRules() == healActive,
        "restoring saved base healing keeps its policy summary");
    const auto healStamp = YR::Recording::Encode(TechnoRules());
    Verify((healStamp.features & PH_HEAL_BASE_NO_SCATTER) &&
        YR::Recording::PreparePlayback(healStamp,69) &&
        YR::Recording::FinishPlayback(TechnoRules()) && YR::Recording::Accept(TechnoRules()),
        "native playback carries scatter-free base healing");
    auto unknownHealStamp = healStamp;
    unknownHealStamp.features |= 1u << 10;
    Verify(!YR::Recording::PreparePlayback(unknownHealStamp,69) && !YR::Recording::Preparing(),
        "playback rejects unknown base healing policy feature bits");
    YR::Recording::Reset();
    ClearScenarioDisplay();

    Map.Array[0] = saved;
    if (!length) Map.Array.Resize(0);
    attacker.Class = nullptr;
    attacker.House = nullptr;
    static_cast<TechnoClass&>(attacker).Berzerk = false;
    target.Class = nullptr;
    target.House = nullptr;
    RuleINI = original;
    Session.Type = mode;
}
