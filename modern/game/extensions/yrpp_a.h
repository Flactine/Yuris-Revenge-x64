// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include "yrpp_a_sync_api.h"
#include "yrpp_a_space_api.h"
#include "yrpp_a_actions_api.h"
#include "extension_host.h"
#include <vector>

class MissionClass;
class AnimClass;
class HouseClass;
class TechnoTypeClass;
class ObjectTypeClass;
class TechnoClass;
class InfantryClass;
class AircraftClass;
class BulletTypeClass;
class FootClass;
class UnitClass;
class BuildingClass;
class WeaponTypeClass;
class WarheadTypeClass;
namespace GameExtensions::Modules {
bool Registered() noexcept;
inline bool cargoWatchActive{},retirementActive{};
int32_t __cdecl WatchRetirement(uint64_t,YR_RetiredV1) noexcept;
int32_t __cdecl WatchCargo(YR_CargoWatchV1) noexcept;
void CargoTick(const TechnoClass&) noexcept;
void CargoRetired(int32_t id) noexcept;
int LocalDelay(int native) noexcept;
void LocalHover(const TechnoClass*) noexcept;
bool LocalKey(uint32_t key,uint32_t modifiers) noexcept;
bool LocalHold() noexcept;
bool LocalViewer() noexcept;
inline bool parasiteActive{};
int32_t __cdecl BindParasite(const YR_ParasiteV1*) noexcept;
YR_ParasiteV1 ParasiteFor(const TechnoTypeClass&,const WarheadTypeClass&) noexcept;
inline bool boardingHealActive{};
int32_t __cdecl BindBoardingHeal(int32_t,int32_t,uint32_t) noexcept;
void BoardingHeal(const TechnoClass&,FootClass&) noexcept;
inline bool survivorsActive{};
int32_t __cdecl BindSurvivors(uint32_t) noexcept;
uint32_t Survivors(const TechnoTypeClass&) noexcept;
inline bool slaveRulesActive{};
int32_t __cdecl BindSlaveRelease(uint32_t) noexcept;
uint32_t SlaveRelease(const TechnoTypeClass&) noexcept;
inline bool crushActive{},cloakActive{};
const YR_CrushLevelsV1* CrushLevels(const TechnoTypeClass&) noexcept;
int CrushPower(const TechnoClass&,const TechnoTypeClass&,const YR_CrushLevelsV1&) noexcept;
int CrushDefense(const TechnoClass&,const YR_CrushLevelsV1&) noexcept;
int32_t __cdecl BindCrush(const YR_CrushV1*) noexcept;
int32_t __cdecl BindCloak(const YR_CloakV1*) noexcept;
const YR_CrushV1* CrushFor(const TechnoTypeClass&) noexcept;
bool CrushCap(const TechnoTypeClass&,double&) noexcept;
float CrushStep(const TechnoTypeClass&,bool overlay,float native) noexcept;
bool CloakFlag(const TechnoTypeClass&,unsigned) noexcept;
int CloakAnimation(const TechnoTypeClass&,bool entering) noexcept;
inline bool cabinActive{},jetTiltActive{};
int32_t __cdecl BindCabin(const YR_CabinV1*) noexcept;
int32_t __cdecl BindJetTilt(const YR_JetTiltV1*) noexcept;
const YR_CabinV1* CabinFor(const TechnoTypeClass&) noexcept;
bool CabinAllows(const TechnoClass&,const WeaponTypeClass&) noexcept;
double CabinPower(const TechnoClass&,double,double) noexcept;
int CabinDamage(const TechnoClass&,int,double) noexcept;
int CabinRange(const TechnoClass&,int,int) noexcept;
inline bool CabinFlag(const TechnoTypeClass& t,unsigned flag) noexcept {
    const auto* rule=cabinActive ? CabinFor(t) : nullptr;
    return rule && (rule->flags&flag);
}
bool JetTilt(const TechnoTypeClass&,double speed,float accel,int16_t turn,float& forward,float& side) noexcept;
struct MovementRules {
    uint32_t set{};
    int32_t values[YR_MOVE_COUNT]{};
    int Get(unsigned key,int native) const noexcept {
        return key<YR_MOVE_COUNT && (set&(1u<<key)) ? values[key] : native;
    }
};
inline bool movementActive{},facingActive{};
int32_t __cdecl BindMovement(uint32_t,int32_t) noexcept;
int32_t __cdecl BindInitialFacing(int32_t,int32_t) noexcept;
bool InitialFacing(const BulletTypeClass&) noexcept;
int32_t __cdecl BindTrajectory(int32_t,uint32_t,int32_t) noexcept;
int32_t __cdecl ShotMetrics(int32_t,int32_t,int32_t*,int32_t*) noexcept;
int ProjectileRange(const TechnoClass&,const WeaponTypeClass&,int);
bool BalloonPath(const FootClass&, bool distributing=false) noexcept;
int DisguiseView(const TechnoClass&,const HouseClass*) noexcept;
bool BlinkVisible(const TechnoClass&) noexcept;
const TechnoTypeClass* DisguiseType(const TechnoClass&) noexcept;
const MovementRules* MovementFor(const TechnoTypeClass&) noexcept;
inline int Movement(const TechnoTypeClass& t,unsigned key,int native) noexcept {
    const auto* rules=movementActive ? MovementFor(t) : nullptr;
    return rules ? rules->Get(key,native) : native;
}
inline int FlightStep(const TechnoTypeClass& t,unsigned key,int native,int remaining) noexcept {
    const int value=Movement(t,key,-1);
    return value<0 ? native : (value<remaining ? value : remaining);
}
inline bool reserveDockActive{};
int32_t __cdecl BindReserveDock(uint32_t) noexcept;
bool ReserveDockEnabled(const TechnoTypeClass&) noexcept;
// Positive: reserved. Zero: keep queueing. Negative: stop using the pair.
int ReserveDock(UnitClass&,BuildingClass&);
inline bool quickUnloadActive{};
struct QuickBinding { YR_QuickReceiptV1 receipt{}; void* user{}; YR_QuickQuoteFnV1 quote{}; };
int32_t __cdecl BindQuickQuote(YR_QuickReceiptV1,YR_QuickQuoteFnV1,void*) noexcept;
int32_t __cdecl BindQuickUnload(YR_QuickReceiptV1,void*) noexcept;
QuickBinding QuickRule(const TechnoTypeClass&) noexcept;
bool TryQuickUnload(UnitClass&);
inline bool fastBoardActive{};
int32_t __cdecl BindFastBoard(int32_t) noexcept;
int FastBoardDistance(const TechnoTypeClass&) noexcept;
// 1 consumed, 0 no override, -1 continue the ordinary docking path.
int MissionBoard(TechnoClass&,FootClass&);
inline bool omniActive{};
int32_t __cdecl BindOmniAim(int32_t,uint32_t) noexcept;
unsigned OmniAim(const TechnoTypeClass&,const WeaponTypeClass&) noexcept;
int32_t __cdecl BindInitialHealth(int32_t,double,double) noexcept;
int InitialStrength(const TechnoTypeClass&) noexcept;
void CloneStrength(const TechnoTypeClass&,TechnoClass&) noexcept;
inline bool transitionsActive{};
struct TransitionBinding { uint32_t mask; YR_TransitionQueryV1 query; void* user; };
int32_t __cdecl BindTransitions(uint32_t,YR_TransitionQueryV1,void*) noexcept;
const TransitionBinding* TransitionFor(const TechnoTypeClass&) noexcept;
bool ApplyTransitions(TechnoClass&,const HouseClass* previous=nullptr) noexcept;
int32_t __cdecl BindPorts(const YR_FiringPortV1*,uint32_t,uint32_t) noexcept;
unsigned FiringPort(const TechnoTypeClass*,int slot,int& x,int& y,int& z) noexcept;
bool VehiclePorts(const TechnoTypeClass*) noexcept;
int32_t __cdecl BindDisguises(int32_t,int32_t,const int32_t*,int32_t) noexcept;
bool ApplyDisguise(TechnoClass&,bool reset) noexcept;
bool ChooseTerrain(const TechnoTypeClass*,ObjectTypeClass*&) noexcept;
inline uint32_t parameterMask{},rateMask{};
void Rates(const TechnoClass&,uint32_t,double&,double&) noexcept;
int32_t __cdecl RegisterRates(uint64_t,uint32_t,YR_RateQueryV1) noexcept;
inline bool Interested(uint32_t n) noexcept { return (parameterMask & (1u<<(n-1)))!=0; }
int Parameter(const TechnoClass&,uint32_t,int,int,int,bool* applied=nullptr) noexcept;
bool CurleyShuffle(const AircraftClass&) noexcept;
bool WarpOutOfRange(const TechnoClass& owner,const TechnoClass& target) noexcept;
int32_t __cdecl RegisterCrew(uint64_t,YR_CrewQueryV1) noexcept;
int32_t __cdecl RegisterScatterParent(uint64_t,YR_ScatterParentV1) noexcept;
int32_t __cdecl RegisterAnimationPlacement(uint64_t,YR_AnimationPlanV1,YR_AnimationResultV1) noexcept;
inline bool animationPlacementActive{};
void AnimationPlacement(const AnimClass&) noexcept;
int32_t PlaceFromAnimation(const YR_PlacementV1&,YR_TechnoRefV1*) noexcept;
int CountryCrew(const char*,int owner,int fallback) noexcept;
int32_t __cdecl RegisterWarp(uint64_t,YR_WarpQueryV1) noexcept;
YR_WarpEffectV1 WarpEffect(const TechnoClass&,uint32_t,int distance=0) noexcept;
int WarpDelay(const TechnoClass&,int distance) noexcept;
void SeatedReload(InfantryClass&) noexcept;
bool InfantryTransition(InfantryClass&,uint32_t) noexcept;
int32_t __cdecl RegisterParameters(uint64_t,uint32_t,YR_ParameterQueryV1) noexcept;
const YR_ActionsV1* Actions() noexcept;
bool Coordinated() noexcept;
bool Active() noexcept;
bool NetworkState() noexcept;
void RebuildRestoredRadar();
// Native placement after a validated synchronous wreck decision. Not a DLL entry point.
int32_t PlaceWreck(const YR_PlacementV1&, YR_TechnoRefV1*) noexcept;
uint32_t SyncWord() noexcept;
bool Input(uint32_t,uint32_t) noexcept;
void ConfirmNetwork() noexcept;
const YR_ModuleSyncV1* SyncService() noexcept;
bool NeedsTypes() noexcept;
inline bool missionActive{},scatterActive{};
TechnoClass* ScatterParent(const TechnoClass& child,bool& occupies) noexcept;
void Mission(const MissionClass&,int32_t previous,uint32_t reason) noexcept;
const YR_ModulesV1* Service() noexcept;
const YR_DictionaryV1* Dictionary() noexcept;
const YR_SpaceV1* SpaceService() noexcept;
const YR_WorldV1* World() noexcept;
bool Lifecycle(Module::Stage) noexcept;
void Configure(const YR_SidebarConfigV2*,int32_t,int32_t,const char*) noexcept;
void Tick() noexcept;
void AfterLogic() noexcept;
int32_t __cdecl RegisterAfter(uint64_t,YR_AfterLogicV1) noexcept;
bool Capture(std::vector<uint8_t>&) noexcept;
bool Preflight(const std::vector<uint8_t>&,bool offline) noexcept;
bool Restore(const std::vector<uint8_t>&,bool offline) noexcept;
}
