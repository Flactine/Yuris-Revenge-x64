// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phobos_rule_views.h"
#include <climits>
#include <vector>

class CCINIClass;
class TechnoTypeClass;
class BuildingTypeClass;
class BuildingClass;
class HouseClass;
class AircraftClass;
class UnitClass;
class AnimTypeClass;
class Cell;
class CellClass;
class TechnoClass;
namespace GameExtensions::RuleViews {
using GuardDelay=YR_IntervalV1;
using SiteRules=YR_FacilityPlanV1;
const YR_BuildingPolicyV1* CheckedBuildingPolicy(const PhobosTypeRulesV1*,uint32_t registered);
const YR_BuildingPolicyV1* BuildingService();
bool CampaignRedeploy(const CCINIClass*);
bool PlacementMode(unsigned& direction);
const SiteRules* SiteFor(const TechnoTypeClass*);
GuardDelay Retry(const TechnoTypeClass*);
int BunkerDelay(const TechnoTypeClass*,int native);
int SiteSound(const TechnoTypeClass*,int native,int action);
const char* SoldVoice(const TechnoTypeClass*,const char* fallback);
const char* CaptureVoice(bool owner);
bool DamageSound(const TechnoTypeClass*);
double OccupyFactor(const TechnoTypeClass*,bool rof,double fallback);
double BunkerFactor(const TechnoTypeClass* unit,const TechnoTypeClass* building,bool rof,double fallback);
bool HasSatellite(const BuildingClass&);
bool SatelliteEnabled(const TechnoTypeClass*,bool grid);
bool HoverDrowns(const TechnoTypeClass*);
int ServiceDelay(const TechnoTypeClass*,int native);
void RepairTerms(const TechnoTypeClass*,const TechnoTypeClass&,int& step,int& cost);
int DrainCash(HouseClass& source,HouseClass& target,int request);
void DrainTick(TechnoClass& source,TechnoClass& target);
const AnimTypeClass* DrainAnimation(const TechnoTypeClass* source,const AnimTypeClass* fallback);
int HealingKind(const TechnoTypeClass*);
void HealingPip(const TechnoTypeClass*,int kind,int& frame,int& x,int& y);
int HealingLimit(const HouseClass&,bool infantry,int sources);
int Surplus(int native,int base,int drain);
bool UnitGrid();
struct GridDelta { long long supply{},load{}; };
int32_t __cdecl GridType(const char*);
void PrepareGrid();
bool SpatialGrid();
void GridRegister(TechnoClass&);
void GridRemove(TechnoClass&);
void GridMoved(TechnoClass&);
void GridSupply(HouseClass&,long long& supply,long long& load,GridDelta&);
void GridBudget(HouseClass&,const GridDelta&);
long long AIMargin(const HouseClass&);

int RadialRange(const TechnoTypeClass*);
// Game thread only. Cached values are borrowed through the next rules reset.
// A null view or absent field leaves the native value unchanged.
struct AmmoDeploy {
    int autoMin{-1},autoMax{-1},unlockMin{-1},unlockMax{-1},delta{};
    bool automatic() const { return autoMin>=0 || autoMax>=0; }
    bool unlocked(int ammo) const { return (unlockMin<0 || ammo>=unlockMin) && (unlockMax<0 || ammo<=unlockMax); }
    bool ready(int ammo) const { return unlocked(ammo) && (autoMin<0 || ammo>=autoMin) && (autoMax<0 || ammo<=autoMax); }
};
bool AutoAmmoDeploy();
bool DeploymentAllowed(const UnitClass&,bool land);
void CheckDeployAmmo(UnitClass&);
void ApplyDeploymentAmmo(UnitClass&,int before,int delta);
struct TypeView {
    AmmoDeploy ammoDeploy;
    uint32_t blockedLand{};
    bool customLand{},checkPath{},blockBuildings{};
    PH_CombatRulesV1 combat_rules{};
    PH_LifeRulesV1 life_rules{};
    bool keep_force_shield{};
    PH_MovementRulesV1 movement_rules{};
    PH_TransportRulesV1 transport_rules{};
    PH_MountRulesV1 mount_rules{};
    bool infantry_auto_deploy{};
    int keepWeapon{-1},keepDistance{};
    bool noMorePursuit{true};
    double prone_speed{-1.0};
    float crash_spin{1.f}, dump_amount{};
    int drop_delay{5}, drop_end_delay{5};
    int landing_dir{INT_MIN},roof{-1};
    uint32_t plans{};
    int ammo_group{-1};
    int cover_ammo{-2}, cover_value{};
    bool deploy_without_ore{};
    bool revert_passenger_owner{true};
    PH_SpawnRulesV1 spawn_rules{};
    PH_FacilityRulesV1 facility_rules{};
    int capture_x{}, capture_y{};
    bool spawn_step{};
    int spawn_step_x{}, spawn_step_y{};
    bool has_exit{},just_has_rally_point{},secondary_rally{};
    int exit_x{}, exit_y{};
    PH_FactoryRulesV1 factory_rules{};
    PH_PlacementRulesV1 placement_rules{};
    bool can_build_under_units{};
    bool limbo_build{};
    int limbo_build_id=-1;
    bool deploy_art{},deploy_keep_visible{},deploy_reverse=true,deploy_unit_drawer=true;
    std::vector<AnimTypeClass*> deploying_anims;
    BuildingTypeClass* deploy_land{};
    BuildingTypeClass* deploy_water{};
    PH_VisibilityRulesV1 visibility_rules{};
    PH_RelationRulesV1 relation_rules{};
    PH_EntryStyleV1 entry_style{};
    bool cameo_always{},cameo_count=true,cameo_statistics{};
    uint32_t cameo_required_houses=~0u;
    int voice_enter_aggressive=-1,voice_exit_aggressive=-1;
    std::vector<const TechnoTypeClass*> cameo_overrides,cameo_alternatives;
    bool low_deploy{},high_deploy{};
    std::vector<uint32_t> forbid;
};
bool LayerOption(const CCINIClass&,unsigned operation,int previous,int& result,const char* section="General");
bool ShareRound(const TypeView& carrier,const TypeView& passenger);
bool DecayRate(const TypeView&,int ammo,int& rate);
float DumpAmount(const TechnoTypeClass*,float available);
bool ExtendedUpgrade(const char* name);
bool AcceptUpgrade(const BuildingTypeClass&,const BuildingClass&,const HouseClass&,int decision);
bool ThroughRoof(const TechnoTypeClass*,bool native);
int AircraftPose(const AircraftClass&,const BuildingClass*,bool production,int fallback);
using PlacementArt=YR_PreviewV1;
struct PlacementGrid : YR_GridV1 {
    int Color(int state) const { return unsigned(state)<4 ? styles[state] : -1; }
    int Frame(bool wet,bool vacate,bool inRange,int count) const {
        const int index=(wet ? water : land)[vacate ? 0 : inRange ? 2 : 1];
        return unsigned(index)<unsigned(count) ? index : 0;
    }
};
const PlacementArt* PreviewArt(const BuildingTypeClass*);
const PlacementGrid* GridStyle();
using BuildingOptions=YR_BuildingPlanV1;
const BuildingOptions* BuildingPolicy(const BuildingTypeClass*);
// -1 keeps the native academy lists. Zero excludes and one admits.
int AcademyFilter(const BuildingTypeClass*,int country,const TechnoTypeClass&);
unsigned GateAxes(const BuildingTypeClass*);
bool DirectRally();
bool HasSecondaryRallyPoint(const BuildingTypeClass*);
bool JustHasRallyPoint(const BuildingTypeClass*);
int AirBarrierDelay();
void WatchOccupation(const CellClass&);
void CheckOccupation();
void ObstacleChanged(const BuildingClass&,Cell origin,bool removed);
bool CanDeployFire(const BuildingTypeClass*);
int TurretStage(const BuildingOptions&,int facing,bool low,int frame,uint64_t& state,int count);
bool ValidPresentation(uint64_t state);
int StartFacing(const BuildingOptions&,int previous);
bool RequiresExitLink(const BuildingTypeClass&);
int FactoryDirection(const BuildingTypeClass*);
int BibDirection(const BuildingTypeClass*);
int RowDirection(const BuildingTypeClass*);
Cell FactoryDoor(const BuildingClass&,Cell fallback);
bool AutoUpgrade(const BuildingTypeClass&);
struct InterceptGuard {
    int delay=1,weapon{},houses=4;
    int range[3]{},minimum[3]{};
    bool cylindrical{};
};
const InterceptGuard* Interceptor(const TechnoTypeClass*);
struct ImpactView {
    double above{},below=1.;
    int electric=1;
    int reverse{}; // PH_RESEARCH_*
    PH_DamageRulesV1 damage_rules{};
    PH_ImpactRulesV1 impact_rules{};
};
struct WeaponView {
    PH_FireRulesV1 fire_rules{};
};
struct OptionsView {
    bool show_selection_flash{};
    PH_DisplayOptionsV1 display_options{};
    PH_InputOptionsV1 input_options{};
};
struct TriggerView {
    PH_TriggerRulesV1 trigger_rules{};
};
struct AttachmentView {
    PH_AttachmentRulesV1 attachment_rules{};
};
struct DefenseView {
    PH_BindDefenseV1 bind_defense{};
};
void Begin(const YR_SidebarConfigV2&,YR_ListEntriesV1);
void Clear();
bool HaveWeapons();
bool HaveImpacts();
void BindType(const YR_SidebarConfigV2&,const TechnoTypeClass&);
void BindWeapon(const YR_SidebarConfigV2&,const char*,int32_t);
void BindImpact(const YR_SidebarConfigV2&,const char*);
const TypeView* Type(const TechnoTypeClass*);
const WeaponView* Weapon(int32_t index);
const ImpactView* Impact(const char* section);
const OptionsView* Options();
bool StopPlanningOnEnter();
double DamagedSpeed(const TechnoTypeClass*);
bool AmphibiousEnter(const TechnoTypeClass*);
bool SyncPassengerOwner(const TechnoTypeClass*,bool& revert);
bool IgnorePassengerRange(const TechnoTypeClass*);
bool SyncDockedOwner(const TechnoTypeClass*);
bool AllowWaterExit(const TechnoTypeClass*, bool& allowed);
bool AllowGrinding(const TechnoTypeClass*, bool own);
bool AllowWheel(const PH_InputOptionsV1&,bool tactical,bool forceMove,bool forceAttack,bool forceSelect);
bool FilterBox();
bool BuildingTypeSelectable();
bool LowSelection(const TechnoTypeClass*);
// One synchronous gesture. Include all selected techno types before testing
// individual orders. Only the uncommon >64 distinct forbid keys allocate.
class DeployGroup {
    bool priority{}, restrictions{};
    int rank=-1;
    uint64_t first{};
    std::vector<uint64_t> extra;
public:
    explicit DeployGroup(int count);
    bool Active() const { return priority || restrictions; }
    bool Prioritizes() const { return priority; }
    void Include(const TechnoTypeClass*,bool eligible=true);
    bool Allows(const TechnoTypeClass*) const;
};
int SelectionFlash();
bool AllowParticleAlpha(const char* particle,const char* warhead,int detail);
int BriefingTheme(int side);
int ParadropDelay(const TechnoTypeClass*,bool loaded);
bool CanDeployHarvester(const TechnoTypeClass*,bool dumping,bool carrying);
bool KeepProtection(const TechnoTypeClass*, bool forceShield);
const TriggerView* Trigger();
const AttachmentView* Attachment(const char* section);
const DefenseView* Defense(const char* section);
// Per-trigger overrides are evaluated only when binding that section.
bool ReadTrigger(const YR_SidebarConfigV2&,const char*,TriggerView&);
}
