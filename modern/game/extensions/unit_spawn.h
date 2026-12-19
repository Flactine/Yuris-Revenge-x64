// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class TechnoClass;
class TechnoTypeClass;
class BuildingClass;
class BuildingTypeClass;
class Cell;
struct YR_SidebarConfigV2;
struct IStream;
struct YR_UnitSpawnDisplayV1;

namespace GameExtensions::Units {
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
void ClearHubTimers();
void ClearDeployMarkers();
bool SpawnTick(TechnoClass& actor);
void OnDestroyed(TechnoClass& actor);
void MemberRemoved(TechnoClass& member);
void InitialLift(TechnoClass& host);
void InitialRider(TechnoClass& host,TechnoClass& rider,int ordinal);
void OwnerChanged(TechnoClass& actor);
void SelectSquad(TechnoClass& actor);
}
