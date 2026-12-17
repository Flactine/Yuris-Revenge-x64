// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class TeamClass;
class HouseClass;
class CCINIClass;
class CRCEngine;
namespace GameExtensions::TeamRaid {
struct State {
    uint32_t started, cursor;
    uint16_t nextReview;
    uint8_t phase; // 0 idle, 1 approach, 2 handoff through unload, 3 capture
};
bool Available();
bool Enabled(const HouseClass& house);
void Clear();
uint32_t Configure(CCINIClass* map, bool restoring, uint32_t saved);
bool Step(TeamClass& team,bool capture);
void Cancel(TeamClass& team);
bool Valid(const State& state);
void Checksum(const TeamClass& team,CRCEngine& crc);
}
