// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn.h"
#include "game/player_name.h"
#include "game/skirmish_seed.h"
#include "game/ares_slot_colors.h"
#include "geometry.h"
#include "ccfile.h"
#include "ccini.h"
#include "_rules.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "init.h"
#include "mplayer.h"
#include "multiplayer.h"
#include "rules.h"
#include "session.h"
#include "scenario.h"
#include "game/spawn_colors.h"
#include <windows.h>

namespace Game { extern int ObserverMode; }
extern HouseClass* DAT_00AC1198;

namespace YR::Spawn {
namespace {
// The lobby reserves -1 for an empty slot and -2 for a random choice.
constexpr int LobbyChoice(int value)
{
    return value < 0 ? -2 : value;
}
}

bool IsInitialObserver(const HouseClass* house)
{
    if (!house) return false;
    const auto* config = Current();
    if (config && config->HasRoster())
        return config->Observer(house->HeapID);
    return house == DAT_00AC1198;
}

// Session nodes were rebuilt from this launch. Validate every restored human
// house before Create_Connections indexes Houses or assigns current endpoints.
bool CheckRestoredPlayers(std::uint32_t frame)
{
    const auto* cfg = Current();
    if (!cfg || cfg->mode != Mode::Network || cfg->ViewIndex() != 0 || cfg->replaySpectator ||
        unsigned(Frame) != frame || cfg->playerCount < 2 || cfg->playerCount > 8 ||
        Session.Players.Count() != cfg->playerCount || Houses.Count() < cfg->playerCount + cfg->aiPlayers)
        return false;
    for (int i = 0; i < cfg->playerCount; ++i) {
        const int id = cfg->players[i].house;
        if (id < 0 || id >= Houses.Count()) return false;
        auto* house = Houses[id];
        if (!i && PlayerPtr != house) return false;
        auto* node = Session.Players[i];
        if (!house || !node || house->HeapID != id || !house->IsHuman || house->LostConnection ||
            wcsncmp(node->Name, house->UIName, 20)) return false;
        if (node->Player.ID != id) return false;
    }
    return true;
}

void BindRestoredObserver(const Config& cfg)
{
    DAT_00AC1198 = nullptr;
    // The launcher's first entry is local, including multi-observer matches.
    if (cfg.hasSpectators) {
        for (int i = 0; i < cfg.playerCount; ++i) {
            const int id = cfg.players[i].house;
            if (cfg.Observer(id)) {
                DAT_00AC1198 = Houses[id];
                break;
            }
        }
    }
    Game::ObserverMode = DAT_00AC1198 == PlayerPtr || (PlayerPtr->IsDefeated && cfg.defeatedBecomesObserver);
}

void ConfigureNetworkNode(NodeNameType& node, const Config& config, int index)
{
    const auto& peer = config.players[index];
    const auto& slot = config.slots[peer.house];
    wcscpy_s(node.Name, peer.name);
    NetNumType net{};
    NetNodeType address{};
    address[3] = static_cast<unsigned char>(peer.house + 1);
    node.Address.Set_Address(net, address, 0);
    node.Slot = {};
    // Keep the color rank and connection ID. Use a real country for the
    // observer house, as Assign_Houses does for the native lobby's -3.
    node.Set_Country(slot.spectator ? 0 : slot.country);
    node.Set_Color(slot.color);
    node.Set_Start(slot.spectator ? -2 : LobbyChoice(slot.start));
    node.Set_Team(-1);
    node.Slot.SpectatorFlag = slot.spectator ? -1 : 0;
    node.Slot.HouseIndex = peer.house;
    node.Slot.Time = -1;
}

namespace {
bool PrepareNetworkPlayers(const Config& config, const AISlotsType& ai)
{
    // Create_Connections skips Players[0]. Keep the local-first order here
    // and use the already computed MultiN index for gameplay and routing.
    // Each of the 2..8 peers needs its own session node once per launch.
    Clear_Vector(&Session.Players);
    for (int i = 0; i < config.playerCount; ++i) {
        auto* player = new NodeNameType{};
        if (!player || !Session.Players.Add(player)) {
            delete player;
            Clear_Vector(&Session.Players);
            return Fail(L"Could not create the network player list.");
        }
        ConfigureNetworkNode(*player, config, i);
    }

    const auto* local = Session.Players[config.ViewIndex()];
    // Recorded peers keep their MultiN slots, but do not participate in
    // connection setup, loading barriers or the live network command pump.
    Session.Type = config.LiveNetwork() ? GAME_IPX : GAME_SKIRMISH;
    if (config.replayFile[0]) {
        Session.NetOpen = Session.ViaPacketRouter = Session.UsePacketRouter = false;
        Session.UniqueID = config.gameID;
        Session.CommProtocol = COMM_PROTOCOL_MULTI_E_COMP;
        Session.FrameSendRate = config.frameSendRate;
        Session.MaxAhead = config.maxAhead;
        Session.LatencyFudge = Session.PrecalcMaxAhead = Session.PrecalcDesiredFrameRate = 0;
    }
    Session.Options.AISlots = ai;
    Session.FUN_0069B760(local->Slot.Country, false);
    Session.Set_Color(local->Slot.ColorIdx, false);
    Session.Start = local->Slot.Start;
    Session.InitialStart = local->Slot.InitialStart;
    Session.Team = -1;
    Session.MasterPlayerID = -1;
    // The handshake resolves the host. Other1 is only the first remote peer.
    Session.MasterPlayerName[0] = 0;
    Session.GameName[0] = 0;
    Game::ObserverMode = config.replaySpectator || local->Slot.SpectatorFlag == -1;
    return true;
}
}

bool RestoreLocalPlayer(const Config& config)
{
    if (!config.LocalMultiplayer() || config.mode != Mode::Load || Session.Type != GAME_SKIRMISH ||
        !PlayerPtr || !PlayerPtr->Class || !PlayerPtr->IsHuman ||
        unsigned(PlayerPtr->HeapID) >= unsigned(Houses.Count()) || Houses[PlayerPtr->HeapID] != PlayerPtr)
        return Fail(L"Could not identify the local player in this skirmish save.");

    // A local save restores the house graph, not the lobby. Do not reroll slots
    // or replace any saved AI, alliance, starting position or RNG state.
    Clear_Vector(&Session.Players);
    auto* node = new NodeNameType{};
    if (!node || !Session.Players.Add(node)) {
        delete node;
        return Fail(L"Could not restore the local multiplayer seat.");
    }
    PlayerName::local.Set(Session.Handle, config.name);
    wcsncpy_s(node->Name, config.name, _TRUNCATE);
    wcsncpy_s(PlayerPtr->UIName, node->Name, _TRUNCATE);
    node->Set_Country(PlayerPtr->Class->HeapID);
    // A local save owns the shaded scheme. Confirm its inverse with the
    // bound provider before falling back to the original menu search.
    const int scheme = PlayerPtr->Scheme;
    int color = scheme / 2;
    if (DAT_00AC1198 == PlayerPtr && BoundSpawnScheme(0) >= 0) {
        // Preserve the native local seat marker even if LightGrey is also a
        // valid ordinary color. The explicit observer flag remains decisive.
        color = AresUI::PlayerColors.Count;
    } else if (scheme < 1 || !(scheme & 1) || BoundSpawnScheme(color) != scheme) {
        color = 0;
        while (color < AresUI::PlayerColors.Count && Session.Color_Index_To_Scheme(color) != scheme)
            ++color;
    }
    node->Set_Color(color);
    node->Set_Start(PlayerPtr->StartingPoint);
    node->Set_Team(-1);
    node->Slot.SpectatorFlag = DAT_00AC1198 == PlayerPtr ? -1 : 0;
    node->Player.ID = PlayerPtr->HeapID;
    node->Player.SquadID = PlayerPtr->SquadID;
    Session.NumPlayers = 1;
    Session.MasterPlayerID = node->Player.ID;
    return true;
}

// Before the first configuration there is no provider reply. Only a plain
// local game may provision a rules-defined pair. The final check is mandatory.
static bool ProvisionalSpawnColor(const Config& config, int color)
{
    if (!PlainSpawnLobby(&config) || !GameExtensions::Battle::Enabled(YR_B_UI_OPTION) ||
        !RuleINI) return false;
    // INIClass::Get_Bool only checks one character and does not accept "on".
    const auto* flag = RuleINI->Find_Entry("General", "SkirmishUnlimitedColors");
    const char* value = flag ? flag->Value : nullptr;
    if (!value || (_stricmp(value, "true") && _stricmp(value, "yes") &&
        _stricmp(value, "on") && strcmp(value, "1"))) return false;
    const int entries = RuleINI->Entry_Count("Colors");
    return entries > 0 && entries <= 4096 && unsigned(color) < unsigned(entries) &&
        ColorSchemes.Count() == 2 * entries;
}

bool PrepareSkirmish(Config& config)
{
    const bool network = config.mode == Mode::Network;
    const int humans = network ? config.playerCount : 1;
    if (network && (humans < 2 || humans > 8))
        return Fail(L"A network match requires two to eight human players.");
    if (unsigned(config.aiPlayers) > unsigned(8 - humans) ||
        (!network && config.slots[0].spectator && !config.aiPlayers))
        return Fail(L"Invalid number of AI players for this skirmish.");

    // Native cooperative and siege modes require a lobby map index and/or
    // designated human defender. Client maps supply their own slots and teams.
    auto* mode = MultiplayerGameMode::Get(config.gameMode);
    // Keep the requested loading screen even when the client supplies the
    // teams and the engine cannot enter the old two-player campaign lobby.
    config.coopLoading = mode && mode->vt_entry_08();
    if (config.coopLoading && !config.readMissionSection) {
        // Resolve once on entry, not on every pause or menu redraw.
        config.coopBriefing[0] = 0;
        CCFileClass file(MissionFile("MISSIONMD.INI"));
        CCINIClass mission;
        if (file.Is_Available() && mission.Load(file, false, false))
            config.ReadCoopBriefing(mission);
    }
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
    for (int i = 0; i < humans + config.aiPlayers; ++i) {
        const auto& slot = config.slots[i];
        if (network && (slot.country < 0 || slot.color < 0 ||
            (i < humans && unsigned(config.players[i].house) >= unsigned(humans))))
            return Fail(L"Invalid network player slot.");
        if ((network || !slot.spectator) && slot.color >= 0 && !AresUI::PlayerColors.Valid(slot.color) &&
            !ProvisionalSpawnColor(config, slot.color))
            return Fail(L"A requested player color is unavailable.");
        if (slot.spectator) {
            if (i >= humans) return Fail(L"A computer player cannot be an observer.");
            continue;
        }
        if (slot.country >= HouseTypes.Count() || (slot.country >= 0 && HouseTypes[slot.country]->IsMultiplayPassive))
            return Fail(L"A requested country is unavailable or passive.");
        if (i >= humans) {
            ai.Countries[i] = LobbyChoice(slot.country);
            ai.Colors[i] = LobbyChoice(slot.color);
            ai.Starts[i] = LobbyChoice(slot.start);
            ai.Difficulties[i] = slot.difficulty < 0 ? config.aiDifficulty : slot.difficulty;
        }
    }

    Session.MPGameMode = mode;
    Session.Suspended = 0;
    Session.NumPlayers = humans;
    Session.ScenarioIsOfficial = false;
    Session.ScenarioDigest[0] = 0;
    Session.ScenarioFileLength = config.saveGame[0] ? 0 : CCFileClass(config.scenario).Size();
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

    PlayerName::local.Set(Session.Handle, config.name);
    if (network) return PrepareNetworkPlayers(config, ai);
    const auto& local = config.slots[0];
    SkirmishSeed::PrepareSlots(ai, local.spectator ? -3 : LobbyChoice(local.country),
        local.spectator ? AresUI::PlayerColors.Count : LobbyChoice(local.color),
        local.spectator ? -2 : LobbyChoice(local.start), -1, config.seed);
    if (Session.Players.Count() != 1)
        return Fail(L"Could not create the local skirmish player.");
    auto* player = Session.Players[0];
    wcsncpy_s(player->Name, config.name, _TRUNCATE);
    wcsncpy_s(Session.MasterPlayerName, player->Name, _TRUNCATE);
    player->Slot.SpectatorFlag = local.spectator ? -1 : 0;
    Game::ObserverMode = config.replaySpectator || local.spectator;
    return true;
}

const wchar_t* StartError(const Config& config, int count)
{
    // Stacked explicit starts share one waypoint. Each random player needs a
    // free point, otherwise the engine's distance picker has no valid result.
    unsigned occupied = 0;
    int required = 0;
    const int humans = config.mode == Mode::Network ? config.playerCount : 1;
    for (int i = 0; i < humans + config.aiPlayers; ++i) {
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
    if (!config || (config->mode != Mode::Skirmish && config->mode != Mode::Network)) return true;
    int count = 0;
    while (count < 8 && Scen->Is_Valid_Waypoint(count)) ++count;
    if (const auto* error = StartError(*config, count)) return Fail(error);
    Session.ScenarioMaxPlayers = count;
    return true;
}
}
