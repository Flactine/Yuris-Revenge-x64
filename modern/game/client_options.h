// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstring>
#include <optional>

namespace YR::Spawn {
// Local preferences live outside the synchronized lobby and recorded spawn.ini.
struct ClientOptions {
    bool allowChat = true;
    std::optional<bool> allowTaunts;
    bool disableEdgeScrolling = false;
    bool frameless = false;
    bool mpDebug = false, showDebug = true;
    bool dumpTypes = false;
    bool quickExit = false;
    bool runInBackground = true;
    bool forceMultiplayer = false, writeStatistics = false;
    bool skipCreateAppMutex = false, singleProcAffinity = false, skipScoreScreen = false;

    static ClientOptions Read(bool spawned, int& width, int& height);

    void ApplyCommunication(bool (&enabled)[8], bool& taunts) const noexcept
    {
        // Initial mute only. The diplomacy panel can still edit individual slots.
        if (!allowChat) std::memset(enabled, 0, sizeof enabled);
        if (allowTaunts) taunts = *allowTaunts;
    }

    void ApplyDebug(bool quickMatch, bool& debug, bool& visible, unsigned char& sync) const noexcept
    {
        if (quickMatch) {
            debug = visible = false;
            sync = 0;
        } else if (mpDebug) {
            debug = true;
            visible = showDebug;
            sync = 1;
        }
    }
};

inline ClientOptions clientOptions;
}
