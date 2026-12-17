// SPDX-License-Identifier: GPL-3.0-or-later
// Link the actual x64 skirmish and session objects with check_skirmish_seed_preparation.ps1.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rand.h"
#include "_rules.h"
#include "ccini.h"
#include "globals.h"
#include "ipxmgr.h"
#include "wsproto.h"
#include "houstype.h"
#include "house.h"
#include "mplayer.h"
#include "multiplayer.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "skirmish_seed.h"
#include "spawn.h"

#include <array>
#include <cstdio>
#include <cstring>

DynamicVectorClass<MultiplayerGameMode*>& Game_Modes();
namespace Game { extern int ObserverMode; }

namespace {

constexpr int Random = -2;
constexpr int Inactive = -1;
constexpr int ExplicitCountry = 8;
constexpr int ExplicitColor = 6;
constexpr int ExplicitStart = 1;
constexpr int ExplicitTeam = 2;
constexpr std::uint32_t FixedSeed = 0;

bool Check(bool ok, const char* message)
{
    if (!ok) std::fprintf(stderr, "FAIL: %s\n", message);
    return ok;
}

struct RandomState {
    unsigned long long scenario;
    unsigned long long nonCritical;
    int matchSeed;
    bool operator==(const RandomState&) const = default;
};

RandomState ObserveRandom()
{
    return {Scen->RandomNumber.Diagnostic_State_Hash(),
        NonCriticalRandomNumber.Diagnostic_State_Hash(), Seed};
}

using Slot = std::array<int, 5>;

Slot ReadAI(const AISlotsType& ai, int index)
{
    return {ai.Difficulties[index], ai.Countries[index], ai.Colors[index],
        ai.Starts[index], ai.Allies[index]};
}

bool InRange(int value, int count)
{
    return value >= 0 && value < count;
}

struct Preparation {
    std::array<int, 4> human;
    std::array<Slot, 8> ai;
    bool operator==(const Preparation&) const = default;
};

Preparation ObservePreparation()
{
    const NodeNameType& human = *Session.Players[0];
    Preparation result{{human.Slot.Country, human.Slot.ColorIdx, human.Slot.Start, human.Slot.Team}, {}};
    for (int slot = 0; slot < 8; ++slot) result.ai[slot] = ReadAI(Session.Options.AISlots, slot);
    return result;
}

bool CheckPreparedSlots(const Preparation& result)
{
    const auto& human = result.human;
    const auto& randomAI = result.ai[1];
    const Slot inactive{Inactive, Inactive, Inactive, Inactive, Inactive};
    if (!Check(InRange(human[0], 10) && InRange(human[1], 8)
            && human[2] == ExplicitStart && human[3] == ExplicitTeam,
            "human random choices are valid and explicit choices survive")
        || !Check(Session.FUN_0069B700() == Random && Session.FUN_0069B720() == Random,
            "random human preferences are preserved")
        || !Check(randomAI[0] == 1 && InRange(randomAI[1], 10) && InRange(randomAI[2], 8)
            && randomAI[3] == Random && randomAI[4] == Inactive,
            "AI country and color resolve while the random start remains for match loading")
        || !Check(result.ai[2] == Slot{2, ExplicitCountry, ExplicitColor, 2, 3},
            "explicit AI choices survive")
        || !Check(human[1] != randomAI[2] && human[1] != ExplicitColor
            && randomAI[2] != ExplicitColor, "colors are distinct and respect reserved colors")) return false;

    for (int slot : {0, 3, 4, 5, 6, 7}) {
        if (!Check(result.ai[slot] == inactive, "inactive slot is cleared")) return false;
    }
    return true;
}

bool NetworkPreparation(bool guest)
{
    using namespace YR::Spawn;
    // The country destructors still refer to Rule when detaching.
    struct RestoreRules {
        RulesClass* rules = Rule;
        CCINIClass* ini = RuleINI;
        ~RestoreRules() { Rule = rules; RuleINI = ini; }
    } restore;
    RulesClass rules;
    Rule = &rules;
    CCINIClass ini;
    RuleINI = &ini;
    HouseTypeClass first("SideA"), second("SideB"), neutral("Neutral"), special("Special");
    MultiplayerGameMode mode(L"Battle", L"", "fixture.ini", "", true, 1);
    Game_Modes().Add(&mode);
    Config cfg;
    cfg.mode = Mode::Network;
    cfg.playerCount = 2;
    cfg.aiPlayers = 1;
    cfg.host = !guest;
    cfg.players[guest ? 1 : 0] = {L"Host", {}, 41100, 1};
    cfg.players[guest ? 0 : 1] = {L"Guest", {}, 41101, 0};
    wcscpy_s(cfg.name, cfg.players[0].name);
    cfg.slots[0] = {0, 2, 1, -1, 4};
    cfg.slots[1] = {1, 6, 1};
    cfg.slots[2] = {0, 0, -1, 2, 1};
    Session.MasterPlayerID = 7;
    wcscpy_s(Session.MasterPlayerName, L"Previous");
    wcscpy_s(Session.GameName, L"Previous");
    const auto before = ObserveRandom();
    bool ok = Check(PrepareSkirmish(cfg) && Session.Type == GAME_IPX && Session.NumPlayers == 2
        && Session.Players.Count() == 2 && Session.Options.AIPlayers == 1
        && Session.House == (guest ? 0 : 1) && Session.PrefColor == (guest ? 2 : 6)
        && Session.MasterPlayerID == -1 && !Session.MasterPlayerName[0] && !Session.GameName[0]
        && ObserveRandom() == before, "network preparation replaces the offline roster without a random draw");
    for (int i = 0; ok && i < 2; ++i) {
        auto* player = Session.Players[i];
        const int house = cfg.players[i].house;
        NetNumType net, zero{};
        NetNodeType node, expected{};
        expected[3] = static_cast<unsigned char>(house + 1);
        player->Address.Get_Address(net, node);
        ok = Check(!wcscmp(player->Name, cfg.players[i].name) && player->Player.ID == house
            && player->Get_Country() == house && player->Get_Color() == cfg.slots[house].color
            && player->Get_Start() == 1 && player->Get_Team() == -1
            && !std::memcmp(net, zero, sizeof net) && !std::memcmp(node, expected, sizeof node),
            "network peers are local-first with the same house, color and virtual address on both ends");
    }
    const auto& ai = Session.Options.AISlots;
    ok = ok && Check(ReadAI(ai, 2) == Slot{2, 0, 0, Random, Inactive}
        && ai.Countries[0] == Inactive && ai.Countries[1] == Inactive && ai.Countries[7] == Inactive,
        "network AI follows every human and clears stale offline choices");
    ok = ok && Check(!StartError(cfg, 2) && StartError(cfg, 1), "two humans may share a start");
    cfg.slots[1].start = 0;
    ok = ok && Check(StartError(cfg, 2) && !StartError(cfg, 3),
        "network starts reserve space for a random AI after both human slots");
    // The guest was watching locally. A second observer follows the host
    // in color order. Neither consumes a map start or moves the AI slot.
    strcpy_s(cfg.replayFile, "match.yrrp");
    cfg.gameID = 0x87654321u;
    cfg.frameSendRate = 3;
    cfg.maxAhead = 15;
    cfg.hasSpectators = true;
    cfg.playerCount = 3;
    cfg.players[2] = {L"Observer", {}, 41102, 2};
    cfg.slots[3] = cfg.slots[2];
    cfg.slots[0] = {0, 2, -1, -1, 0, true};
    cfg.slots[2] = {0, 7, -1, -1, 0, true};
    Session.NetOpen = Session.ViaPacketRouter = Session.UsePacketRouter = true;
    ok = ok && Check(PrepareSkirmish(cfg) && Session.Type == GAME_SKIRMISH &&
        !Session.NetOpen && !Session.ViaPacketRouter && !Session.UsePacketRouter &&
        Session.UniqueID == cfg.gameID && Session.FrameSendRate == 3 && Session.MaxAhead == 15 &&
        Session.NumPlayers == 3 && Session.Players.Count() == 3 && Session.Options.AIPlayers == 1 &&
        Session.Players[0]->Player.ID == (guest ? 0 : 1) && (Game::ObserverMode != 0) == guest &&
        Session.Players[guest ? 0 : 1]->Slot.SpectatorFlag == -1 &&
        Session.Players[guest ? 1 : 0]->Get_Start() == 0 &&
        Session.Players[2]->Slot.SpectatorFlag == -1 && Session.Players[2]->Get_Start() == Random &&
        ReadAI(ai, 3) == Slot{2, 0, 0, Random, Inactive} && ai.Countries[2] == Inactive &&
        !StartError(cfg, 2) && StartError(cfg, 1) && ObserveRandom() == before,
        "offline network replay preserves local perspective, two observers and AI without transport or RNG");
    cfg.replayViewPlayer = 1;
    ok = ok && Check(PrepareSkirmish(cfg) && (Game::ObserverMode != 0) == !guest &&
        Session.PrefColor == (guest ? 6 : 2) && Session.Players[0]->Player.ID == (guest ? 0 : 1) &&
        Session.Players[1]->Player.ID == (guest ? 1 : 0) && Session.Players[2]->Player.ID == 2 &&
        ObserveRandom() == before, "switch seat without reordering peers or consuming RNG");
    cfg.replaySpectator = true;
    ok = ok && Check(PrepareSkirmish(cfg) && Game::ObserverMode && Session.NumPlayers == 3 &&
        Session.Players.Count() == 3 && Session.Players[guest ? 1 : 0]->Slot.SpectatorFlag != -1 &&
        ObserveRandom() == before, "virtual observer neither adds a seat nor displaces the active player");
    cfg = Config{};
    cfg.forceMultiplayer = true;
    cfg.aiPlayers = 1;
    cfg.slots[0] = {0, 2, 1};
    cfg.slots[1] = {1, 4, 0, 1};
    cfg.frameSendRate = 3;
    cfg.maxAhead = 18;
    ok = ok && Check(PrepareSkirmish(cfg) && StartLocalMultiplayer(cfg) &&
        Session.Type == GAME_IPX && !Session.LoadGame && Session.NumPlayers == 1 &&
        Session.Players.Count() == 1 && Session.Options.AIPlayers == 1 &&
        Session.FrameSendRate == 3 && Session.MaxAhead == 18 && !Session.NetOpen &&
        PacketTransport && PacketTransport->Get_Protocol() == PROTOCOL_NONE &&
        !Ipx.Num_Connections() && !wcscmp(Session.MasterPlayerName, Session.Players[0]->Name),
        "forced multiplayer starts the real queues without a socket or remote peers");
    delete PacketTransport;
    PacketTransport = nullptr;
    {
        HouseClass saved(&second);
        saved.IsHuman = true;
        saved.StartingPoint = 3;
        saved.Scheme = Session.Color_Index_To_Scheme(0);
        auto* previous = PlayerPtr;
        PlayerPtr = &saved;
        cfg.mode = Mode::Load;
        wcscpy_s(cfg.name, L"Renamed");
        Session.Type = GAME_SKIRMISH;
        const auto state = ObserveRandom();
        ok = ok && Check(RestoreLocalPlayer(cfg) && StartLocalMultiplayer(cfg) &&
            Session.LoadGame && Session.NumPlayers == 1 && Session.Players.Count() == 1 &&
            Session.Players[0]->Player.ID == saved.HeapID && Session.Players[0]->Get_Start() == 3 &&
            !wcscmp(saved.UIName, L"Renamed") && !wcscmp(Session.MasterPlayerName, saved.UIName) &&
            Session.Create_Connections() && !Ipx.Num_Connections() &&
            Session.MasterPlayerID == saved.HeapID && ObserveRandom() == state,
            "forced multiplayer rebinds the saved local house by ID without rerolling it");
        PlayerPtr = previous;
        delete PacketTransport;
        PacketTransport = nullptr;
    }
    Session.MPGameMode = nullptr;
    Game_Modes().Delete(&mode);
    return ok;
}

bool Run(bool reopen)
{
    static ScenarioClass scenario;
    Scen = &scenario;
    Session.Type = GAME_SKIRMISH;
    std::strcpy(Session.Handle, "Seed check");
    Seed = reopen ? 9821 : 17;
    NonCriticalRandomNumber = reopen ? 121U : 31U;
    Scen->RandomNumber = reopen ? 23U : 471U;

    auto input = SkirmishSeed::EmptyAISlots();
    input.Difficulties[1] = 1;
    input.Countries[1] = Random;
    input.Colors[1] = Random;
    input.Starts[1] = Random;
    input.Difficulties[2] = 2;
    input.Countries[2] = ExplicitCountry;
    input.Colors[2] = ExplicitColor;
    input.Starts[2] = 2;
    input.Allies[2] = 3;

    if (reopen) {
        auto cancelled = input;
        cancelled.Difficulties[7] = 0;
        cancelled.Countries[7] = 5;
        cancelled.Colors[7] = 7;
        cancelled.Starts[7] = 3;
        cancelled.Allies[7] = 1;

        const auto before = ObserveRandom();
        SkirmishSeed::PrepareSlots(cancelled, Random, Random, 3, 1, std::nullopt);
        const auto after = ObserveRandom();
        if (!Check(after.scenario != before.scenario && after.nonCritical == before.nonCritical
                && after.matchSeed == before.matchSeed, "Back uses only the existing preparation stream")
            || !Check(Session.Players.Count() == 1 && Session.Players[0]->Slot.Start == 3
                && ReadAI(Session.Options.AISlots, 7) == Slot{0, 5, 7, 3, 1},
                "cancelled preparation leaves a human and a slot to replace on reopen")) return false;
    }

    const auto originalState = ObserveRandom();
    SkirmishSeed::PrepareSlots(input, Random, Random, ExplicitStart, ExplicitTeam, FixedSeed);
    if (!Check(ObserveRandom() == originalState, "fixed preparation restores RNG and match seed")
        || !Check(Session.Players.Count() == 1, "preparation has exactly one human")) return false;
    const auto seeded = ObservePreparation();
    if (!CheckPreparedSlots(seeded)) return false;

    // Follow the same native preparation with a matching unseeded stream as the reference.
    Scen->RandomNumber = FixedSeed;
    const auto control = ObserveRandom();
    SkirmishSeed::PrepareSlots(input, Random, Random, ExplicitStart, ExplicitTeam, std::nullopt);
    const auto next = ObserveRandom();
    if (!Check(next.scenario != control.scenario && next.nonCritical == control.nonCritical
            && next.matchSeed == control.matchSeed, "unseeded preparation advances the existing RNG")
        || !Check(Session.Players.Count() == 1 && ObservePreparation() == seeded,
            "seeded choices match native preparation started with that seed")) return false;

    constexpr int humanCountry = 4;
    constexpr int humanColor = 3;
    for (const auto seed : {std::optional<std::uint32_t>{12345}, std::optional<std::uint32_t>{}}) {
        SkirmishSeed::PrepareSlots(input, humanCountry, humanColor, ExplicitStart, ExplicitTeam, seed);
        if (!Check(Session.Players.Count() == 1, "explicit preparation has exactly one human")) return false;
        const auto& human = *Session.Players[0];
        if (!Check(human.Slot.Country == humanCountry
                && human.Slot.ColorIdx == humanColor && human.Slot.SpectatorFlag == 0
                && Session.FUN_0069B700() == humanCountry && Session.FUN_0069B720() == humanColor,
                "explicit human country and color survive with or without a seed")
            || !Check(Session.Options.AISlots.Colors[1] != humanColor,
                "a random AI color does not overwrite an explicit human color")) return false;
    }

    std::printf("PREPARED");
    for (const int value : seeded.human) std::printf(" %d", value);
    for (const auto& slot : seeded.ai) {
        for (const int value : slot) std::printf(" %d", value);
    }
    std::printf("\n");
    return NetworkPreparation(reopen);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "fresh") != 0 && std::strcmp(argv[1], "reopen") != 0)) return 2;
    const bool ok = Run(std::strcmp(argv[1], "reopen") == 0);
    Clear_Vector(&Session.Players);
    Scen = nullptr;
    return ok ? 0 : 1;
}
