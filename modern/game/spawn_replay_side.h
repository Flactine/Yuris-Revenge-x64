// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "map_limits.h"
#include <cstddef>
#include <cstring>

namespace YR::Spawn::Replay {
enum class SideType : unsigned char { Chat = 1, Place = 2, Delete = 3, Text = 4, Taunt = 5 };
#pragma pack(push, 1)
struct SideRecord {
    int frame{};
    SideType type{};
    int house{}, aux{}, x{}, y{}, z{};
    wchar_t name[24]{}, text[128]{};
};
#pragma pack(pop)
static_assert(sizeof(int) == 4 && sizeof(wchar_t) == 2 && sizeof(SideRecord) == 329);
static_assert(offsetof(SideRecord, house) == 5 && offsetof(SideRecord, name) == 25 &&
    offsetof(SideRecord, text) == 73);

void RecordSide(const SideRecord& record);

namespace SideDetail {
inline constexpr unsigned Limit = 64;

inline bool Valid(const SideRecord& record)
{
    if (unsigned(record.house) >= 8) return false;
    switch (record.type) {
    case SideType::Chat: return record.aux >= 0;
    case SideType::Place:
        return record.aux >= -1 && record.aux < 3 && unsigned(record.x) < MapLimits::Pitch * 256 &&
            unsigned(record.y) < MapLimits::Pitch * 256 && record.z >= -MapLimits::Pitch * 256 && record.z < MapLimits::Pitch * 256;
    case SideType::Delete: case SideType::Text: return unsigned(record.aux) < 3;
    case SideType::Taunt:
        // Two banks of 16 countries x 8 lines use all 256 command bytes.
        return unsigned(record.aux) <= 255;
    default: return false;
    }
}

inline void Terminate(SideRecord& record)
{
    // Wire strings start at odd offsets. Do not pass them to wide-string APIs.
    const wchar_t zero = 0;
    auto* bytes = reinterpret_cast<unsigned char*>(&record);
    memcpy(bytes + offsetof(SideRecord, name) + 23 * sizeof(wchar_t), &zero, sizeof zero);
    memcpy(bytes + offsetof(SideRecord, text) + 127 * sizeof(wchar_t), &zero, sizeof zero);
}
}
}
