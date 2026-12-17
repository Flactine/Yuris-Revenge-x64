// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class TeamClass;
class TechnoClass;
class CRCEngine;
namespace GameExtensions::TeamCombat {
// Native image. MissionTarget owns the swizzled and detach-aware focus.
struct State {
    int retries, distance, reward;
    unsigned retryStart;
    unsigned char mode, waiting, killed, active; // 1 attack, 2 move
};
constexpr bool Handles(int id) {
    return (id>=10000 && id<=10017) || (id>=10050 && id<=10061)
        || (id>=12000 && id<=12002) || id==14000 || id==14004;
}
bool Available();
bool Valid(const State& state);
bool Step(TeamClass& team,int id,int argument);
void Killed(TechnoClass& killer,TechnoClass& victim);
void Reset(State& state);
void Checksum(const TeamClass& team,CRCEngine& crc);
}
