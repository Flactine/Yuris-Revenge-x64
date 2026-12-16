// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "frame_trace.h"
#include "_logic.h"
#include "globals.h"
#include "house.h"
#include "logic.h"
#include "object.h"
#include "scenario.h"
#include "session.h"
#include <cstdlib>

void Trace_Startup(char const * stage, HRESULT result);

namespace GameTrace {
namespace {

class TraceOutput {
public:
    TraceOutput()
    {
        wchar_t* path = nullptr;
        std::size_t size = 0;
        if (_wdupenv_s(&path, &size, L"YR_X64_FRAME_TRACE") == 0 && path && *path) {
            if (_wfopen_s(&file, path, L"wb") != 0) {
                OutputDebugStringA("x64 frame trace: cannot open YR_X64_FRAME_TRACE output.\n");
            }
        }
        ::free(path);
    }
    ~TraceOutput() { if (file) std::fclose(file); }
    void Fail()
    {
        std::fclose(file);
        file = nullptr;
        OutputDebugStringA("x64 frame trace: write failed; tracing disabled.\n");
    }
    std::FILE* file = nullptr;
};

} // namespace

void Capture_Frame()
{
    static TraceOutput output;
    if (!output.file || !Scen) return;
    FrameWriter writer(output.file);
    const int count = Logic.Count();
    const int houseCount = Houses.Count();
    const std::uint32_t outcome = (PlayerWins ? 1U : 0U) | (PlayerLoses ? 2U : 0U)
        | (PlayerRestarts ? 4U : 0U) | (PlayerAborts ? 8U : 0U);
    if (!writer.Begin({Frame, ScenarioCRC, Scen->RandomNumber.Diagnostic_State_Hash(),
            static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(houseCount),
            outcome, static_cast<std::uint32_t>(Seed)})) {
        output.Fail();
        return;
    }
    for (int i = 0; i < count; ++i) {
        const ObjectClass* object = Logic[i];
        ObjectState state{-1, -1, -1, 0, 0, 0, 0, 0};
        if (object) {
            const auto* owner = object->Owner_HouseClass();
            state = {object->Fetch_ID(), static_cast<int>(object->RTTI),
                owner ? owner->Fetch_ID() : -1, object->Position.X, object->Position.Y,
                object->Position.Z, object->Strength,
                (object->IsActive ? 1U : 0U) | (object->IsInLimbo ? 2U : 0U)
                    | (object->IsOnBridge ? 4U : 0U) | (object->IsFalling ? 8U : 0U)};
        }
        if (!writer.Object(state)) {
            output.Fail();
            return;
        }
    }
    for (int i = 0; i < houseCount; ++i) {
        const HouseClass* house = Houses[i];
        HouseState state{-1, 0, 0, -1, 0, 0};
        if (house) {
            state = {house->Fetch_ID(), house->Credits, house->HarvestedCredits,
                static_cast<int>(house->BuildStructure), house->CurBuildings,
                (house->IsHuman ? 1U : 0U) | (house->IsPlayerControl ? 2U : 0U)
                    | (house->IsDefeated ? 4U : 0U) | (house->IsBaseBuilding ? 8U : 0U)};
        }
        if (!writer.House(state)) {
            output.Fail();
            return;
        }
    }
    if (!writer.End()) {
        output.Fail();
    } else if (Frame == 0 && Session.Type == GAME_SKIRMISH && !Session.Play) {
        Trace_Startup("Skirmish frame 0: sample complete", S_OK);
    }
}

} // namespace GameTrace
