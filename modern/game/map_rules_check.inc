// SPDX-License-Identifier: GPL-3.0-or-later
#include "script.h"
#include "team.h"
#include "teamtype.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/simulation_api.h"

static void CheckMapRules(HouseClass& player)
{
    using namespace GameExtensions;
    namespace M = GameExtensions::MapRules;
    const auto mode = Session.Type;
    auto* prior = RuleINI;
    const auto rng = Scen->RandomNumber;
    const bool changed = Scen->IsGlobalChanged;
    Session.Type = GAME_NORMAL;
    Scen->RandomNumber = Random2Class(314159);
    CCINIClass rules, map;
    BannerFixture banner(rules,map);
    GroupFixture groups(rules,map);
    RuleINI = &rules;
    UnitTypeClass fullName("ABCDEFGHIJKLMNOPQRSTUVWX");
    rules.Put_String(fullName.Name(),"DropCrate","Money");
    map.Put_String(fullName.Name(),"DropCrate","Veteran");
    BuildingTypeClass noDrop("P5DROPBAD");
    map.Put_String(noDrop.Name(),"DropCrate","123");
    rules.Put_String("VariableNames","512","Shared,3");
    rules.Put_String("VariableNames","1","Route,1000");
    map.Put_String("VariableNames","1234","Local,7");
    map.Put_String("VariableNames","2147483647","Sparse,-55");
    map.Put_String("VariableNames","bad","Invalid,99");
    map.Put_String("VariableNames","4","Legacy,256");
    map.Put_String("VariableNames","1","Checkpoint,-61");
    Verify(Scen->Read_Global_INI(rules) && Scen->Read_Local_INI(map),"read native flags with sparse IDs");
    rules.Put_String("AI","AI.Strategy.CaptureRaids","yes");
    rules.Put_String("AI","AI.System.Mode","Observe");
    map.Put_String("AI","AI.System.Mode","Assisted");
    ConfigureScenarioDisplay(&map);
    const auto summary = TechnoRules();
    int number{};
    bool flag = false;
    Verify(M::Active() && M::Event(502,INT_MAX,"-55") && !M::Get(false,0,number) &&
        M::Event(502,1,"-61") && M::Event(508,1,"1000"),"separate sparse integer scopes and reject invalid keys");
    Verify(Scen->Fetch_Local_Value(4,flag) && flag && Scen->Set_Local_To(4,false) &&
        M::Event(502,4,"0") && !Scen->LocalFlags[4].Value,"native setters and conditionals share declared variables");
    const auto initialWord = M::SyncWord();
    CheckMapTriggers(player);
    CheckNativeMapEvents(player);
    CheckTeamLoad(player);
    CheckScriptLists(player);
    CheckTeamChrono(player);
    CheckTeamRepair(player);
    CheckTeamFlow(player);
    CheckTeamMasks(player);
    CheckTeamCombatOrders(player);
    CheckTeamRaidOrders(player);
    CheckConditionValues(player);
    CheckTechRoutes(player);
    CheckAIConditions(player);
    CheckConditionTree();
    CheckTeamOrders(player);
    CheckMapActions(player);
    CheckMapStrike();
    CheckNativeHouseActions();
    CheckMissionActions(player);
    CheckNativeDropCrate(player,fullName,noDrop);
    groups.Check(player);
    banner.Check(player);
    Verify(initialWord && M::SyncWord() == initialWord && TechnoRules() == summary,
        "restoring a variable restores the live checksum without changing the handshake");
    {
        ScriptTypeClass type("P5ORDERS");
        map.Put_String(type.Name(),"Name","Variable script");
        map.Put_String(type.Name(),"0","18001,132306"); // local 1234 += 2
        map.Put_String(type.Name(),"1","18049,33555666"); // local 1234 += global 512
        map.Put_String(type.Name(),"2","18015,66535"); // missing global 999
        Verify(type.Read_INI(map) && type.MissionCount == 3,"parse full-width team script operands");
        ScriptClass script(&type);
        TeamTypeClass group("P5GROUP");
        TeamClass team(nullptr,&player);
        team.Class = &group;
        team.Script = &script;
        team.IsAltered = team.IsUnderStrength = false;
        team.IsMoving = team.IsFullStrength = true;
        team.AI();
        Verify(team.IsNextMission && M::Event(502,1234,"9"),"team executes exactly one variable step");
        team.AI();
        Verify(team.IsNextMission && M::Event(502,1234,"12"),"team and trigger share local and global state");
        team.AI();
        Verify(team.IsNextMission && M::Event(502,1234,"12"),"missing variable completes script step");
        team.Script = nullptr;
        team.Class = nullptr;
    }
    auto expected = Scen->RandomNumber;
    const int draw = expected(1,20000);
    Verify(M::Action(502,9999,0,100,0,0) && M::Action(502,1234,1,20000,0,0) &&
        M::Get(false,1234,number) && number == draw && Scen->RandomNumber() == expected(),
        "one draw for a valid target only");
    const auto* timer=M::TimerVariable(true,512);
    Verify(timer && M::Put(false,0,0)==1 && M::Put(true,INT_MAX,101)==1 &&
        M::Put(false,6,-123)==1 && M::TimerVariable(true,512)==timer && *timer==3,
        "I009 new keys on either side of declared keys keep timers valid");
    M::StoreGlobals();
    Verify(M::Put(true,INT_MAX,102)==1,"I011 edit anonymous global after checkpoint");
    Verify(M::Action(501,512,0,-200000,1,0) && M::Action(501,1,0,2000,1,0),
        "edit campaign globals");
    const auto modifiedWord = M::SyncWord();
    Verify(modifiedWord != initialWord && TechnoRules() == summary,
        "runtime writes update the game checksum independently of the handshake");
    NativeSave::PolicyBlock saved, readback;
    ILockBytesPtr bytes;
    IStoragePtr file;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&bytes)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(bytes,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        NativeSave::CapturePolicy(saved) && saved.header.mapVersion == NativeSave::VariableVersion() && saved.header.mapVersion >= 22 && saved.Write(file) &&
        !readback.Read(file,NativeSave::PolicyVersion(),0) &&
        !readback.Read(file,NativeSave::PolicyVersion(),2) &&
        !readback.Read(file,NativeSave::PolicyVersion(),saved.header.mapVersion - 2) &&
        !readback.Read(file,NativeSave::PolicyVersion(),saved.header.mapVersion ^ 1u) &&
        readback.Read(file,NativeSave::PolicyVersion(),saved.header.mapVersion) &&
        NativeSave::MatchesPolicyTypes(readback),"preserve 24-character IDs and require the map service");
    Verify(readback.banners.size()==1 && readback.banners[0].id==33 && readback.banners[0].duration==2 &&
        readback.banners[0].global==1 && readback.banners[0].variable==512,"banner instance in saved policy");
    Verify(saved.header.mapVersion>=24 && readback.limitGroups.size()==8 && !readback.limitTerms.empty(),
        "compiled groups and member weights in saved policy");
    saved.limitTerms[0].slot=-1;
    Verify(!saved.Write(file),"unknown limit member rejected before save");
    saved.limitTerms[0]=readback.limitTerms[0];
    saved.banners[0].type=-1;
    Verify(!saved.Write(file),"invalid saved banner type rejected");
    saved.banners[0].type=readback.banners[0].type;
    saved.banners[0].frame=-1;
    Verify(!saved.Write(file),"invalid saved banner frame rejected");
    saved.banners[0].frame=0;
    Verify(readback.header.raidFlags==3,"raid flags merge rule defaults with map overrides");
    Verify(readback.header.timerConfigured && readback.header.timerMode == 4 &&
        readback.header.timerReverse == 1 && readback.header.timerBase == 512,
        "513 timer selection saved alongside variables");
    auto& stored = saved.data[saved.Offset(YR_TECHNO_UNIT) + fullName.HeapID].flags;
    const unsigned original = stored;
    stored = 20u << NativeSave::DropShift;
    Verify(!saved.Write(file),"invalid saved crate payload rejected");
    stored = original;
    saved.header.timerMode=5;
    Verify(!saved.Write(file),"513 invalid timer mode rejected");
    saved.header.timerMode=4;
    saved.header.timerReverse=2;
    Verify(!saved.Write(file),"513 invalid reverse rejected");
    saved.header.timerReverse=1;
    saved.header.timerConfigured=0;
    Verify(!saved.Write(file),"513 inconsistent timer flags rejected");
    saved.header.timerConfigured=1;
    saved.header.raidFlags=4;
    Verify(!saved.Write(file),"unsupported raid flag bits rejected");
    saved.header.raidFlags=3;
    saved.variables.scope[0][1].index = saved.variables.scope[0][0].index;
    Verify(!saved.Write(file),"duplicate variable keys rejected");
    ClearScenarioDisplay();
    map.Put_String("SOVMF","BuildLimitGroup.Nums","1");
    ConfigureScenarioDisplay(&map);
    Verify(TechnoRules().digest != summary.digest,"group-only change affects handshake");
    M::RestoreGlobals();
    Verify(!M::Get(false,6,number) && !M::Get(true,INT_MAX,number),
        "I011 subsequent map does not inherit undeclared anonymous keys");
    groups.Pair(player,true);
    map.Put_String("SOVMF","BuildLimitGroup.Nums","2");
    map.Put_String("AI","AI.System.Mode","Observe");
    map.Put_String(fullName.Name(),"DropCrate","unknown");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    Verify(!MissionActions::TimerText(25) && !MissionActions::SavePending(),
        "500/513 new scenario clears pending save and restores native timer");
    Verify(DropCrate::Default(&fullName) == 0, "invalid map crate keeps rules Money at index zero");
    map.Put_String(fullName.Name(),"DropCrate","Veteran");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    Verify(TechnoRules().digest != summary.digest,"raid policy contributes to handshake");
    map.Put_String("VariableNames","1234","Local,88");
    map.Put_String("AI","AI.System.Mode","Assisted");
    ClearScenarioDisplay();
    M::ResetCampaign();
    ConfigureScenarioDisplay(&map);
    Verify(TechnoRules().digest != summary.digest && M::Event(502,1234,"88"),
        "map variable definitions affect synchronized rule digest");
    ClearScenarioDisplay();
    {
        map.Put_String("AI","AI.System.Mode","Observe");
        map.Put_String("P5IMAGE","Horizontal","left");
        map.Put_String("SOVMF","BuildLimitGroup.Nums","1");
        NativeSave::PolicyRestore restore(readback);
        ConfigureScenarioDisplay(&map);
    }
    Verify(M::SyncWord() == modifiedWord && M::Event(508,512,"-200000") && M::Get(false,1234,number) && number == draw &&
        M::Event(508,1,"2000"),"saved variables override edited declarations");
    Verify(M::Get(false,0,number) && !number && M::Get(false,6,number) && number==-123 &&
        M::Get(true,INT_MAX,number) && number==102 && !M::Insertions(false) && !M::Insertions(true),
        "I010 loaded sparse keys restored without stale bindings");
    groups.Pair(player,false);
    banner.Restored();
    Verify(DropCrate::Default(&fullName) == CRATE_VETERAN, "type crate restored from policy stream");
    const auto* resumed = MissionActions::TimerText(25);
    Verify(resumed && !wcscmp(resumed,L"-200000") && !MissionActions::SavePending(),
        "513 restored live variable and 500 not replayed after load");
    NativeSave::PolicyBlock restored;
    Verify(NativeSave::CapturePolicy(restored) && restored.header.raidFlags==3,
        "raid flags restored despite edited map");
    M::RestoreGlobals();
    const auto* checkpoint = MissionActions::TimerText(25);
    Verify(M::Get(true,INT_MAX,number) && number==101,"I011 saved anonymous checkpoint restored");
    Verify(checkpoint && !wcscmp(checkpoint,L"3"),"513 follows campaign checkpoint without a timer tick");
    Verify(M::Event(508,512,"3") && M::Event(508,1,"1000"),"restore full-width campaign checkpoint after loading");
    ClearScenarioDisplay();
    M::ResetCampaign();
    banner.Cleared();
    Verify(DropCrate::Default(&fullName) == -1,"crate bindings retired with scenario");
    Verify(!M::Active() && !M::SyncWord() && !M::Event(502,1234,"88"),"retire map state on clear");
    Verify(M::Put(false,0,1)==YR_SIM_REJECTED && !M::TimerVariable(false,0),
        "I009 cleared scenario cannot create variables");
    Session.Type = mode;
    Scen->RandomNumber = rng;
    Scen->IsGlobalChanged = changed;
    RuleINI = prior;
}
