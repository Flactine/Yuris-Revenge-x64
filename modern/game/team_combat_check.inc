// SPDX-License-Identifier: GPL-3.0-or-later
// Reuse the actual armed infantry, registered building, map cell and player.
{
    namespace Combat = GameExtensions::TeamCombat;
    namespace Lists = GameExtensions::ScriptLists;
    const auto before = Scen->RandomNumber;
    const auto savedMode = player.ScriptEnemyOverride;
    NativeSave::PolicyBlock original;
    Lists::Capture(original);
    CCINIClass ini;
    TeamTypeClass group("P5TEAMCOMBAT");
    ScriptTypeClass scriptType("P5TARGETS");
    ini.Put_String(scriptType.Name(),"Name","Combat dispatch");
    ini.Put_String(scriptType.Name(),"0","12000,2");
    ini.Put_String(scriptType.Name(),"1","14000,9");
    ini.Put_String(scriptType.Name(),"2","10010,4");
    ini.Put_String("AITargetTypes","List",building.Name());
    Lists::Configure(&ini,nullptr);
    Verify(scriptType.Read_INI(ini) && scriptType.MissionCount==3 && Lists::TargetCount(0)==1,
        "combat parser preserves preparation and target list");
    ScriptClass script(&scriptType);
    team.Class=&group;
    team.Script=&script;
    team.IsAltered=team.IsUnderStrength=false;
    team.IsMoving=team.IsFullStrength=true;
    team.Member=nullptr;
    team.AI();
    team.AI();
    Verify(team.Combat.retries==2 && team.Combat.reward==9 && team.IsNextMission,
        "12000 and 14000 execute through native dispatcher");
    team.AI();
    Verify(team.IsNextMission && !team.Combat.retries && team.Combat.reward==9,
        "10010 empty team completes without claiming reward");
    team.Member=&a;
    a.Team=&team;
    a.Member=nullptr;
    a.NavCom=a.TarCom=nullptr;
    a.MissionQueue=MISSION_NONE;
    HouseTypeClass country("P5WAR");
    country.IsMultiplayPassive=false;
    HouseClass enemy(&country);
    site.House=&enemy;
    site.CurrentMission=MISSION_GUARD;
    site.EstimatedHealth=100;
    building.IsLegalTarget=true;
    building.IsInvisibleInGame=false;
    building.MaxStrength=100;
    AITriggerTypeClass trigger("P5KILL");
    ini.Put_String("AITriggerTypes",trigger.Name(),"Kill,<none>,<all>,1,-1,<none>,00,40,10,60,1,0,1,0,<none>,1,1,1");
    Verify(trigger.Read_INI(ini),"combat weight trigger");
    trigger.Set_First_TeamType(&group);
    const auto oldEnemy=player.Enemy;
    player.Enemy=player.HeapID;
    Combat::Step(team,14004,1);
    Combat::Step(team,12000,2);
    Verify(!Combat::Step(team,10003,0) && !team.MissionTarget && team.Combat.waiting,
        "14004 limits explicit list to current enemy");
    player.Enemy=enemy.HeapID;
    team.Combat.retryStart=unsigned(Frame)-29;
    Verify(!Combat::Step(team,10003,0) && !team.MissionTarget && team.Combat.retries==2,
        "12000 suppresses early reacquisition");
    team.Combat.retryStart=unsigned(Frame)-30;
    Verify(!Combat::Step(team,10003,0) && team.MissionTarget==&site && a.TarCom==&site &&
        !team.Combat.retries && !team.Combat.waiting,"10003 retries and issues a native attack");
    Combat::Killed(b,site);
    Combat::Killed(a,b);
    Verify(!team.Combat.killed && trigger.Get_Current_Weight()==40,"unrelated kills cannot satisfy script");
    building.DontScore=true;
    site.RegisterDestruction(&a);
    site.RegisterDestruction(&a);
    Verify(team.Combat.killed && !team.Combat.reward && trigger.Get_Current_Weight()==49 &&
        Combat::Step(team,10003,0) && !team.MissionTarget && !a.TarCom,
        "14000 pays once and 10003 completes on team kill");
    site.DestructionSettled=false;
    Verify(!Combat::Step(team,10010,2) && team.MissionTarget==&site,"10010 threat acquisition");
    team.Detach(&site,true);
    Verify(!team.MissionTarget && !Combat::Step(team,10010,2) && team.MissionTarget==&site,
        "object detachment clears focus and permits reacquisition");
    site.House=&player;
    Verify(Combat::Step(team,10010,2) && !a.TarCom && !team.MissionTarget,
        "captured target immediately released");
    Combat::Step(team,12001,2);
    Combat::Step(team,12002,2);
    Verify(Combat::Step(team,10055,0) && !team.Combat.mode && !team.Combat.distance,
        "10055 friendly random move consumes preparation");
    auto expected=Scen->RandomNumber;
    const int chosen=expected(0,1);
    Combat::Step(team,14004,2);
    Verify(player.ScriptEnemyOverride==chosen && expected()==Scen->RandomNumber(),
        "14004 chooses once and stores the result for all teams");
    Combat::Step(team,14004,-1);
    Verify(player.ScriptEnemyOverride==-1 && Combat::Step(team,10051,9999),
        "14004 restore and invalid target list");
    Combat::Step(team,12000,1);
    Verify(!Combat::Step(team,10003,0) && team.Combat.waiting,"finite retry scheduled");
    team.Combat.retryStart=unsigned(Frame)-30;
    Verify(Combat::Step(team,10003,0) && !team.Combat.waiting,"finite retry exhausted");
    Combat::Step(team,12000,0);
    Combat::Step(team,10003,0);
    team.Combat.retryStart=unsigned(Frame)-30;
    Verify(!Combat::Step(team,10003,0) && team.Combat.waiting && team.Combat.retries==-1,
        "12000 zero retries indefinitely");
    auto invalid=team.Combat;
    invalid.killed=1;
    Verify(!Combat::Valid(invalid),"reject concurrent kill and empty-target sleep");
    team.Combat={};
    player.Enemy=oldEnemy;
    player.ScriptEnemyOverride=savedMode;
    team.Script=nullptr;
    team.Class=nullptr;
    a.Team=nullptr;
    Lists::Configure(nullptr,&original);
    Scen->RandomNumber=before;
}
