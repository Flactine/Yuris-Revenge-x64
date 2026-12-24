// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/extensions/yrpp_b2_labels.inc"
#include "scheme.h"
#include "game/ares_slot_colors.h"
#include "game/spawn_playback.h"
#include "game/spawn_replay.h"
#include <cstring>

namespace YR::Spawn {
inline bool PlainSpawnLobby(const Config* lobby)
{
    return lobby && lobby->mode == Mode::Skirmish && lobby->playerCount == 1 &&
        !lobby->forceMultiplayer && Session.Type == GAME_SKIRMISH &&
        !Session.Record && !Session.Play && !lobby->recordReplay && !lobby->replayFile[0] &&
        !Replay::Playing() && !Replay::Active();
}

// Only accept a positive reply for this exact ordered pair. A menu fallback
// can have the same numeric value, so do not use it as evidence on restore.
inline int BoundSpawnScheme(int color)
{
    const int size = ColorSchemes.Count();
    if (color < 0 || color >= size / 2 || (size & 1)) return -1;
    const int scheme = GameExtensions::Battle::Labels::Scheme(color, size);
    if (scheme != color * 2 + 1) return -1;
    const auto* base = ColorSchemes[scheme - 1];
    const auto* shade = ColorSchemes[scheme];
    if (!base || !shade || base->ID != scheme || shade->ID != scheme + 1 ||
        base->IntensityLevels != 1 || shade->IntensityLevels != 53 || !shade->Converter ||
        !base->Name || !*base->Name || !shade->Name || _stricmp(base->Name, shade->Name))
        return -1;
    return scheme;
}
}
