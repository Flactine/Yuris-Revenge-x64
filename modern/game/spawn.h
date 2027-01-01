// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "../network/spawn_delivery.h"

class HouseClass;
class INIClass;
class ScenarioClass;
struct NodeNameType;

namespace YR::Spawn {
enum class Mode { Skirmish, Mission, Load, Network };
struct Peer {
    wchar_t name[20]{}; // Includes the terminator, as in NodeNameType::Name.
    char ip[16]{};
    std::uint16_t port = 0; // Direct UDP port, or player ID if tunnelPort is set.
    int house = -1; // Zero-based index into Config::slots.
};
struct Slot {
    int country = -1, color = -1, start = -1, difficulty = -1;
    unsigned allies = 0; // bit n refers to Multi(n+1)
    bool spectator = false;
    int handicapDifficulty = -1; // Explicit post-assignment override, including human players.
    int startingCredits = 0; // Final whole credits, resolved once after MultiN ordering.
};
enum class DefeatAction { Finish, Continue, Observe };
struct Config {
    Mode mode = Mode::Skirmish;
    char scenario[260] = "spawnmap.ini", saveGame[260]{};
    char savedGameDir[260] = "Saved Games";
    char missionSection[260]{};
    char mapID[260]{}; // Original client map for artwork and briefing lookup.
    bool coopLoading = false; // Requested mode, before replacing the legacy lobby.
    char coopBriefing[256]{}; // Presentation only. Never retain a string table pointer.
    void ReadCoopBriefing(const INIClass& ini);
    bool CanAdvanceMission(const ScenarioClass& scenario) const;

    static constexpr std::string_view MapStem(std::string_view path)
    {
        const auto slash = path.find_last_of("/\\");
        if (slash != path.npos) path.remove_prefix(slash + 1);
        if (path == "." || path == "..") return {};
        return path.substr(0, path.find_last_of('.'));
    }
    wchar_t name[64] = L"Player", mapName[128]{}, uiGameMode[128]{};
    Slot slots[8]{}; // MultiN order: humans by color, then computers.
    Peer players[8]{}; // Network only: local player, then Other1 to Other7.
    int playerCount = 1;
    bool host = false;
    bool aiOnly = false; // All human slots are spectators, independent of local peer order.
    bool hasSpectators = false;
    bool continueWithoutHumans = false, defeatedBecomesObserver = false;
    std::uint32_t gameID = 0;
    int protocol = 2, frameSendRate = 4, maxAhead = 24;
    unsigned maxLatencyLevel = 9;
    bool frameAwareGate = true;
    DeliveryOptions delivery;
    int connTimeout = 3600, reconnectTimeout = 2400; // 60 Hz system ticks.
    bool disableChat = false, quickMatch = false;
    char tunnelIp[16]{};
    std::uint16_t tunnelPort = 0;
    std::uint32_t seed = 0;
    int gameMode = 1, gameSpeed = 0, aiPlayers = 0, aiDifficulty = 1;
    int credits = 10000, unitCount = 0, techLevel = 10;
    int campaignID = -1, humanDifficulty = 1, computerDifficulty = 1, customMissionID = 0;
    unsigned autoSaveInterval = 7200, autoSaveCount = 5, nextAutoSaveNumber = 0;
    bool disableSaveLoad = false, showMPSaveGameButton = true, numberNetworkSaves = false;
    // Populated by the native network launcher only, never accepted from INI.
    std::uint64_t networkKey = 0;
    std::uint32_t networkMap = 0, resumeFrame = 0, resumeCRC = 0;
    char replayFile[260]{};
    int replayKeyframeInterval = 0, replayKeyframeStorageLimitMB = 512;
    int replayPlaybackSpeed = 0; // Target FPS; zero follows the recorded speed.
    int replayViewPlayer = 0; // Recorder-first node index, not a color-ordered MultiN slot.
    bool replaySpectator = false, replayShroudEnabled = false, replayControlBar = false;
    int ViewIndex() const
    {
        return replayFile[0] && mode == Mode::Network && !replaySpectator &&
            replayViewPlayer > 0 && replayViewPlayer < playerCount && replayViewPlayer < 8 ? replayViewPlayer : 0;
    }
    bool replayFreeCamera = false, replayShowSelections = true, replayShowChatAndBeacons = true;
    bool forceMultiplayer = false;
    bool recordReplay = false;
    char replayFileOut[260] = "replay.yrrp";
    bool writeStatistics = false;
    char mapHash[255]{};
    bool disableGameSpeed = false, skipScoreScreen = false, aiNamesByDifficulty = false;
    bool observerShowAI = false;
    bool bases = true, bridgeDestroy = true, crates = false, shortGame = false;
    // Omitted preserves each country's choice. Bases=no always suppresses both.
    std::optional<bool> startWithConstructionYard;
    bool superweapons = true, buildOffAlly = false, multiEngineer = false;
    bool alliesAllowed = false, harvesterTruce = false, fogOfWar = false, mcvRedeploy = true;
    bool specialHouseIsAlly = true, readMissionSection = false;
    enum class Delivery { Skip, Send, Reject };
    Delivery ChatDelivery(int channel, int slot, unsigned allies, bool observer, const bool (&enabled)[8]) const
    {
        if (disableChat || channel < 1 || channel > 3) return Delivery::Reject;
        if (slot < 0 || slot >= playerCount || slot >= 8 || slot == players[0].house) return Delivery::Skip;
        if (channel == 3 || (channel == 1 ? enabled[slot] : (allies & (1u << slot)) != 0))
            return Delivery::Send;
        return observer ? Delivery::Reject : Delivery::Skip;
    }
    bool TauntRecipient(int slot, const bool (&enabled)[8]) const
    {
        return slot >= 0 && slot < playerCount && slot < 8 && slot != players[0].house && enabled[slot];
    }
    // The transport maps the verified sender to a one-based virtual node.
    int ChatSender(unsigned node, const bool (&enabled)[8]) const
    {
        if (disableChat || !node || node > unsigned(playerCount) || node > 8) return -1;
        const int slot = int(node) - 1;
        return slot != players[0].house && enabled[slot] ? slot : -1;
    }
    const wchar_t* DisplayName(const wchar_t* name) const { return quickMatch ? L"Player" : name; }
    bool HasRoster() const { return mode == Mode::Skirmish || mode == Mode::Network; }
    // A recorded multiplayer lobby still needs all its houses, but no transport.
    // A single local seat can exercise multiplayer simulation without peers.
    bool LocalMultiplayer() const {
        return forceMultiplayer && !replayFile[0] && playerCount == 1 &&
            (mode == Mode::Skirmish || mode == Mode::Load);
    }
    bool LiveNetwork() const { return mode == Mode::Network && !replayFile[0]; }
    // Initial spectators can stay for the AI battle. Promoting one defeated
    // player must never change the shared decision on that peer alone.
    DefeatAction AfterDefeat(int alive, int humans, bool localDefeat) const
    {
        if (alive <= 1 || (!humans && !continueWithoutHumans && !hasSpectators))
            return DefeatAction::Finish;
        return localDefeat && defeatedBecomesObserver ? DefeatAction::Observe : DefeatAction::Continue;
    }
    bool ShowOnObserverSidebar(unsigned house, bool human) const
    {
        return house < 8 && house < unsigned(playerCount + aiPlayers) &&
            !Observer(house) && (human || observerShowAI || replaySpectator);
    }
    bool Observer(unsigned house) const
    {
        return house < 8 && house < unsigned(playerCount) && slots[house].spectator;
    }
    // The viewed node is local-first, but House IDs rank players by color.
    // A different observer's slot never authorizes the current view.
    bool ViewingObserverSeat(int house) const
    {
        return mode == Mode::Network && playerCount > 0 && playerCount <= 8 &&
            players[ViewIndex()].house == house && Observer(house);
    }
};
// Accumulate all surviving participants during the existing defeat count.
// A team must be reciprocal for every pair, not just allied to a common leader.
struct ObservedTeams {
    unsigned alive = 0;
    unsigned common = ~0u;

