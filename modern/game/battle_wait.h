// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "render_clock.h"
#include "frame_cost.h"
#include <windows.h>

namespace YR::Timing {

// Only the main loop uses this one-shot timer. No extra timer thread,
// process-wide resolution change, polling or wait under a surface borrow.
class BattleWait {
    HANDLE timer{};
    long long hz{};
    PacingMode mode = PacingMode::Original;
    BattleSchedule schedule;
    RenderClock display;

    void Disable() noexcept
    {
        Reset();
        if (timer) CloseHandle(timer);
        timer = nullptr;
        mode = PacingMode::Fallback;
    }

public:
    BattleWait() noexcept
    {
        LARGE_INTEGER frequency{};
        if (!QueryPerformanceFrequency(&frequency)) return;
        hz = frequency.QuadPart;
        wchar_t option[2]{};
        if (GetEnvironmentVariableW(L"YR_X64_FRAME_PACING", option, 2) != 1 || option[0] != L'1') return;
        timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
            TIMER_MODIFY_STATE | SYNCHRONIZE);
        mode = timer ? PacingMode::Deadline : PacingMode::Fallback;
    }
    BattleWait(const BattleWait&) = delete;
    BattleWait& operator=(const BattleWait&) = delete;
    ~BattleWait() { Disable(); }

    LocalFrame Begin(std::uint64_t generation, unsigned frame, unsigned delay) noexcept
    {
        if (!timer && !FrameCost::active) return {};
        return schedule.Begin(FrameCost::Now(), hz, generation, frame, delay, mode);
    }

    void Reset() noexcept { schedule.Reset(); display.Reset(); }

    RenderInterval Samples(LocalFrame tick, unsigned rate) noexcept
    { return display.Begin(tick, hz, rate); }

    // Return false to use the existing FrameTimer (still armed at frame
    // start). After a failed wait, never add another full period.
    bool Wait(PacingSample& sample) noexcept
    { return Wait(sample, {}, [](RenderPoint) noexcept { return false; }); }

    template<class Draw>
    bool Wait(PacingSample& sample, RenderInterval interval, Draw&& draw) noexcept
    {
        auto& tick = sample.tick;
        sample.before = FrameCost::Now();
        if (tick.mode != PacingMode::Deadline) return false;
        auto now = sample.before;
        for (;;) {
            if (now >= tick.due) {
                schedule.Reset();
                sample.wake = now;
                return true;
            }
            const auto point = interval.Next(now);
            const auto remaining = (point.date ? point.date : tick.due) - now;
            if (!timer || remaining <= 0 || remaining > hz / 10) break;
            LARGE_INTEGER due{};
            due.QuadPart = -((remaining * 10'000'000 + hz - 1) / hz);
            // No message pump and no surface loan across a timer wait.
            const DWORD timeout = static_cast<DWORD>((remaining * 1000 + hz - 1) / hz) + 2;
            if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) break;
            ++sample.waits;
            const auto status = WaitForSingleObject(timer, timeout);
            if (status == WAIT_TIMEOUT) {
                CancelWaitableTimer(timer);
                Reset();
                tick.mode = PacingMode::Fallback;
                return false;
            }
            if (status != WAIT_OBJECT_0) break;
            now = FrameCost::Now();
            if (!point.date) {
                sample.wake = now;
                schedule.Complete(tick, sample.before, sample.wake);
                return true;
            }
            if (interval.Timely(point, now)) {
                // A busy device, a changed view or any failure drops the
                // remaining optional samples. Always keep the original due.
                if (!draw(point)) interval = {};
                now = FrameCost::Now();
            }
        }
        Disable();
        tick.mode = PacingMode::Fallback;
        return false;
    }
};

} // namespace YR::Timing
