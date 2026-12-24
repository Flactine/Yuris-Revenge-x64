// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "_command.h"
#include "_rules.h"
#include "abstype.h"
#include "aitrig.h"
#include "ares_csf.h"
#include "ares_logging.h"
#include "debug_log.h"
#include "command.h"
#include "globals.h"
#include "house.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "session.h"
#include <cstdio>
#include <string>

// Ares 3.0p1 ui-features/keyboardcommandshotkeys and commandlinearguments.
namespace AresDebug {
inline bool AllowControl = false;
inline bool Parse(char const *arg)
{
    if (!_stricmp(arg, "-AI-CONTROL")) AllowControl = true;
    else if (!_stricmp(arg, "-LOG")) Logging = true;
    else return false;
    return true;
}
inline std::wstring DisabledText(std::wstring text, wchar_t const *name)
{
    // A mod supplies the message, not a printf format string.
    const auto at = text.find(L"%s");
    if (at != std::wstring::npos) text.replace(at, 2, name);
    return text;
}
inline void Message(wchar_t const *text)
{
    int white = Fetch_Scheme_Index_By_Name("White", 53);
    if (white < 0) white = Fetch_Scheme_Index_By_Name("White");
    Session.Messages.Add_Message(nullptr, 0, text, white < 0 ? 0 : white, TextPrintType(0x4046), 150, false);
}
inline bool ToggleControl(HouseClass &h)
{
    if (!Rule || !AllowControl || !Rule->DebugKeysEnabled || h.IsDefeated || h.LocalControl.Mode || Session.MultiplayerObserver ||
        Session.Play || (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH)) return false;
    auto &s = h.DebugControl;
    if (!s.Active) {
        if (!h.IsHuman && !h.IsPlayerControl) return false;
        s = {true, h.IsHuman, h.IsPlayerControl, h.IsStarted, h.IsAlerted, h.IsAITriggersOn,
             h.IsBaseBuilding, h.IQ, h.Control.IQ, h.Difficulty};
        h.IsHuman = h.IsPlayerControl = false;
        h.IsStarted = h.IsAlerted = h.IsAITriggersOn = h.IsBaseBuilding = true;
        h.IQ = h.Control.IQ = Rule->MaxIQ;
        h.Difficulty = DIFF_EASY; // Native handicap, AI_Difficulty() returns hard.
    } else {
        h.IsHuman = s.Human;
        h.IsPlayerControl = s.Player;
        h.IsStarted = s.Started;
        h.IsAlerted = s.Alerted;
        h.IsAITriggersOn = s.Triggers;
        h.IsBaseBuilding = s.BaseBuilding;
        h.IQ = s.Level;
        h.Control.IQ = s.ControlLevel;
        h.Difficulty = s.Difficulty;
        s = {};
    }
    h.RecalcPower = true;
    return true;
}
inline bool Dump(FILE *file, bool plans)
{
    if (!file) return false;
    fprintf(file, "\n[Frame %d]\n", int(Frame));
    if (plans) {
        for (int i = 0; i < Houses.Count(); ++i) {
            const auto *h = Houses[i];
            if (!h || h->Is_Human_Player() || h->IsDefeated) continue;
            fprintf(file, "[Base %d]\n", i);
            auto const &nodes = h->Base.Nodes;
            for (int j = 0; j < nodes.Count(); ++j) {
                auto const &node = nodes[j];
                auto *type = unsigned(node.Type) < unsigned(BuildingTypes.Count()) ? BuildingTypes[node.Type] : nullptr;
                fprintf(file, "%d=%s(%d),%d,%d\n", j, type ? type->Name() : "?", int(node.Type),
                        int(node.CellID.X), int(node.CellID.Y));
            }
        }
    } else {
        fprintf(file, "[Types]\n");
        for (int i = 0; i < AbstractTypes.Count(); ++i) {
            if (auto *type = AbstractTypes[i])
                fprintf(file, "%d=%d,%s\n", i, int(type->Fetch_RTTI()), type->Name());
        }
        fprintf(file, "[AITriggerWeights]\n");
        for (int i = 0; i < AITriggerTypes.Count(); ++i) {
            if (auto *trigger = AITriggerTypes[i])
                fprintf(file, "%s=%.17g\n", trigger->Name(), trigger->Get_Current_Weight());
        }
    }
    return !ferror(file);
}

enum Kind { Snapshot, Types, Plans, Control, Log };
struct Label { char const *ID, *Key; wchar_t const *English, *Chinese, *Description; };
inline constexpr Label Labels[] = {
    {"MapSnapshot","TXT_MAP_SNAPSHOT",L"Map Snapshot",L"\u5730\u56fe\u5feb\u7167",L"Save the current map as a YRM file."},
    {"DumpTypes","TXT_DUMP_TYPES",L"Dump Types",L"\u5bfc\u51fa\u7c7b\u578b",L"Append types and AI trigger weights to debug.log."},
    {"DumpAIBasePlan","TXT_DUMP_AI_BASE_PLAN",L"AI Base Plan Logger",L"\u5bfc\u51fa AI \u57fa\u5730\u8ba1\u5212",L"Append AI base plans to debug.log."},
    {"AIControl","TXT_AI_CONTROL",L"AI Control",L"AI \u63a5\u7ba1",L"Toggle AI control in an offline game."},
    {"Toggle DEBUG.TXT logging","TXT_DEBUG_LOGGING",L"Debug Logging",L"\u8c03\u8bd5\u65e5\u5fd7",L"Toggle debug.log output."}
};
class Command final : public CommandClass {
    Kind Action;
public:
    explicit Command(Kind action) : Action(action) {}
    char const *Get_Unique_Name() const override { return Labels[Action].ID; }
    wchar_t const *Get_Category() const override {
        return AresCSF::CommandText("TXT_DEVELOPMENT", L"Development", L"\u5f00\u53d1");
    }
    wchar_t const *Get_Display_Name() const override {
        auto &item = Labels[Action];
        return AresCSF::CommandText(item.Key, item.English, item.Chinese);
    }
    wchar_t const *Get_Description() const override {
        auto &item = Labels[Action];
        return AresCSF::CommandText((std::string(item.Key) + "_DESC").c_str(), item.Description, item.Chinese);
    }
    void Execute(int) const override {
        if (Action == Log) {
            Logging = !Logging;
            Message(Logging ? L"debug.log ON" : L"debug.log OFF");
            return;
        }
        if (!Rule || !Rule->DebugKeysEnabled) {
            Message(DisabledText(AresCSF::CommandText("TXT_COMMAND_DISABLED", L"The %s command is not available.",
                L"%s \u547d\u4ee4\u5df2\u7981\u7528\u3002"), Get_Display_Name()).c_str());
            return;
        }
        if (Action == Control) {
            if (PlayerPtr && ToggleControl(*PlayerPtr))
                Message(PlayerPtr->DebugControl.Active ? L"AI assumed control." : L"Player assumed control.");
        } else if (Action == Snapshot && Scen) {
            SYSTEMTIME time{};
            GetLocalTime(&time);
            char name[96];
            sprintf_s(name, "Map.%04u%02u%02u-%02u%02u%02u-%05u.yrm", time.wYear, time.wMonth,
                time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
            if (GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES) return;
            Write_Scenario_INI(name, false);
            wchar_t status[128];
            swprintf_s(status, L"Map snapshot: %hs", name);
            Message(GetFileAttributesA(name) == INVALID_FILE_ATTRIBUTES ? L"Map snapshot failed." : status);
        } else if (Action == Types || Action == Plans) {
            if (!Logging) { Message(L"debug.log OFF"); return; }
            YR::DebugLog::Section block;
            FILE* file = block.Open(Action == Plans ? "AI plans" : "types",true);
            if (!file) { Message(L"Cannot open debug.log."); return; }
            const bool ok = Dump(file, Action == Plans);
            const bool closed = block.Close();
            Message(ok && closed ? L"Saved to debug.log." : L"Cannot write debug.log.");
        }
    }
};
inline void Register()
{
    AllCommands.Add(new Command(Snapshot));
    AllCommands.Add(new Command(Types));
    AllCommands.Add(new Command(Plans));
    AllCommands.Add(new Command(Log));
    if (AllowControl) AllCommands.Add(new Command(Control));
}
}
