// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TeamClass;
class CRCEngine;
struct IStream;
namespace GameExtensions::TeamFlow {
struct Stack;
// Plain native image, initialized only on fresh construction.
// Positive periods repeat the interrupted line. Negative periods advance once.
struct State {
    int period;
    unsigned started;
    Stack* calls;
};
bool Available();
void Reward(TeamClass& team, int amount);
void InvalidateTriggers();
void ClearTriggers();
bool Step(TeamClass& team, int id, int argument);
bool Timeout(TeamClass& team);
void Clear(State& state);
void Checksum(const TeamClass& team, CRCEngine& crc);
long Save(const State& state, IStream* stream);
long Load(State& state, IStream* stream);
}
