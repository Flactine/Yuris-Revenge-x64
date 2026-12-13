// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn.h"
#include "ccfile.h"
#include "geometry.h"
#include "scenario.h"
#include "session.h"
#include "goptions.h"
#include <windows.h>

namespace YR::Spawn {
namespace {
bool requested = false;
bool failed = false;
Config request;
}

void Enable() { requested = true; }
bool Enabled() { return requested; }
bool Failed() { return failed; }
const Config* Current() { return requested ? &request : nullptr; }

bool Fail(const wchar_t* reason)
{
    if (!failed) {
        failed = true;
        OutputDebugStringW(reason);
        MessageBoxW(nullptr, reason, L"Yuri's Revenge x64 - CnCNet", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    }
    return false;
}

const char* MissionFile(const char* fallback)
{
    return requested && request.readMissionSection ? "spawn.ini" : fallback;
}

const char* MissionSection(const char* scenario)
{
    return requested && request.readMissionSection && request.missionSection[0] ? request.missionSection : scenario;
}

bool Prepare()
{
    std::wstring error;
    if (!ReadConfig(request, error)) return Fail(error.c_str());
    Session.LoadGame = false;
    Session.Type = request.mode == Mode::Skirmish ? GAME_SKIRMISH : GAME_NORMAL;
    if (request.mode == Mode::Load) return LoadSaved(request);
    if (strlen(request.scenario) < 5 || !CCFileClass(request.scenario).Is_Available())
        return Fail(L"Cannot find the scenario specified by spawn.ini in the game directory or loaded MIX files.");
    Scen->Set_Scenario_Name(request.scenario);
    Options.GameSpeed = Session.Options.GameSpeed = request.gameSpeed;
    if (request.mode == Mode::Skirmish) return PrepareSkirmish(request);

    Session.Options.Goodies = true;
    Session.Options.BuildOffAlly = request.buildOffAlly;
    Options.Difficulty = request.humanDifficulty;
    return true;
}
}
