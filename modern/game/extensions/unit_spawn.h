// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class TechnoClass;
class AircraftClass;
class HouseClass;
class TechnoTypeClass;
class BuildingClass;
class BuildingTypeClass;
class Cell;
struct YR_SidebarConfigV2;
struct IStream;
struct YR_UnitSpawnDisplayV1;

namespace YR::ECS { class ObjectTurn; }
namespace GameExtensions::Units {
inline const TechnoClass* restoringPassenger=nullptr;
bool WaitingForMagazine(AircraftClass&);
void DeathOwner(TechnoClass&,HouseClass*);
void HiddenDeath(TechnoClass&);
void ForgetDeath(TechnoClass&);
void TickHiddenDeaths();
int VirtualVanishDelay(const BuildingTypeClass&);
bool DeathTick(TechnoClass&);
void EffectDeath(TechnoClass&,uint32_t,const char* const*,uint32_t);
void BindSharedLift(const TechnoTypeClass& type,const YR_SidebarConfigV2& config);
void IndexType(const TechnoTypeClass& type,const YR_SidebarConfigV2& config);
void TransferFeedback(TechnoClass&,bool receive);
bool MatchesGiftMark(const TechnoTypeClass*,const char*);
void UpgradeHub(BuildingClass& host);
bool HoldHubUpgrade(BuildingClass&,const BuildingTypeClass&);
void CancelHubUpgrade(BuildingClass&);
bool PlanHub(BuildingClass* pending,BuildingClass* base,const Cell& clicked,Cell& anchor,bool valid,bool& complete);
void CommitHub(bool queued);
bool UndoHub(bool all);
using HubPreview=void (*)(const BuildingTypeClass&,const Cell&,bool);
void PreviewHub(const Cell&,HubPreview);
using HubStatus=void (*)(const BuildingTypeClass&,const Cell&,bool,int64_t,int,const YR_UnitSpawnDisplayV1&);
using HubLink=void (*)(const TechnoClass&,const TechnoClass&,const YR_UnitSpawnDisplayV1&);
void DrawHubs(HubStatus,HubLink);
inline bool planningHub{};
void ForgetHub(const BuildingClass&);
long SaveHub(const BuildingClass&,IStream*);
long LoadHub(const BuildingClass&,IStream*);
void ResetTypes();
void ForgetTurnType(const TechnoTypeClass& type) noexcept;
void ClearHubTimers();
void ForgetPatrol(const TechnoClass&);
long SavePatrol(const TechnoClass&,IStream*);
long LoadPatrol(const TechnoClass&,IStream*);
void ClearDeployMarkers();
bool SpawnTick(TechnoClass& actor);
bool BeforeAI(TechnoClass& actor,const YR::ECS::ObjectTurn&);
void OnDestroyed(TechnoClass& actor);
void MemberRemoved(TechnoClass& member);
void InitialLift(TechnoClass& host);
void InitialRider(TechnoClass& host,TechnoClass& rider,int ordinal);
void OwnerChanged(TechnoClass& actor);
void SelectSquad(TechnoClass& actor);
void SquadRecycle(TechnoClass& leader,BuildingClass* grinder);
bool SquadFits(TechnoClass& leader,const TechnoClass& host,bool garrison);
void SquadEntered(TechnoClass& leader,TechnoClass& host,bool garrison);
bool MemberSelectionBlocked(const TechnoClass& actor);
}