    void Include(const Config& config, unsigned house)
    {
        if (house < unsigned(config.playerCount) || house >= unsigned(config.playerCount + config.aiPlayers)
            || house >= 8) return;
        const unsigned self = 1u << house;
        alive |= self;
        common &= config.slots[house].allies | self;
    }
    bool Finished() const { return (alive & ~common) == 0; }
};
bool ParseConfig(std::string_view bytes, Config& cfg, std::wstring& error, bool skipScoreDefault = false);
bool ReadConfig(Config& cfg, std::wstring& error);
bool ValidScenarioPath(const char* path);
const wchar_t* StartError(const Config& config, int count);
bool PrepareSkirmish(Config& config);
bool RestoreLocalPlayer(const Config& config);
bool StartLocalMultiplayer(const Config& config);
void ConfigureNetworkNode(NodeNameType& node, const Config& config, int index);
bool IsInitialObserver(const HouseClass* house);
bool ValidateStarts();
bool ConfirmTechnoRules();
bool LoadSaved(const Config& config);
bool CheckRestoredPlayers(std::uint32_t frame);
void BindRestoredObserver(const Config& config);
bool Fail(const wchar_t* reason);
bool Enabled();
bool StatisticsEnabled();
bool DumpRulesTypes();

// A fresh instance belongs to one match, never to a save or replay.
struct QuickExit {
    bool queued = false;
    void Advance();
};
void BeginStatistics();
void FinishStatistics(bool sawResult);
void FlushStatistics();
bool Failed();
void Enable();
const Config* Current();
inline bool Cooperative(const Config* cfg = Current())
{
    return cfg && cfg->HasRoster() && cfg->coopLoading;
}
inline bool LocalMultiplayer()
{
    const auto* cfg = Current();
    return cfg && cfg->LocalMultiplayer();
}
inline const Config* NetworkConfig()
{
    const auto* cfg = Current();
    return cfg && cfg->LiveNetwork() ? cfg : nullptr;
}
inline const wchar_t* MatchName(const wchar_t* name)
{
    const auto* cfg = Current();
    return cfg ? cfg->DisplayName(name) : name;
}
inline bool ChatDisabled()
{
    const auto* cfg = NetworkConfig();
    return cfg && cfg->disableChat;
}
bool Prepare();
inline bool SaveLoadDisabled()
{
    const auto* config = Current();
    return config && config->disableSaveLoad && config->mode != Mode::Load;
}
const char* MissionFile(const char* fallback);
const char* MissionSection(const char* scenario);
bool SelectNextMission(ScenarioClass& scenario, int choice);
void BeginNextMission(const ScenarioClass& scenario);
}
