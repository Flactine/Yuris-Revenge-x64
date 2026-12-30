// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckAnimationTurns()
{
    namespace A = YR::ECS::AnimationTurn;
    const auto saved = Scen->RandomNumber;
    // Compare against the old expression, including its distinct bounds for
    // reversing the last pass, repeating the middle, and drawing shadows.
    struct Limits {
        int Start, End, LoopEnd;
        bool PingPong, Reverse, Shadow;
    };
    bool match = true;
    for (int mask = 0; mask < 16; ++mask) {
        for (int start : {0, 2}) {
            const Limits limits{start, 9, 6, bool(mask & 1), bool(mask & 2), bool(mask & 4)};
            const bool reverse = bool(mask & 8);
            for (int count : {0, 1, 2, 3, 254, 255}) {
                for (int stage = -1; stage <= 10; ++stage) {
                    auto expected = A::Boundary::Continue;
                    auto next = static_cast<unsigned char>(count);
                    if (limits.PingPong && ((next <= 1 && (stage >= limits.End || stage == 0)) ||
                        (next > 1 && (stage >= limits.LoopEnd - start || stage == start)))) {
                        expected = A::Boundary::Bounce;
                    } else if ((next <= 1 && stage >= limits.End) || (next > 1 && stage >= limits.LoopEnd - start) ||
                        (limits.Shadow && !limits.Reverse && !reverse && stage >= limits.LoopEnd - start) ||
                        ((limits.Reverse || reverse) && stage <= 0)) {
                        if (next && next != UCHAR_MAX) --next;
                        expected = next ? A::Boundary::Restart : A::Boundary::Expire;
                    }
                    auto actual = static_cast<unsigned char>(count);
                    match &= A::Finish(limits, reverse, stage, actual) == expected && next == actual;
                }
            }
        }
    }
    Check(match, "E11 animation exact native decision and debit across 2304 boundaries");
    bool skip = false;
    int delay = INT_MIN;
    Check(A::Begin(skip, delay, true) == A::Work::Wait && delay == INT_MIN &&
        A::Begin(skip, delay = 0, false) == A::Work::Wait,
        "E11 inactive animation and negative delay never overflow into a start");

    struct MissingArt final : AnimTypeClass {
        mutable int reads = 0;
        MissingArt() : AnimTypeClass("E11_NO_ART") {}
        void const* Get_Image_Data() const override { ++reads; return nullptr; }
    } next;
    next.End = next.LoopEnd = -1;
    next.MiddleFrameIndex = -1;
    next.LoopCount = 3;
    next.Rate = 4;
    next.Normalized = false;
    AnimTypeClass type("E11_CLOCK");
    type.MiddleFrameIndex = -1;
    type.End = 9;
    type.LoopEnd = 6;
    type.LoopStart = 3;
    type.Start = 2;
    type.Next = &next;

    AnimClass anim;
    anim.Type = &type;
    anim.IsInert = true;
    anim.IsInLimbo = true;
    anim.IsActive = true;
    anim.SkipProcessOnce = true;
    anim.RemainingIterations = 2;
    anim.LoopDelay = 2;
    auto& clock = anim.Animation;
    clock.Set_Rate(3);
    clock.Set_Stage(2);
    clock.Timer = 0;
    anim.AI();
    Check(!anim.SkipProcessOnce && anim.LoopDelay == 2 && clock.Fetch_Stage() == 2,
        "E11 first skipped native turn does not consume delay");
    anim.AI();
    anim.AI();
    Check(anim.LoopDelay == 0 && clock.Fetch_Stage() == 2 && !clock.Has_Changed(),
        "E11 start after two turns does not also advance");
    anim.AI();
    Check(clock.Fetch_Stage() == 3 && clock.Has_Changed() && anim.RemainingIterations == 2,
        "E11 native animation advances once on the next due turn");
    anim.Paused = true;
    clock.Timer = 0;
    anim.AI();
    anim.Paused = false;
    anim.PowerOff = true;
    anim.AI();
    Check(clock.Fetch_Stage() == 3 && clock.Has_Changed() && clock.About_To_Change(),
        "E11 paused and power-off clocks retain pending state");
    anim.PowerOff = false;
    anim.AI();
    Check(clock.Fetch_Stage() == 1 && anim.RemainingIterations == 1 && clock.Has_Changed(),
        "E11 resumed repeat starts at the relative loop beginning");
    anim.AI();
    Check(!clock.Has_Changed() && clock.Fetch_Stage() == 1,
        "E11 running intermediate turn clears changed flag");
    type.PingPong = true;
    clock.Set_Stage(8);
    clock.Timer = 0;
    anim.AI();
    Check(anim.RemainingIterations == 1 && clock.Fetch_Step() == -1 && clock.Fetch_Stage() == 9,
        "E11 bounce takes precedence over final expiry");
    type.PingPong = false;
    anim.Reverse = true;
    anim.RemainingIterations = UCHAR_MAX;
    clock.Set_Stage(1);
    clock.Timer = 0;
    anim.AI();
    Check(anim.RemainingIterations == UCHAR_MAX && clock.Fetch_Stage() == 6,
        "E11 unlimited reverse restarts at the absolute loop end");
    anim.Reverse = false;
    anim.RemainingIterations = 1;
    clock.Set_Step(1);
    clock.Set_Stage(8);
    clock.Timer = 0;
    anim.AI();
    Check(anim.Type == &next && anim.RemainingIterations == 3 && clock.Fetch_Stage() == next.Start &&
        clock.Fetch_Rate() == 4 && next.End == 1 && next.LoopEnd == 1 && next.reads == 1,
        "E11 native next type resolves missing shape without losing rate or loop count");
    anim.AI();
    Check(next.reads == 1 && saved.Diagnostic_State_Hash() == Scen->RandomNumber.Diagnostic_State_Hash(),
        "E11 resolved animation avoids repeat art lookup and consumes no extra RNG");
    Scen->RandomNumber = saved;
}
