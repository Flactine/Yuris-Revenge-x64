// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn_playback.h"
#include "game/spawn_replay.h"
#include "session.h"
namespace GameExtensions::Units {
// Only the local unrecorded command uses elapsed time. Keep the frame
// deadline for AI orders, synchronized commands and recorded sessions.
inline bool LocalDeploymentClock() {
    const auto* c=YR::Spawn::Current();
    return (Session.Type==GAME_NORMAL || Session.Type==GAME_SKIRMISH) &&
        !Session.Play && !Session.Record && !YR::Spawn::Replay::Active() && !YR::Spawn::Replay::Playing() &&
        (!c || (!c->recordReplay && !c->replayFile[0] && !c->forceMultiplayer));
}
template<class T> void StartWaypointClock(T& u,unsigned frames) {
    u.DeployMs=LocalDeploymentClock() && frames<=4500 ? frames*1000u/15u : 0;
    u.DeploySample=u.DeployMs ? GetTickCount() : 0;
}
template<class T> bool ExpiredWaypoint(T& u,bool expiredFrame) {
    if (!u.DeployMs || !LocalDeploymentClock()) return expiredFrame;
    const unsigned now=GetTickCount(),elapsed=now-u.DeploySample;
    u.DeploySample=now;
    if (elapsed>=u.DeployMs) {u.DeployMs=0;return true;}
    u.DeployMs-=elapsed;
    return false;
}
}
