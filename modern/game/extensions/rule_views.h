// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phobos_rule_views.h"

class TechnoTypeClass;
class BuildingTypeClass;
namespace GameExtensions::RuleViews {
// Game thread only. Cached values are borrowed through the next rules reset.
// A null view or absent field leaves the native value unchanged.
struct TypeView {
    PH_CombatRulesV1 combat_rules{};
    PH_LifeRulesV1 life_rules{};
    PH_MovementRulesV1 movement_rules{};
    PH_TransportRulesV1 transport_rules{};
    PH_MountRulesV1 mount_rules{};
    PH_SpawnRulesV1 spawn_rules{};
    PH_FacilityRulesV1 facility_rules{};
    int capture_x{}, capture_y{};
    PH_FactoryRulesV1 factory_rules{};
    PH_PlacementRulesV1 placement_rules{};
    BuildingTypeClass* deploy_land{};
    BuildingTypeClass* deploy_water{};
    PH_VisibilityRulesV1 visibility_rules{};
    PH_RelationRulesV1 relation_rules{};
    PH_EntryStyleV1 entry_style{};
};
struct ImpactView {
    PH_DamageRulesV1 damage_rules{};
    PH_ImpactRulesV1 impact_rules{};
};
struct WeaponView {
    PH_FireRulesV1 fire_rules{};
};
struct OptionsView {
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
const TriggerView* Trigger();
const AttachmentView* Attachment(const char* section);
const DefenseView* Defense(const char* section);
// Per-trigger overrides are evaluated only when binding that section.
bool ReadTrigger(const YR_SidebarConfigV2&,const char*,TriggerView&);
}
