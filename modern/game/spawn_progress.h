// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "session.h"
#include "progress.h"
#include <cstddef>
#include <cstring>

char * __fastcall FUN_007350C0(wchar_t const * text);

namespace YR::Spawn::LoadProgress {
// Keep the existing wire length and never write through Name into Serial.
inline constexpr int ReportSize = 0x33;
inline constexpr int RequiredSize = offsetof(GlobalPacketType, Progress) + sizeof(GlobalPacketType::Progress);
static_assert(RequiredSize <= ReportSize);

inline void EncodeName(char (&name)[MPLAYER_NAME_MAX], const wchar_t* player)
{
    strncpy_s(name, FUN_007350C0(player), _TRUNCATE);
}

inline bool Receive(ProgressScreenClass& screen, const GlobalPacketType& packet, int bytes,
                    IPXAddressClass& from, const DynamicVectorClass<NodeNameType*>& players,
                    bool virtualNodes)
{
    if (bytes < RequiredSize || packet.Command != NET_PROGRESS_REPORT ||
        !screen.IsActive || screen.MainProgress <= 0 || screen.PlayerCount <= 1 ||
        screen.PlayerCount > MAX_PLAYERS || packet.Progress.Percent < 0 ||
        packet.Progress.Percent > 100) return false;

    // Slot zero is local. Reuse the receiver's roster search (at most seven
    // peers). Spawner nodes uniquely identify houses even with duplicate names.
    for (int i = 1; i < screen.PlayerCount && i < players.Count(); ++i) {
        auto* peer = players[i];
        if (!peer || !peer->Address.Is_Same_Node(from)) continue;
        if (!virtualNodes) {
            char expected[MPLAYER_NAME_MAX];
            EncodeName(expected, peer->Name);
            if (_strnicmp(expected, packet.Name, sizeof(expected)) != 0) continue;
        }
        // Earlier reports can arrive after the reliable completion packet.
        const double next = (screen.MainProgress * 0.01) * packet.Progress.Percent;
        if (next <= screen.PlayerProgress[i]) return false;
        screen.Set_Progress_Percent(i, packet.Progress.Percent);
        return true;
    }
    return false;
}
}
