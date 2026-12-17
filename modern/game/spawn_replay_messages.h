// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn_replay.h"
#include "game/spawn_replay_side.h"
#include <cwchar>

namespace YR::Spawn::Replay {
void PlayBeacon(const SideRecord& record);

// The disk record is packed. Only aligned buffers may reach the UI and CRT.
struct ChatLine {
    wchar_t name[24]{}, text[128]{};

    bool Read(const SideRecord& record, int schemes)
    {
        if (record.type != SideType::Chat || record.aux < 0 || record.aux >= schemes) return false;
        memcpy(name, record.name, sizeof name);
        memcpy(text, record.text, sizeof text);
        name[23] = text[127] = 0;
        return name[0] && text[0];
    }
};

inline void RecordChat(int house, int scheme, const wchar_t* name, const wchar_t* text)
{
    if (!Active() || !name || !*name || !text || !*text) return;
    SideRecord record{};
    record.type = SideType::Chat;
    record.house = house;
    record.aux = scheme;
    memcpy(record.name, name, wcsnlen(name, 23) * sizeof(wchar_t));
    memcpy(record.text, text, wcsnlen(text, 127) * sizeof(wchar_t));
    RecordSide(record);
}

inline void RecordTaunt(int house, unsigned char command)
{
    if (!Active()) return;
    SideRecord record{};
    record.type = SideType::Taunt;
    record.house = house;
    record.aux = command;
    RecordSide(record);
}
}
