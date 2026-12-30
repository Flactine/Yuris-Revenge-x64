// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/battle_view.h"
#include "game/spawn_playback.h"
#include "globals.h"
#include "house.h"
#include "session.h"

namespace YR::Display {
// Sample on the game thread inside the replay render scope. An option
// outside that scope cannot change simulation or grant display access.
inline ECS::BattleView CurrentBattleView() noexcept
{
    return {ECS::WorldLifetime(), PlayerPtr ? int(PlayerPtr->HeapID) : -1,
        bool(Session.MultiplayerObserver), Spawn::Replay::drawingFullMap, bool(Debug_Map)};
}
}
