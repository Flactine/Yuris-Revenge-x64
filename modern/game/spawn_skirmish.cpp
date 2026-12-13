// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn.h"
#include "game/skirmish_seed.h"
#include "game/ares_slot_colors.h"
#include "geometry.h"
#include "ccfile.h"
#include "ccini.h"
#include "_rules.h"
#include "globals.h"
#include "houstype.h"
#include "init.h"
#include "multiplayer.h"
#include "rules.h"
#include "session.h"
#include "scenario.h"
#include <windows.h>

namespace Game { extern int ObserverMode; }

namespace YR::Spawn {
namespace {
// The lobby reserves -1 for an empty slot and -2 for a random choice.
constexpr int LobbyChoice(int value)
{
    return value < 0 ? -2 : value;
}
}

bool PrepareSkirmish(const Config& config)
{
    const auto& local = config.slots[0];
    if (unsigned(config.aiPlayers) >= 8 || (local.spectator && !config.aiPlayers))
        return Fail(L"Invalid number of AI players for this skirmish.");

    // Native cooperative and siege modes require a lobby map index and/or
    // designated human defender. Client maps supply their own slots and teams.
    auto* mode = MultiplayerGameMode::Get(config.gameMode);
    if (!mode || mode->vt_entry_04() || !mode->IsAIAllowed())
        mode = MultiplayerGameMode::Get(1);
    if (!mode || mode->vt_entry_04() || !mode->IsAIAllowed())
        return Fail(L"No offline skirmish mode is available in the game rules.");

    // The skipped lobby normally reads these before resolving random slots.
    CCINIClass ui;
    CCFileClass uiFile("UIMD.INI");
    if (uiFile.Is_Available() && ui.Load(uiFile, false, false))
        ui.Load_Includes("UIMD.INI");
    AresUI::PlayerColors.Read(ui);
    Rule->Do_HouseTypes(*RuleINI);
    Rule->Do_Sides(*RuleINI);
    for (int i = 0; i < HouseTypes.Count(); ++i)
        HouseTypes[i]->Read_INI(*RuleINI);
    if (HouseTypeClass::From_Name("Neutral") == HOUSE_NONE || HouseTypeClass::From_Name("Special") == HOUSE_NONE)
        return Fail(L"The rules must define Neutral and Special countries.");

    auto ai = SkirmishSeed::EmptyAISlots();
    for (int i = 0; i <= config.aiPlayers; ++i) {
        const auto& slot = config.slots[i];
        if (slot.spectator) {
            if (i) return Fail(L"Only the local skirmish player can be an observer.");
            continue;
        }
        if (slot.country >= HouseTypes.Count() || (slot.country >= 0 && HouseTypes[slot.country]->IsMultiplayPassive))
            return Fail(L"A requested country is unavailable or passive.");
        if (slot.color >= 0 && !AresUI::PlayerColors.Valid(slot.color))
            return Fail(L"A requested player color is unavailable.");
        if (i != 0) {
            ai.Countries[i] = LobbyChoice(slot.country);
            ai.Colors[i] = LobbyChoice(slot.color);
            ai.Starts[i] = LobbyChoice(slot.start);
            ai.Difficulties[i] = slot.difficulty < 0 ? config.aiDifficulty : slot.difficulty;
        }
    }

    Session.MPGameMode = mode;
    Session.Suspended = 0;
    Session.NumPlayers = 1;
    Session.ScenarioIsOfficial = false;
    Session.ScenarioDigest[0] = 0;
    Session.ScenarioFileLength = CCFileClass(config.scenario).Size();
    Session.ScenarioMaxPlayers = 8;
    strcpy_s(Session.ScenarioFileName, config.scenario);
    BuildLevel = config.techLevel;
    auto& options = Session.Options;
    options.MPModeIndex = mode->MPModeIndex;
    options.ScenarioIndex = -1; // Client-generated map, no PKT list entry.
    wcsncpy_s(options.ScenarioDescription, config.mapName, _TRUNCATE);
    options.Bases = config.bases;
    options.Credits = config.credits;
    options.BridgeDestruction = config.bridgeDestroy;
    options.Goodies = config.crates;
    options.ShortGame = config.shortGame;
    options.SWAllowed = config.superweapons;
    options.BuildOffAlly = config.buildOffAlly;
    options.GameSpeed = config.gameSpeed;
    options.CrapEngineers = config.multiEngineer;
    options.Ghosts = false;
    options.UnitCount = config.unitCount;
    options.AIPlayers = config.aiPlayers;
    options.AIDifficulty = static_cast<DiffType>(config.aiDifficulty);
    options.AlliesAllowed = config.alliesAllowed;
    options.HarvTruce = config.harvesterTruce;
    options.CTF = false;
    options.FogOfWar = config.fogOfWar;
    options.MCVRedeploy = config.mcvRedeploy;

    // PrepareSlots copies the legacy handle to a 20-wide-character field.
    // Restore the Unicode name directly after the native seeded random picks.
    constexpr int limit = sizeof(Session.Handle) < 20 ? sizeof(Session.Handle) : 20;
    if (!WideCharToMultiByte(CP_ACP, 0, config.name, -1, Session.Handle, limit, nullptr, nullptr))
        strcpy_s(Session.Handle, "Player");
    SkirmishSeed::PrepareSlots(ai, local.spectator ? -3 : LobbyChoice(local.country),
        local.spectator ? AresUI::PlayerColors.Count : LobbyChoice(local.color),
        local.spectator ? -2 : LobbyChoice(local.start), -1, config.seed);
    if (Session.Players.Count() != 1)
        return Fail(L"Could not create the local skirmish player.");
    auto* player = Session.Players[0];
    wcsncpy_s(player->Name, config.name, _TRUNCATE);
    wcsncpy_s(Session.MasterPlayerName, player->Name, _TRUNCATE);
    player->Slot.SpectatorFlag = local.spectator ? -1 : 0;
    Game::ObserverMode = local.spectator;
    return true;
}

const wchar_t* StartError(const Config& config, int count)
{
    // Stacked explicit starts share one waypoint. Each random player needs a
    // free point, otherwise the engine's distance picker has no valid result.
    unsigned occupied = 0;
    int required = 0;
    for (int i = 0; i <= config.aiPlayers; ++i) {
        const auto& slot = config.slots[i];
        if (slot.spectator) continue;
        if (slot.start < 0) {
            ++required;
        } else {
            if (slot.start >= count)
                return L"A requested start is missing from the map's contiguous waypoints.";
            const unsigned bit = 1u << slot.start;
            if (!(occupied & bit)) ++required;
            occupied |= bit;
        }
    }
    if (required > count)
        return L"Not enough map starting waypoints for the requested players.";
    return nullptr;
}

bool ValidateStarts()
{
    const auto* config = Current();
    if (!config || config->mode != Mode::Skirmish) return true;
    int count = 0;
    while (count < 8 && Scen->Is_Valid_Waypoint(count)) ++count;
    if (const auto* error = StartError(*config, count)) return Fail(error);
    Session.ScenarioMaxPlayers = count;
    return true;
}
}
