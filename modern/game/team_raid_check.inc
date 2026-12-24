// SPDX-License-Identifier: GPL-3.0-or-later
// Reuse the sparse map and native truck/engineer fixtures.
{
    namespace Dispatch = GameExtensions::TeamRaid;
    const auto session=Session.Type;
    CCINIClass settings;
    settings.Put_String("AI","AI.Strategy.CaptureRaids","yes");
    HouseTypeClass faction("P5RAIDOWN"), other("P5RAIDENEMY");
    faction.IsMultiplayPassive=other.IsMultiplayPassive=false;
    auto home=std::make_unique<HouseClass>(&faction);
    auto opponent=std::make_unique<HouseClass>(&other);
    auto& owner=*home;
    auto& enemy=*opponent;
    owner.Enemy=enemy.HeapID;
    owner.IsDefeated=enemy.IsDefeated=owner.IsHuman=false;
    enemy.BaseCenter=center.CellID;
    Session.Type=GAME_SKIRMISH;
    settings.Put_String("AI","AI.System.Mode","Observe");
    Verify(Dispatch::Available() && Dispatch::Configure(&settings,false,0)==2 && !Dispatch::Enabled(owner),
        "raid observe mode never sends orders");
    settings.Put_String("AI","AI.System.Mode","Assisted");
    Verify(Dispatch::Configure(&settings,false,0)==3 && Dispatch::Enabled(owner),
        "raid assisted skirmish allowed");
    owner.IsHuman=true;
    Verify(!Dispatch::Enabled(owner),"raid excludes human owners");
    owner.IsHuman=false;
    Session.Type=GAME_NORMAL;
    Verify(!Dispatch::Enabled(owner),"raid excludes campaign");
    Session.Type=GAME_SKIRMISH;
    site.House=&enemy;
    site.Strength=100;
    site.IsActive=site.IsDown=true;
    site.IsInLimbo=site.IsDiscoveredByComputer=false;
    site.CurrentMission=MISSION_GUARD;
    site.MissionQueue=MISSION_NONE;
    factory.IsCaptureable=true;
    factory.ToBuild=RTTI_UNITTYPE;
    truck.House=passenger.House=&owner;
    truck.IsInPlayfield=passenger.IsInPlayfield=false;
    truck.ObjectClass::Set_Coord(Coord(cells[49].CellID));
    passenger.ObjectClass::Set_Coord(Coord(cells[50].CellID));
    passenger.IsInLimbo=passenger.IsInTransport=true;
    passenger.IsDown=false;
    truck.Cargo.Attach(&passenger);
    team.House=&owner;
    const auto roundTrip = [&](bool inReview, bool capture) {
        TeamClass copy(nullptr,&owner);
        copy.Raid=team.Raid;
        copy.RaidObjective=team.RaidObjective;
        IStreamPtr stream;
        Verify(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) && SUCCEEDED(copy.Save(stream,FALSE)),
            "S8 raid phase saved");
        Dispatch::Cancel(copy);
        Verify(SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(copy.Load(stream)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&owner),&owner)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&site),&site)) &&
            SUCCEEDED(Swizzler.Reset()) && copy.RaidObjective==&site &&
            copy.Raid.phase==team.Raid.phase && copy.Raid.started==team.Raid.started &&
            copy.Raid.cursor==team.Raid.cursor && copy.Raid.nextReview==team.Raid.nextReview,
            "S8 raid restores objective, window, deadline and phase");
        Swizzler.Discard();
        // No members on the restored copy. A premature review would cancel it.
        if (inReview) Verify(!Dispatch::Step(copy,capture) && copy.RaidObjective==&site &&
            copy.Raid.nextReview==team.Raid.nextReview, "S9 restored raid sleeps until next review");
        team.Raid=copy.Raid;
        team.RaidObjective=copy.RaidObjective;
        Dispatch::Cancel(copy);
    };
    Verify(Dispatch::Step(team,true) && !team.RaidObjective,"20003 never chooses a new target");
    Verify(!Dispatch::Step(team,false) && !team.RaidObjective,"20002 ignores undiscovered factory");
    site.IsDiscoveredByComputer=true;
    Verify(!Dispatch::Step(team,false) && !team.RaidObjective,"20002 no repeated scan in same frame");
    team.Raid.started=unsigned(Frame)-20;
    Verify(!Dispatch::Step(team,false) && team.RaidObjective==&site && truck.NavCom,
        "20002 selects a discovered enemy production site");
    roundTrip(true,false);
    const int oldOrders=truck.orders, oldPaths=truck.paths;
    team.Raid.started=unsigned(Frame)-40;
    Verify(!Dispatch::Step(team,false) && team.Raid.nextReview==60 && truck.orders==oldOrders &&
        truck.paths==oldPaths, "S9 resumed approach retains valid route and mission");
    team.Raid.started=unsigned(Frame)-1200;
    Verify(Dispatch::Step(team,false) && !team.RaidObjective && !truck.NavCom && !team.Raid.phase,
        "20002 approach deadline cancels pending path");
    factory.ToBuild=RTTI_NONE;
    other.IsMultiplayPassive=true;
    Verify(!Dispatch::Step(team,false) && !team.RaidObjective,"raid rejects unlisted neutral structure");
    Rule->NeutralTechBuildings.Add(&factory);
    team.Raid.started=unsigned(Frame)-20;
    Verify(!Dispatch::Step(team,false) && team.RaidObjective==&site,"raid allows registered neutral technology");
    team.Detach(&site,true);
    Verify(!team.RaidObjective,"raid native detach clears objective");
    Dispatch::Cancel(team);
    Rule->NeutralTechBuildings.Delete_Index(Rule->NeutralTechBuildings.Count()-1);
    factory.ToBuild=RTTI_UNITTYPE;
    other.IsMultiplayPassive=false;
    truck.ObjectClass::Set_Coord(Coord(cells[50].CellID));
    truck.NavCom=nullptr;

    TaskForceClass force("P5RAIDTF");
    force.ClassCount=2;
    force.Members[0]=EnlistedMemberClass(1,&hull);
    force.Members[1]=EnlistedMemberClass(1,&soldier);
    ScriptTypeClass type("P5RAIDSC");
    TeamTypeClass group("P5RAIDTEAM");
    settings.Put_String(type.Name(),"Name","Engineer transport raid");
    settings.Put_String(type.Name(),"0","10103,0");
    settings.Put_String(type.Name(),"1","20002,0");
    settings.Put_String(type.Name(),"2","8,2");
    settings.Put_String(type.Name(),"3","20003,0");
    settings.Put_String(type.Name(),"4","49,0");
    Verify(type.Read_INI(settings) && type.MissionCount==5,"WoD raid chain native parser");
    ScriptClass script(&type);
    group.TaskForce=&force;
    group.IsGuardSlower=group.IsReinforcable=group.TransportsReturnOnUnload=false;
    team.Script=&script;
    team.Class=&group;
    team.Total=2;
    team.Quantity[0]=team.Quantity[1]=1;
    team.IsAltered=team.IsUnderStrength=team.IsReforming=false;
    team.IsMoving=team.IsFullStrength=team.IsHasBeen=true;
    truck.Team=passenger.Team=&team;
    truck.IsInitiated=passenger.IsInitiated=true;
    team.AI();
    Verify(team.IsNextMission && script.Current_Line()==0,"10103 recognizes onboard engineer");
    team.AI();
    Verify(team.IsNextMission && team.RaidObjective==&site && team.Raid.phase==2,
        "20002 transfers objective across native unload");
    roundTrip(false,false);
    truck.Cargo.Detach_Object();
    passenger.IsInTransport=passenger.IsInLimbo=false;
    passenger.IsDown=true;
    ++ScenarioInit;
    team.AI();
    --ScenarioInit;
    Verify(team.Member==&passenger && !truck.Team && team.IsNextMission && script.Current_Line()==2 &&
        team.RaidObjective==&site,"native 8,2 releases transport but keeps raid engineer");
    team.AI();
    Verify(!team.IsNextMission && script.Current_Line()==3 && passenger.TarCom==&site &&
        passenger.NavCom==&site && passenger.MissionQueue==MISSION_CAPTURE,
        "20003 assigns the original target to the dismounted engineer");
    roundTrip(true,true);
    const int captures=passenger.orders, paths=passenger.paths;
    team.Raid.started=unsigned(Frame)-20;
    team.AI();
    Verify(!team.IsNextMission && passenger.orders==captures && passenger.paths==paths &&
        team.Raid.nextReview==40, "S9 resumed capture does not repeat target or mission");
    site.House=&owner;
    team.Raid.started=unsigned(Frame)-40;
    team.AI();
    Verify(team.IsNextMission && !passenger.TarCom && !passenger.NavCom && !team.RaidObjective,
        "20003 stops on allied ownership");
    team.AI();
    Verify(script.Current_Line()==4 && team.Succeeded,"native 49 remains script controlled");
    team.Member=nullptr;
    passenger.Team=truck.Team=nullptr;
    team.Class=nullptr;
    team.Script=nullptr;
    team.House=&player;
    site.IsDown=false;
    site.IsInLimbo=true;
    site.House=nullptr;
    truck.House=nullptr;
    passenger.House=nullptr;
    Verify(!Dispatch::Valid({1,0,0,2}) && !Dispatch::Valid({0,1,20,3}) &&
        !Dispatch::Valid({0,0,1220,1}) && !Dispatch::Valid({0,0,0,4}),
        "raid rejects invalid handoff, capture cursor, timer and phase");
    Dispatch::Configure(nullptr,true,3);
    Session.Type=session;
}
