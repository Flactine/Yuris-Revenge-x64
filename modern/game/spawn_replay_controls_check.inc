// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay_controls.h"

static void SpawnReplayControlsChecks()
{
    using Controls = YR::Spawn::Replay::Controls;
    using Action = Controls::Action;
    auto& navigation = YR::Spawn::Replay::navigation;
    navigation.EscapeDown(false, 1);
    navigation.EscapeDown(true, 0x40000001);
    Check(!navigation.exitRequested, "unfocused and repeated Escape cannot end playback");
    navigation.EscapeDown(true, 1);
    navigation.EscapeDown(false, 1);
    Check(navigation.exitRequested, "a focused Escape press survives until the next replay tick");
    YR::Spawn::Replay::ClosePlayback();
    Check(!navigation.exitRequested, "closing a replay clears pending exit input");
    navigation.last = 40;
    Check(!navigation.RequestStep(0, false) && !navigation.RequestStep(40, true) &&
        !navigation.TakeTick(true) && navigation.TakeTick(false),
        "out-of-range steps do not affect the playback gate");
    Check(navigation.RequestStep(15, true) && !navigation.RequestStep(15, true) &&
        !navigation.Seeking() && navigation.TakeTick(true) && !navigation.TakeTick(true),
        "one paused step consumes exactly one tick even after repeated requests");
    Check(navigation.RequestStep(15, false) && navigation.target == 14 && navigation.restarting &&
        !navigation.RequestStep(15, true) && !navigation.Arrived(14),
        "back step requires a world restore before arrival");
    navigation.restarting = false;
    Check(navigation.TakeTick(true) && !navigation.RequestStep(10, false) &&
        navigation.Arrived(14) && !navigation.TakeTick(true),
        "rewinding advances to the requested tick and stays paused");
    navigation.RequestStep(14, true);
    navigation.Seek(14, 31);
    Check(!navigation.singleStep && navigation.Arrived(31) && !navigation.TakeTick(true),
        "a seek replaces an unconsumed step");
    navigation.RequestStep(31, true);
    YR::Spawn::Replay::ClosePlayback();
    Check(!navigation.singleStep && !navigation.TakeTick(true), "closing a replay clears a pending step");
    Controls controls;
    controls.Reset(1, 0);
    Check(controls.fps == 45 && !controls.paused && !controls.overridden,
        "replay controls initialize from recorded speed");
    Check(controls.Key(1, true, Action::Pause) && controls.paused &&
        !controls.Key(1, true, Action::Pause) && controls.paused,
        "pause toggles once per press, ignoring auto-repeat");
    controls.Key(1, false, Action::Pause);
    Check(controls.Key(1, true, Action::Pause) && !controls.paused,
        "released pause key can resume playback");
    Check(controls.Recorded(4) && controls.fps == 15 && !controls.Recorded(-1),
        "unmodified replay pacing follows recorded speed deltas");
    controls.Key(2, true, Action::Faster);
    Check(controls.fps == 20 && controls.overridden && !controls.Recorded(0) && controls.fps == 20,
        "manual speed survives subsequent recorded speed changes");
    controls.Reset(0, 73);
    controls.Key(2, true, Action::Faster);
    Check(controls.fps == 90, "arbitrary configured FPS steps to the next faster rung");
    controls.Key(4, true, Action::Slower);
    Check(controls.fps == 60, "speed down chooses the previous ladder rung");
    controls.Reset(0, 73);
    controls.Key(4, true, Action::Slower);
    Check(controls.fps == 60 && !controls.Recorded(6),
        "configured speed overrides recording before any manual control");
    controls.Reset(0, 2000);
    Check(!controls.Key(2, true, Action::Faster) && controls.fps == 2000,
        "fastest playback rung stays uncapped");
    controls.Reset(6, 0);
    Check(!controls.Key(4, true, Action::Slower) && controls.fps == 10,
        "slowest playback rung stays at ten FPS");
    controls.Reset(0, 1);
    Check(!controls.Key(4, true, Action::Slower) && controls.fps == 1,
        "speed down never speeds up a configured sub-ladder rate");
    controls.Key(1, true, Action::Pause);
    controls.Reset(0, 0);
    Check(!controls.paused && !controls.overridden && !controls.pressed && controls.fps == 60,
        "new replay clears pause, held keys and speed overrides");
}
