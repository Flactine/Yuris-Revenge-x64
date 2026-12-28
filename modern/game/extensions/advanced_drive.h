// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_plans.h"
class AbstractClass;
class FootClass;
class UnitClass;
class HouseClass;
class TechnoClass;
namespace GameExtensions::AdvancedDrive {
inline constexpr int Forward=7,Reverse=8;
template<class Mission> bool Format(const Mission& m,int move) {
    return (m.IsPlanningEvent==Forward || m.IsPlanningEvent==Reverse) &&
        m.Mission==move && !m.Target.Is_Valid() && !m.Destination.Is_Valid() && !m.Follow.Is_Valid();
}
void Selection();
bool Order(TechnoClass&,HouseClass*,bool);
// Owned by the type, saved and hashed with it. No borrowed module state.
struct Profile : YR_DrivePlanV1 { YR_DriveDynamicsV1 dynamics; };
const Profile* Get(const FootClass&);
void Reset(UnitClass&);
void Damaged(UnitClass&);
bool Chasing(const UnitClass&,const AbstractClass*);
void EmergencyStop(UnitClass&);
void PowerLost(UnitClass&);
void Update(UnitClass&);
void Hover(UnitClass&,bool powered);
int WalkFrame(const UnitClass&,int frame);
float SignedTilt(const FootClass&,float);
void EnterTrack(UnitClass&,const Profile&,int start,int end,int following);
void Advance(UnitClass&,const Profile&,double cap,int distance,int baseSpeed);
bool Backing(FootClass&,int);
bool Reversed(const FootClass&);
bool Tilts(const FootClass&);
double Speed(const FootClass&,double);
}
