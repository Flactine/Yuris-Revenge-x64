// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
class FactoryClass;class BuildingClass;class BuildingTypeClass;class Cell;class TeamClass;
class FootClass;class HouseClass;class TechnoClass;class TechnoTypeClass;class CCINIClass;
namespace GameExtensions::AIField {
struct JobState {
    uint64_t id;
    int32_t kind,owner,started,progress,target,home_x,home_y,protect_x,protect_y,cursor,last_x,last_y,assault_epoch;
    int32_t garrisonIssued;
    bool Garrison() const { return id && kind==2; }
};
struct SupportMemberState { int32_t team,owner,mission,queue; };
struct TeamSupportState {
    int32_t active,owner,started,home_x,home_y,protect_x,protect_y,script,line,timeout,next,not_assigned,moving,returning,return_started;
};
struct DeploymentMotion { int32_t x,y,z,owner,air,valid; };
struct DeploymentState { int32_t active,x,y,z,weapon,radius,cursor,occupant,enemy,started; };
struct Bid {
    uint64_t id;
    int32_t key,started,seen,cost,startup,recovery,air,checked;
};
struct HouseState {
    Bid offers[4];
    int32_t map_cursor,map_water,map_land,map_frame;
    uint64_t expansionTask,repairTask;
    int32_t expansionType,vehicleCost,startup,repairTarget;
    int32_t hits[3],recent[3],coverage[3],survey[3],sampled;
    uint64_t next,temp_wave;
    int32_t incident_frame,protect_x,protect_y,garrison_cursor,garrison_frame,assault_epoch,assault_cursor,assault_count,temp_product,temp_type,temp_ready,temp_next,temp_spacing_used;
};
void Configure(CCINIClass*,bool restoring);
void Clear();
uint64_t Digest();
void FootTick(FootClass&);
void HouseTick(HouseClass&);
FootClass* StartDefender(BuildingClass&,const TechnoTypeClass&);
void Damaged(TechnoClass&,TechnoClass*);
void Retire(FootClass&);
bool Budget(HouseClass&,int source,int cost,int startup,bool recovery=false,bool antiAir=false,int key=0);
void Receipt(HouseClass&,int source,bool accepted);
bool PermitRepair(BuildingClass&);
void RepairResult(BuildingClass&,bool);
bool PlanningBudget(HouseClass&,int cost,int startup);
void FactoryChanged(FactoryClass&,int reason);
bool TeamTick(TeamClass&);
void TeamRetire(TeamClass&);
void TeamMemberLeft(FootClass&,const TeamClass&);
void BuildingTick(BuildingClass&);
void Placed(BuildingClass&,uint64_t wave);
bool AllowBuilding(const HouseClass&,const BuildingTypeClass&);
bool AllowedSite(const HouseClass&,const BuildingTypeClass&,const Cell&);
bool MapActive();
int MapWeight(HouseClass&,int roles,int native);
int RefineryScore(const HouseClass&,const BuildingTypeClass&,const Cell&,int native);
}
