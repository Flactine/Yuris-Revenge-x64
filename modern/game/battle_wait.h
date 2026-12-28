// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_pacing.h"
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

    void Disable() noexcept
    {
        schedule.Reset();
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

    void Reset() noexcept { schedule.Reset(); }

    // Return false to use the existing FrameTimer (still armed at frame
    // start). After a failed wait, never add another full period.
    bool Wait(PacingSample& sample) noexcept
    {
        auto& tick = sample.tick;
        sample.before = FrameCost::Now();
        if (tick.mode != PacingMode::Deadline) return false;
        const auto remaining = tick.due - sample.before;
        if (remaining <= 0) {
            schedule.Reset();
            sample.wake = sample.before;
            return true;
        }
        if (timer && remaining <= hz / 10) {
            LARGE_INTEGER due{};
            due.QuadPart = -((remaining * 10'000'000 + hz - 1) / hz);
            // A finite timeout is essential on the window thread. Unlike
            // a message pump, this cannot re-enter gameplay inside Sync_Delay.
            const DWORD timeout = static_cast<DWORD>((remaining * 1000 + hz - 1) / hz) + 2;
            if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
                ++sample.waits;
                const auto status = WaitForSingleObject(timer, timeout);
                if (status == WAIT_OBJECT_0) {
                    sample.wake = FrameCost::Now();
                    schedule.Complete(tick, sample.before, sample.wake);
                    return true;
                }
                // A late signal is local to this frame. Re-arm the same
                // handle next time instead of abandoning it for the session.
                if (status == WAIT_TIMEOUT) {
                    CancelWaitableTimer(timer);
                    schedule.Reset();
                    tick.mode = PacingMode::Fallback;
                    return false;
                }
            }
        }
        Disable();
        tick.mode = PacingMode::Fallback;
        return false;
    }
};

} // namespace YR::Timing
