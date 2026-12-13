// SPDX-License-Identifier: GPL-3.0-or-later
#include "ares_debug_keys.h"
namespace YR::Tests::DebugKeys {
void Run(void (*check)(bool, const char *))
{
    using namespace AresDebug;
    const auto saved = Session.Type;
    const auto observer = Session.MultiplayerObserver;
    const auto playback = Session.Play;
    const bool enabled = Rule->DebugKeysEnabled, control = AllowControl, logging = Logging;
    Session.Type = GAME_SKIRMISH;
    Session.MultiplayerObserver = Session.Play = false;
    AllowControl = Logging = false;
    HouseTypeClass country("DEBUGHOUSE");
    HouseClass human(&country);
    human.IsHuman = true;
    human.IsPlayerControl = false;
    human.IQ = 2;
    check(enabled && !ToggleControl(human) && Parse("-ai-control") && Parse("-LOG") &&
        !Parse("-LOG-CSF") && Logging, "debug keys default on but AI takeover requires its exact launch flag");
    CCINIClass ini;
    ini.Put_String("GlobalControls", "DebugKeysEnabled", "no");
    Rule->General(ini);
    check(!Rule->DebugKeysEnabled && !ToggleControl(human) && human.IsHuman &&
        DisabledText(L"%s blocked %n %s", L"Dump") == L"Dump blocked %n %s" &&
        DisabledText(L"Disabled", L"Dump") == L"Disabled", "disabled debug commands use just one literal name substitution");
    Rule->DebugKeysEnabled = true;
    check(ToggleControl(human) && !human.IsHuman && human.IsStarted && human.IQ == Rule->MaxIQ &&
        human.AI_Difficulty() == DIFF_HARD, "AI control activates production and hard AI in a skirmish");
    check(ToggleControl(human) && human.IsHuman && !human.IsPlayerControl && human.IQ == 2 &&
        !human.DebugControl.Active, "returning control restores the exact original house settings");
    Session.Type = GAME_IPX;
    check(!ToggleControl(human) && human.IsHuman, "local debug command cannot change network simulation");
    const int first = AllCommands.Count();
    Register();
    check(AllCommands.Count() == first + 5 &&
        !strcmp(AllCommands[first]->Get_Unique_Name(), "MapSnapshot") &&
        !strcmp(AllCommands[first + 1]->Get_Unique_Name(), "DumpTypes") &&
        !strcmp(AllCommands[first + 2]->Get_Unique_Name(), "DumpAIBasePlan") &&
        !strcmp(AllCommands[first + 4]->Get_Unique_Name(), "AIControl"),
        "four gated commands and independent logging command retain their binding IDs");
    while (AllCommands.Count() > first) {
        const int index = AllCommands.Count() - 1;
        delete AllCommands[index];
        AllCommands.Delete_Index(index);
    }
    Session.Type = saved;
    Session.MultiplayerObserver = observer;
    Session.Play = playback;
    Rule->DebugKeysEnabled = enabled;
    AllowControl = control;
    Logging = logging;
}
}
