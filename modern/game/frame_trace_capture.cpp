// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "frame_trace.h"
#include "frame_cost.h"
#include <memory>
#include <new>
#include "_logic.h"
#include "globals.h"
#include "house.h"
#include "logic.h"
#include "object.h"
namespace GameExtensions::Obs { void TraceLeases(std::FILE*,const ObjectClass&); }
#include "scenario.h"
#include "session.h"
#include <cstdlib>

void Trace_Startup(char const * stage, HRESULT result);

namespace GameTrace {
namespace {

// Only immutable F2/E records cross threads. One batch can be in flight
// while the simulation fills the other. Never reuse a batch before its
// callback returns, even on a write failure or scenario teardown.
class SummaryBatches {
    static constexpr unsigned Capacity = 1024;
    FrameSummary records[2][Capacity];
    unsigned buffer = 0, used = 0;
    std::FILE* file;
    PTP_WORK work;
    const FrameSummary* pending = nullptr;
    bool ok = true;

    bool Write(const FrameSummary* first, unsigned count) const
    {
        for (unsigned i = 0; i < count; ++i) {
            if (!first[i].Write(file)) return false;
        }
        return std::fflush(file) == 0;
    }
    static void CALLBACK Save(PTP_CALLBACK_INSTANCE, void* data, PTP_WORK)
    {
        auto& self = *static_cast<SummaryBatches*>(data);
        self.ok = self.Write(self.pending, Capacity);
    }
    void Join()
    {
        if (!pending) return;
        WaitForThreadpoolWorkCallbacks(work, FALSE);
        pending = nullptr;
    }
public:
    explicit SummaryBatches(std::FILE* dest) : file(dest), work(CreateThreadpoolWork(Save, this, nullptr)) {}
    ~SummaryBatches()
    {
        Join();
        if (work) CloseThreadpoolWork(work);
    }
    FrameSummary& Next() { return records[buffer][used]; }
    bool Commit()
    {
        if (++used != Capacity) return true;
        if (!work) return Flush();
        Join();
        if (!ok) return false;
        pending = records[buffer];
        buffer ^= 1;
        used = 0;
        SubmitThreadpoolWork(work);
        return true;
    }
    bool Flush()
    {
        Join();
        if (used && ok) ok = Write(records[buffer], used);
        used = 0;
        return ok;
    }
};

class TraceOutput;
TraceOutput* current = nullptr;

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
        wchar_t mode[2]{};
        if (file && GetEnvironmentVariableW(L"YR_X64_FRAME_TRACE_SUMMARY", mode, 2) == 1 && mode[0] == L'1') {
            summary.reset(new (std::nothrow) SummaryBatches(file));
            if (!summary) Fail();
        }
        if (file && !summary && GetEnvironmentVariableW(L"YR_X64_FRAME_STATE",mode,2)==1 && mode[0]==L'1')
            _wfopen_s(&details,L"frame-state.log",L"wbx");
        if (details) _wfopen_s(&effectEvents,L"frame-effects.log",L"wbx");
        current = this;
    }
    ~TraceOutput()
    {
        if (effectEvents) { std::fclose(effectEvents); effectEvents=nullptr; }
        if (details) std::fclose(details);
        current = nullptr;
        Flush();
        if (file) std::fclose(file);
    }
    void Flush()
    {
        if (summary && !summary->Flush()) Fail();
    }
    void Fail()
    {
        summary.reset();
        std::fclose(file);
        file = nullptr;
        OutputDebugStringA("x64 frame trace: write failed; tracing disabled.\n");
    }
    std::unique_ptr<SummaryBatches> summary;
    std::FILE* file = nullptr;
    std::FILE* details = nullptr;
};

TraceOutput& Output()
{
    static TraceOutput output;
    return output;
}

} // namespace

void Begin()
{
    (void)Output();
}

void Flush()
{
    if (current) current->Flush();
}

std::uint32_t Outcome()
{
    return (PlayerWins ? 1U : 0U) | (PlayerLoses ? 2U : 0U)
        | (PlayerRestarts ? 4U : 0U) | (PlayerAborts ? 8U : 0U);
}

void Capture_Frame(std::uint32_t beforeReplayCleanup)
{
    auto& output = Output();
    if (!output.file || !Scen) return;
    FrameCost::Timer capture(FrameCost::TraceCapture);
    auto* batch = output.summary.get();
    auto writer = batch ? FrameWriter(batch->Next()) : FrameWriter(output.file);
    if (output.details) std::fprintf(output.details,"F %d\n",Frame);
    const int count = Logic.Count();
    const int houseCount = Houses.Count();
    const auto outcome = beforeReplayCleanup==UINT32_MAX ? Outcome() : beforeReplayCleanup;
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
            // Optional full trace only. Reuse the current object visit and
            // serialize existing rows without triggering effect refreshes.
            if (output.details && object->Is_Techno()) GameExtensions::Obs::TraceLeases(output.details,*object);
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
    if (output.details) std::fflush(output.details);
    if (effectEvents) std::fflush(effectEvents);
    const bool opening = Frame == 0 && Session.Type == GAME_SKIRMISH && !Session.Play;
    capture.Next(FrameCost::TracePublish);
    if (!writer.End() || (batch && (!batch->Commit() || (opening && !batch->Flush())))) {
        output.Fail();
    } else if (opening) {
        Trace_Startup("Skirmish frame 0: sample complete", S_OK);
    }
}

} // namespace GameTrace
