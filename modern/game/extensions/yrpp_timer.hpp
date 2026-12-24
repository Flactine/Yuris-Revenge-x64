// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <limits>

namespace YRpp {
// Unsigned simulation stamps are distinct from TimerStruct's stopped sentinel.
// The caller must sample within one wrap of start.
constexpr uint32_t ElapsedFrames(uint32_t frame, uint32_t start) noexcept {
    return frame - start;
}
constexpr int64_t FrameDeadline(int32_t frame, int32_t delay) noexcept {
    return int64_t(frame) + delay;
}
enum class ReviewState { Waiting, Due, Finished };
constexpr ReviewState ReviewAt(uint32_t elapsed, uint32_t next, uint32_t timeout) noexcept {
    return elapsed >= timeout ? ReviewState::Finished :
        elapsed < next ? ReviewState::Waiting : ReviewState::Due;
}

// Behavioral adaptation of Phobos-Mix YRpp/Timer.h (TimerStruct).
// Explicit simulation frames replace the engine-global clock; this is not an
// engine object layout or serialization contract. Operations are O(1), allocation free.
struct TimerStruct {
    std::int32_t StartTime = -1;
    std::int32_t TimeLeft = 0;

    constexpr TimerStruct() noexcept = default;
    constexpr TimerStruct(std::int32_t duration, std::int32_t frame) noexcept { Start(duration, frame); }
    constexpr void Start(std::int32_t duration, std::int32_t frame) noexcept {
        StartTime = frame;
        TimeLeft = duration;
    }
    constexpr void Stop() noexcept {
        StartTime = -1;
        TimeLeft = 0;
    }
    constexpr bool IsTicking() const noexcept { return StartTime != -1; }
    constexpr std::int32_t GetTimeLeft(std::int32_t frame) const noexcept {
        if (!IsTicking())
            return TimeLeft;
        const auto left =
            static_cast<std::int64_t>(TimeLeft) - (static_cast<std::int64_t>(frame) - StartTime);
        return left <= 0 ? 0 : left > INT32_MAX ? INT32_MAX : static_cast<std::int32_t>(left);
    }
    constexpr void Pause(std::int32_t frame) noexcept {
        if (IsTicking()) {
            TimeLeft = GetTimeLeft(frame);
            StartTime = -1;
        }
    }
    constexpr void Resume(std::int32_t frame) noexcept {
        if (!IsTicking())
            StartTime = frame;
    }
    constexpr bool HasTimeLeft(std::int32_t frame) const noexcept { return GetTimeLeft(frame) > 0; }
    constexpr bool Completed(std::int32_t frame) const noexcept { return IsTicking() && !HasTimeLeft(frame); }
    constexpr bool InProgress(std::int32_t frame) const noexcept { return IsTicking() && HasTimeLeft(frame); }
    constexpr bool Expired(std::int32_t frame) const noexcept { return !InProgress(frame); }
    constexpr bool HasStarted(std::int32_t frame) const noexcept { return IsTicking() || HasTimeLeft(frame); }
};
// Frame -1 remains the source's stopped sentinel. Pass nonnegative simulation
// frames in normal use. Backward frames increase the remaining duration as in
// YRpp; overflow is saturated instead of invoking signed-overflow UB. No implicit
// wraparound clock, global clock, uninitialized constructor, or layout promise.
using CDTimerClass = TimerStruct;
} // namespace YRpp
