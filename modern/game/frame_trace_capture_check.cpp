// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "frame_trace.h"
#include "_logic.h"
#include "_rules.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "logic.h"
#include "mainloop.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "unit.h"

#include <cstdio>
#include <new>
#include <string_view>

namespace {

struct Match {
    HouseClass human;
    HouseClass ai;
    UnitClass aiUnit;
    UnitClass humanUnit;

    Match(HouseTypeClass& type, int cash)
        : human(&type), ai(&type), aiUnit(nullptr, nullptr), humanUnit(nullptr, nullptr)
    {
        human.ID = 100;
        human.Credits = 10000;
        human.BuildStructure = STRUCT_NONE;
        human.CurBuildings = 1;
        human.IsHuman = human.IsPlayerControl = true;

        ai.ID = 200;
        ai.Credits = cash;
        ai.HarvestedCredits = 250;
        ai.BuildStructure = static_cast<StructType>(5);
        ai.CurBuildings = 2;
        ai.IsBaseBuilding = true;

        SetUnit(aiUnit, ai, 902, Coord(512, 768, 24), 70, true);
        SetUnit(humanUnit, human, 901, Coord(256, 512, 0), 90, false);
    }

    ~Match()
    {
        Logic.Remove(&humanUnit);
        Logic.Remove(&aiUnit);
    }

    static void SetUnit(UnitClass& unit, HouseClass& owner, int id, const Coord& coord, int health, bool bridge)
    {
        unit.ID = id;
        unit.House = &owner;
        unit.Position = coord;
        unit.Strength = health;
        unit.IsActive = true;
        unit.IsInLimbo = false;
        unit.IsOnBridge = bridge;
        unit.IsFalling = false;
    }
};

} // namespace

int main(int argc, char** argv)
{
    static_assert(sizeof(void*) == 8 && RTTI_UNIT == 1);
    if (argc != 2) return 2;
    const std::string_view variant = argv[1];
    if (variant == "inactive") {
        Session.Type = GAME_SKIRMISH;
        Session.Play = false;
        Frame = 0;
        GameActive = false;
        return Main_Loop() && Frame == 0 ? 0 : 1;
    }
    if (variant != "first" && variant != "relocated" && variant != "credits" && variant != "replay-win" && variant != "batches") return 2;

    // Force different addresses even if Windows reuses the image's ASLR base.
    const std::uintptr_t base = variant == "relocated" ? UINT64_C(0x200000000) : UINT64_C(0x100000000);
    void* storage = VirtualAlloc(reinterpret_cast<void*>(base), sizeof(Match),
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!storage) {
        std::fputs("Could not reserve the requested fixture address.\n", stderr);
        return 1;
    }

    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    HouseTypeClass country("TRACECHECK");
    GameActive = false;
    auto* match = ::new (storage) Match(country, variant == "credits" ? 9251 : 9250);
    const bool linked = Logic.Submit(&match->aiUnit, false) && Logic.Submit(&match->humanUnit, false)
        && Logic.Count() == 2 && Houses.Count() == 2
        && Houses[0] == &match->human && Houses[1] == &match->ai;
    bool unchanged = false;
    if (linked) {
        Session.Type = GAME_SKIRMISH;
        Session.Play = false;
        Frame = 0;
        ScenarioCRC = 0x89abcdef;
        Seed = 12345;
        PlayerWins = PlayerLoses = PlayerRestarts = PlayerAborts = false;
        // Constructors consume RNG. Set the initial state after setup.
        scenario.RandomNumber = Seed;
        Random2Class control(Seed);
        const auto rng = scenario.RandomNumber.Diagnostic_State_Hash();
        if (variant == "replay-win") {
            PlayerWins = true;
            const auto beforeCleanup = GameTrace::Outcome();
            PlayerWins = false;
            GameTrace::Capture_Frame(beforeCleanup);
            if (PlayerWins) return 1;
        } else GameTrace::Capture_Frame();
        if (variant == "batches") {
            for (Frame = 1; Frame <= 3075; ++Frame) {
                GameTrace::Capture_Frame();
                if (Frame == 2049) {
                    GameTrace::Flush();
                    GameTrace::Flush();
                }
            }
            Frame = 0;
        }
        unchanged = Frame == 0 && scenario.RandomNumber.Diagnostic_State_Hash() == rng
            && scenario.RandomNumber() == control();
        std::printf("RNG=%016llx ADDRESS=%016llx\n", rng, static_cast<unsigned long long>(base));
    }

    match->~Match();
    VirtualFree(storage, 0, MEM_RELEASE);
    if (!linked) std::fputs("Could not populate the production logic and house lists.\n", stderr);
    if (linked && !unchanged) std::fputs("Capturing the first frame changed the simulation state.\n", stderr);
    return linked && unchanged ? 0 : 1;
}
