// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay_bar.h"

static void SpawnReplayBarChecks()
{
    using namespace YR::Spawn::Replay;
    const auto savedBar = bar;
    const auto savedLayout = barLayout;
    bar = {true, false, 50, 100, 60, -1};
    barLayout = MakeBarLayout(10, 20, 640, 400, 16);
    const auto g = barLayout;
    Check(g.panel.x >= 10 && g.panel.y >= 20 &&
        g.panel.x + g.panel.width <= 650 && g.panel.y + g.panel.height <= 420,
        "replay bar stays inside its tactical viewport");
    Check(HitBar(g.pause.x, g.pause.y).action == BarAction::Pause &&
        HitBar(g.slower.x, g.slower.y).action == BarAction::Slower &&
        HitBar(g.faster.x, g.faster.y).action == BarAction::Faster,
        "replay buttons use the rendered screen-space bounds");
    Check(HitBar(g.start.x, g.start.y).action == BarAction::Seek &&
        HitBar(g.start.x, g.start.y).frame == 0 &&
        HitBar(g.end.x, g.end.y).action == BarAction::Seek &&
        HitBar(g.end.x, g.end.y).frame == 100 &&
        HitBar(g.back.x, g.back.y).action == BarAction::StepBack &&
        HitBar(g.forward.x, g.forward.y).action == BarAction::StepForward,
        "replay start, end and single-step buttons dispatch distinct actions");
    bar.target = 80;
    Check(HitBar(g.back.x, g.back.y).action == BarAction::None &&
        HitBar(g.forward.x, g.forward.y).action == BarAction::None &&
        HitBar(g.end.x, g.end.y).frame == 100,
        "steps are disabled during catch-up while endpoint jumps can retarget it");
    bar.target = -1;
    bar.frame = 0;
    Check(HitBar(g.back.x, g.back.y).action == BarAction::None &&
        HitBar(g.forward.x, g.forward.y).action == BarAction::StepForward,
        "cannot single-step before the beginning");
    bar.frame = bar.last;
    Check(HitBar(g.back.x, g.back.y).action == BarAction::StepBack &&
        HitBar(g.forward.x, g.forward.y).action == BarAction::None,
        "cannot step out of the last visible tick");
    bar.frame = 50;
    Check(HitBar(g.timeline.x, g.timeline.y).frame == 0 &&
        HitBar(g.timeline.x + g.timeline.width - 1, g.timeline.y).frame == 100,
        "replay timeline reaches both endpoint frames");
    Check(HitBar(g.timeline.x - 1, g.timeline.y).action == BarAction::None &&
        HitBar(g.timeline.x + g.timeline.width, g.timeline.y).action == BarAction::None &&
        HitBar(g.timeline.x, g.timeline.y + g.timeline.height).action == BarAction::None &&
        HitBar(g.panel.x + g.panel.width, g.panel.y).action == BarAction::None,
        "replay hit regions exclude gaps and right and bottom edges");
    bar.last = INT32_MAX;
    Check(HitBar(g.timeline.x + g.timeline.width - 1, g.timeline.y).frame == INT32_MAX &&
        BarFrameOffset(INT32_MAX, INT32_MAX, g.timeline.width) == g.timeline.width - 1,
        "long replay timeline arithmetic does not overflow");
    bar.last = 0;
    Check(HitBar(g.timeline.x, g.timeline.y).action == BarAction::None &&
        BarFrameOffset(0, 0, g.timeline.width) == 0,
        "empty recording timeline cannot seek or divide by zero");
    bar.visible = false;
    Check(HitBar(g.pause.x, g.pause.y).action == BarAction::None && !barLayout.panel.width,
        "hidden replay bar clears stale clickable geometry");
    bar.visible = true;
    Check(HitBar(g.pause.x, g.pause.y).action == BarAction::None,
        "reopened replay bar requires a new drawn layout");
    Check(!MakeBarLayout(0, 0, 299, 480, 16).panel.width &&
        !MakeBarLayout(0, 0, 640, 60, 16).panel.width &&
        !MakeBarLayout(INT32_MAX, 0, 640, 480, 16).panel.width &&
        !MakeBarLayout(0, 0, 640, 480, INT32_MAX).panel.width,
        "tiny or invalid viewports hide the complete replay bar");
    const auto compactLayout = MakeBarLayout(0, 0, 300, 100, 16);
    Check(compactLayout.panel.width > 0 && compactLayout.status.width > 0 &&
        compactLayout.start.x + compactLayout.start.width < compactLayout.back.x &&
        compactLayout.back.x + compactLayout.back.width < compactLayout.slower.x &&
        compactLayout.slower.x + compactLayout.slower.width < compactLayout.pause.x &&
        compactLayout.pause.x + compactLayout.pause.width < compactLayout.faster.x &&
        compactLayout.faster.x + compactLayout.faster.width < compactLayout.forward.x &&
        compactLayout.forward.x + compactLayout.forward.width < compactLayout.end.x &&
        compactLayout.end.x + compactLayout.end.width < compactLayout.status.x &&
        compactLayout.status.x + compactLayout.status.width < compactLayout.panel.x + compactLayout.panel.width &&
        compactLayout.timeline.y >= compactLayout.pause.y + compactLayout.pause.height,
        "minimum replay layout retains nonoverlapping controls and timeline");
    ClearBarLayout();
    Check(HitBar(g.pause.x, g.pause.y).action == BarAction::None,
        "cleared replay layout consumes no clicks");
    bar = savedBar;
    barLayout = savedLayout;
}
