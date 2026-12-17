// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_flow.h"
#include "game/extensions/script_lists.h"
#include "script.h"
#include "teamtype.h"
#include "team.h"
#include "aitrig.h"
#include "crc.h"

static void CheckTeamFlow(HouseClass& player)
{
    namespace Flow = GameExtensions::TeamFlow;
    namespace Lists = GameExtensions::ScriptLists;
    Verify(Flow::Available(),"flow service ready");
    const auto oldRandom = Scen->RandomNumber;
    NativeSave::PolicyBlock original;
    Lists::Capture(original);
    CCINIClass ini;
    TeamTypeClass group("P5FLOWTEAM");
    ScriptTypeClass main("P5ROOT"), branch("P5CALL"), inner("P5NESTED");
    ini.Put_String(main.Name(),"Name","Control");
    ini.Put_String(main.Name(),"0","16001,2");
    ini.Put_String(main.Name(),"1","5,30");
    ini.Put_String(main.Name(),"2","16000,3");
    ini.Put_String(main.Name(),"3","10100,60");
    ini.Put_String(main.Name(),"4","16002,0");
    ini.Put_String(main.Name(),"5","16003,100");
    ini.Put_String(main.Name(),"6","49,0");
    ini.Put_String(main.Name(),"7","16004,0");
    ini.Put_String(main.Name(),"8","14003,0");
    ini.Put_String(main.Name(),"9","14002,12");
    ini.Put_String(main.Name(),"10","14001,1000");
    ini.Put_String(branch.Name(),"Name","First level");
    ini.Put_String(branch.Name(),"0","16004,1");
    ini.Put_String(branch.Name(),"1","16005,0");
    ini.Put_String(inner.Name(),"Name","Second level");
    ini.Put_String(inner.Name(),"0","49,0");
    ini.Put_String(inner.Name(),"1","16005,0");
    Verify(main.Read_INI(ini) && branch.Read_INI(ini) && inner.Read_INI(ini) && main.MissionCount == 11,
        "flow parser retains consecutive control steps");
    ini.Put_String("AIScriptsList","First",branch.Name());
    ini.Put_String("AIScriptsList","Second",inner.Name());
    Lists::Configure(&ini,nullptr);
    ScriptClass script(&main);
    TeamClass team(nullptr,&player);
    team.Script = &script;
    team.Class = &group;
    team.IsMoving = team.IsFullStrength = true;
    team.IsAltered = team.IsUnderStrength = false;
    team.AI();
    Verify(team.IsNextMission && team.Flow.period == -30,"16001 arms one-shot deadline");
    team.AI();
    Verify(!team.IsNextMission && script.Current_Line()==1 && int(team.TimeOut) > 30,
        "16001 independent of vanilla guard timer");
    team.Flow.started -= 29;
    team.AI();
    Verify(!team.IsNextMission,"16001 no early timeout");
    team.Flow.started -= 1;
    team.AI();
    Verify(team.IsNextMission && !team.Flow.period && script.Current_Line()==1,"16001 interrupts vanilla action once");
    team.AI();
    team.AI();
    Verify(team.Flow.period == 45 && script.Current_Line()==3 && !team.IsNextMission,"16000 arms repeat");
    team.TimeOut = 4;
    team.Flow.started -= 45;
    team.AI();
    team.AI();
    Verify(script.Current_Line()==3 && !team.IsNextMission && int(team.TimeOut)==900 && team.Flow.started==unsigned(Frame),
        "16000 restarts interrupted action with fresh timer");
    team.TimeOut = 0;
    team.AI();
    team.AI();
    Verify(team.IsNextMission && script.Current_Line()==4 && !team.Flow.period,"16002 cancels repeated jump");
    auto expected = Scen->RandomNumber;
    expected(1,100);
    team.AI();
    Verify(team.IsNextMission && script.Current_Line()==6 && !team.Succeeded &&
        Scen->RandomNumber() == expected(),"16003 skips exactly one line with one scenario draw");
    team.AI();
    Verify(script.Current_Type()==&branch && script.Current_Line()==-1 && team.IsNextMission,
        "16004 calls a group without executing the callee early");
    team.AI();
    Verify(script.Current_Type()==&inner && script.Current_Line()==-1,"16004 nested call");
    const auto hash = [&]() { CRCEngine crc; Flow::Checksum(team,crc); return crc(); };
    const int active = hash();
    IStreamPtr stream;
    Verify(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) && SUCCEEDED(Flow::Save(team.Flow,stream)),
        "16004 save active nested return stack");
    Flow::Clear(team.Flow);
    Verify(hash()!=active && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
        SUCCEEDED(Flow::Load(team.Flow,stream)) && hash()==active,"16004 restore saved callers and stack hash");
    {
        IStreamPtr objects;
        team.Flow.period = -60;
        team.Flow.started = unsigned(Frame)-15u;
        const int timed = hash();
        team.Combat={2,4,9,unsigned(Frame)-5,2,1,0,1};
        Verify(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&objects)) &&
            SUCCEEDED(team.Save(objects,FALSE)) && SUCCEEDED(script.Save(objects,FALSE)),
            "native team save includes timer and nested script");
        team.Combat={};
        script.Switch_Type(&main,0);
        Flow::Clear(team.Flow);
        Verify(SUCCEEDED(objects->Seek({},STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(team.Load(objects)) && SUCCEEDED(script.Load(objects)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&group),&group)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&player),&player)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&inner),&inner)) &&
            SUCCEEDED(Swizzler.Reset()) && team.Script==&script && script.Current_Type()==&inner &&
            team.Flow.period==-60 && hash()==timed && !Flow::Timeout(team),
            "native team load resumes remaining delay and inner script");
        Verify(team.Combat.waiting && team.Combat.retries==2 && team.Combat.distance==4 &&
            team.Combat.reward==9 && team.Combat.mode==2 && unsigned(Frame)-team.Combat.retryStart==5,
            "native team restore preserves attack retry, reward and pending move policy");
        team.Combat={};
        Swizzler.Discard();
        Flow::Step(team,16002,0);
    }
    team.AI();
    Verify(team.Succeeded,"16004 enters first instruction");
    team.AI();
    Verify(script.Current_Type()==&branch && script.Current_Line()==0,"16005 restores inner caller");
    team.AI();
    Verify(script.Current_Type()==&main && script.Current_Line()==7,"16005 restores outer caller");
    team.AI();
    Verify(!team.Succeeded && script.Current_Line()==8,"14003 cancels previous success");
    {
        AITriggerTypeClass trigger("P5WEIGHTS");
        ini.Put_String("AITriggerTypes",trigger.Name(),"Weights,<none>,<all>,1,-1,<none>,00,40,10,60,1,0,1,0,<none>,1,1,1");
        Verify(trigger.Read_INI(ini) && trigger.Get_Current_Weight()==40,"read AI trigger weight range");
        trigger.Set_Second_TeamType(&group);
        team.AI();
        Verify(team.IsNextMission && trigger.Get_Current_Weight()==28,"14002 secondary team reduces weight");
        team.AI();
        Verify(team.IsNextMission && trigger.Get_Current_Weight()==60,"14001 raises weight up to maximum");
        Verify(Flow::Step(team,14002,100) && trigger.Get_Current_Weight()==10,"14002 respects minimum");
        AITriggerTypeClass other("P5LATER");
        ini.Put_String("AITriggerTypes",other.Name(),"Later,<none>,<all>,1,-1,<none>,00,30,10,60,1,0,1,0,<none>,1,1,1");
        Verify(other.Read_INI(ini),"second matching trigger");
        other.Set_First_TeamType(&group);
        Verify(Flow::Step(team,14001,5) && trigger.Get_Current_Weight()==15 && other.Get_Current_Weight()==30,
            "first matching secondary takes priority over later primary");
        trigger.Set_Second_TeamType(nullptr);
        Verify(Flow::Step(team,14001,5) && trigger.Get_Current_Weight()==15 && other.Get_Current_Weight()==35,
            "team trigger index invalidated after reassignment");
    }
    expected = Scen->RandomNumber;
    Verify(Flow::Step(team,16004,9999) && Flow::Step(team,16005,0) && script.Current_Type()==&main &&
        script.Current_Line()==10 && expected()==Scen->RandomNumber(),"invalid group and empty return preserve flow and random stream");
    Verify(Flow::Step(team,16000,INT_MAX) && team.Flow.period==INT_MAX &&
        Flow::Step(team,16001,-1) && !team.Flow.period,"timer overflow and negative cancellation");
    Flow::Clear(team.Flow);
    ULARGE_INTEGER shortLength{};
    shortLength.QuadPart=6;
    Verify(SUCCEEDED(stream->SetSize(shortLength)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
        FAILED(Flow::Load(team.Flow,stream)) && !team.Flow.calls,"truncated return stack leaves no partial state");
    team.Script = nullptr;
    team.Class = nullptr;
    Lists::Configure(nullptr,&original);
    Scen->RandomNumber = oldRandom;
}
