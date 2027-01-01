// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay_bar.h"

static void SpawnReplayBarChecks()
{
    using namespace YR::Spawn::Replay;
    namespace D = YR::Display;
    auto& capture = D::battleCapture;
    const auto savedCapture = capture;
    const auto savedBar = bar;
    const auto savedInputs = barInputs;
    const auto savedGeneration = barGeneration;
    capture.Reset();
    ClearBarLayout();
    const auto hit = [&](int x, int y) { return HitBar(x, y, bar); };
    bar = {true, false, 50, 100, 60, -1};
    const auto g = MakeBarLayout(10, 20, 640, 400, 16);
    PublishBarLayout(g, bar);
    Check(g.panel.x >= 10 && g.panel.y >= 20 &&
        g.panel.x + g.panel.width <= 650 && g.panel.y + g.panel.height <= 420,
        "replay bar stays inside its tactical viewport");
    Check(hit(g.pause.x, g.pause.y).action == BarAction::Pause &&
        hit(g.slower.x, g.slower.y).action == BarAction::Slower &&
        hit(g.faster.x, g.faster.y).action == BarAction::Faster,
        "replay buttons use the rendered screen-space bounds");
    Check(hit(g.start.x, g.start.y).action == BarAction::Seek &&
        hit(g.start.x, g.start.y).frame == 0 &&
        hit(g.end.x, g.end.y).action == BarAction::Seek &&
        hit(g.end.x, g.end.y).frame == 100 &&
        hit(g.back.x, g.back.y).action == BarAction::StepBack &&
        hit(g.forward.x, g.forward.y).action == BarAction::StepForward,
        "replay start, end and single-step buttons dispatch distinct actions");
    bar.target = 80;
    PublishBarLayout(g, bar);
    Check(hit(g.back.x, g.back.y).action == BarAction::None &&
        hit(g.forward.x, g.forward.y).action == BarAction::None &&
        hit(g.end.x, g.end.y).frame == 100,
        "steps are disabled during catch-up while endpoint jumps can retarget it");
    bar.target = -1;
    bar.frame = 0;
    PublishBarLayout(g, bar);
    Check(hit(g.back.x, g.back.y).action == BarAction::None &&
        hit(g.forward.x, g.forward.y).action == BarAction::StepForward,
        "cannot single-step before the beginning");
    bar.frame = bar.last;
    PublishBarLayout(g, bar);
    Check(hit(g.back.x, g.back.y).action == BarAction::StepBack &&
        hit(g.forward.x, g.forward.y).action == BarAction::None,
        "cannot step out of the last visible tick");
    bar.frame = 50;
    PublishBarLayout(g, bar);
    Check(hit(g.timeline.x, g.timeline.y).frame == 0 &&
        hit(g.timeline.x + g.timeline.width - 1, g.timeline.y).frame == 100,
        "replay timeline reaches both endpoint frames");
    Check(hit(g.timeline.x - 1, g.timeline.y).action == BarAction::None &&
        hit(g.timeline.x + g.timeline.width, g.timeline.y).action == BarAction::None &&
        hit(g.timeline.x, g.timeline.y + g.timeline.height).action == BarAction::None &&
        hit(g.panel.x + g.panel.width, g.panel.y).action == BarAction::None,
        "replay hit regions exclude gaps and right and bottom edges");
    bar.last = INT32_MAX;
    PublishBarLayout(g, bar);
    Check(hit(g.timeline.x + g.timeline.width - 1, g.timeline.y).frame == INT32_MAX &&
        BarFrameOffset(INT32_MAX, INT32_MAX, g.timeline.width) == g.timeline.width - 1,
        "long replay timeline arithmetic does not overflow");
    bar.last = 0;
    PublishBarLayout(g, bar);
    Check(hit(g.timeline.x, g.timeline.y).action == BarAction::None &&
        BarFrameOffset(0, 0, g.timeline.width) == 0,
        "empty recording timeline cannot seek or divide by zero");
    bar.visible = false;
    ClearBarLayout();
    Check(hit(g.pause.x, g.pause.y).action == BarAction::None && !CoversBar(g.pause.x, g.pause.y),
        "hidden replay bar clears stale clickable geometry");
    bar.visible = true;
    Check(hit(g.pause.x, g.pause.y).action == BarAction::None,
        "reopened replay bar requires a new drawn layout");
    Check(!MakeBarLayout(0, 0, 299, 480, 16).panel.width &&
        !MakeBarLayout(0, 0, 640, 60, 16).panel.width &&
        !MakeBarLayout(INT32_MAX, 0, 640, 480, 16).panel.width &&
        !MakeBarLayout(0, 0, 640, 480, INT32_MAX).panel.width,
        "tiny or invalid viewports hide the complete replay bar");
    const auto compactLayout = MakeBarLayout(0, 0, 300, 100, 16);
    const auto localMatches = [](const BarLayout& screen) {
        const auto local = screen.Local();
        const auto matches = [&](BarRect r, BarRect s) {
            return r.x >= 0 && r.y >= 0 && r.x + r.width <= screen.panel.width &&
                r.y + r.height <= screen.panel.height && r.x + screen.panel.x == s.x &&
                r.y + screen.panel.y == s.y && r.width == s.width && r.height == s.height;
        };
        return matches(local.panel, screen.panel) && matches(local.start, screen.start) &&
            matches(local.back, screen.back) && matches(local.slower, screen.slower) &&
            matches(local.pause, screen.pause) && matches(local.faster, screen.faster) &&
            matches(local.forward, screen.forward) && matches(local.end, screen.end) &&
            matches(local.timeline, screen.timeline) && matches(local.status, screen.status);
    };
    Check(localMatches(g) && localMatches(compactLayout) &&
        localMatches(MakeBarLayout(300, 30, 1920, 1080, 100)),
        "replay-only pixels align with all screen-space buttons and timeline across sizes");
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
    Check(hit(g.pause.x, g.pause.y).action == BarAction::None,
        "cleared replay layout consumes no clicks");

    const auto* page = reinterpret_cast<const Surface*>(std::uintptr_t(1));
    const auto* primary = reinterpret_cast<const Surface*>(std::uintptr_t(2));
    const auto render = [&](const BarLayout& layout, bool show) {
        const auto start = capture.Begin();
        PublishBarLayout(layout, bar);
        Check(capture.Complete(start, page), "replay bar belongs to its source page");
        capture.Copied(page, primary);
        if (show) capture.Presented(capture.Output(), true);
    };
    const auto pause = [&](const BarLayout& layout) {
        return hit(layout.pause.x, layout.pause.y).action == BarAction::Pause;
    };
    bar = {true, false, 50, 100, 60, -1};
    render(g, false);
    Check(!pause(g) && !CoversBar(g.pause.x, g.pause.y),
        "copying replay pixels alone cannot activate a button");
    capture.Presented(capture.Output(), true);
    Check(pause(g) && CoversBar(g.panel.x, g.panel.y),
        "visible replay panel owns controls and gaps");
    D::NativeHudPress::Fetched(capture.PresentedPixels());
    {
        D::NativeHudPress down(true);
        ++bar.frame;
        render(g, true);
        Check(pause(g), "ordinary progress preserves a queued replay press");
        render(compactLayout, false);
        Check(pause(g) && !pause(compactLayout),
            "rejected presentation preserves the displayed replay layout");
        render(g, true);
        Check(pause(g), "an unshown alternate layout does not retire a replay press");
        render(compactLayout, true);
        Check(!pause(g) && !pause(compactLayout),
            "a queued press does not migrate to a newly presented replay layout");
        render(g, true);
        Check(!pause(g), "a replay control that visibly moved away and back needs a new press");
    }
    D::NativeHudPress::Fetched({});
    Check(pause(g), "a fresh press can use the replacement replay layout");
    bar.paused = true;
    Check(!pause(g), "a second stale pause press cannot resume playback");
    render(g, true);
    Check(pause(g), "a visible resume button can resume playback");
    bar.target = 70;
    Check(!pause(g) && hit(g.back.x, g.back.y).action == BarAction::None &&
        hit(g.forward.x, g.forward.y).action == BarAction::None,
        "live catch-up disables stale replay steps and pause");
    render(g, true);
    bar.target = -1;
    Check(hit(g.forward.x, g.forward.y).action == BarAction::None,
        "a disabled button cannot step before its enabled state is visible");
    render(g, true);
    InvalidateBarActions();
    Check(CoversBar(g.pause.x, g.pause.y) && !pause(g),
        "a hidden or reopened bar still shields the scene until the old pixels retire");
    render({}, true);
    Check(!CoversBar(g.pause.x, g.pause.y), "omitted replay panel releases the scene on presentation");
    render(compactLayout, true);
    Check(pause(compactLayout), "a newly drawn compact replay panel is interactive");
    capture.Cover();
    Check(!pause(compactLayout) && !CoversBar(compactLayout.pause.x, compactLayout.pause.y),
        "a covering page retires replay input immediately");
    bar = savedBar;
    barInputs = savedInputs;
    barGeneration = savedGeneration;
    capture = savedCapture;
}
