// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

struct IStream;

namespace NativeSave {

// Persisted GameType values. The file reader runs independently of the lobby
// and can reject network records before any game objects have been touched.
inline constexpr int Campaign = 0;
inline constexpr int Skirmish = 5;
inline constexpr bool IsOffline(int gameType)
{
    return gameType == Campaign || gameType == Skirmish;
}

void BeginScenarioLoad(int gameType);
bool ReadScenario(IStream *stream);
void FinishScenarioLoad();

}
