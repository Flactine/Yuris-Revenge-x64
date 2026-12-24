// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/mission_actions.h"
#include "game/spawn_playback.h"

static void CheckMissionActions(HouseClass& player)
{
    namespace A = GameExtensions::MissionActions;
    namespace R = YR::Spawn::Replay;
    Verify(A::Available() && !A::TimerText(12) && !A::SavePending(), "500/513 default to native HUD and no save");
    char row[] = "2,500,4,NOSTR:Checkpoint,0,0,0,0,A,513,0,0,1,120,0,0,A";
    char expected[128]{}, built[128]{};
    strcpy_s(expected,row+2);
    strtok(row,",");
    TActionClass save, display;
    save.Read_INI();
    display.Read_INI();
    save.Build_INI_Entry(built);
    strcat_s(built,",");
    display.Build_INI_Entry(built);
    Verify(!strcmp(built,expected),"500/513 preserve adjacent CSF, mode, base and reverse operands");
    const auto run = [&](TActionClass& action) { return action(&player,nullptr,nullptr,CELL_NONE); };
    const auto shows = [](int seconds,const wchar_t* text) {
        const auto* result = A::TimerText(seconds);
        return result && !wcscmp(result,text);
    };
    const auto before = Scen->MissionTimer.Value();
    const auto active = Scen->MissionTimer.Is_Active();
    Verify(run(display) && shows(30,L"75.00%") && shows(60,L"50.00%"),"513 progresses with remaining seconds");
    display.TriggerRect = Rect(0,120,1,0);
    Verify(run(display) && shows(30,L"01:30"),"513 reverse clock");
    display.TriggerRect = Rect(2,120,0,0);
    Verify(run(display) && shows(30,L"30"),"513 numeric remaining seconds");
    display.TriggerRect = Rect(3,1234,1,0);
    Verify(run(display) && shows(30,L"7"),"513 local variable ignores reverse");
    display.TriggerRect = Rect(3,9999,0,0);
    Verify(run(display) && shows(30,L"0"),"513 missing variable displays zero");
    display.TriggerRect = Rect(4,512,1,0);
    Verify(run(display) && shows(30,L"3") && Scen->MissionTimer.Value() == before &&
        Scen->MissionTimer.Is_Active() == active, "513 global variable leaves the expiry timer untouched");

    wchar_t label[128]{}, title[45]{};
    wcscpy_s(title,Scen->UINameLoaded);
    wcscpy_s(Scen->UINameLoaded,L"Campaign");
    CCINIClass settings;
    bool handled = false;
    Verify(A::InitialSave(settings,handled) && handled && !A::InitialSave(settings,handled),
        "default campaign initial save fires once and skips restored games");
    handled = false;
    settings.Put_String("Phobos","SaveGameOnScenarioStart","no");
    Verify(!A::InitialSave(settings,handled) && handled,"disabled campaign initial save consumed once");
    Verify(A::RequestQuickSave() && A::RequestQuickSave() && A::TakeSave(label) &&
        !wcsncmp(label,L"Campaign - ",11) && !A::TakeSave(label),"quicksave is independent and coalesced");
    Verify(run(save) && A::SavePending(),"500 defers storage beyond the trigger chain");
    strcpy_s(save.Text,"NOSTR:Latest");
    Verify(run(save) && A::TakeSave(label) && !wcscmp(label,L"Campaign - Latest") &&
        !A::TakeSave(label),"500 last same-frame request wins once");
    wcscpy_s(Scen->UINameLoaded,title);
    const auto playback = R::playback;
    Verify(run(save) && A::SavePending(),"500 queued before switching to replay");
    Verify(A::RequestQuickSave(),"queue quicksave before playback");
    R::playback = R::Playback::Offline;
    Verify(!A::RequestQuickSave(),"no quicksave during replay");
    Verify(!A::TakeSave(label) && run(save) && !A::SavePending(),"500 skips playback at both boundaries");
    R::playback = playback;
    const auto mode = Session.Type;
    Session.Type = GAME_IPX;
    Verify(!A::RequestQuickSave(),"no local quicksave in network games");
    Verify(run(save) && !A::SavePending(),"500 cannot write an offline save in network play");
    Session.Type = GAME_SKIRMISH;
    handled = false;
    Verify(!A::InitialSave(settings,handled) && !handled && A::RequestQuickSave() && A::TakeSave(label),
        "skirmish skips campaign auto but keeps quicksave");
    Verify(run(save) && A::TakeSave(label) && wcsstr(label,L"Latest"),"500 accepts an offline skirmish");
    Session.Type = mode;
    char oversized[] = "1,500,4,NOSTR:abcdefghijklmnopqrstuvwxyz012345,0,0,0,0,A";
    strtok(oversized,",");
    TActionClass rejected;
    rejected.Read_INI();
    Verify(run(rejected) && !A::SavePending(),"500 never resolves a truncated label");
    Verify(run(save) && A::SavePending(),"500 unsaved request for scenario reset check");
}
