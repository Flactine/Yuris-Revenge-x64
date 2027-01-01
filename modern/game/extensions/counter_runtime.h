// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct YR_MissionPageV1;
namespace GameExtensions::Counters { bool MissionPage(YR_MissionPageV1&); }
#include "counter_policy.h"
#include "rtti.hh"
class CRCEngine;
class ObjectClass;
class BuildingClass;
class UnitClass;
class InfantryClass;
class AbstractClass;
class WarheadTypeClass;
class SuperClass;
struct CounterLedger;
struct IStream;
class HouseClass;
class TechnoTypeClass;
class BuildingTypeClass;
class TechnoClass;
class StorageClass;
class RadioClass;
namespace GameExtensions::Counters {
// Synchronous only. A nested explosion restores its caller's center on exit.
struct BlastLocation {
    inline static thread_local const BlastLocation* current{};
    const BlastLocation* previous=current;
    const ObjectClass* victim;
    const WarheadTypeClass* warhead;
    uint32_t cell;
    int x,y,z;
    const TechnoClass* source;
    BlastLocation(const ObjectClass* target,const WarheadTypeClass* wh,int cx,int cy,int cz,const TechnoClass* from)
        :victim(target),warhead(wh),cell(uint16_t(cx>>8)|(uint32_t(uint16_t(cy>>8))<<16)),
         x(cx),y(cy),z(cz),source(from) { current=this; }
    ~BlastLocation() { current=previous; }
};
inline uint32_t mask{};
const YR_CounterPolicyV1* Policy();
void Reset();
int64_t NetCash(const HouseClass&);
void BindWarhead(int index);
void DispatchChoice(HouseClass& owner);
bool Inspect(const TechnoClass&,const char* key,YR_CounterValueV1& out);
void DrawBars(const TechnoClass&,void*,YR_CounterPaintV1);
double RebateBeforeHit(TechnoClass& shooter,TechnoClass& victim,const char* weapon);
uint32_t Shot(HouseClass*,const char*,TechnoClass*,AbstractClass*);
void RecordHit(TechnoClass& victim,TechnoClass& attacker,int incoming,int weapon,int damage);
int FindWeapon(const char* name);
bool ReturnShot(TechnoClass&,TechnoClass&,int weapon,int damage);
void Bind(const char* id,int index,bool building);
void BindSuperLinks(const YR_SidebarConfigV2&,const char*,int);
void ApplySuperLinks(SuperClass&);
void BindRewardType(const TechnoTypeClass&);
void BindProduct(const TechnoTypeClass&,const YR_SidebarConfigV2&,YR_EntryExistsV1);
bool IsStation(const BuildingClass&);
void TrackStation(BuildingClass&);
void DropStation(const BuildingClass&);
void ClearStations();
TechnoClass* PreviousDock(const InfantryClass&);
bool WaitInDock(InfantryClass&,TechnoClass&,int frames);
void MoveDock(TechnoClass&,TechnoClass&);
void CloseDock(TechnoClass&);
void CancelPendingAwards(TechnoClass&);
void BindUpdates(const TechnoTypeClass&);
bool NeedsAirport(const TechnoClass&);
enum : uint32_t { Filtered=8, AirportFiltered=16, Supply=1u<<YR_CT_SUPPLY, Recover=1u<<YR_CT_RECOVER, Fields=1u<<30, Jobs=1u<<31 };
uint32_t LedgerUpdates(const TechnoTypeClass&,const CounterLedger*,uint32_t);
// No service lookup or type-name search on the common unrelated-unit path.
template<class Type> inline uint32_t UnitUpdates(const Type& type,const CounterLedger* book) {
    const auto flags=type.CounterUpdates;
    if (book) return LedgerUpdates(type,book,flags);
    return (!(flags&Filtered) || (flags&(YR_CU_CONTINUOUS|YR_CU_INITIALIZE))) ? mask&Supply : 0u;
}
// Returns the dispatched phases, or -1 if the actor was lost.
int DispatchUnit(TechnoClass&,const TechnoTypeClass&,uint32_t work);
enum class OreRun { Native, Waiting, Retry, Return, MineHere, NoOre };
OreRun LoadFromStation(UnitClass&,int radius,bool weighted);
int Permission(const HouseClass&,const TechnoTypeClass&);
bool VirtualBoon(const HouseClass&,const TechnoTypeClass&);
void VirtualCRC(const HouseClass&,CRCEngine&);
int VirtualCount(const HouseClass&,int type);
bool VirtualLimitReached(const HouseClass&,const TechnoTypeClass&);
int SpeedFactories(const HouseClass&,RTTIType,bool naval);
int VirtualFactoryCount(const HouseClass&,RTTIType,bool naval);
int VirtualPurifierCount(const HouseClass&,int deployed);
int LocalHealingSources(const HouseClass&,bool infantry,int deployed);
int HealingSources(const HouseClass&,bool infantry,int deployed);
bool HiddenRadar(const HouseClass&,bool satellite);
float HiddenCost(const HouseClass&,const TechnoTypeClass&,float native);
void RebuildVirtualProduction(HouseClass&);
void PlantRosterChanged(HouseClass&);
void BindFactoryPlant(const BuildingTypeClass&,const YR_SidebarConfigV2&);
float ProductionCost(const HouseClass&,const TechnoTypeClass&,float native);
unsigned VirtualFactoryPlans(const HouseClass&,RTTIType,bool naval);
int RevokeVirtual(HouseClass&,int type,int group,int amount,bool newest=false);
int GrantVirtual(HouseClass&,int type,int group);
void ExpireVirtual(HouseClass&);
int RevokeVirtualGroup(HouseClass&,int group,int amount);
void VirtualBudget(const HouseClass&,long long& supply,long long& load);
void GridAdjustment(const HouseClass&,long long& output,long long& load);
void RestoreQueuedUse(SuperClass&);
void VirtualProviders(const HouseClass&,unsigned char* states,int count);
bool VirtualProvider(const HouseClass&,int super);
inline bool Active(uint32_t kind) noexcept { return (mask & (1u<<kind)) != 0; }
void EndFields(TechnoClass&) noexcept;
void InvalidateEchoSources() noexcept;
void Converted(TechnoClass&,const TechnoTypeClass&);
void Clear(CounterLedger*&) noexcept;
void BeginQueueRestore() noexcept;
void DiscardQueueRestore() noexcept;
bool FinishQueueRestore() noexcept;
long Load(IStream*,CounterLedger*&) noexcept;
long Save(IStream*,const CounterLedger*) noexcept;
uint32_t Run(uint32_t kind,HouseClass* house,const char* id=nullptr,TechnoClass* unit=nullptr,
    TechnoClass* target=nullptr,double amount=0,HouseClass* other=nullptr,double* accepted=nullptr,int incoming=-1,int weapon=-1,
    YR_CounterViewV1* view=nullptr,const double* stored=nullptr,double* capacities=nullptr,int* groups=nullptr,
    const YR_CargoStyleV1** styles=nullptr,double armor=1.,const YR_CounterQuoteV1* quote=nullptr,int32_t* unloadWait=nullptr);
uint32_t Charge(TechnoClass&,TechnoClass*,const WarheadTypeClass&,int damage,bool reflected,int beforeHit=0);
struct Cargo {
    int groups[4]{-1,-1,-1,-1};
    int32_t unloadWait{};
    double capacities[4]{};
    double amounts[4]{};
    const YR_CargoStyleV1* styles[4]{};
};
double Gather(const TechnoClass& unit,int ore,Cargo* draw=nullptr);
int Unload(StorageClass&,HouseClass*,int first,bool& changed,TechnoClass* receiver,const TechnoTypeClass* vehicle=nullptr);
bool Instant(const char* id);
void Kill(TechnoClass& victim,TechnoClass& killer,int price,bool reward);
bool ReplacesAmmo(const TechnoClass&);
bool HasRoom(TechnoClass&,RadioClass*);
void Action(const char* id,HouseClass* actor,int from,int to,int amount);
}
