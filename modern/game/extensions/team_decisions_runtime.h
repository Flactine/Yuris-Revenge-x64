// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "team_decisions_api.h"
#include <vector>
class CCINIClass;class TeamClass;class CellClass;class FootClass;class AITriggerTypeClass;class HouseClass;
namespace GameExtensions::TeamDecisions {
const PhobosTeamDecisionsV1* Service();
const PH_TeamSettingsV1& Settings();
void Configure(CCINIClass*,bool restoring);
void Clear();
uint64_t Digest();
struct Area {int x=-1,y=-1;struct Sample{int distance,slots;};std::vector<Sample> samples;};
bool Close(FootClass&,CellClass*,int stray,bool moving,Area&);
int Patrol(TeamClass&,int argument,CellClass*&);
bool ScheduleActive();
bool Admit(AITriggerTypeClass&,HouseClass&);
int Priority(const AITriggerTypeClass&);
void Picked(AITriggerTypeClass&,HouseClass&);
void Created(TeamClass&);
void Ended(TeamClass&);
int Update(TeamClass&);
bool Review(TeamClass&);
}
