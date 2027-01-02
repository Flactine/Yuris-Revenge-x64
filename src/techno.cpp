// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#ifdef YR_UNIT_GLB
#include "game/glb/rigid.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/ai_field_runtime.h"
#include "loco.h"
#include "jumpjet.h"
#include "game/extensions/ai_defense_prediction.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/factory_defense.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/pip_spacing.h"
#include "game/extensions/building_presentation.h"
#include "game/extensions/construction_cover.h"
#include "game/passenger_limbo.h"
#include "game/frame_cost.h"
#include "game/ecs/threat_query.h"
#if !defined(YR_ECS_THREAT_BASELINE) && !defined(YR_ECS_THREAT_PREVIOUS)
#define YR_ECS_THREAT_FILTER
#include "game/ecs/threat_candidate.h"
#endif
#include "game/extensions/extension_sidebar.h"
#include "game/extensions/health_bar.h"
#include "game/extensions/shields.h"
#include "game/extensions/shield_visuals.h"
#include "game/extensions/shield_break.h"
#include "game/extensions/optional_policies.h"
#include "game/extensions/target_effects.h"
#include "game/extensions/cargo_view.h"
#include "game/extensions/presentation_policy.h"
#include "game/extensions/factory_overlay.h"
#include "game/extensions/site.h"
#include "game/extensions/sw_sidebar.h"
#include "game/extensions/country_crew.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/slot_runtime.h"
#include "game/extensions/counter_geometry.h"
#include "game/extensions/garrison_runtime.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/atmosphere.h"
#include "game/extensions/unit_policy.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/sea_coverage.h"
#include "game/extensions/heading.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/unit_parts.h"
#include "game/extensions/carrier_deck.h"
#include "game/extensions/settlement_api.h"
#include "game/extensions/experience_growth.h"
#include <cmath>
#include "game/extensions/weapon_runtime.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/drop_crate.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/yrpp_b_native.h"
#include "bitfont.h"
#include "game/extensions/yrpp_b2_settled.inc"
#include "game/extensions/yrpp_b2_intent.inc"
#include "game/extensions/yrpp_b2_radar.inc"
#include "game/spawn.h"
#include "game/extensions/yrpp_b2_share.inc"
#include "game/extensions/yrpp_b2_advice.inc"
#include "game/extensions/yrpp_b2_marker.inc"
#include "game/extensions/yrpp_b_commands.h"
#include "game/common_scenario.h"
#include "game/common_house_sync.h"
#include "game/extensions/yrpp_a_part_shadow.h"
#include "game/extensions/yrpp_a_claims.h"
#include "game/extensions/type_updates.h"
#include "game/extensions/yrpp_a_spawn.h"
#include "game/extensions/yrpp_a_loss.h"
#include <optional>
#include <algorithm>
#include "game/ares_ui.h"
#include "game/shroud_changes.h"
#include "game/spysat_cells.h"
#include "game/ares_radar_jam.h"
#include "game/ares_status.h"
#include "game/ares_operator.h"
#endif
class PlanningTokenClass;
class TechnoClass;
PlanningTokenClass * __fastcall Planning_New_Token(TechnoClass * techno);
#include "ftimer.h"
#include "vectornorm.h"
#include "dialog.h"
#include "geometry.h"
#include "techno.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_emp.h"
#endif
#include "_bench.h"
#include "_convert.h"
#include "_keyboar.h"
#include "_map.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "aircraft.h"
#include "airctype.h"
#include "airstrike.h"
#include "anim.h"
#include "bench.h"
#include "blit.h"
#include "bomblist.h"
#include "bound.h"
#include "bsurface.h"
#include "building.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "blight.h"
#endif
#include "capmgr.h"
#include "builtype.h"
#include "bullet.h"
#include "bomb.h"
#include "bullettype.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "data.h"
#include "dbgprint.h"
#include "dialog.h"
#include "draw.h"
#include "dsurface.h"
#if defined(YR_X64_DX11)
#include "game/gpu_hud_shape.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include "game/ecs/progress_view.h"
#include "game/ecs/foreground_view.h"
#include "game/ecs/tactical_markers.h"
#include "game/draw_projection.h"
#include "game/render_actor.h"
#include "game/ecs/render_motion.h"
#include <memory>
#include <new>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/battle_view.h"
#include "game/ecs/health_view.h"
#if defined(YR_X64_DX11)
#include "game/ui_tutorial.h"
#endif
#include "game/render_links.h"
#include "game/ecs/pip_view.h"
#include "game/ecs/selection_view.h"
#endif
#include "_rect.h"
#include "ebolt.h"
#include "event.h"
#include "fog.h"
#include "globals.h"
#include "goptions.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "factory.h"
#include "game/engine_lifetime.h"
#include "game/engine_scenario.h"
#include "game/ecs/capture_exit.h"
#include "game/ecs/target_release.h"
#include "persistence/load_reference.h"
#include "persistence/reference_kind.h"
#include "game/engine_hit_watch.h"
#include "game/ecs/death_settlement.h"
#include "game/ecs/kill_experience.h"
#include "game/ecs/ammunition.h"
#include "game/ecs/weapon_range.h"
#include "game/ecs/projectile_launch.h"
#include "game/ecs/threat_score.h"
#include "game/common_orders.h"
#include "game/ecs/mission_targeting.h"
#include "game/ares_sw.h"
#endif
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "ipiggy.h"
#include "ion.h"
#include "isotile.h"
#include "isotype.h"
#include "language\language.h"
#include "laser.h"
#include "_logic.h"
#include "logic.h"
#include "lightcon.h"
#include "mono.h"
#include "overtype.h"
#include "notify.h"
#include "parasite.h"
#include "partsys.h"
#include "planning.h"
#include "psystype.h"
#include "queue.h"
#include "radbeam.h"
#include "revent.h"
#include "rules.h"
#include "scheme.h"
#include "session.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#if defined(YR_X64_DX11)
#include "game/pointer_sight.h"
#include "game/common_space.h"
#endif
#endif
#include "shapeset.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "stimer.h"
#include "sun.h"
#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#endif
#include "tactical.h"
#include "tag.h"
#include "team.h"
#include "techtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "tiberium.h"
#include "game/ares_power_overlay.h"
#include "game/common_draw.h"
#include "game/building_index.h"
#include "game/ares_ore.h"
#endif
#include "temporal.h"
#include "tracker.h"
#include "unit.h"
#include "unittype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "display/unit_projection.h"
#endif
#include "vanim.h"
#include "vein.h"
#include "voc.h"
#include "wpaudio/unit_voice.h"
#include "vox.h"
#include "voxdrsys.h"
#include "stbuffer.h"
#include "cast.h"
#undef LoadString
#include "stringtable.h"
#include "_voxel.h"
#include "voxlib.h"
#include "warhead.h"
#include "wave.h"
#include "weapon.h"
#include "bench.hh"
#include "tube.hh"
#include "trajhelp.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b3_death.inc"
#include "game/extensions/yrpp_b3_fire.inc"
#include "game/extensions/yrpp_b3_delay.inc"
#include "game/extensions/yrpp_b3_special.inc"
#include "game/extensions/yrpp_b3_art.inc"
#include "game/extensions/yrpp_b3_wreck.inc"
#include "game/extensions/yrpp_b3_rig.inc"
#include "game/extensions/yrpp_b3_slots.inc"
#include "game/extensions/yrpp_b3_combat.inc"
#include "game/frame_trace.h"
#include "game/extensions/tooltip_ui.h"
#include "game/extensions/control_session.h"
#include "game/extensions/achievement_combat.h"
#include "game/extensions/observation_runtime.inc"
double GameExtensions::Shield::HitArmor(TechnoClass& u,const WarheadTypeClass& wh,HouseClass* owner) {
	if (!u.House) return 1.;
	const double armor=u.House->GetArmorMultiplier(u.TClass)*u.ArmorBias*u.Effects.Armor*
		Obs::PAE::Armor(u,&wh,owner,Obs::PAE::ArmorQuery::Shield);
	return u.Has_Ability(ABILITY_STRONGER) ? armor*Rule->VeteranArmor : armor;
}
namespace GameExtensions::Battle {
#include "game/extensions/target_effects.inc"
int TemporalStep(const TechnoClass& source,const TechnoClass& t,const WeaponTypeClass& weapon,
    int slot,int base) noexcept {
    const auto* wh=weapon.WarheadPtr;
    if (!wh || !Rule || !source.House || !t.House || !source.IsActive || !t.IsActive ||
        t.IsInLimbo || t.DestructionSettled || t.Strength<=0 || !t.TClass || !source.TClass) return base;
    auto e=Native(YR_B_TEMPORAL_STEP,0,source.House,&source,&t);
    if (!e.actor.registration || !e.target.registration) return base;
    e.type_index=wh->Fetch_ID();
    e.instance=weapon.Fetch_ID();
    e.kind=slot;
    auto& h=e.data.hit_policy;
    h.warhead=wh->Name();
    h.amount=base;
    h.armor=t.TClass->Armor;
    h.verses=wh->Versus(t.TClass->Armor);
    h.victim=HouseKey(t.House);
    const int flags=Reduce(e,0,YR_B_WARP_MULTIPLIERS|YR_B_WARP_VERSUS);
    if (!flags) return base;
    double armor=1.;
    int amount=base;
    if (flags&YR_B_WARP_MULTIPLIERS) {
        double attack=PayloadFactor(source);
        armor=t.House->GetArmorMultiplier(t.Techno_Type_Class())*t.ArmorBias*t.Effects.Armor*
            GameExtensions::Obs::PAE::Stats(t).armor;
        if (source.Has_Ability(ABILITY_FIREPOWER)) attack*=Rule->VeteranCombat;
        if (t.Has_Ability(ABILITY_STRONGER)) armor*=Rule->VeteranArmor;
        if (!(armor>0.) || !std::isfinite(armor) || !(attack>=0.) || attack*base>INT_MAX) return base;
        amount=int(attack*base);
    }
    if (amount && (flags&YR_B_WARP_VERSUS)) {
        if (t.Fetch_RTTI()==RTTI_INFANTRY) {
            const auto& inf=static_cast<const InfantryClass&>(t);
            if (inf.IsDeployed()) amount=wh->Deployed_Damage(amount);
            else if (inf.IsProne) {
                const double value=amount*wh->ProneDamage;
                if (!(value>=0. && value<=INT_MAX)) return base;
                amount=int(value);
            }
        }
        amount=EstimateDamage(amount,wh,t,0);
    }
    const double step=amount/armor;
    return step>=0. && step<=INT_MAX ? int(step) : base;
}
bool SplitEffectsAllow(const TechnoClass* u,AbstractClass* target,const WeaponTypeClass& weapon) noexcept {
    return GameExtensions::Obs::PAE::EffectsAllow(u,target,weapon);
}
double PayloadFactor(const TechnoClass& t) noexcept {
    return t.House ? t.House->FirepowerBias * t.FirepowerBias * t.Effects.Firepower *
        GameExtensions::Obs::PAE::Stats(t).firepower : 0.0;
}
}
#include "game/extensions/weapon_behavior.inc"
namespace GameExtensions::Directional {
static DamageResult Resolve(const Shot* shot,int incoming,TechnoClass& target,const WarheadTypeClass* wh,
	int amount,int distance,bool forced,int receipt,Battle::HitDecision scale)
{
	DamageResult out{amount};
	if (!receipt || forced || !wh || target.Fetch_RTTI()!=RTTI_UNIT ||
		unsigned(distance)>64 || unsigned(incoming)>65535 || !RulesActive()) return out;
	const auto* policy=Service();
	if (!policy || !policy->directional(wh->Name())) return out;
	const auto* type=target.Techno_Type_Class()->Name();
	const int facing=target.PrimaryFacing.Current().As_Int() & 65535;
	// Hooks.ReceiveDamage.cpp:61-114 combines all factors before truncation.
	const auto* extension=Policies::Tail<YR_DirectionalFactorV1>(YR_DIRECTIONAL_ARMOR_SERVICE);
	if (extension && extension->factor) {
		const double factor=extension->factor(type,wh->Name(),facing,incoming);
		if (factor!=1.) {
			scale.factor*=factor;
			scale.keepOne=scale.keepZero=true;
			out.amount=scale.Scale(receipt);
		}
	} else out.amount=policy->damage(type,wh->Name(),facing,incoming,amount);
	if (!shot || shot->reflected || amount<0 || !Counters::Active(YR_CT_REFLECT)) return out;
	out.incoming=incoming;
	if (const auto* weapon=shot->weapon; weapon && weapon->WarheadPtr==wh) {
		const auto& ids=Obs::weaponIDs;
		const auto it=ids.find(weapon->Name());
		if (it!=ids.end() && unsigned(it->second)<unsigned(Weapons.Count()) && Weapons[it->second]==weapon)
			out.weapon=it->second;
	}
	return out;
}
DamageResult Apply(const Shot* shot,TechnoClass& target,const WarheadTypeClass* wh,int amount,int distance,bool forced)
{
	return Resolve(shot,shot ? shot->incoming : -1,target,wh,amount,distance,forced,amount,{});
}
}

int GameExtensions::Counters::FindWeapon(const char* name)
{
    const auto it=Obs::weaponIDs.find(name);
    return it==Obs::weaponIDs.end() ? -1 : it->second;
}
bool GameExtensions::Counters::ReturnShot(TechnoClass& unit,TechnoClass& attacker,int index,int damage)
{
    if (Obs::Borrow::current || unsigned(index)>=unsigned(Weapons.Count())) return true;
    auto* gun=Weapons[index];
    auto* data=unit.Get_Class_Weapon_Data(0);
    if (!gun || !data || !gun->Bullet || gun->Burst<=0 || gun->Spawner || gun->Suicide || gun->LimboLaunch ||
        gun->DiskLaser || gun->DrainWeapon || gun->Abductor) return true;
    const auto* wh=gun->WarheadPtr;
    if (!wh || wh->Temporal || wh->Parasite || wh->MindControl || wh->IvanBomb) return true;
    Obs::Borrow scope(unit,0,*data,gun);
    scope.extra=scope.reflected=true;
    scope.power=damage;
    if (unit.TechnoClass::Can_Fire(&attacker,0,true)!=FIRE_OK || !unit.In_Range(&attacker,0)) return true;
    Obs::Book::Round round{};
    return Obs::BurstTick(unit,scope,round,&attacker)>=0;
}
#endif
#if defined(YR_X64_DX11)
#include "display/bloom_settings.h"
#include "display/water_settings.h"
#include "display/dx11_voxel_raster.h"
#include "game/gpu_sprite_batch.h"
#include "game/actor_submit.h"
#include "game/progress_submit.h"
#include "game/building_shadow.h"
#include "display/render_pass.h"
#include "display/lighting_controls.h"
#include "game/world_voxel_projection.h"
#include "game/voxel_shadow.h"
#include "motlib.h"
#endif

// SYNTHETIC: GAMEMD 0x006F28A0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x006F28D0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006F28F0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006F2910 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006F2930 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006F2950 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006F2970 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006F29B0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006F29E0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006F2A10 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006F2A40 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006F2A50 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006F2A70 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006F2A90 SYMBOL
// _$E41



// SYNTHETIC: GAMEMD 0x006F2AB0 SYMBOL
// _$E275
// SYNTHETIC: GAMEMD 0x006F2AD0 SYMBOL
// _$E272
CDTimerClass<FrameTimerClass> TechnoClass::ActionLineTimer;

// FUNCTION: GAMEMD 0x006F2AF0
// FUNCTION: GAMEMD 0x006F2B20
CDTimerClass<SystemTimerClass> TechnoClass::TalkBubbleTimer;

// FUNCTION: GAMEMD 0x006F2B40
TechnoClass::TechnoClass(HouseClass * house) :
	BASECLASS(),
	Flashing(),
	Animation(),
	Cargo(),
	YR_RAW_LINK(Transporter)(NULL),
	LastFireBulletFrame(-100),
	CurrentTurretNumber(-1),
	unknown_int_128(-1),
	YR_RAW_LINK(BehindAnim)(NULL),
	YR_RAW_LINK(DeployAnim)(NULL),
	InAir(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR_RAW_LINK(MobileLight)(nullptr),
	InitialPayloadApplied(false),
	CrateCloakable(false), HiddenTick(HiddenRole::None), CounterData(nullptr),
	AutoDeathSince(-1), AutoDeathType(-1), SpawnParent(-1), SpawnSlot(-1), SpawnDelay(-1), SpawnRounds(0), SpawnMask(0), SquadHead(-1), SquadNext(-1), SquadPlan(-1), YR_RAW_LINK(SquadMarker)(nullptr),
#endif
	CurrentWeaponNumber(0),
	CurrentRanking(-1),
	CurrentGattlingStage(0),
	GattlingValue(0),
	TurretAnimFrame(0),
	Veterancy(),
	ArmorBias(1),
	FirepowerBias(1),
	IdleTimer(0),
	RadarFlashTimer(0),
	TargetingTimer(45),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ExtraThreatLastPoint(0,0,0), ExtraThreatLostTick(0),
	ExtraThreatLastValid(false), ExtraThreatLastEmpty(false),
#endif
	IronCurtainTimer(0),
	IronTintTimer(0),
	IronTintStage(10),
	AirstrikeTimer(0),
	AirstrikeTintTimer(0),
	ForceShielded(0),
	Deactivated(false),
	YR_RAW_LINK(DrainTarget)(NULL),
	YR_RAW_LINK(DrainingMe)(NULL),
	YR_RAW_LINK(DrainAnim)(NULL),
	Disguised(false),
	DisguiseCreationFrame(0),
	InfantryBlinkTimer(0),
	DisguiseBlinkTimer(0),
	UnlimboingInfantry(false),
	ReloadTimer(0),
	RadarPos(0, 0),
	SpiedBy(0),
	Group(-1),
	YR_RAW_LINK(ArchivedTarget)(NULL),
	YR_RAW_LINK(House)(house),
	Cloak(UNCLOAKED),
	CloakingDevice(),
	CloakDelay(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SonarLock(0), WeaponLock(0), SelfHealDelay(0),
#endif
	WarpFactor(0),
	unknown_bool_250(false),
	LastSightCoords(COORD_NONE),
	LastSightRange(0),
	LastSightHeight(0),
	GapSuperCharged(false),
	GeneratingGap(false),
	GapRadius(0),
	BeingWarpedOut(false),
	WarpingOut(false),
	unknown_bool_272(false),
	YR_RAW_LINK(TemporalImUsing)(NULL),
	TemporalTargetingMe(NULL),
	IsImmobilized(false),
	unknown_280(0),
	ChronoLockRemaining(0),
	ChronoDestCoords(COORD_NONE),
	YR_RAW_LINK(Airstrike)(NULL),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	IncomingAirstrike(nullptr),
#endif
	Berzerk(false),
	BerzerkDurationLeft(0),
	SprayOffsetIndex(0),
	Uncrushable(false),
	YR_RAW_LINK(DirectRockerLinkedUnit)(NULL),
	YR_RAW_LINK(LocomotorTarget)(NULL),
	YR_RAW_LINK(LocomotorSource)(NULL),
	YR_RAW_LINK(TarCom)(NULL),
	YR_RAW_LINK(SuspendedTarCom)(NULL),
	YR_RAW_LINK(CaptureManager)(NULL),
	YR_RAW_LINK(MindControlledBy)(NULL),
	MindControlledByAUnit(false),
	YR_RAW_LINK(MindControlRingAnim)(NULL),
	MindControlledByHouse(NULL),
	YR_RAW_LINK(SpawnManager)(NULL),
	YR_RAW_LINK(SpawnOwner)(NULL),
	SlaveManager(NULL),
	SlaveOwner(NULL),
	OriginallyOwnedByHouse(NULL),
	YR_RAW_LINK(BunkerLinkedItem)(NULL),
	PitchAngle(0),
	Arm(0),
	ChargeTurretDelay(0),
	Ammo(-1),
	PurchasePrice(0),
	YR_RAW_LINK(Wave)(NULL),
	AngleRotatedSideways(0),
	AngleRotatedForwards(0),
	RockingSidewaysPerFrame(0),
	RockingForwardsPerFrame(0),
	YR_RAW_LINK(EnteredByInfType)(INFANTRY_NONE),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HijackerHouse(nullptr), PassengerOriginalHouse(nullptr), HijackerHealth(0), HijackerVeterancy(0),
#endif
	Storage(),
	Door(),
	BarrelPitch(3),
	PrimaryFacing(),
	SecondaryFacing(),
	BurstIndex(0),
	TargetingLaserTimer(0),
	SinkingYOffset(0),
	CountedAsOwned(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BountyAwarded(false), DestructionSettled(false), IsWreckage(false), WreckPrepared(false), WreckPlan{}, StanceOverride(0), StanceActive(0), DropCrateOverride(-2),
	DriverKilled(false), SurvivorsDone(false),
	OperatorDeactivated(false), PowerDeactivated(false), Effects{nullptr, 1, 1, 1, 1, false},
	Observations(nullptr),
	ShieldProfile(0), ShieldOverride(0), ShieldAnimation(0), ShieldData{},
#endif
	IsSinking(false),
	WasSinkingAlready(false),
	IsNeedingRescue(false),
	IsUseless(false),
	IsTickedOff(false),
	IsCloakable(false),
	IsLeader(false),
	IsALoaner(false),
	IsInPlayfield(false),
	TurretRecoil(),
	BarrelRecoil(),
	IsTethered(false),
	IsAlternativeTether(false),
	IsOwnedByPlayer(false),
	IsDiscoveredByPlayer(false),
	IsDiscoveredByComputer(false),
	IsALemon(false),
	UnusedCooldown(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CanCloakDuringRearm(false),
#else
	Unused1(false),
#endif
	SightIncrease(0),
	IsTeamRecruitable(true),
	IsAutocreateRecruitable(true),
	IsRadarTracked(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	LastSensorContact(DETECTED_NONE),
#endif
	IsInTransport(false),
	IsCrashing(false),
	WasCrashingAlready(false),
	IsBeingManipulated(false),
	YR_RAW_LINK(BeingManipulatedBy)(NULL),
	ChronoWarpedByHouse(NULL),
	IsOnPatrol(false),
	IsMouseHovering(false),
	ShouldBeReselectOnUnlimbo(false),
	OldTeam(NULL),
	CountedAsOwnedSpecial(false),
	Absorbed(false),
	IsOnWaypointPatrol(false),
	unknown_43C(0),
	CurrentTargetThreatValues(0, 0),
	CurrentTargets(0, 0),
	AttackedTargets(0, 0),
	IsTurretRotateSoundPlaying(1),
	TurretIsRotating(0),
	IsGattlingSoundPlaying(false),
	unknown_4BC(0),
	IsUnusedGattlingSoundPlaying(false),
	unknown_4D8(0),
	unknown_bool_4F8(false),
	unknown_4FC(::Frame),
	YR_RAW_LINK(QueueUpToEnter)(NULL),
	EMPLockRemaining(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR_RAW_LINK(EMPAnim)(nullptr), EMPDeactivated(false), EMPWasHarvesting(false),
#endif
	FiringRadBeam(NULL),
	PlanningToken(NULL),
	Disguise(NULL),
	DisguisedAsHouse(NULL)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShieldData.Initialize();
#endif
	TurretRotateSoundController.Init();
	GattlingSoundController.Init();
	UnusedGattlingSoundController.Init();
	QueuedVoiceSoundController.Init();
	QueuedVoiceIndex = -1;
	PlayingVoiceIndex = -1;
#if defined(YR_X64_DX11)
	if (Technos.Add(this)) YR::ECS::TacticalMarkers::Appended(Technos.Count() - 1, this);
#else
	Technos.Add(this);
#endif
	HousePtrTracker.Add(this);
	AbstractFlags |= 1;
	InitialOwner = house;
	for (int i = 0; i < 8; i++) {
		YR_RAW_LINK(ParticleSystems)[i] = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (NativeSave::constructingTechno) {
		SoundRandomSeed = 0;
	} else {
		SoundRandomSeed = Scen->RandomNumber();
		Create_ID();
	}
#else
	SoundRandomSeed = Scen->RandomNumber();
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
template<class T>
HRESULT CreateLoadTarget(IUnknown *outer, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = nullptr;
	if (outer) return CLASS_E_NOAGGREGATION;
	// Keep the ordinary list/tracker registrations. Identity, RNG and
	// creation notifications belong only to newly spawned game objects.
	struct Allocation {
		bool previous = NativeSave::constructingTechno;
		Allocation() { NativeSave::constructingTechno = true; }
		~Allocation() { NativeSave::constructingTechno = previous; }
	};
	T *object;
	try {
		Allocation allocating;
		object = new T();
	} catch (const std::bad_alloc &) {
		return E_OUTOFMEMORY;
	}
	if (!object) return E_OUTOFMEMORY;
	const HRESULT result = object->QueryInterface(iid, out);
	if (FAILED(result)) delete object;
	else ObjectLinks::Restoring(object, true);
	return result;
}
}

template<> HRESULT STDMETHODCALLTYPE TClassFactory<BuildingClass>::CreateInstance(IUnknown *outer, REFIID iid, void **out)
{
	return CreateLoadTarget<BuildingClass>(outer, iid, out);
}
template<> HRESULT STDMETHODCALLTYPE TClassFactory<UnitClass>::CreateInstance(IUnknown *outer, REFIID iid, void **out)
{
	return CreateLoadTarget<UnitClass>(outer, iid, out);
}
template<> HRESULT STDMETHODCALLTYPE TClassFactory<InfantryClass>::CreateInstance(IUnknown *outer, REFIID iid, void **out)
{
	return CreateLoadTarget<InfantryClass>(outer, iid, out);
}
template<> HRESULT STDMETHODCALLTYPE TClassFactory<AircraftClass>::CreateInstance(IUnknown *outer, REFIID iid, void **out)
{
	return CreateLoadTarget<AircraftClass>(outer, iid, out);
}
template<> HRESULT STDMETHODCALLTYPE TClassFactory<HouseClass>::CreateInstance(IUnknown *outer, REFIID iid, void **out)
{
	return CreateLoadTarget<HouseClass>(outer, iid, out);
}
template<> HRESULT STDMETHODCALLTYPE TClassFactory<FactoryClass>::CreateInstance(IUnknown *outer, REFIID iid, void **out)
{
	return CreateLoadTarget<FactoryClass>(outer, iid, out);
}
#endif

// FUNCTION: GAMEMD 0x006F3270
TechnoTypeClass const * TechnoClass::Techno_Type_Class(void) const
{
	return((TechnoTypeClass const *)Class_Of());
}

// FUNCTION: GAMEMD 0x006F3280
bool TechnoClass::Can_Scatter(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Modules::scatterActive || GameExtensions::Units::Parts::Linked(*this)) {
		bool occupies=false;
		if (GameExtensions::Modules::ScatterParent(*this,occupies)) return false;
	}
#endif
	if (Mission != MISSION_SLEEP && Mission != MISSION_STICKY && Mission != MISSION_UNLOAD && !TClass->IsTrain) {
		return(true);
	}

	return(false);
}

// FUNCTION: GAMEMD 0x006F32D0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool Planning_Active(void);
#include "game/yrpp_b2_share.inc"
#endif
bool TechnoClass::Is_Players_Army(void) const
{
	if (Strength <= 0) {
		return(false);
	}
	if (IsInLimbo || !IsInPlayfield) {
		return(false);
	}
	if (RTTI == RTTI_BUILDING) {
		return(false);
	}
	if (!IsDiscoveredByPlayer) {
		return(false);
	}
	if (!TClass->IsSelectable) {
		return(false);
	}
	if (!House->Is_Player_Control()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return GameExtensions::Battle::SharedOrders::Local(this);
#else
		return(false);
#endif
	}
	return(true);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Trees are objects, but their weapon selection and fire permissions use
// the terrain under them just like an order targeting the cell itself.
static const CellClass* Weapon_Point_Cell(const AbstractClass* target)
{
	switch (target->Fetch_RTTI()) {
	case RTTI_CELL: return static_cast<const CellClass*>(target);
	case RTTI_TERRAIN: return static_cast<const ObjectClass*>(target)->Get_Cell_Ptr();
	default: return nullptr;
	}
}

static bool Naval_Weapon_Cell(const CellClass& cell)
{
	const auto land = cell.Land_Type();
	return land == LAND_WATER || land == LAND_BEACH;
}
#endif

// FUNCTION: GAMEMD 0x006F3330
int TechnoClass::What_Weapon_Should_I_Use(AbstractClass * target) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (InOpenToppedTransport) {
		const int slot=GameExtensions::Units::PayloadSlot(*this);
		if (slot>=0) return slot;
	}
    if (target && !target->Is_Techno() && GameExtensions::Battle::Enabled(YR_B_WEAPON_POINT)) {
        const int slot=GameExtensions::Battle::PointWeapon(*this,*target);
        if (slot>=0) return slot;
    }
    if (target && target->Is_Techno() && GameExtensions::Battle::Enabled(YR_B_WEAPON)) {
        const int slot=GameExtensions::Battle::Target(YR_B_WEAPON,this,static_cast<TechnoClass*>(target),
            -1,0,TechnoTypeClass::MAX_WEAPONS-1);
        if (unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot)) {
            const auto* data=Get_Class_Weapon_Data(slot);
            if (data && data->Weapon) return slot;
        }
    }
	const auto *ammoType = TClass;
	if (target && target->Fetch_RTTI()==RTTI_BULLET && ammoType) {
		if (auto* api=GameExtensions::Obs::Interception()) {
			const int index=api->weapon(ammoType->Name());
			if (unsigned(index)<TechnoTypeClass::MAX_WEAPONS) {
				const auto* slot=Get_Class_Weapon_Data(index);
				if (slot && slot->Weapon) return index;
			}
		}
	}
	// The original distance policy runs at selection entry for Techno
	// targets only. Ground/terrain, invalid slots and missing weapons
	// retain the complete native path, including low-ammo selection.
	if (target && target->Is_Techno()) {
		const auto *policy = GameExtensions::WeaponPolicy::ForType(ammoType->Name());
		if (policy && unsigned(policy->switch_slot) <= 1) {
			const auto *api = GameExtensions::WeaponPolicy::Service();
			if (api && api->select_slot) {
				const Coord from = Center_Coord(), to = target->Center_Coord();
				const int slot = api->select_slot(policy, from.X, from.Y, to.X, to.Y);
				if (unsigned(slot) <= 1) {
					const auto *data = Get_Class_Weapon_Data(slot);
					if (data && data->Weapon) return slot;
				}
			}
		}
	}
	const int lowAmmo = ammoType->LowAmmoSlot(Ammo);
	if (lowAmmo >= 0 && YR::ECS::WeaponAt(*this, lowAmmo)) return lowAmmo;
	bool inwater;
	if (ammoType->HasMultipleTurrets() && !ammoType->IsGattling) {
#else
	bool inwater;
	if (TClass->HasMultipleTurrets() && !TClass->IsGattling) {
#endif
		return(CurrentWeaponNumber == -1 ? 0 : CurrentWeaponNumber);
	}

	if (CanOccupyFire()) {
		return(0);
	}

	WeaponTypeClass const * secondary = SecondaryWeapon;
	if (secondary == NULL) {
		return(0);
	}
	WeaponTypeClass const * primary = PrimaryWeapon;
	if (primary == NULL) {
		return(0);
	}
	if (secondary->NeverUse) {
		return(0);
	}
	if (target == NULL) {
		return(0);
	}

	if (InOpenToppedTransport && TClass->OpenTransportWeapon != -1) {
		return(TClass->OpenTransportWeapon);
	}

	TechnoClass * techno = (target->AbstractFlags & 1) ? (TechnoClass *)target : NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Check weapon-specific attached effects when choosing the pair, not
	// just after selection in Can_Fire. A missing mark may require the
	// other gun in the current stage even if its armor and AA flags match.
	const auto selectable = [&](const WeaponTypeClass& w, int slot) {
		return (!GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE) ||
			GameExtensions::Battle::Special::Allowed(*this,target,w,slot,false)) &&
			(!techno || GameExtensions::Obs::PAE::EffectsAllow(this,techno,w));
	};
    if (target->Fetch_RTTI()==RTTI_CELL) {
        const auto* cell=static_cast<const CellClass*>(target);
        const auto* wall=cell->Overlay!=OVERLAY_NONE ? OverlayTypes[cell->Overlay] : nullptr;
        if (wall && wall->IsWall) {
            const int policy=GameExtensions::Battle::Special::RuleValue(*this,YR_B_COMBAT_WALL_SELECT,0,0,2,target);
            if (policy) {
                const int first=TClass->IsGattling ? CurrentGattlingStage*2 : 0;
                const auto* p=Get_Class_Weapon_Data(first);
                const auto* q=Get_Class_Weapon_Data(first+1);
                const auto destroys=[&](const WeaponTypeClass* w) {
                    return w && w->WarheadPtr && (w->WarheadPtr->IsWallDestroyer ||
                        (w->WarheadPtr->IsWoodDestroyer && wall->Armor==ARMOR_WOOD));
                };
                const bool allowed=p && p->Weapon && GameExtensions::Battle::Special::Allowed(*this,target,*p->Weapon,first,false);
                if ((!allowed || !destroys(p ? p->Weapon : nullptr)) && q && destroys(q->Weapon) &&
                    (policy==1 || !allowed) && GameExtensions::Battle::Special::Allowed(*this,target,*q->Weapon,first+1,false))
                    return first+1;
                return first;
            }
        }
    }
#endif
	if (TClass->IsGattling) {
		int stage = CurrentGattlingStage;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Resolve the current stage, not the first pair's AA and armor flags.
		if (unsigned(stage) >= TechnoTypeClass::MAX_WEAPONS / 2) return 0;
		const int first = stage * 2;
		if (stage) {
			const auto* a = Get_Class_Weapon_Data(first);
			primary = a ? a->Weapon : nullptr;
			const auto* b = Get_Class_Weapon_Data(first + 1);
			secondary = b ? b->Weapon : nullptr;
		}
		if (!primary) return secondary ? first + 1 : 0;
		if (!secondary || secondary->NeverUse) return first;
		if (!techno) {
			if (TClass->NavalTargeting == 7 || TClass->LandTargeting == 2) {
				const auto* cell = Weapon_Point_Cell(target);
				if (cell && !Naval_Weapon_Cell(*cell)) return first + 1;
			}
			return first;
		}
		const bool airborne = techno->In_Air();
		const auto eligible = [&](const WeaponTypeClass& w, int slot) {
			return w.Bullet && w.WarheadPtr && (!airborne || w.Bullet->IsAntiAircraft)
				&& (techno->Layer!=LAYER_UNDERGROUND || GameExtensions::Battle::BelowAllowed(*this,*techno,&w))
				&& w.WarheadPtr->Versus(ArmorType(GameExtensions::Shield::Armor(*techno,w.WarheadPtr))) != 0.0
				&& selectable(w, slot);
		};
		if (!eligible(*secondary, first + 1)) return first;
		if (!airborne && !techno->IsOnBridge && Naval_Weapon_Cell(*techno->Get_Cell_Ptr()))
			return SelectNavalTargeting(target) == 1 ? first + 1 : first;
		if (!eligible(*primary, first) || TClass->LandTargeting == 2) return first + 1;
		return first;
#else
		if (secondary->Bullet->IsAntiAircraft && techno != NULL && techno->In_Air()) {
			return(stage * 2 + 1);
		}
		return(stage * 2);
#endif
	}

	if (secondary->WarheadPtr->Airstrike) {
		if (target->RTTI == RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Special::RuleValue(*this,5,As_Building(target)->Class->CanC4,0,1,target,secondary,1)) {
#else
			if (As_Building(target)->Class->CanC4) {
#endif
				if (!As_Building(target)->TClass->ResourceDestination) {
					goto success;
				}
				if (!As_Building(target)->TClass->ResourceGatherer) {
					return(1);
				}
			}
		}
		return(0);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (techno && (techno->BunkerLinkedItem || techno->RTTI == RTTI_BUILDING)) {
		if (primary->WarheadPtr->IsLocomotor) return 1;
		if (secondary->WarheadPtr->IsLocomotor) return 0;
	}
#else
	if (primary->WarheadPtr->IsLocomotor && techno != NULL && techno->RTTI == RTTI_BUILDING) {
		return(1);
	}
#endif

	if (secondary->DrainWeapon && techno != NULL && techno->TClass->Drainable && DrainTarget == NULL && !House->Is_Ally(techno)) {
		return(1);
	}

	if (secondary->AreaFire && Mission == MISSION_UNLOAD) {
		return(1);
	}

	if (RTTI == RTTI_BUILDING && ((BuildingClass *)this)->IsOverpowered) {
		return(1);
	}

	if (target->RTTI == RTTI_BUILDING && House->CanOverpower(target) && secondary->WarheadPtr->ElectricAssault && ((BuildingClass *)target)->Class->Overpowerable) {
		return(1);
	}

	if (RTTI == RTTI_AIRCRAFT && ((AircraftClass *)this)->IsKamikaze) {
		return(1);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Forced choices retain priority; ordinary fallback respects both filters.
	if (!selectable(*secondary, 1)) return 0;
	if (!selectable(*primary, 0)) return 1;
	if (!GameExtensions::Battle::AllowFallback(*this,*target,*primary,*secondary)) return 0;
	if (!techno && (TClass->NavalTargeting == 7 || TClass->LandTargeting == 2)) {
		const auto* cell = Weapon_Point_Cell(target);
		if (cell && !Naval_Weapon_Cell(*cell)) return 1;
	}
#endif
	if (target->RTTI == RTTI_CELL) {
		CellClass * cell = (CellClass *)target;
		bool proceed = true;
		if (cell->Land_Type() == LAND_WATER || !cell->On_Ground()) {
			proceed = cell->IsUnderBridge && TClass->Naval;
		}
		if (proceed && !cell->In_Air() && TClass->LandTargeting == 2) {
			return(1);
		}
	}

	if (techno != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			int primaryArmor=int(techno->TClass->Armor);
			if (GameExtensions::Shield::TargetArmor(*techno,*primary->WarheadPtr,primaryArmor) &&
				primary->WarheadPtr->Versus(ArmorType(primaryArmor))==0.) return 1;
		}
		if (secondary->WarheadPtr->Versus(ArmorType(GameExtensions::Shield::Armor(*techno,secondary->WarheadPtr))) == 0.0) {
#else
		if (secondary->WarheadPtr->Modifier[techno->TClass->Armor] == 0.0) {
#endif
			return(0);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (primary->WarheadPtr->Versus(ArmorType(GameExtensions::Shield::Armor(*techno,primary->WarheadPtr))) == 0.0) {
#else
		if (primary->WarheadPtr->Modifier[techno->TClass->Armor] == 0.0) {
#endif
			return(1);
		}
#ifdef YR_ECS_THREAT_FILTER
		inwater = YR::ECS::WaterOrBeach(*techno->Get_Cell_Ptr());
#else
		inwater = techno->Get_Cell_Ptr()->Land_Type() == LAND_WATER || techno->Get_Cell_Ptr()->Land_Type() == LAND_BEACH;
#endif
		if (techno->In_Air()) {
			inwater = false;
		}
		if (!techno->IsOnBridge && inwater) {
			int result = SelectNavalTargeting(target);
			if (result == -1) {
				result = 0;
			}
			return(result);
		}
		if (!techno->In_Air() && TClass->LandTargeting == 2) {
			return(1);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (secondary->Bullet->IsAntiAircraft && !primary->Bullet->IsAntiAircraft) {
#else
		if (secondary->Bullet->IsAntiAircraft) {
#endif
			if (techno->In_Air()) {
success:
				return(1);
			}
		}
		return(0);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x006F3820
int TechnoClass::SelectNavalTargeting(AbstractClass * target) const
{
	if (target == NULL) goto none;
	if (!(target->AbstractFlags & 1)) {
none:
		return(-1);
	}
	TechnoClass * techno = (TechnoClass *)target;
	unsigned char underwater = techno->TClass->Underwater;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (underwater && GameExtensions::Sea::Unified(*techno)) {
		// Only the actual water layer changes target class. Sonar only grants sight.
		if (!GameExtensions::Sea::Submerged(*techno)) underwater=0;
		else {
			const int mode=TClass->NavalTargeting;
			if (!GameExtensions::Sea::Visible(*techno,House)) return -1;
			const bool second=GameExtensions::Sea::PreferSecondary(*techno,mode);
			if (second && GameExtensions::Sea::Allows(SecondaryWeapon,mode)) return 1;
			if (GameExtensions::Sea::Allows(PrimaryWeapon,mode,!second)) return 0;
			return !second && GameExtensions::Sea::Allows(SecondaryWeapon,mode,mode==0 || mode==5 || mode==7) ? 1 : -1;
		}
	}
	if (underwater && techno->Fetch_RTTI()==RTTI_UNIT &&
		(TClass->NavalTargeting==0 || TClass->NavalTargeting==5 || TClass->NavalTargeting==7)) {
		const auto* dive=GameExtensions::Units::Traits(techno->TClass->Name());
		const auto* api=GameExtensions::Units::Policy();
		if (dive && (dive->flags&YR_DIVE_ENABLE) && api && api->naval) {
			if (dive->dive_depth ? !static_cast<UnitClass*>(techno)->DiveDepth : int(techno->CloakDelay)>0) return 0;
			if (PrimaryWeapon && api->naval(PrimaryWeapon->Name(),TClass->NavalTargeting)) return 0;
			if (SecondaryWeapon && api->naval(SecondaryWeapon->Name(),TClass->NavalTargeting)) return 1;
			return -1;
		}
	}
#endif
	bool organic = techno->TClass->Organic;
	bool hover = techno->TClass->Speed == SPEED_HOVER;
	bool unnatural = techno->TClass->Unnatural;

	switch (TClass->NavalTargeting) {
		case 0:
			if (underwater && techno->Cloak != 0) {
				return(-1);
			}
			break;

		case 1:
			return(underwater != 0);

		case 2:
			return(underwater ? 0 : -1);

		case 3:
			if (organic || unnatural) {
				return(1);
			}
			break;

		case 4:
			if (!hover && !organic) {
				return(1);
			}
			break;

		case 6:
			return(-1);
		case 7:
			return(0);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x006F3950
int TechnoClass::How_Many_Survivors(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (TClass->PilotCount >= 0) return TClass->PilotCount;
#endif
	if (TClass->IsCrew) {
		return(1);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x006F3970
int TechnoClass::Combat_Damage(int which) const
{
	int value = 0;

	if (which == -1) {
		int divisor = 0;
		if (Has_Turret_Weapons() && !Techno_Type_Class()->IsGattling) {
			WeaponDataStruct const * wdata = Get_Class_Weapon_Data(CurrentWeaponNumber);
			if (wdata == NULL) {
				return(0);
			}
			WeaponTypeClass const * weapon = wdata->Weapon;
			if (weapon == NULL) {
				return(0);
			}
			value += weapon->Attack;
			value += weapon->AmbientDamage;
			divisor = 1;
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && !defined(YR_ECS_THREAT_BASELINE)
			// Read a virtual slot before the next one replaces its borrowed data.
			// Some combat providers expose only the primary bank.
			if (auto const* primary = YR::ECS::WeaponAt(*this,0)) {
				value += primary->Attack;
				value += primary->AmbientDamage;
				divisor = 1;
			}
			if (auto const* secondary = YR::ECS::WeaponAt(*this,1)) {
				value += secondary->Attack;
				value += secondary->AmbientDamage;
				divisor += 1;
			}
#else
			if (PrimaryWeapon != NULL) {
				value += PrimaryWeapon->Attack;
				value += PrimaryWeapon->AmbientDamage;
				divisor = 1;
			}
			if (SecondaryWeapon != NULL) {
				value += SecondaryWeapon->Attack;
				value += SecondaryWeapon->AmbientDamage;
				divisor += 1;
			}
#endif
		}
		if (divisor > 0) {
			return(value / divisor);
		}
		return(0);
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (const auto* weapon=YR::ECS::WeaponAt(*this,which)) {
			value+=weapon->Attack;
			value+=weapon->AmbientDamage;
		}
#else
		if (Get_Class_Weapon_Data(which)->Weapon != NULL) {
			value += Get_Class_Weapon_Data(which)->Weapon->Attack;
			value += Get_Class_Weapon_Data(which)->Weapon->AmbientDamage;
		}
#endif
		return(value);
	}
}

// FUNCTION: GAMEMD 0x006F3AD0
Coord TechnoClass::Fire_Coord(int which, Point3D base) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Muzzle_Coord(which, base, GameExtensions::Battle::MuzzleStep(*this,which,BurstIndex)%2!=0);
}

Coord TechnoClass::Muzzle_Coord(int which, Point3D base, bool left) const
{
#else
	const bool left = BurstIndex % 2 != 0;
#endif
	TechnoTypeClass const * tclass = TClass;
	int flhx = 0;
	int flhy = 0;
	int flhz = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (which >= 0 && RTTI==RTTI_UNIT && InOpenToppedTransport && Transporter && Transporter!=this &&
		GameExtensions::Modules::VehiclePorts(Transporter->Techno_Type_Class())) {
		// Like native infantry, only a firing passenger needs its current
		// ordinal. The singly linked manifest has no reverse slot index.
		const int seat=Transporter->Cargo.IndexOf(this);
		if (seat>0) return Transporter->TechnoClass::Fire_Coord(-seat,Coord(0,0,0));
	}
	const bool alternate=which<0;
	bool bodyPort=false;
#endif
	if (which < 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		which = which==INT_MIN ? INT_MAX : -which;
#else
		which = -which;
#endif
		if (which <= 5) {
			TPoint3D<int> flh = TClass->AlternativeFLH[which - 1];
			flhx = flh.X;
			flhy = flh.Y;
			flhz = flh.Z;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bodyPort=(GameExtensions::Modules::FiringPort(tclass,which-1,flhx,flhy,flhz)&YR_PORT_ON_BODY)!=0;
#endif
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* weapon = unsigned(which) < TechnoTypeClass::MAX_WEAPONS ? Get_Class_Weapon_Data(which) : nullptr;
		if (!weapon) return Center_Coord();
#else
		WeaponDataStruct const * weapon = Get_Class_Weapon_Data(which);
#endif
		flhx = weapon->FireFLH.X;
		flhy = weapon->FireFLH.Y;
		flhz = weapon->FireFLH.Z;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (weapon->Weapon && !GameExtensions::Obs::Borrow::Matches(*this,which) &&
			GameExtensions::Battle::FireGeometry::Muzzle(*this,*weapon->Weapon,which,flhx,flhy,flhz) &&
			GameExtensions::Battle::MuzzleStep(*this,which,BurstIndex)%2 && flhy!=INT_MIN) flhy=-flhy;
#endif
	}
	flhx += base.X;
	flhy += base.Y;
	flhz += base.Z;

	Matrix3D matrix;
	double angle;
	FootClass const * foot = static_cast<FootClass const *>(this);

	if (foot != NULL && (AbstractFlags & 4) && foot->Locomotion != NULL) {
		matrix = foot->Locomotion->Draw_Matrix(NULL);
		angle = Turret_Facing().As_Radian32() - PrimaryFacing.Current().As_Radian32();
	} else {
		matrix.Make_Identity();
		angle = Turret_Facing().As_Radian32();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (bodyPort || (!alternate && GameExtensions::Obs::Borrow::Matches(*this,which) && GameExtensions::Obs::Borrow::current->onBody))
		angle=(AbstractFlags & 4) && foot->Locomotion ? 0. : PrimaryFacing.Current().As_Radian32();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto mount=(!alternate && !GameExtensions::Obs::Borrow::Matches(*this,which))
		? GameExtensions::Battle::Rig::Muzzle(*this,which) : GameExtensions::Battle::Rig::Offset{};
	if (mount.x || mount.y || mount.z) matrix.Translate(float(mount.x),float(mount.y),float(mount.z));
	const float flhScale=bodyPort ? 1.f : GameExtensions::Battle::Pivot(matrix,*this,tclass->TurretOffset,1.f,1);
	matrix.Rotate_Z(angle);
	if (mount.lateral) matrix.Translate(0.f,float(mount.lateral),0.f);
	// Passenger ports belong to the hull, not to the carrier's current burst.
	const bool mirror=left && !(alternate && tclass->OpenTopped);
	matrix.Translate(flhx*flhScale,flhy*flhScale*(mirror ? -1 : 1),flhz*flhScale);
#else
	matrix.Translate(tclass->TurretOffset, 0, 0);
	matrix.Rotate_Z(angle);
	matrix.Translate(flhx, flhy * (BurstIndex % 2 != 0 ? -1 : 1), flhz);
#endif

	Vector3 firevec = matrix * Vector3(0, 0, 0);
	Coord coord(firevec.X, -firevec.Y, firevec.Z);

	return(Render_Coord() + coord);
}

// FUNCTION: GAMEMD 0x006F3D60
Coord TechnoClass::Turret_Coord(int which) const
{
	TechnoTypeClass const * tclass = TClass;
	Matrix3D matrix;
	double angle;
	FootClass const * foot = static_cast<FootClass const *>(this);

	if (foot != NULL && (AbstractFlags & 4) && foot->Locomotion != NULL) {
		matrix = foot->Locomotion->Draw_Matrix(NULL);
		angle = Turret_Facing().As_Radian32() - PrimaryFacing.Current().As_Radian32();
	} else {
		matrix.Make_Identity();
		angle = Turret_Facing().As_Radian32();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::Pivot(matrix,*this,tclass->TurretOffset,1.f,2);
#else
	matrix.Translate(tclass->TurretOffset, 0, 0);
#endif
	matrix.Rotate_Z(angle);

	Vector3 firevec = matrix * Vector3(0, 0, 0);
	Coord coord(firevec.X, -firevec.Y, firevec.Z);

	return(Render_Coord() + coord);
}

static inline void Set_Recoil(RecoilData & recoil, TurretControl const & control)
{
	recoil.Turret.Travel = control.Travel;
	recoil.Turret.CompressFrames = control.CompressFrames;
	recoil.Turret.RecoverFrames = control.RecoverFrames;
	recoil.Turret.HoldFrames = control.HoldFrames;
}

// FUNCTION: GAMEMD 0x006F3F40
void TechnoClass::Init(void)
{
	if (House != NULL) {
		if (PlayerPtr == House) {
			IsOwnedByPlayer = true;
		} else {
			IsOwnedByPlayer = false;
		}
	}

	if (TClass != NULL) {
		if (PlanningToken == NULL) {
			Planning_New_Token(this);
		}

		if (TClass->Spawns != NULL) {
			SpawnManager = new SpawnManagerClass(this, TClass->Spawns, TClass->SpawnsNumber, TClass->SpawnRegenRate, TClass->SpawnReloadRate);
		}

		if (TClass->Enslaves != NULL) {
			SlaveManager = new SlaveManagerClass(this, TClass->Enslaves, TClass->SlavesNumber, TClass->SlaveRegenRate, TClass->SlaveReloadRate);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Both fixed slots may require an instance. Prefer primary settings on duplicates.
		for (int slot = 0; slot < 2; ++slot) {
			const auto *data = Get_Class_Weapon_Data(slot);
			const auto *weapon = data ? data->Weapon : nullptr;
			const auto *warhead = weapon ? weapon->WarheadPtr : nullptr;
			if (!warhead) continue;
			if (warhead->MindControl && !CaptureManager) {
				CaptureManager = new CaptureManagerClass(this, weapon->Attack, weapon->InfiniteMindControl);
			}
			if (warhead->Parasite && RTTI != RTTI_BUILDING) {
				auto *foot = static_cast<FootClass *>(this);
				if (!foot->ParasiteImUsing) {
					foot->ParasiteImUsing = new ParasiteClass(foot);
					foot->ParasiteImUsing->WeaponSlot = slot;
				}
			}
			if (warhead->Temporal && !TemporalImUsing) {
				TemporalImUsing = new TemporalClass(this);
				TemporalImUsing->WarpPerStep = weapon->Attack;
				TemporalImUsing->WeaponSlot = slot;
			}
		}
#else
		if (Get_Class_Weapon_Data(0)->Weapon != NULL && Get_Class_Weapon_Data(0)->Weapon->WarheadPtr->MindControl) {
			CaptureManager = new CaptureManagerClass(this, Get_Class_Weapon_Data(0)->Weapon->Attack, Get_Class_Weapon_Data(0)->Weapon->InfiniteMindControl);
		}

		if (RTTI != RTTI_BUILDING && Get_Class_Weapon_Data(0)->Weapon != NULL && Get_Class_Weapon_Data(0)->Weapon->WarheadPtr->Parasite) {
			static_cast<FootClass *>(this)->ParasiteImUsing = new ParasiteClass(static_cast<FootClass *>(this));
		}

		if (Get_Class_Weapon_Data(0)->Weapon != NULL && Get_Class_Weapon_Data(0)->Weapon->WarheadPtr->Temporal) {
			TemporalImUsing = new TemporalClass(this);
			TemporalImUsing->WarpPerStep = Get_Class_Weapon_Data(0)->Weapon->Attack;
		}
#endif

		if (TClass->AirstrikeTeam > 0) {
			Airstrike = new AirstrikeClass(this);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExtensions::Modules::ApplyDisguise(*this,false) && TClass->CanDisguise && TClass->PermaDisguise) {
#else
		if (TClass->CanDisguise && TClass->PermaDisguise) {
#endif
			Disguised = true;
			DisguisedAsHouse = House;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Never feed a country's infantry image into a vehicle renderer.
			if (RTTI==RTTI_UNIT) Disguise=const_cast<TechnoTypeClass*>(TClass);
			else Disguise=House ? const_cast<InfantryTypeClass*>(House->Default_Disguise()) : nullptr;
			Disguised = Disguise != nullptr;
#else
			if (House->ActLike == 0) {
				Disguise = (ObjectTypeClass *)Rule->AlliedDisguise;
			} else if (House->ActLike == 1) {
				Disguise = (ObjectTypeClass *)Rule->SovietDisguise;
			} else {
				Disguise = (ObjectTypeClass *)Rule->ThirdDisguise;
			}
#endif
		}

		Set_Recoil(TurretRecoil, TClass->TurretAnimData);
		Set_Recoil(BarrelRecoil, TClass->BarrelAnimData);
		IsTurretRotateSoundPlaying = 1;
		TurretIsRotating = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (GameExtensions::Shield::enabled && !ShieldProfile &&
            YR::Common::Scenario().phase!=YR::Common::Phase::Loading)
            GameExtensions::Shield::PrepareReceipt(*this);
        if (House && GameExtensions::Battle::Enabled(YR_B_SCAN_INITIAL) &&
            YR::Common::Scenario().phase!=YR::Common::Phase::Loading)
            GameExtensions::Battle::InitialScan(*this);
#endif
	}
}

// FUNCTION: GAMEMD 0x006F4300
TechnoClass::TechnoClass(NoInitClass const & x) :
	BASECLASS(x),
	Flashing(x),
	Animation(x),
	Cargo(x),
	Veterancy(x),
	IdleTimer(x),
	RadarFlashTimer(x),
	TargetingTimer(x),
	IronCurtainTimer(x),
	IronTintTimer(x),
	InfantryBlinkTimer(x),
	DisguiseBlinkTimer(x),
	ReloadTimer(x),
	CloakDelay(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SonarLock(x), WeaponLock(x), SelfHealDelay(x),
#endif
	Arm(x),
	Storage(x),
	Door(x),
	BarrelPitch(x),
	PrimaryFacing(x),
	SecondaryFacing(x),
	TargetingLaserTimer(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The derived Load reconstructs the vtables after TechnoClass::Load.
	// Keep the allocated vectors and all pending fixup slots in place.
	CurrentTargetThreatValues(x),
	CurrentTargets(x),
	AttackedTargets(x)
#else
	CurrentTargetThreatValues(0, 0),
	CurrentTargets(0, 0),
	AttackedTargets(0, 0)
#endif
{
	// On x64 the original constructor already registered this address. Placement
	// construction only repairs local vtables, even after a short read.
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	bool found = false;
	for (int i = 0; i < Technos.Count(); i++) {
		if (Technos[i] == this) {
			found = true;
			break;
		}
	}
#endif
	TurretRotateSoundController.Init();
	GattlingSoundController.Init();
	UnusedGattlingSoundController.Init();
	QueuedVoiceSoundController.Init();
	QueuedVoiceIndex = -1;
	PlayingVoiceIndex = -1;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (!found) {
		Technos.Add(this);
	}
#endif
}


// FUNCTION: GAMEMD 0x006F4500
TechnoClass::~TechnoClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameActive && (GameExtensions::Modules::cargoWatchActive || GameExtensions::Modules::retirementActive))
		GameExtensions::Modules::CargoRetired(Fetch_ID());
	// The designator may already have switched its normal combat target.
	while (GameActive && IncomingAirstrike) IncomingAirstrike->ClearTarget();
	GameExtensions::Sea::Remove(*this);
	GameExtensions::Units::ForgetPatrol(*this);
	GameExtensions::Units::Deck::Release(*this,false);
	GameExtensions::Units::Parts::Release(*this,false);
	if (GameExtensions::Modules::claimed) GameExtensions::Modules::ForgetClaims(Fetch_ID());
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Shield::Release(*this);
	GameExtensions::Obs::RetireContributor(*this);
	if (GameActive && CounterData) {
		GameExtensions::Counters::EndFields(*this);
        GameExtensions::Counters::CloseDock(*this);
        GameExtensions::Counters::Slots::Removed(*this);
	}
	GameExtensions::Counters::Clear(CounterData);
	GameExtensions::Units::ForgetDeath(*this);
	if (SpawnParent>=0 && GameActive) GameExtensions::Units::MemberRemoved(*this);
	GameExtensions::Forget(*this);
	AresRadarJam::Remove(this);
	if (Effects.Head) Effects.Clear();
	GameExtensions::Aiming::Forget(*this);
	GameExtensions::Obs::Clear(*this);
#endif
	if (PlanningToken != NULL) {
		PlanningToken->Destroy();
		PlanningToken = NULL;
	}

	if (CaptureManager != NULL) {
		delete CaptureManager;
		CaptureManager = NULL;
	}

	if (SpawnManager != NULL) {
		delete SpawnManager;
		SpawnManager = NULL;
	}

	if (SlaveManager != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Inactive map disposal may already have destroyed the workers
		// without LostSlave. Their slots are borrowed, only the nodes live.
		if (GameActive || !YR::Common::Engine::MapDisposal::Active())
#endif
		SlaveManager->Killed(NULL, 0);
		delete SlaveManager;
		SlaveManager = NULL;
	}

	if (TemporalImUsing != NULL) {
		delete TemporalImUsing;
		TemporalImUsing = NULL;
	}

	if (Airstrike != NULL && Airstrike->Owner == this) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameActive) Airstrike->InvalidatePointer(this);
#endif
		delete Airstrike;
		Airstrike = NULL;
	}

	TurretRotateSoundController.End();
	TurretRotateSoundController.FUN_00405C00();
	GattlingSoundController.End();
	GattlingSoundController.FUN_00405C00();
	UnusedGattlingSoundController.End();
	UnusedGattlingSoundController.FUN_00405C00();
	QueuedVoiceSoundController.FUN_00405C00();

	YR_RAW_LINK(House) = NULL;
	IsOwnedByPlayer = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresSW::ResetHover();
#endif
#if defined(YR_X64_DX11)
	// Share DynamicVector::Delete's one native ordinal lookup.
	const int markerSlot = Technos.ID(this);
	if (markerSlot >= 0 && Technos.Delete_Index(markerSlot))
		YR::ECS::TacticalMarkers::Removed(markerSlot, Technos.Count() + 1, this);
#else
	Technos.Delete(this);
#endif
	HousePtrTracker.Delete(this);

	if (BehindAnim != NULL) {
		BehindAnim->Delete_Me();
		BehindAnim = NULL;
	}

	if (DeployAnim != NULL) {
		DeployAnim->Delete_Me();
		DeployAnim = NULL;
	}
}

// FUNCTION: GAMEMD 0x006F47A0
int TechnoClass::Time_To_Build(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Techno_Type_Class()->Build_Time_For(*House);
#else
	int val = Class_Of()->Time_To_Build();
	val = val * House->FUN_0050C0A0(Techno_Type_Class());
	val = val * Techno_Type_Class()->BuildTimeMultiplier;

	float power = House->Power_Fraction();
	float modifier = 1.0f - (1.0f - power) * Rule->LowPowerPenaltyModifier;
	if ((double)Rule->MinLowPowerProductionSpeed >= (double)modifier) {
		modifier = Rule->MinLowPowerProductionSpeed;
	}
	if (power < 1.0f && (double)Rule->MaxLowPowerProductionSpeed <= (double)modifier) {
		modifier = Rule->MaxLowPowerProductionSpeed;
	}
	if (modifier == 0.0f) {
		modifier = 0.01f;
	}
	val = val / modifier;

	bool naval = false;
	if (Fetch_RTTI() == RTTI_UNIT) {
		TechnoTypeClass const * type = Techno_Type_Class();
		if (type != NULL) {
			naval = type->Naval;
		}
	}
	int count = House->FUN_00500910(Fetch_RTTI(), naval);
	float multiple = Rule->MultipleFactory;
	if (multiple > 0.0f && count - 1 > 0) {
		for (int i = count - 1; i > 0; i--) {
			val = val * multiple;
		}
	}

	if (Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass const *)this)->Class->IsWall) {
		return(val * Rule->WallBuildSpeedCoefficient);
	}
	return(val);
#endif
}

// FUNCTION: GAMEMD 0x006F4960
bool TechnoClass::Revealed(HouseClass * house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!house || !House) return false;
#endif
	if (house == PlayerPtr) {
		if (IsDiscoveredByPlayer) {
			return(false);
		}
	} else {
		if (IsDiscoveredByComputer) {
			return(false);
		}
		IsDiscoveredByComputer = true;
	}

	if (BASECLASS::Revealed(house)) {
		if (!house->Is_Human_Player() && Get_Mission() == MISSION_AMBUSH) {
			QueueMission(MISSION_HUNT, false);
		}

		if (house == PlayerPtr) {
			IsDiscoveredByPlayer = true;
			House->RecalcPower = true;
			House->RecalcRadar = true;

			if (!IsOwnedByPlayer) {
				if (!ScenarioInit && Tag != NULL) {
					Tag->Spring(TEVENT_DISCOVERED, this);
				}

				House->IsDiscovered = true;
			}
		} else {
			IsDiscoveredByComputer = true;
		}
		return(true);
	}
	return(false);
}


// FUNCTION: GAMEMD 0x006F4A40
void TechnoClass::Hidden(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!House) return;
#endif
	if (IsDiscoveredByPlayer) {
		if (!House->Is_Human_Player()) {
			IsDiscoveredByPlayer = false;
		}
	}
}


// FUNCTION: GAMEMD 0x006F4A70
bool TechnoClass::Mark(MarkType mark)
{
	if (BASECLASS::Mark(mark)) {
		if (IsTethered) {
			Transmit_Message(RADIO_REDRAW);
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006F4AB0
RadioMessageType TechnoClass::Receive_Message(RadioClass * from, RadioMessageType message, RadioMessageParam & param)
{
	WeaponDataStruct const * weapon;
	int cost;
	int step;
	switch (message) {
		case RADIO_ATTACK_THIS:
			weapon = GetTurretWeapon();
			if (weapon != NULL && weapon->Weapon != NULL) {
				Assign_Target((AbstractClass *)param);
				QueueMission(MISSION_ATTACK, false);
				return(RADIO_ROGER);
			}
			break;

		case RADIO_TETHER:
			if (RTTI == RTTI_AIRCRAFT && As_Aircraft(this)->Class->IsAirportBound) {
				break;
			}
			if (!IsTethered) {
				IsTethered = true;
				Transmit_Message(RADIO_TETHER, from);
				return(RADIO_ROGER);
			}
			break;

		case RADIO_UNTETHER:
			if (IsTethered) {
				IsTethered = false;
				Transmit_Message(RADIO_UNTETHER, from);
				return(RADIO_ROGER);
			}
			break;

		case RADIO_ALT_TETHER:
			if (!IsAlternativeTether) {
				IsAlternativeTether = true;
				Transmit_Message(RADIO_ALT_TETHER, from);
				return(RADIO_ROGER);
			}
			break;

		case RADIO_ALT_UNTETHER:
			if (IsAlternativeTether) {
				IsAlternativeTether = false;
				Transmit_Message(RADIO_ALT_UNTETHER, from);
				return(RADIO_ROGER);
			}
			break;

		case RADIO_UNLOADED:
			Transmit_Message(RADIO_UNTETHER, from);
			return(Transmit_Message(RADIO_OVER_OUT, from));

		case RADIO_OVER_OUT:
			if (IsTethered && ((TechnoClass *)from)->IsTethered) {
				Transmit_Message(RADIO_UNTETHER, from);
			}
			BASECLASS::Receive_Message(from, message, param);
			return(RADIO_ROGER);

		case RADIO_UNLOAD:
		case RADIO_BACKUP_NOW:
		case RADIO_HOLD_STILL:
			Transmit_Message(RADIO_TETHER, from);
			BASECLASS::Receive_Message(from, message, param);
			return(RADIO_ROGER);

		case RADIO_RELOAD:
			if (Ammo == Techno_Type_Class()->MaxAmmo) {
				return(RADIO_NEGATIVE);
			}
			Ammo++;
			return(RADIO_ROGER);

		case RADIO_REPAIR:
			if (HealthRatio < Rule->ConditionGreen) {
				cost = Techno_Type_Class()->Repair_Cost();
				step = Techno_Type_Class()->Repair_Step();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (from && from->Fetch_RTTI()==RTTI_BUILDING)
					GameExtensions::RuleViews::RepairTerms(static_cast<BuildingClass*>(from)->Class,*Techno_Type_Class(),step,cost);
#endif
				if (step <= 1) {
					step = 1;
				}

				if (House->Available_Money() >= cost) {
                    if (cost != 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        const int before=House->Available_Money();
#endif
                        House->Spend_Money(cost);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        if (from && from->Fetch_RTTI()==RTTI_BUILDING && GameExtensions::Battle::Enabled(YR_B_SETTLED)) {
                            const auto& station=*static_cast<const BuildingClass*>(from);
                            GameExtensions::Battle::Settled::Report(YR_B_SETTLED_REPAIR,
                                GameExtensions::Battle::Settled::Delta(House->Available_Money(),before),-1,
                                station.House,&station,this,{station.Position.X,station.Position.Y,station.Position.Z});
                        }
#endif
                    }
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const auto repair = YR::Common::Combat::Engine::Heal(*this, step, INT_MAX,
						YR::Common::Combat::Change::Repair);
					EstimatedHealth = EstimatedHealth > INT_MAX - repair.Delta() ? INT_MAX : EstimatedHealth + int(repair.Delta());
#else
					Strength += step;
					EstimatedHealth += step;
#endif

					if (Is_Foot() && ((FootClass *)this)->ParasiteEatingMe != NULL) {
						((FootClass *)this)->ParasiteEatingMe->ParasiteImUsing->SuppressAndExit();
					}

					if (HealthRatio > Rule->ConditionYellow || HeightAGL < -10) {
						if (ParticleSystems[ATTACHED_PARTICLE_DAMAGE] != NULL) {
							ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
						}
					}

					if (HealthRatio < Rule->ConditionGreen) {
						return(RADIO_ROGER);
					}
					EstimatedHealth = Strength = Techno_Type_Class()->MaxStrength;
					return(RADIO_ALL_DONE);
				}
				return(RADIO_CANT);
			}
			return(RADIO_NEGATIVE);

		default:
			break;
	}
	return(BASECLASS::Receive_Message(from, message, param));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool In_Cloak_Field(CellClass const & cell, HouseClass const & house)
{
	return (cell.CloakedBy & house.Allied_House_Mask()) != 0;
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool YR::View::SharesCloak(const TechnoClass& object)
{
	const auto* owner = object.House;
	return Session.MultiplayerObserver || object.IsOwnedByPlayer ||
		(Session.Type != GAME_NORMAL && owner && PlayerPtr &&
		 PlayerPtr->Is_Ally(owner) && owner->Is_Ally(PlayerPtr));
}

bool YR::View::VisibleToPointer(const TechnoClass& object)
{
	// A child may have its own projected sprite even with OccupiesCell=no.
	// Apply the click-through rule before the friendly visibility shortcut.
	if (GameExtensions::Units::Parts::SkipPointer(object)) return false;
	if (object.IsOwnedByPlayer) return true;
	if (object.Techno_Type_Class()->IsInvisible) return false;
	bool cloaked = object.Cloak == CLOAKED;
	if (object.RTTI == RTTI_BUILDING) {
		const auto& building = static_cast<const BuildingClass&>(object);
		if (building.Class->IsInvisibleInGame) return false;
		cloaked |= building.TranslucencyLevel == 15;
	}
	return !cloaked || SharesCloak(object) || object.Is_Sensed_By_Player();
}
#endif

#if defined(YR_X64_DX11)
namespace {
thread_local YR::View::PointerSight* readingSight{};
}
bool YR::View::PointerSight::Read(const TechnoClass& object)
{
	if (object.Cloak != CLOAKED && (object.RTTI != RTTI_BUILDING ||
		static_cast<const BuildingClass&>(object).TranslucencyLevel != 15))
		return VisibleToPointer(object);

	subject = &object;
	struct Restore {
		PointerSight* previous;
		~Restore() { readingSight = previous; }
	} restore{readingSight};
	readingSight = this;
	if (VisibleToPointer(object)) return true;
	subject = nullptr;
	return false;
}

bool YR::View::PointerSight::Current() const noexcept
{
	if (!subject) return true;
	if (!sensed) return SharesCloak(*subject);
	return PlayerPtr && Common::Space::Lookup(Map, at) == sensed && sensed->Is_Sensed(PlayerPtr->HeapID);
}
#endif

// FUNCTION: GAMEMD 0x006F4EB0
void TechnoClass::Sensed(void)
{
	int i;

	CellClass & cell = Map[Center_Coord().As_Cell()];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Cloak == CLOAKED && IsSelected && PlayerPtr && House != PlayerPtr &&
		!YR::View::SharesCloak(*this) && !cell.Is_Sensed(PlayerPtr->HeapID)) {
#else
	if (Cloak == CLOAKED && PlayerPtr != NULL && House != PlayerPtr && !cell.Is_Sensed(PlayerPtr->HeapID)) {
#endif
		Unselect();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (In_Cloak_Field(cell, *House) && Is_Ready_To_Cloak()) {
#else
	if (cell.Is_Cloaked(House->HeapID) && Is_Ready_To_Cloak()) {
#endif
		DynamicVectorClass<TechnoClass *> targeting_me;
		for (i = Technos.Count() - 1; i >= 0; i--) {
			TechnoClass * tech = Technos[i];
			if (tech->TarCom == this) {
				if (Map[Center_Coord()].Is_Sensed(tech->House->HeapID) || tech->House == House) {
					targeting_me.Add(tech);
				}
			}
		}
		Do_Cloak();
		for (i = targeting_me.Count() - 1; i >= 0; i--) {
			targeting_me[i]->Assign_Target(this);
		}
	}
}


// FUNCTION: GAMEMD 0x006F5090
void TechnoClass::Per_Cell_Process(PCPType why)
{
	if (why == PCP_END) {
		if (TemporalImUsing != NULL && TemporalImUsing->Target != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::Battle::OrderRule(YR_B_POLICY_KEEP_LOCK,*this,0,TemporalImUsing->Target))
#endif
			TemporalImUsing->LetGo();
		}

		Cell cell = Center_Coord().As_Cell();

		Sensed();

		if (Tag != NULL) {
			Tag->Spring(TEVENT_NEAR_WAYPOINT, this);
		}

		if (!IsInPlayfield && Map.In_Local_Radar(cell, true)) {
			IsInPlayfield = true;
		}

		if (!IsDiscoveredByPlayer && Map[cell].IsVisible) {
			Revealed(PlayerPtr);
		}

		Map[cell].Trigger_Veins();
	}
}

#if defined(YR_X64_DX11)
static int Queue_Unit_Marker(Surface & target, ConvertClass & convert, ShapeSet const * shape,
	int frame, Point2D const & point, Rect const & window, ShapeFlags_Type effect, YR::ECS::MarkerRun run)
{
	using namespace YR::Display;
	if (&target != CompositeSurface || !Is_Sprite_Capture_Active(&target) || !DepthBuffer || !AlphaBuffer ||
		target.Is_Direct_Draw() || (target.Is_Locked() && !PrimitiveBatchScope::Covers(&target))) return 0;

	// Draw_Shape normally resolves lazy references. Load before taking any
	// surface lock so a first-use icon also participates in the GPU pass.
	auto * shp = reinterpret_cast<SHPStruct *>(const_cast<ShapeSet *>(shape));
	if (shp && shp->Flags == -1) {
		auto * ref = static_cast<SHPReference *>(shp);
		if (!ref->Loaded) ref->Load();
		if (!ref->Data) return 1;
		shp = ref->Data;
	}
	const auto marker = Describe_Hud_Shape(target, convert, shape, frame, point, window,
		ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
	if (!marker) return 0;
	const auto & area = marker->dest;
	const auto & zb = DepthBuffer->Get_Bounds();
	const auto & ab = AlphaBuffer->Get_Bounds();
	if (Intersect(area, Rect(0, zb.Y, zb.Width, zb.Height)) != area ||
		Intersect(area, Rect(0, ab.Y, ab.Width, ab.Height)) != area) return 0;

	// HUD shapes never test or write world depth. Signed -1 passes even Z=0
	// on both the GPU and ordered replay. Plain pips ignore the light plane.
	static constexpr unsigned short unlit[256] = {};
	SpriteDraw draw{};
	draw.view.mode = marker->mode;
	draw.view.depth.z = -1;
	draw.view.depth.numerator = 1;
	draw.input.shadeTable = unlit;
	draw.input.palette = marker->palette;
	draw.view.paletteSize = 256;
	if (effect == SHAPE_ALPHA) {
		// Both raw and RLE alpha blitters use this converter's intensity
		// palette and lighting remap. Only the Z-read variant exposes them.
		const auto * lit = dynamic_cast<BlitTransXlatAlphaZRead<unsigned short> const *>(
			convert.Blitter_From_Flags(ShapeFlags_Type(SHAPE_ALPHA | SHAPE_ZREAD)));
		if (!lit) return 0;
		draw.input.shadeTable = lit->Gpu_Alpha_Table(1000);
		draw.input.palette = lit->Gpu_Palette();
		draw.view.paletteSize = lit->Gpu_Palette_Size();
	} else if (effect == SHAPE_DARKEN) {
		draw.view.mode = SceneRasterMode::ShadowSprite;
		draw.view.tint = DSurface::Get_Halfbright_Mask();
	} else if (effect != SHAPE_NORMAL) {
		return 0;
	}
	draw.input.encoded = marker->pixels;
	draw.view.indexStride = marker->sourceStride;
	draw.view.leadSkip = marker->leadSkip;
	// Only top-clipped RLE frames need a walk: SHP stores a length per
	// row, with no row index. Stop at the first visible row, as RLE_Blit does.
	for (int skip = marker->topSkip; skip > 0; --skip) {
		const int size = draw.input.encoded[0] | (draw.input.encoded[1] << 8);
		if (size < 3) return 0;
		draw.input.encoded += size;
	}

	SpriteCaptureGuard capture(target, true);
	if (!capture) return 0;
	draw.target.dest = &target;
	draw.target.destPixels = static_cast<unsigned short *>(target.Lock(area.Top_Left()));
	if (!draw.target.destPixels) return 0;
	draw.view.pitch = target.Stride();
	draw.view.x = area.X;
	draw.view.y = area.Y;
	draw.view.width = area.Width;
	draw.view.height = area.Height;
	draw.target.depth = reinterpret_cast<unsigned short *>(DepthBuffer->Get_Buffer_Offset({area.X, area.Y - zb.Y}));
	draw.view.depthStride = DepthBuffer->Get_Buffer_Width();
	draw.target.alpha = reinterpret_cast<unsigned short *>(Shroud_Offset(*AlphaBuffer, {area.X, area.Y - ab.Y},
		area.Width, area.Height, true));
	draw.view.alphaStride = AlphaBuffer->Get_Buffer_Width();
	// A pair of full, unclipped endpoints proves the whole monotone run.
	// A cropped stamp may have the same size as another frame, so never
	// infer its source dimensions from the clipped draw or a previous tick.
	bool whole = false;
	if (run.count >= 2 && run.count <= YR::ECS::MarkerRun::Limit && effect == SHAPE_NORMAL &&
		!marker->topSkip && !marker->leadSkip && typeid(target) == typeid(DSurface)) {
		const auto full = shp->GetFrameBounds(frame);
		const auto last = area + Point2D(run.X(run.count - 1), run.Y(run.count - 1));
		whole = full.Width == area.Width && full.Height == area.Height &&
			Intersect(last, Intersect(window, target.Get_Rect())) == last &&
			Intersect(last, Rect(0, zb.Y, zb.Width, zb.Height)) == last &&
			Intersect(last, Rect(0, ab.Y, ab.Width, ab.Height)) == last;
	}
	const int queued = whole ? Queue_Marker_Run(draw, run) : int(Try_Queue_Sprite(draw));
	target.Unlock();
	if (queued) convert.Set_Remap(nullptr);
	return queued;
}

#include "game/extensions/visible_art.h"
static int Draw_Unit_Marker(ConvertClass & convert, ShapeSet const * shape, int frame, Point2D const & point,
	Rect const & window, ShapeFlags_Type effect = SHAPE_NORMAL, int height_offset = 0, YR::ECS::MarkerRun run = {})
{
	if (const int queued = Queue_Unit_Marker(*LogicalSurface, convert, shape, frame, point, window, effect, run))
		return queued;
	YR::Common::LocalCanvas(LogicalSurface, window).Image(&convert, shape, frame, point,
		ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | effect), height_offset);
	return 1;
}

void YR::Display::ProgressMaterials::Draw(const ECS::ProgressView& view, const Rect& clip) const
{
	using ECS::ProgressArt;
	const auto* pip = shapes[unsigned(ProgressArt::Empty)];
	const bool background = pip && pip->Get_Count() > 0;
	const auto paint = [&](ProgressArt slot, int frame, int x, int y) {
		const auto* shape = shapes[unsigned(slot)];
		if (slot == ProgressArt::Clock)
			Draw_Unit_Marker(*SidebarDrawer, shape, frame, Point2D(x, y), clip, SHAPE_TRANSLUCENT50);
		else
			Draw_Unit_Marker(*NormalDrawer, shape, frame, Point2D(x, y), clip);
	};
	const auto current = CurrentBattleView();
	if (collectingActorCommands) {
		view.Draw(current, background, paint, [&](ProgressArt slot, int frame, int x, int y, ECS::MarkerRun run) {
			return Draw_Unit_Marker(*NormalDrawer, shapes[unsigned(slot)], frame, Point2D(x, y), clip,
				SHAPE_NORMAL, 0, run);
		});
	} else {
		view.Draw(current, background, paint);
	}
}

namespace {
using YR::ECS::ProgressArt;

void Draw_Status_Progress(const TechnoClass& unit, const Rect& clip)
{
	namespace Overlay = GameExtensions::FactoryOverlay;
	const bool building = unit.RTTI == RTTI_BUILDING;
	const bool extras = Overlay::HasExtras();
	if (!building && !extras) return;

	// Resolve relations and producer callbacks on the game thread. Keep
	// callbacks outside the draw loop, including the optional second lane.
	const auto viewer = YR::Display::CurrentBattleView();
	const auto subject = YR::ECS::ForegroundSubject::Capture(viewer, YR::Display::displayLayerRevision, unit);
	Overlay::ExtraBars status;
	const int active = extras ? Overlay::Extra(unit, status) : 0;
	if (extras && !YR::Display::ActorCurrent(&unit)) return;
	Overlay::Bars factory;
	int clock = 0;
	bool production = false;
	if (building) {
		const auto& producer = static_cast<const BuildingClass&>(unit);
		clock = GameExtensions::Site::BuildingClock(producer);
		production = Overlay::Plan(producer, factory);
	}
	if (!active && !clock && !production) return;
	if (!subject.Current(YR::Display::CurrentBattleView(), YR::Display::displayLayerRevision, unit)) return;
	if (building && YR::ECS::HiddenBuilding(static_cast<const BuildingClass&>(unit).IsFogged,
		Scen && Scen->Special.IsFogOfWar, viewer)) return;

	// Fog is sampled only for a visible object with an actual meter. A
	// selection exception never enables status timers or the site clock.
	const auto cell = unit.Get_Cell();
	const YR::ECS::ProgressAccess access{
		Map.Is_Valid(cell) && !Map[cell].Is_Shrouded() && !Map[cell].Is_Fogged(),
		unit.IsSelected || unit.IsMouseHovering};
	if (!access.Timers() && !(production && access.Factory())) return;

	// Only active meters need an anchor. The visible record reuses the
	// accepted center if no callback moved the camera or the object.
	Point2D point;
	if (!YR::Display::ProjectObject(unit, unit.Center_Coord(), point)) return;
	YR::ECS::ProgressView view(viewer);
	YR::Display::ProgressMaterials materials;
	const auto* pip = static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes);
	materials[ProgressArt::Empty] = pip;
	auto anchor = point;
	int delta = 0;
	if (active || production) {
		const auto* type = unit.Techno_Type_Class();
		if (!type) return;
		delta = type->PixelSelectionBracketDelta;
		if (building) {
			const auto dim = type->Lepton_Dimensions();
			anchor += TacticalMap->Coord_To_Pixel_Absolute(Coord(-dim.X/2, dim.Y/2, dim.Z));
		}
	}
	if (access.Timers()) {
		// At most three enabled styles, in their existing paint order.
		for (int i = 0; i < active; ++i) {
			const auto& bar = status.rows[i];
			const auto* shape = bar.shape ? bar.shape : pip;
			if (!shape || bar.frame < 0 || bar.frame >= shape->Get_Count()) continue;
			const auto slot = ProgressArt(unsigned(ProgressArt::Extra0) + i);
			materials[slot] = shape;
			view.Bar(slot, building, anchor.X, anchor.Y, delta, bar.x, bar.y, bar.length,
				bar.filled[0], bar.frame);
		}
		if (clock > 0 && SidebarDrawer) {
			const auto* effect = GameExtensions::SWBar::Effect(true);
			if (effect && clock < effect->Get_Count()) {
				materials[ProgressArt::Clock] = effect;
				view.Clock(point.X, point.Y, clock);
			}
		}
	}
	if (production && access.Factory()) {
		const bool top = factory.shape && factory.frame >= 0 && factory.frame < factory.shape->Get_Count();
		materials[ProgressArt::Factory] = factory.shape;
		// Preserve both native production lanes, including empty top art.
		for (int i = 0; i < factory.count; ++i)
			view.Bar(ProgressArt::Factory, true, anchor.X, anchor.Y, delta, factory.x, factory.y,
				factory.length, factory.filled[i], top ? factory.frame : -1, i);
	}
	if (!view.Empty()) materials.Draw(view, clip);
}
} // namespace
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
using YR::ECS::HealthView;
using YR::ECS::SelectionView;
struct PipPainter {
	const ShapeSet* primary;
	const ShapeSet* secondary;
	const Rect& clip;

	void operator()(YR::ECS::PipArt art, int frame, int x, int y, bool darken) const
	{
		const auto* shape = art == YR::ECS::PipArt::Primary ? primary : secondary;
		const auto effect = darken ? SHAPE_DARKEN : SHAPE_NORMAL;
#if defined(YR_X64_DX11)
		Draw_Unit_Marker(*NormalDrawer, shape, frame, Point2D(x, y), clip, effect);
#else
		Draw_Shape(*LogicalSurface, *NormalDrawer, shape, frame, Point2D(x, y), clip,
			ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | effect));
#endif
	}
};

struct SelectionPainter {
	int color;
	void operator()(YR::ECS::SelectionLine line) const
	{
		const auto a = line.from, b = line.to;
		TacticalMap->Draw_3D_Line(Coord(a.x, a.y, a.z), Coord(b.x, b.y, b.z), color, 0);
	}
};

// Only the synchronous sink knows about SHPs, the clip rectangle and the
// current target. Material bindings never enter the ECS view or cross frames.
// A control group is independent of cargo capacity, custom seats and ammo.
// Anchor the badge to the actual bar, including the type's bracket delta.
void Draw_Mobile_Group(const TechnoClass& unit, const HealthView& view, const Rect& clip)
{
	if (unsigned(unit.Group) >= 10 || !unit.House || !BitFont::Instance || !BitText::Instance) return;
	view.Bounds(YR::Display::CurrentBattleView(), [&](int left, int top, int, int height) {
		const wchar_t text[] = {wchar_t(L'0' + (unit.Group + 1) % 10), 0};
		const auto size = Drawing_GetTextDimensions(text, Point2D(0, 0), 0x49, 0, 0);
		const Point2D where(left - size.Width - 4, top + (height - size.Height) / 2);
		// Text is clip-relative, surface primitives are absolute.
		const Rect outline(clip.X + where.X - 2, clip.Y + where.Y - 1, size.Width + 4, size.Height + 2);
		const Rect box = Intersect(outline, clip);
		if (!box.Is_Valid()) return;
		const int color = DSurface::Build_Hicolor_Pixel(unit.House->RemapColorRGB);
		LogicalSurface->Fill_Rect(box, 0);
		LogicalSurface->Draw_Rect(box, color);
		Simple_Text_Print_Wide(text, LogicalSurface, &clip, &where, color, 0, (TextPrintType)0x49, 1);
	});
}

void Submit_Health_Board(const HealthView& view, const ShapeSet* board, const Rect& clip)
{
	view.DrawBoard(YR::Display::CurrentBattleView(), [&](int frame, int x, int y) {
#if defined(YR_X64_DX11)
		Draw_Unit_Marker(*NormalDrawer, board, frame, Point2D(x, y), clip, SHAPE_ALPHA);
#else
		Draw_Shape(*LogicalSurface, *NormalDrawer, board, frame, Point2D(x, y), clip,
			ShapeFlags_Type(SHAPE_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER));
#endif
	});
}

void Submit_Health_Pips(const HealthView& view, const ShapeSet* pip, int frame, int fill, const Rect& clip)
{
	const auto paint = [&](int image, int x, int y, int column, int count) {
#if defined(YR_X64_DX11)
		Draw_Unit_Marker(*NormalDrawer, pip, image, Point2D(x, y), clip,
			GameExtensions::Battle::Marker::LastPip(fill, column, count));
#else
		Draw_Shape(*LogicalSurface, *NormalDrawer, pip, image, Point2D(x, y), clip,
			ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER));
#endif
	};
	const auto current = YR::Display::CurrentBattleView();
#if defined(YR_X64_DX11)
	if (YR::Display::collectingActorCommands) {
		view.Draw(current, frame, fill, paint, [&](int image, int x, int y, YR::ECS::MarkerRun run) {
			return Draw_Unit_Marker(*NormalDrawer, pip, image, Point2D(x, y), clip, SHAPE_NORMAL, 0, run);
		});
		return;
	}
#endif
	view.Draw(current, frame, fill, paint);
}

void Draw_Native_Health(const TechnoClass& actor, const HealthView& view, double ratio, int frame, const Rect& clip)
{
	if (view.Length() <= 0) return;
	// A custom fill of zero leaves the empty building pips visible. Hiding
	// the bar skips this function entirely, including the marker callback.
	const int fill = GameExtensions::Battle::Marker::Bar(actor, view.Length(), YR_BarFill(view.Count(ratio), 0));
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(&actor)) return;
	if (YR::Tutorial::Wants(YR::Tutorial::Kind::SelectedHealth) && actor.IsSelected) {
		view.Bounds(YR::Display::CurrentBattleView(), [&](int x,int y,int w,int h) {
			YR::Tutorial::Mark(YR::Tutorial::Kind::SelectedHealth,
				YR::Tutorial::Clip({clip.X+x,clip.Y+y,w,h},{clip.X,clip.Y,clip.Width,clip.Height}));
		});
	}
#endif
	Submit_Health_Pips(view, static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes), frame, fill, clip);
}
} // namespace
#endif

// FUNCTION: GAMEMD 0x006F5190
void TechnoClass::Draw_Post_Render(Point2D const & point, Rect const & cliprect) const
{
	if (IsSinking) {
		return;
	}

	if (BombVisible && AttachedBomb != NULL) {
		if (!Map[Get_Cell()].Is_Shrouded()) {
			Point2D pixel;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool centered = GameExtensions::Battle::BombCenter(*this, true);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
			const Coord anchor = centered ? Center_Coord() : Render_Coord();
#if defined(YR_X64_DX11)
			YR::Display::ProjectObject(*this, anchor, pixel);
#else
			TacticalMap->Coord_To_Pixel(anchor, pixel);
#endif
			if (auto *icon = AttachedBomb->Icon(); icon && icon->Get_Count() > 0)
#if defined(YR_X64_DX11)
				Draw_Unit_Marker(*MouseDrawer, icon, AttachedBomb->Get_Current_Flicker_Frame(), pixel, TacticalRect, SHAPE_ALPHA);
#else
				Draw_Shape(*LogicalSurface, *MouseDrawer, icon, AttachedBomb->Get_Current_Flicker_Frame(), pixel, TacticalRect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA));
#endif
#else
			TacticalMap->Coord_To_Pixel(Render_Coord(), pixel);
			Draw_Shape(*LogicalSurface, *MouseDrawer, Rule->BOMBCURS_SHP, AttachedBomb->Get_Current_Flicker_Frame(), pixel, TacticalRect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA));
#endif
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI == RTTI_BUILDING && MouseDrawer) {
		const auto markers = YR::PowerOverlay::Select(*static_cast<BuildingClass const *>(this),
			PlayerPtr, Session.MultiplayerObserver, *Rule);
		if ((markers.wrench || markers.power) && !Map[Get_Cell()].Is_Shrouded()) {
			Point2D pixel;
#if defined(YR_X64_DX11)
			const bool projected = YR::Common::Detail::OnThread() && TacticalMap &&
				YR::Display::ProjectObject(*this, Render_Coord(), pixel);
#else
			const bool projected = YR::Common::Project(TacticalMap, Render_Coord(), pixel);
#endif
			if (projected) markers.Draw(pixel, Frame, Options.Normalize_Delay(14) / 4,
				[&](ShapeSet const *shape, int frame, Point2D pos) {
#if defined(YR_X64_DX11)
					Draw_Unit_Marker(*MouseDrawer, shape, frame, pos, cliprect, SHAPE_ALPHA);
#else
					YR::Common::LocalCanvas(LogicalSurface, cliprect).Image(MouseDrawer, shape, frame, pos,
						ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA));
#endif
				});
		}
	}
#else
	if (this != NULL && RTTI == RTTI_BUILDING && ((BuildingClass const *)((RTTI == RTTI_BUILDING) ? this : NULL))->IsRepairing) {
		if (!Map[Get_Cell()].Is_Shrouded()) {
			Point2D pixel;
			TacticalMap->Coord_To_Pixel(Render_Coord(), pixel);
			int frame = Options.Normalize_Delay(14) / 4;
			if (frame < 2) frame = 2;
			Draw_Shape(*LogicalSurface, *MouseDrawer, (ShapeSet const *)BuildingTypeClass::WrenchShapes, 6 * (Frame % frame) / (frame - 1), pixel, cliprect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA));
		}
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool disguised = !Session.MultiplayerObserver && IsDisguisedAs(PlayerPtr);
	const bool visibleBody = Visual_Character() != VISUAL_HIDDEN;
	const bool visibleMarker = !disguised && visibleBody;
	// Only the insignia may use a visible disguise. Keep all other markers hidden.
	if (visibleBody) {
#else
	if (!IsDisguisedAs(PlayerPtr) && Visual_Character() != VISUAL_HIDDEN) {
#endif
		DrawVeterancyPips(point, cliprect);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}

	if (IsSelected) {
		if (RTTI == RTTI_BUILDING) {

			int color = WHITE;
			if (HeightAGL < -4) {
				color = BLACK;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto dim = TClass->Lepton_Dimensions();
			const SelectionPainter paint{NormalDrawer->Convert_Pixel(color)};
			const auto center = Center_Coord();
			const SelectionView box({center.X, center.Y, center.Z}, {dim.X, dim.Y, dim.Z});
			box.PostBeforeHealth(paint);
			if (Strength > 0 && (House->Is_Ally(PlayerPtr) || Rule->IsHealthBar)) {
				Draw_Health_Bar_Old(point, cliprect);
			}
			box.PostAfterHealth(paint);
#else
			Point3D dim = TClass->Lepton_Dimensions();
			int x = dim.X / 2;
			int y = dim.Y / 2;
			color = NormalDrawer->Convert_Pixel(color);
			Coord center = Center_Coord();

			if (RTTI != RTTI_INFANTRY) {
				Draw_Double_Selection_Bracket(center + Coord(x, y, 0), center + Coord(-x, y, 0), color);
				Draw_Double_Selection_Bracket(center + Coord(x, y, 0), center + Coord(x, -y, 0), color);
				Draw_Double_Selection_Bracket(center + Coord(-x, y, 0), center + Coord(-x, y, dim.Z), color);
				Draw_Double_Selection_Bracket(center + Coord(x, -y, 0), center + Coord(x, -y, dim.Z), color);
			}

			if (Strength > 0 && (House->Is_Ally(PlayerPtr) || Rule->IsHealthBar)) {
				Draw_Health_Bar_Old(point, cliprect);
			}

			if (RTTI != RTTI_INFANTRY) {
				Draw_Single_Selection_Bracket(center + Coord(x, y, 0), center + Coord(x, y, dim.Z), color);
				Draw_Single_Selection_Bracket(center + Coord(x, -y, dim.Z), center + Coord(x, y, dim.Z), color);
				Draw_Single_Selection_Bracket(center + Coord(-x, y, dim.Z), center + Coord(x, y, dim.Z), color);
			} else {
				Draw_Single_Selection_Bracket(center + Coord(-x, y, 0), center + Coord(x, y, 0), color);
				Draw_Single_Selection_Bracket(center + Coord(-x, y, 0), center + Coord(-x, y, dim.Z), color);
				Draw_Single_Selection_Bracket(center + Coord(x, -y, dim.Z), center + Coord(x, -y, 0), color);
				Draw_Single_Selection_Bracket(center + Coord(x, -y, dim.Z), center + Coord(-x, -y, dim.Z), color);
			}
#endif
		}

		Draw_Health_Bar(point, cliprect, false);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Preserve the existing hover rule for disguises. Automatic bars must
	// never reveal hidden or disguised objects, even when their HP changes.
	const bool hoverBar = !IsSelected && ((IsMouseHovering && (!disguised || GetDisguiseHouse(true))) ||
		(visibleMarker && Strength > 0 && (Options.HealthBarMode == 1 ||
			(Options.HealthBarMode == 2 && Strength < TClass->MaxStrength) ||
			GameExtensions::Battle::Marker::Bar(*this,0,0)==1)));
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	if (hoverBar) {
		Draw_Health_Bar(point, cliprect, true);
	} else if (!IsSelected && visibleMarker && GameExtensions::Battle::Enabled(YR_B_MARKER)) {
		// No native bar for this object. Still allow persistent markers.
		GameExtensions::Battle::Marker::Paint(*this,point.X,point.Y,false,YR_B_MARKER_BEFORE);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		GameExtensions::Battle::Marker::Paint(*this,point.X,point.Y,false,YR_B_MARKER_AFTER);
	}
#else
	if (IsMouseHovering && !IsSelected) {
		if (IsDisguisedAs(PlayerPtr)) {
			if (GetDisguiseHouse(true)) {
				Draw_Health_Bar(point, cliprect, true);
			}
		} else {
			Draw_Health_Bar(point, cliprect, true);
		}
	}
#endif

#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
	if (visibleMarker && IsSelected && TacticalMap && CurrentObject.Count()==1 && CurrentObject[0]==this) {
		GameExtensions::SelectionVisuals::DrawMembers(*this,*TacticalMap,point.X,point.Y);
		if (!YR::Display::ActorCurrent(this)) return;
	}
	if (visibleMarker && NormalDrawer && TacticalMap)
		Draw_Status_Progress(*this, cliprect);
#endif
	if (TalkBubbleOwner == this && TalkBubbleType > 0 && (int)TalkBubbleTimer > 0) {
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
		Draw_Unit_Marker(*NormalDrawer, (ShapeSet const *)ObjectTypeClass::TalkBubbleShapes, TalkBubbleType - 1, point, cliprect);
#else
		Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::TalkBubbleShapes, TalkBubbleType - 1, point, cliprect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL));
#endif
	}
}

// FUNCTION: GAMEMD 0x006F5EF0
void TechnoClass::Draw_Double_Selection_Bracket(Coord const & coord1, Coord const & coord2, int color)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SelectionView::Double({coord1.X, coord1.Y, coord1.Z}, {coord2.X, coord2.Y, coord2.Z}, SelectionPainter{color});
#else
	Coord c1 = (coord1 + coord1 + coord1 + coord2) / 4;
	Coord c2 = (coord2 + coord2 + coord2 + coord1) / 4;

	if (coord1.Z > c1.Z) {
		TacticalMap->Draw_3D_Line(coord1, c1, color, 0);
	} else {
		TacticalMap->Draw_3D_Line(c1, coord1, color, 0);
	}

	if (coord2.Z > c2.Z) {
		TacticalMap->Draw_3D_Line(coord2, c2, color, 0);
	} else {
		TacticalMap->Draw_3D_Line(c2, coord2, color, 0);
	}
#endif
}

// FUNCTION: GAMEMD 0x006F6030
void TechnoClass::Draw_Single_Selection_Bracket(Coord const & coord1, Coord const & coord2, int color)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SelectionView::Single({coord1.X, coord1.Y, coord1.Z}, {coord2.X, coord2.Y, coord2.Z}, SelectionPainter{color});
#else
	Coord c1 = (coord1 + coord1 + coord1 + coord2) / 4;

	if (coord1.Z > c1.Z) {
		TacticalMap->Draw_3D_Line(coord1, c1, color, 0);
	} else {
		TacticalMap->Draw_3D_Line(c1, coord1, color, 0);
	}
#endif
}

// FUNCTION: GAMEMD 0x006F60C0
void TechnoClass::Draw_Health_Bar_Old(Point2D const &, Rect const &) const
{
}

// FUNCTION: GAMEMD 0x006F60D0
void TechnoClass::Draw_Pre_Render(Point2D const & point, Rect const & cliprect) const
{
	if (RTTI == RTTI_BUILDING && IsSelected) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto dim = TClass->Lepton_Dimensions();
		const SelectionPainter paint{NormalDrawer->Convert_Pixel(HeightAGL < -4 ? BLACK : WHITE)};
		const auto center = Center_Coord();
		const SelectionView box({center.X, center.Y, center.Z}, {dim.X, dim.Y, dim.Z});
		box.Pre(paint);
#else
		if (RTTI != RTTI_INFANTRY) {
			int color = WHITE;
			if (HeightAGL < -4) {
				color = BLACK;
			}
			Point3D dim = TClass->Lepton_Dimensions();
			dim.X /= 2;
			dim.Y /= 2;
			color = NormalDrawer->Convert_Pixel(color);
			Coord center = Center_Coord();
			Draw_Double_Selection_Bracket(center + Coord(-dim.X, -dim.Y, 0), center + Coord(-dim.X, -dim.Y, dim.Z), color);
			Draw_Double_Selection_Bracket(center + Coord(-dim.X, -dim.Y, 0), center + Coord(dim.X, -dim.Y, 0), color);
			Draw_Double_Selection_Bracket(center + Coord(-dim.X, -dim.Y, 0), center + Coord(-dim.X, dim.Y, 0), color);
			Draw_Double_Selection_Bracket(center + Coord(-dim.X, -dim.Y, dim.Z), center + Coord(-dim.X, dim.Y, dim.Z), color);
			Draw_Double_Selection_Bracket(center + Coord(-dim.X, -dim.Y, dim.Z), center + Coord(dim.X, -dim.Y, dim.Z), color);
		}
#endif
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
struct CounterDrawContext { Point2D anchor; const Rect& clip; const TechnoClass& actor; };
void __cdecl PaintCounterBar(void* raw,const YR_CounterBarV1* bar)
{
	if (!bar || !bar->image || !*bar->image || bar->count<0 || bar->rounds<0 ||
		int64_t(bar->count)+bar->rounds>INT_MAX || unsigned(bar->mode)>YR_BAR_PIPS ||
		std::abs(int64_t(bar->spacing))>8192) return;
	const auto& ctx=*static_cast<CounterDrawContext*>(raw);
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(&ctx.actor)) return;
#endif
	const auto* art=static_cast<const ShapeSet*>(AresUI::Shape(bar->image));
	if (!art || art->Get_Count()<=0 || art->Get_Width()<=0 || art->Get_Width()>8192) return;
	auto draw=[&](const ShapeSet* shape,int frame,Point2D at) {
		if (!shape || frame<0 || frame>=shape->Get_Count()) return;
#if defined(YR_X64_DX11)
		Draw_Unit_Marker(*NormalDrawer,shape,frame,at,ctx.clip);
#else
		Draw_Shape(*LogicalSurface,*NormalDrawer,shape,frame,at,ctx.clip,ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER));
#endif
	};
	const int64_t x=int64_t(ctx.anchor.X)+bar->x,y=int64_t(ctx.anchor.Y)+bar->y;
	auto at=[&](const ShapeSet* shape,int frame,int64_t px,int64_t py) {
		if (px>=INT_MIN && px<=INT_MAX && py>=INT_MIN && py<=INT_MAX)
			draw(shape,frame,Point2D(int(px),int(py)));
	};
	if (bar->box && *bar->box && bar->box_frame>=0)
		at(static_cast<const ShapeSet*>(AresUI::Shape(bar->box)),bar->box_frame,
			x+bar->box_x,y+bar->box_y);
	const int spacing=bar->spacing ? bar->spacing : art->Get_Width();
	const auto* pips=bar->mode==YR_BAR_PIPS ? reinterpret_cast<const YR_CounterPipsV1*>(bar) : nullptr;
	const int filled=bar->count+bar->rounds;
	const int count=pips ? pips->total : filled;
	if (count<filled) return;
	const int64_t left=bar->mode==YR_BAR_GROUPS || pips ? (int64_t(count)-1)*spacing/2 : 0;
	const auto range=counter_geometry::visible(count,x-left,spacing,ctx.clip.X,ctx.clip.Width,art->Get_Width());
	// Per drawn bar, visit only potentially visible sprites; clipping bounds
	// work for arbitrarily long configured strips without allocating cells.
	if (GameTrace::effectEvents && range.first<range.last && bar->frame>=0 && bar->frame<art->Get_Count())
		std::fprintf(GameTrace::effectEvents,"P %d %d %d %d %d %d\n",Frame,ctx.actor.Fetch_ID(),
			bar->frame,bar->count,int(range.first),int(range.last));
	for (int64_t i=range.first;i<range.last;++i)
		at(art,i<bar->count ? bar->frame : i<filled ? bar->round_frame : pips->empty_frame,
			x+i*spacing-left,y);
}
}
#endif

// FUNCTION: GAMEMD 0x006F64A0
void TechnoClass::Draw_Health_Bar(Point2D const & xpoint, Rect const & cliprect, bool sensed_underground) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Fetch_RTTI() == RTTI_BUILDING && static_cast<BuildingClass const*>(this)->Class->IsFirestormWall) return;
	const bool customMarker=GameExtensions::Battle::Enabled(YR_B_MARKER);
	const auto viewer = YR::Display::CurrentBattleView();
	const YR::ECS::HealthPoint anchor{xpoint.X, xpoint.Y};
	const int hide=customMarker ? GameExtensions::Battle::Marker::Paint(*this,xpoint.X,xpoint.Y,true,YR_B_MARKER_BEFORE) : 0;
#if defined(YR_X64_DX11)
	if (customMarker && !YR::Display::ActorCurrent(this)) return;
#endif
	const auto paintShield=[&](const ShapeSet* shp,int frame,const Point2D& point,bool alpha) {
#if defined(YR_X64_DX11)
		if (alpha) Draw_Unit_Marker(*NormalDrawer,shp,frame,point,cliprect,SHAPE_ALPHA);
		else Draw_Unit_Marker(*NormalDrawer,shp,frame,point,cliprect);
#else
		Draw_Shape(*LogicalSurface,*NormalDrawer,shp,frame,point,cliprect,
			ShapeFlags_Type((alpha ? SHAPE_ALPHA : 0)|SHAPE_WIN_REL|SHAPE_CENTER));
#endif
	};
#endif
	if (RTTI == RTTI_BUILDING) {
		Get_Height_AGL();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto dim = TClass->Lepton_Dimensions();
		const auto layout = YR::ECS::BuildingHealthLayout::Projected(dim.X, dim.Y, dim.Z, [](int x, int y, int z) {
			const auto point = TacticalMap->Coord_To_Pixel_Absolute(Coord(x, y, z));
			return YR::ECS::HealthPoint{point.X, point.Y};
		});
		const Point2D p2(layout.base.x, layout.base.y);
		if (!(hide & YR_B_HIDE_BAR)) {
			const auto view = HealthView::Building(viewer, anchor, layout);
			view.DrawShield(viewer, [&](YR::ECS::HealthPoint start, int length) {
				GameExtensions::Shield::DrawBar(*this,Point2D(start.x,start.y),length,false,paintShield);
			});
			const int frame = Is_Yellow_HP() ? 2 : Is_Red_HP() ? 4 : 1;
			Draw_Native_Health(*this, view, HealthRatio, frame, cliprect);
		}
#else
		Point3D dim = TClass->Lepton_Dimensions();
		Coord coord = dim - dim / 2;
		coord.Z = dim.Z;
		coord.X = -coord.X;

		Point2D p0 = TacticalMap->Coord_To_Pixel_Absolute(coord);
		coord.X = -coord.X;
		coord.Y = -coord.Y;
		coord.X = -coord.X;
		Point2D p1 = TacticalMap->Coord_To_Pixel_Absolute(coord);
		coord.Z = 0;
		coord.Y = -coord.Y;
		Point2D p2 = TacticalMap->Coord_To_Pixel_Absolute(coord);
		coord.X = -coord.X;
		coord.Y = -coord.Y;
		coord.X = -coord.X;

		int barlen = (p0.Y - p1.Y) / 2;

		int n = (int)(HealthRatio * barlen);
		if (n <= 1) {
			n = 1;
		}
		if (n >= barlen) {
			n = barlen;
		}

		int condcolor = 1;
		if (Is_Yellow_HP()) {
			condcolor = 2;
		} else if (Is_Red_HP()) {
			condcolor = 4;
		}

		Point2D bar(4 * barlen, 2 - 2 * barlen);
		int index;

		for (index = 0; index < n; index++) {
			Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::PipShapes, condcolor, xpoint + p0 + bar + Point2D(3, 2) - Point2D(4 * index, -2 * index), cliprect, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER));
		}

		for (index = n; index < barlen; index++) {
			Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::PipShapes, 0, xpoint + p0 + bar + Point2D(3, 2) - Point2D(4 * index, -2 * index), cliprect, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER));
		}
#endif

		bool showpips = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Session.MultiplayerObserver || (PlayerPtr && (House->Is_Ally(PlayerPtr) || (SpiedBy & PlayerPtr->Spy_Mask())))) {
#else
		if (House->Is_Ally(PlayerPtr) || (SpiedBy & (1 << PlayerPtr->Class->House))) {
#endif
			showpips = true;
		}
		if (this != NULL && RTTI == RTTI_BUILDING) {
			BuildingClass const * building = (RTTI == RTTI_BUILDING) ? (BuildingClass const *)this : NULL;
			if (building->Class->CanBeOccupied) {
				showpips = true;
			}
		}
		if (TClass->PipsDrawForAll || showpips) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!(hide & YR_B_HIDE_PIPS))
#endif
			Draw_Pips(xpoint + p2, xpoint, cliprect);
		}

	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!(hide & YR_B_HIDE_BAR)) GameExtensions::Shield::DrawBar(*this,xpoint,0,(hide&YR_B_HIDE_BOARD)!=0,paintShield);
		int pip_rows = 1;
		CounterDrawContext bars{xpoint+Point2D(0,TClass->PixelSelectionBracketDelta-(RTTI==RTTI_INFANTRY ? 24 : 25)),cliprect,*this};
		GameExtensions::Counters::DrawBars(*this,&bars,PaintCounterBar);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		const int delta = TClass->PixelSelectionBracketDelta;
		const bool infantry = RTTI == RTTI_INFANTRY;
		const auto* board = static_cast<const ShapeSet*>(ObjectTypeClass::SelectShapes);
		int health_bar_count = 17;
		if (!infantry) {
			if ((RTTI == RTTI_UNIT || RTTI == RTTI_AIRCRAFT) && ObjectTypeClass::PipShapes) {
				const auto* service = GameExtensions::Lookup<YR_HealthBarV1>(YR_HEALTH_BAR_SERVICE, 1);
				const auto* bar = GameExtensions::Presentation::Health(service, TClass->Name());
#if defined(YR_X64_DX11)
				if (!YR::Display::ActorCurrent(this)) return;
#endif
				if (bar) {
					// Theater cache also remembers misses. An absent board must
					// keep native dimensions even while the unit is not selected.
					const auto* shp = static_cast<const ShapeSet*>(AresUI::Shape(bar->board));
					if (shp && shp->Get_Count() > 0 && shp->Get_Width() > 0 && shp->Get_Height() > 0) {
						board = shp;
						health_bar_count = bar->length;
						pip_rows = bar->rows;
					}
				}
			}
		}
		const auto view = HealthView::Mobile(viewer, anchor, delta, infantry, health_bar_count, pip_rows);
		if (IsSelected && !(hide & YR_B_HIDE_BOARD)) Submit_Health_Board(view, board, cliprect);
		if (!(hide & YR_B_HIDE_BAR)) {
			const double ratio = HealthRatio;
			Draw_Native_Health(*this, view, ratio, HealthView::MobileFrame(ratio, Rule->ConditionYellow, Rule->ConditionRed), cliprect);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
		}
#else
		Point2D offset;
		int health_bar_count;

		if (RTTI == RTTI_INFANTRY) {
			if (IsSelected) {
				Point2D adjust(11, TClass->PixelSelectionBracketDelta - 25);
				Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::SelectShapes, 1, xpoint + adjust, cliprect, ShapeFlags_Type(SHAPE_ALPHA|SHAPE_WIN_REL|SHAPE_CENTER));
			}
			offset = Point2D(-5, -24);
			offset.Y += TClass->PixelSelectionBracketDelta;
			health_bar_count = 8;
		} else {
			if (IsSelected) {
				Point2D adjust(1, TClass->PixelSelectionBracketDelta - 26);
				Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::SelectShapes, 0, xpoint + adjust, cliprect, ShapeFlags_Type(SHAPE_ALPHA|SHAPE_WIN_REL|SHAPE_CENTER));
			}
			offset = Point2D(-15, -25);
			offset.Y += TClass->PixelSelectionBracketDelta;
			health_bar_count = 17;
		}

		int n = (int)(HealthRatio * health_bar_count);
		if (n <= 1) {
			n = 1;
		}
		if (n >= health_bar_count) {
			n = health_bar_count;
		}

		int shapenum = 16;
		if (HealthRatio <= Rule->ConditionYellow) {
			shapenum = 17;
		}
		if (HealthRatio <= Rule->ConditionRed) {
			shapenum = 18;
		}

		for (int index = 0; index < n; index++) {
			Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::PipShapes, shapenum, xpoint + offset + Point2D(2 * index, 0), cliprect, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER));
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Session.MultiplayerObserver || (PlayerPtr && (House->Is_Ally(PlayerPtr) || (SpiedBy & PlayerPtr->Spy_Mask())))) {
#else
		if (House->Is_Ally(PlayerPtr) || (SpiedBy & (1 << PlayerPtr->Class->House))) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Reuse native pip visibility. A custom cargo bar can coexist
			// with other scales, including PipScale=none.
			if ((TClass->Capacity > 0 || GameExtensions::Counters::Active(YR_CT_CARGO)) && NormalDrawer && GameExtensions::RulesActive()) {
				const auto* api = GameExtensions::Lookup<YR_CargoDisplayV1>(YR_CARGO_DISPLAY_SERVICE,1);
				auto drawCargo=[&](const YR_CargoStyleV1* bar,double amount,int capacity) {
				if (bar && bar->count>=0 && bar->spacing>=0 && !bar->image[127] && !bar->box[127]) {
					const bool infantry = RTTI==RTTI_INFANTRY;
					const int count = bar->count ? bar->count : infantry ? 3 : 5;
					YR_CargoRunsV1 runs{};
					const bool validRuns = api->runs(amount,capacity,count,&runs);
#if defined(YR_X64_DX11)
					if (!YR::Display::ActorCurrent(this)) return;
#endif
					if (validRuns &&
						runs.full>=0 && unsigned(runs.partial)<=1 && runs.empty>=0 &&
						int64_t(runs.full)+runs.partial+runs.empty==count) {
						auto* icon = static_cast<const ShapeSet*>(*bar->image ? AresUI::Shape(bar->image) :
							infantry ? ObjectTypeClass::PipShapes : ObjectTypeClass::Pip2Shapes);
						const int64_t x=int64_t(xpoint.X)+bar->x;
						const int64_t y=int64_t(xpoint.Y)+TClass->PixelSelectionBracketDelta-25+bar->y;
						auto mark = [&](const ShapeSet* shape,int frame,int64_t px,int64_t py) {
							if (!shape || frame<0 || frame>=shape->Get_Count() || px<INT32_MIN || px>INT32_MAX ||
								py<INT32_MIN || py>INT32_MAX) return;
							const Point2D point{int(px),int(py)};
#if defined(YR_X64_DX11)
							Draw_Unit_Marker(*NormalDrawer,shape,frame,point,cliprect);
#else
							Draw_Shape(*LogicalSurface,*NormalDrawer,shape,frame,point,cliprect,
								ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER));
#endif
						};
						if (icon && icon->Get_Width()>0 && icon->Get_Height()>0) {
							if (*bar->box && bar->box_frame>=0)
								mark(static_cast<const ShapeSet*>(AresUI::Shape(bar->box)),bar->box_frame,x+bar->box_x,y+bar->box_y);
							GameExtensions::CargoView::Icons(*bar,runs,x,icon->Get_Width(),cliprect.X,
								int64_t(cliprect.X)+cliprect.Width,icon->Get_Count(),
								[&](int frame,int px) { mark(icon,frame,px,y); });
						}
					}
				}
				};
				if (api && api->style && api->runs) {
					GameExtensions::Counters::Cargo cargo;
					const auto gathered = GameExtensions::Counters::Gather(*this,-1,&cargo);
#if defined(YR_X64_DX11)
					if (!YR::Display::ActorCurrent(this)) return;
#endif
					if (gathered>=0) {
						for (int i=0;i<4;++i) if (cargo.styles[i] && cargo.capacities[i]>0 && cargo.capacities[i]<=INT_MAX) {
							drawCargo(cargo.styles[i],cargo.amounts[i],int(cargo.capacities[i]));
#if defined(YR_X64_DX11)
							if (!YR::Display::ActorCurrent(this)) return;
#endif
						}
					} else if (TClass->Capacity>0) {
#if defined(YR_X64_DX11)
						const int capacity = TClass->Capacity;
						const double amount = Storage.Get_Total_Amount();
						const auto* style = api->style(TClass->Name(),capacity);
						if (!YR::Display::ActorCurrent(this)) return;
						drawCargo(style,amount,capacity);
						if (!YR::Display::ActorCurrent(this)) return;
#else
						drawCargo(api->style(TClass->Name(),TClass->Capacity),Storage.Get_Total_Amount(),TClass->Capacity);
#endif
					}
				}
			}
			if (!(hide & YR_B_HIDE_PIPS)) {
				Draw_Pips(xpoint + Point2D(-10, 10), xpoint, cliprect);
#if defined(YR_X64_DX11)
				if (!YR::Display::ActorCurrent(this)) return;
#endif
				Draw_Mobile_Group(*this, view, cliprect);
			}
#else
			Draw_Pips(xpoint + Point2D(-10, 10), xpoint, cliprect);
#endif
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (customMarker) {
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		GameExtensions::Battle::Marker::Paint(*this,xpoint.X,xpoint.Y,true,YR_B_MARKER_AFTER);
	}
#endif
}

// FUNCTION: GAMEMD 0x006F6AC0
bool TechnoClass::Limbo(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Sea::Remove(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameActive && !IsInLimbo && CounterData) GameExtensions::Counters::Slots::Removed(*this,true);
	if (Observations) {
		if (!(Fetch_RTTI()==RTTI_BUILDING && TClass->UndeploysInto && CurrentMission==MISSION_DECONSTRUCTION && Status==2))
		{
			const YR::Common::Combat::Engine::Identity recipient(this);
			GameExtensions::Obs::PAE::Update(*this,YR_AE_ENTRY);
			if (!recipient.Matches(this) || !Observations) return false;
		}
		Observations->charge={};
		for (auto& item:Observations->slots) GameExtensions::Obs::EndIndicator(*this,item.second.state);
		Observations->dirty=true;
	}
	GameExtensions::Aiming::Forget(*this);
	if (SquadMarker) {
		AnimClass* marker=SquadMarker;
		SquadMarker=nullptr;
		marker->Delete_Me();
	}
	if (MobileLight) {
		MobileLight->Delete_Me();
		MobileLight = nullptr;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsInLimbo && Effects.Head) Effects.Hide(true);
#endif
	if (!IsInLimbo && TClass != NULL) {
		if (TClass->RevealToAll) {
			vt_entry_48C(0, 0, 1, PlayerPtr);
		} else {
			vt_entry_48C(0, 0, 0, 0);
		}
		Map.RevealArea3(Coord(Position), LastSightRange - 3, LastSightRange + 3, false);
		if (TClass->GapGenerator) {
			DestroyGap();
		}
		if (TClass->BombSight != 0) {
			BombListInstance.RemoveDetector(this);
		}
		if (TClass->OpenTopped) {
			TechnoClass * passenger = Cargo.Attached_Object();
			if (passenger != NULL) {
				do {
					passenger->Assign_Target(NULL);
					passenger = (TechnoClass *)passenger->Next;
				} while (passenger != NULL && (passenger->AbstractFlags & 4));
			}
		}
		House->Tracking_Active_Remove(this, false);
		if (Risk() > 0) {
			if (this != NULL && (AbstractFlags & 4)) {
				CellClass * cell = &Map[((FootClass *)this)->LastAdjacencyCell];
				if (cell != NULL) {
					cell->Adjust_Threat(Owner(), -ThreatPosed);
					ThreatPosed = 0;
				}
			} else {
				CellClass * cell = Get_Cell_Ptr();
				if (cell != NULL) {
					cell->Adjust_Threat(Owner(), -ThreatPosed);
					ThreatPosed = 0;
				}
			}
		}
		if (IsRadarTracked) {
			Radar_Untrack();
		}
		TurretRotateSoundController.EndLooping();
		IsTurretRotateSoundPlaying = true;
		TurretIsRotating = 0;
		GattlingSoundController.EndLooping();
		IsGattlingSoundPlaying = false;
		unknown_4BC = 0;
		UnusedGattlingSoundController.EndLooping();
		IsUnusedGattlingSoundPlaying = false;
		unknown_4D8 = 0;
	}
	const bool removed=BASECLASS::Limbo();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (removed) {
        GameExtensions::Counters::InvalidateEchoSources();
        if (CounterData) GameExtensions::Counters::EndFields(*this);
    }
    if (removed && CounterData && Fetch_RTTI()==RTTI_AIRCRAFT)
		GameExtensions::Units::ResetMagazineDock(*static_cast<AircraftClass*>(this));
	if (removed) GameExtensions::Shield::Release(*this);
	if (removed) GameExtensions::Units::Parts::Hide(*this);
	if (removed) GameExtensions::Units::HiddenDeath(*this);
	if (removed && GameExtensions::Battle::Enabled(YR_B_MOTION)) GameExtensions::Battle::Motion(*this,true);
	if (removed && GameExtensions::Modules::claimed) GameExtensions::Modules::ForgetClaims(Fetch_ID());
	if (removed) GameExtensions::Battle::Wreck::Removed(*this);
#endif
	return removed;
}

// FUNCTION: GAMEMD 0x006F6CA0
bool TechnoClass::Unlimbo(Coord const & coord, Dir256 dir)
{
	if (BASECLASS::Unlimbo(coord, dir)) {
		IsInPlayfield = Map.In_Local_Radar(coord.As_Cell());
		if (!IsActive) {
			return(true);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Units::ForgetDeath(*this);
		HiddenTick=HiddenRole::None;
		// A returning rider is already out of limbo. Coalesce the inner transfer
		// so observers see both the new owner and its active count.
		std::optional<YR::Common::Engine::OwnerTransfer> returning;
		const YR::Common::Combat::Engine::Identity exiting(PassengerOriginalHouse ? this : nullptr);
		if (PassengerOriginalHouse) {
			returning.emplace(*this, PassengerOriginalHouse, YR::Common::OwnerReason::Dependent);
			Restore_Passenger_Owner();
			if (!exiting.Matches(this) || !IsActive) return false;
		}
#endif
		UpdateSight(0, 0, 0, 0, 0);
		Map.RevealArea3(Coord(Position), 0, LastSightRange + 3, false);
		if (TClass->BombSight != 0) {
			BombListInstance.AddDetector(this);
		}
		House->Tracking_Active_Add(this, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (returning) {
			returning->Commit();
			if (!exiting.Matches(this) || !IsActive || IsInLimbo) return false;
		}
		GameExtensions::Obs::Seed(*this);
		if (Tag) {
			const YR::Common::Combat::Engine::Identity spawned(this);
			GameExtensions::Obs::PAE::Seed(*this);
			if (!spawned.Matches(this) || !IsActive) return false;
		} else GameExtensions::Obs::PAE::Seed(*this);
		if (!CaptureManager && GameExtensions::Counters::Slots::Controller(*this))
			CaptureManager=new CaptureManagerClass(this,1,false);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (RTTI==RTTI_BUILDING && !ScenarioInit) {
			auto& site=*static_cast<BuildingClass*>(this);
			const auto* b=GameExtensions::RuleViews::BuildingPolicy(site.Class);
			if (b && !site.Class->IsLaserFence && (b->random || b->face>=0)) {
				if (site.ConstructionFacing<0) site.ConstructionFacing=GameExtensions::RuleViews::StartFacing(*b,site.ConstructionFacing);
				dir=Dir256(site.ConstructionFacing);
			}
		}
#endif
		PrimaryFacing.Set(dir);
		BarrelPitch.Set(DIR_E << 8);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BarrelPitch.Set(DirType(DIR_E << 8) - (TClass->FireAngle << 8));
#else
		BarrelPitch.Set_Desired(DirType(DIR_E << 8) - (TClass->FireAngle << 8));
#endif
		IsTurretRotateSoundPlaying = true;
		TurretIsRotating = 0;
		if (RTTI == RTTI_INFANTRY) {
			UnlimboingInfantry = true;
		}
		Enter_Idle_Mode(true);
		UnlimboingInfantry = false;
		if (Ready_To_Next_Mission()) {
			Commence();
		}
		SightIncrease = Get_Sight_Bonus(coord);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TClass->Defence.HasSpotlight) AresDefence::SyncLight(*this);
		if (!InitialPayloadApplied) {
			TClass->InitialPayload.Apply(*this);
			GameExtensions::Units::InitialLift(*this);
		}
#endif
		if (!Map.In_Local_Radar(coord.As_Cell())) {
			IsDiscoveredByPlayer = false;
		}
		CellClass * cell = Get_Cell_Ptr();
		if (cell != NULL) {
			cell->Adjust_Threat(Owner(), ThreatPosed = Risk());
		}
		RadarPos = Map.Coord_To_Radar_Pixel(PositionCoord, true);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006F6F40
int TechnoClass::Get_Sight_Bonus(Coord const & coord)
{
	return(10 * (coord.Z / Rule->LeptonsPerSightIncrease));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static YR::ECS::RangeElevation Shot_Elevation(const TechnoClass& actor, const AbstractClass& target)
{
	if (!actor.On_Ground() || !target.On_Ground()) return {};
	const auto from = actor.Center_Coord().As_Cell();
	const auto to = target.Center_Coord().As_Cell();
	return YR::ECS::RangeElevation::Read(Map[from].GetLevel(), Map[to].GetLevel(),
		Rule->ElevationIncrement, Rule->ElevationIncrementBonus, Rule->ElevationBonusCap);
}

// Base range queries have no target and skip the attack-only adjustments.
// In_Weapon_Range handles native unlimited range before any provider runs.
static int Effective_Weapon_Range(const TechnoClass& actor, const WeaponTypeClass& weapon,
	const AbstractClass* target = nullptr)
{
	int range = GameExtensions::Battle::FireGeometry::Reach(actor, weapon, target, weapon.Range);
	range = GameExtensions::Obs::PAE::Range(actor, weapon, range);
	if (target || range != -512)
		range = GameExtensions::Battle::RearmRange(actor, weapon, target, range, false);
	return range;
}
#endif

// FUNCTION: GAMEMD 0x006F6F60
int TechnoClass::Elevation_Distance(AbstractClass const * target) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Shot_Elevation(*this, *target).Direct();
#else
	if (!On_Ground() || !target->On_Ground()) {
		return(0);
	}
	Cell mycell = Center_Coord().As_Cell();
	Cell theircell = target->Center_Coord().As_Cell();
	CellClass * mine = &Map[mycell];
	CellClass * theirs = &Map[theircell];
	int diff = (mine->GetLevel() - theirs->GetLevel() < 0) ? 0 : mine->GetLevel() - theirs->GetLevel();
	double bonus = MIN((diff / Rule->ElevationIncrement) * Rule->ElevationIncrementBonus, Rule->ElevationBonusCap);
	int height = LEVEL_LEPTON_H * diff;
	int range = (int)bonus << 8;
	return((int)fastmath::sqrt((double)(range * range + height * height)));
#endif
}

// FUNCTION: GAMEMD 0x006F70E0
int TechnoClass::Elevation_Range_Bonus(AbstractClass const * target) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Shot_Elevation(*this, *target).horizontal;
#else
	if (!On_Ground() || !target->On_Ground()) {
		return(0);
	}
	Cell mycell = Center_Coord().As_Cell();
	Cell theircell = target->Center_Coord().As_Cell();
	CellClass * mine = &Map[mycell];
	CellClass * theirs = &Map[theircell];
	int diff = (mine->GetLevel() - theirs->GetLevel() < 0) ? 0 : mine->GetLevel() - theirs->GetLevel();
	double bonus = MIN((diff / Rule->ElevationIncrement) * Rule->ElevationIncrementBonus, Rule->ElevationBonusCap);
	return((int)bonus << 8);
#endif
}

// FUNCTION: GAMEMD 0x006F7220
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool TechnoClass::In_Weapon_Range(Coord const & coord, AbstractClass * target, WeaponTypeClass * weapon,int extra) const
#else
bool TechnoClass::In_Weapon_Range(Coord const & coord, AbstractClass * target, WeaponTypeClass * weapon) const
#endif
{
	if (target == NULL || weapon == NULL) {
		return(false);
	}
	int range = weapon->Range;
	if (range == -512) {
		return(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::WeaponReach reach{Effective_Weapon_Range(*this, *weapon, target)};
	reach.Movement(extra);
	if (!weapon->Bullet) return false;
	if (target->In_Air()) reach.Add(TClass->AirRangeBonus);
	if (CanOccupyFire()) {
		const bool independent = Fetch_RTTI() == RTTI_BUILDING &&
			GameExtensions::Garrison::Independent(*static_cast<const BuildingClass*>(this));
		reach.Occupy(GetOccupyRangeBonus(), Rule->OccupyWeaponRange, independent);
	}
	if (BunkerLinkedItem && RTTI != RTTI_BUILDING) reach.Cells(Rule->BunkerWeaponRangeBonus);
	if (InOpenToppedTransport && GameExtensions::Units::UsesCabinRules(*this)) {
		if (GameExtensions::Modules::cabinActive)
			reach.value = GameExtensions::Modules::CabinRange(*this, reach.value, Rule->OpenToppedRangeBonus);
		else reach.Cells(Rule->OpenToppedRangeBonus);
	}
	const auto* bullet = weapon->Bullet;
	// Arcs compute their own horizontal bonus after the minimum-range
	// callback. They never consume the direct shot's elevation distance.
	if (bullet->SubjectToElevation && !bullet->IsArcing) reach.Add(Elevation_Distance(target));
	Coord tcoord = target->Center_Coord();
	if (target->On_Ground()) tcoord = YR::ECS::ShotGeometry::Ground(tcoord, Map[tcoord]);
	const int minimum = GameExtensions::Battle::RearmRange(*this, *weapon, target, weapon->MinimumRange, true);
	YR::ECS::ShotGeometry shot{tcoord - coord};
	if (shot.TooClose(minimum)) return false;
	if (bullet->IsArcing) {
		const auto& diff = shot.delta;
		const int dist = shot.Planar();
		if (bullet->SubjectToElevation) reach.Add(Elevation_Range_Bonus(target));
		if (target->Fetch_RTTI() == RTTI_BUILDING && GameExtensions::Battle::Special::RuleValue(*this,
			YR_B_COMBAT_ARC_FOUNDATION, 0, 0, 1, target, weapon, bullet->Fetch_ID())) {
			const auto* type = static_cast<const BuildingClass*>(target)->Class;
			reach.Foundation(type->Height(false), type->Width());
		}
		const int total = reach.value;
#else
	if (target->In_Air()) {
		range += TClass->AirRangeBonus;
	}
	if (CanOccupyFire()) {
		range = (GetOccupyRangeBonus() + Rule->OccupyWeaponRange) << 8;
	}
	if (BunkerLinkedItem != NULL && RTTI != RTTI_BUILDING) {
		range += Rule->BunkerWeaponRangeBonus << 8;
	}
	if (InOpenToppedTransport) {
		range += Rule->OpenToppedRangeBonus << 8;
	}
	BulletTypeClass const * bullet = weapon->Bullet;
	int total = range;
	if (bullet->SubjectToElevation) {
		total = Elevation_Distance(target) + range;
	}
	Coord tcoord = target->Center_Coord();
	if (target->On_Ground()) {
		tcoord.Z = Map.Get_Height_GL(tcoord);
		if (Map[tcoord].IsUnderBridge) {
			tcoord.Z += BRIDGE_LEPTON_HEIGHT;
		}
	}
	int minrange = weapon->MinimumRange;
	if (minrange && (coord - tcoord).Length() < minrange) {
		return(false);
	}
	if (bullet->IsArcing) {
		Coord diff = tcoord - coord;
		int dist = diff.TPoint2D<int>::Length();
		total = range;
		if (bullet->SubjectToElevation) {
			total = Elevation_Range_Bonus(target) + range;
		}
#endif
		if (dist > total) {
			return(false);
		}
		double gravity = weapon->Bullet->IsFloater ? Get_Floater_Gravity() : (double)Rule->Gravity;
		int speed = Calculate_Projectile_Speed(total, gravity);
		if (!Is_Projectile_Trajectory_Valid(speed, dist, diff.Z, gravity)) {
			return(false);
		}
		if (Map[tcoord].IsUnderBridge && tcoord.Z - coord.Z >= 3 * LEVEL_LEPTON_H) {
			return(false);
		}
		if (TrajectoryHelper::FindFirstImpenetrableObstacle(coord, tcoord, weapon, House) != NULL) {
			return(false);
		}
		return(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target->RTTI == RTTI_BUILDING) {
		const auto* type = static_cast<const BuildingClass*>(target)->Class;
		reach.Foundation(type->Height(false), type->Width());
	}
	const bool flat = GameExtensions::Battle::FireGeometry::Flat(*this, *weapon, *target, RTTI == RTTI_AIRCRAFTTYPE);
	if (!shot.Within(reach.value, flat) || YR::ECS::ShotGeometry::BlockedByDeck(coord, tcoord, Map[coord]))
		return false;
#else
	if (target->RTTI == RTTI_BUILDING) {
		total += (((BuildingClass *)target)->Class->Height(false) + ((BuildingClass *)target)->Class->Width()) << 6;
	}
	bool inrange;
	if (RTTI != RTTI_AIRCRAFTTYPE) {
		inrange = (coord - tcoord).Length() <= total;
	} else {
		inrange = (Point2D(coord) - Point2D(tcoord)).Length() <= total;
	}
	if (!inrange) {
		return(false);
	}
	if (Map[coord].IsUnderBridge) {
		int height = Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT;
		if (coord.Z < height && tcoord.Z >= height) {
			return(false);
		}
	}
#endif
	if (TrajectoryHelper::FindFirstImpenetrableObstacle(coord, tcoord, weapon, House) != NULL) {
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x006F7660
bool TechnoClass::TriggersCellInset(AbstractClass * target)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int slot=RTTI==RTTI_INFANTRY ? (TClass->DeployFireWeapon==-1 ?
		What_Weapon_Should_I_Use(target) : TClass->DeployFireWeapon) : IsNotSprayAttack();
	const auto* data=unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot) ?
		Get_Class_Weapon_Data(slot) : nullptr;
	if (target && data && data->Weapon && data->Weapon->AreaFire) {
		const auto* warhead=data->Weapon->WarheadPtr;
#else
	if (IsAreaFire()) {
		WarheadTypeClass const * warhead = GetDeployWeapon()->Weapon->WarheadPtr;
#endif
		if (warhead != NULL) {
			float inset = warhead->SpreadFactor;
			inset -= warhead->CellInset;
			Cell mine = Center_Coord().As_Cell();
			Cell theirs = target->Center_Coord().As_Cell();
			if (mine.Distance_To(theirs) <= inset) {
				return(true);
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006F7780
bool TechnoClass::IsCloseEnoughToAttack(AbstractClass * target) const
{
	return(In_Range(target, What_Weapon_Should_I_Use(target)));
}

// FUNCTION: GAMEMD 0x006F77B0
bool TechnoClass::In_Range(AbstractClass * target, int which) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return In_Move_Range(target,which,0);
}
bool TechnoClass::In_Move_Range(AbstractClass* target,int which,int extra) const
{
#endif
	if (target == NULL) {
		return(true);
	}
	Coord coord = Center_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* weapon = YR::ECS::WeaponAt(*this, which);
	if (!weapon) return false;
#else
	WeaponTypeClass * weapon = Get_Class_Weapon_Data(which)->Weapon;
#endif
	if (weapon != NULL && weapon->CellRangefinding) {
		coord = Map[Center_Coord().As_Cell()].Center_Coord();
		if (IsOnBridge) {
			coord.Z += BRIDGE_LEPTON_HEIGHT;
		}
	}
	if (In_Air()) {
		coord.Z = target->Center_Coord().Z;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return In_Weapon_Range(coord,target,weapon,extra);
#else
	return(In_Weapon_Range(coord, target, weapon));
#endif
}

// FUNCTION: GAMEMD 0x006F78D0
bool TechnoClass::InAuxiliarySearchRange(AbstractClass * target) const
{
	int which = GetSecondaryWeaponIndex();
	WeaponDataStruct const * data = Get_Class_Weapon_Data(which);
	if (data != NULL && data->Weapon != NULL && data->Weapon->NeverUse) {
		return(In_Range(target, which));
	}
	return(IsCloseEnoughToAttack(target));
}

// FUNCTION: GAMEMD 0x006F7930
bool TechnoClass::IsCloseEnoughToAttackCoords(Coord const & coord) const
{
	AbstractClass * target = &Map[coord];
	return(In_Range(target, What_Weapon_Should_I_Use(target)));
}

// FUNCTION: GAMEMD 0x006F7970
bool TechnoClass::In_Range(Coord const & coord, int which) const
{
	return(In_Range(&Map[coord], which));
}

static inline bool Can_Capture_Passive_Target(
	TechnoClass const * attacker,
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ThreatType method,
#endif
	TechnoClass const * object)
{
	if (attacker->House->Is_Human_Player()
		|| object->RTTI != RTTI_BUILDING
		|| attacker->RTTI != RTTI_INFANTRY) return(false);

	bool defending_base = false;
	if (((FootClass *)attacker)->Team != NULL
		&& ((FootClass *)attacker)->Team->Class->IsBaseDefense) {
		defending_base = true;
	}

	bool needs_engineer =
		((BuildingClass *)object)->Class->NeedsEngineer
		&& ((InfantryClass *)attacker)->Class->IsEngineer
		&& object->House != attacker->House;
	bool can_occupy =
		((InfantryClass *)attacker)->Class->Occupier
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Only hunt/script scans and attack-move can turn an empty civilian
		// building into a garrison order. Local guard scans cannot.
		&& (!(method & (THREAT_RANGE | THREAT_AREA)) || attacker->MegaMissionIsAttackMove())
#endif
		&& ((BuildingClass *)object)->CanBeOccupiedBy(
			(InfantryClass *)attacker);

	if (Session.Type == GAME_NORMAL || defending_base
		|| (!needs_engineer && !can_occupy)) return(false);
	return(true);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Suppresses_Area(const TechnoClass& actor)
{
	const auto* turret = actor.GetTurretWeapon();
	return turret && turret->Weapon && turret->Weapon->IsSupressed;
}

static double Suppressed_Area(const HouseClass* House, Cell const& cell)
{
#else
// FUNCTION: GAMEMD 0x006F79A0
double TechnoClass::Area_Modify(Cell const & cell) const
{
	WeaponDataStruct const * weapon_data = GetTurretWeapon();
	if (weapon_data == NULL || weapon_data->Weapon == NULL || !weapon_data->Weapon->IsSupressed) return(1);

#endif
	Rect const & bounds = Map.MapRect;
	int crange = Rule->SupressRadius / CELL_LEPTON;
	double odds = 1;

	for (int radius = 1; radius < crange; radius++) {
		for (int x = -radius; x <= radius; x++) {
			Cell newcell;

			if (cell.X + x < bounds.X) continue;
			if (cell.X + x >= (bounds.X+bounds.Width)) continue;

			if ((cell.Y - radius) >= bounds.Y) {
				newcell = cell + Cell(x, -radius);
				BuildingClass const * building = Map[newcell].Cell_Building();
				if (building != NULL && House->Is_Ally(building)) {
					odds /= 2;
				}
			}

			if ((cell.Y + radius) < (bounds.Y+bounds.Height)) {
				newcell = cell + Cell(x, radius);
				BuildingClass const * building = Map[newcell].Cell_Building();
				if (building != NULL && House->Is_Ally(building)) {
					odds /= 2;
				}
			}
		}
		for (int y = -(radius-1); y < radius; y++) {
			Cell newcell;

			if ((cell.Y + y) < bounds.Y) continue;
			if ((cell.Y + y) >= (bounds.Y+bounds.Height)) continue;

			if ((cell.X - radius) >= bounds.X) {
				newcell = cell + Cell(-radius, y);
				BuildingClass const * building = Map[newcell].Cell_Building();
				if (building != NULL && House->Is_Ally(building)) {
					odds /= 2;
				}
			}

			if ((cell.X + radius) < (bounds.X+bounds.Width)) {
				newcell = cell + Cell(radius, y);
				BuildingClass const * building = Map[newcell].Cell_Building();
				if (building != NULL && House->Is_Ally(building)) {
					odds /= 2;
				}
			}
		}
	}
	return(odds);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// FUNCTION: GAMEMD 0x006F79A0
double TechnoClass::Area_Modify(Cell const& cell) const
{
	return Suppresses_Area(*this) ? Suppressed_Area(House, cell) : 1.0;
}
#endif

#ifdef YR_ECS_THREAT_TRACE
#include "game/ecs/threat_probe.h"
#endif
#ifdef YR_ECS_THREAT_BATCH
#include "game/ecs/threat_batch.h"
#endif

// FUNCTION: GAMEMD 0x006F7CA0
static bool Ordinary_Acquisition(const TechnoClass& unit)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::Battle::OrderRule(YR_B_POLICY_ENGINEER,unit,0)!=0;
#else
	return false;
#endif
}

static bool Friendly_Acquisition(const TechnoClass& unit,const TechnoClass& focus,const WeaponTypeClass* weapon=nullptr)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::Battle::FriendlyWeapon(unit,focus,false,unit.TClass->AttackFriendlies,weapon);
#else
	return unit.TClass->AttackFriendlies;
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Heal_Air(const WeaponTypeClass* gun)
{
	return gun && gun->Attack<0 && gun->Bullet && gun->Bullet->IsAntiAircraft;
}

static const WarheadTypeClass* Aggressive_Spawn_Warhead(const TechnoClass& actor,
    const WeaponTypeClass* weapon,const TechnoClass* target,bool* applicable=nullptr) {
    if (applicable) *applicable=false;
    if (!weapon || !weapon->Spawner || !actor.SpawnManager || !target ||
        target->Fetch_RTTI()!=RTTI_BUILDING || target->IsStrange() ||
        !GameExtensions::Battle::AggressiveStance(actor)) return nullptr;
    const auto* defense=target->GetTurretWeapon();
    if (defense && defense->Weapon && target->Risk()!=0) return nullptr;
    if (applicable) *applicable=true;
    return actor.SpawnManager->Ground_Acquisition_Warhead(target);
}
#endif
bool TechnoClass::CanAutoTargetObject(
	ThreatType method, int mask, int range,
	TechnoClass const * object, int & value,
	int zone, Coord const & coord) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Add(FrameCost::ThreatCandidates);
	if (!object || !object->TClass || !GameExtensions::Units::Parts::Targetable(*object)) return false;
	if (RTTI==RTTI_BUILDING && CanOccupyFire() && !GameExtensions::Garrison::AutomaticTarget(*object))
		return false;
	auto* mountScan=GameExtensions::Obs::MountScan::Find(*this);
	if (mountScan && !mountScan->Allow(*object)) { value=0; return false; }
#ifdef YR_ECS_THREAT_TRACE
	auto& trace = YR::ECS::ThreatProbe::trace;
	trace.Tick();
	++trace.candidates;
	trace.Add(object->Fetch_ID());
#endif
#endif
	bool engineer = Is_Renovator() && !Ordinary_Acquisition(*this);
	int which = What_Weapon_Should_I_Use((TechnoClass *)object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object->Layer == LAYER_UNDERGROUND) {
		if (unsigned(which) >= TechnoTypeClass::MAX_WEAPONS || !Is_Valid_Weapon_Index(which) ||
			!GameExtensions::Battle::BelowAllowed(*this,*object,YR::ECS::WeaponAt(*this,which))) return false;
	}
	// Resolve again after the below-ground policy. Unarmed acquisition is legal.
	const auto* weapon = YR::ECS::WeaponAt(*this,which);
	bool aggressiveSpawn=false;
	const auto* spawnWarhead=Aggressive_Spawn_Warhead(*this,weapon,object,&aggressiveSpawn);
	if (aggressiveSpawn && !spawnWarhead) return false;
	const auto* acquisitionWarhead=spawnWarhead ? spawnWarhead : weapon ? weapon->WarheadPtr : nullptr;
#else
	WeaponTypeClass const * weapon = Get_Class_Weapon_Data(which)->Weapon;
#endif
#ifdef YR_ECS_THREAT_FILTER
	const YR::ECS::CandidateSearch search{int(method),unsigned(mask),range};
	// Preserve the fire check before a provider decision or a movement veto.
	// Ordinary candidates can still fail the inexpensive armor test first.
	const auto excluded = [&] {
		if (object->EstimatedHealth <= 0 && TClass->VHPScan == 2 &&
			!GameExtensions::Battle::OrderRule(YR_B_POLICY_DEPLETED,*this,0,object,weapon)) return true;
		if (!weapon || !weapon->WarheadPtr) return false;
		const auto* type = object->TClass;
		return type && acquisitionWarhead && !acquisitionWarhead->Can_Passive_Acquire(ArmorType(GameExtensions::Shield::Armor(*object,acquisitionWarhead)));
	};
	const bool checkFire = search.ChecksFire();
	const bool blocked = checkFire && RTTI == RTTI_UNIT && static_cast<const UnitClass*>(this)->Movement_Blocked(true);
	const bool fireFirst = checkFire && (blocked || (object->EstimatedHealth <= 0 && TClass->VHPScan == 2 &&
		GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY))
		|| GameExtensions::Counters::Active(YR_CT_CAN_FIRE));
	if (!fireFirst && excluded()) return false;
	if (checkFire && (blocked ? Can_Fire(const_cast<TechnoClass*>(object),which,true)
		: GetFireErrorWithoutRange(const_cast<TechnoClass*>(object),which)) == FIRE_ILLEGAL) return false;
	if (fireFirst && excluded()) return false;
#else
	if (!(method & 0x18200)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (RTTI==RTTI_UNIT && static_cast<const UnitClass*>(this)->Movement_Blocked(true)
			? Can_Fire(const_cast<TechnoClass*>(object),which,true)
			: GetFireErrorWithoutRange(const_cast<TechnoClass*>(object),which))==FIRE_ILLEGAL) {
#else
		&& GetFireErrorWithoutRange((TechnoClass *)object, which) == 5) {
#endif
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object->EstimatedHealth<=0 && TClass->VHPScan==2 &&
		!GameExtensions::Battle::OrderRule(YR_B_POLICY_DEPLETED,*this,0,object,weapon)) return false;
#else
	if (object->EstimatedHealth <= 0 && TClass->VHPScan == 2) return(false);
#endif
	if (weapon != NULL && weapon->WarheadPtr != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& acquisitionWarhead && !acquisitionWarhead->Can_Passive_Acquire(ArmorType(GameExtensions::Shield::Armor(*object,acquisitionWarhead)))) return(false);
#else
		&& (float)weapon->WarheadPtr->Modifier[object->TClass->Armor]
			<= 0.02f) return(false);
#endif
#endif
	if (TClass->LandTargeting == 2 && object->On_Ground()
		&& object->Get_Cell_Ptr()->Land_Type() != LAND_WATER) return(false);

	if (object == NULL || object->IsInLimbo || object->Strength == 0) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool submerged=GameExtensions::Sea::enabled && GameExtensions::Sea::Submerged(*object);
	const bool unifiedDiver=GameExtensions::Sea::Unified(*object);
	if (unifiedDiver) {
		if (!GameExtensions::Sea::CanAim(*this,*object,weapon)) return false;
	} else if (submerged && !GameExtensions::Sea::Visible(*object,House)) return false;
	if (!submerged && !unifiedDiver)
#endif
	if (object->Cloak == CLOAKED) {
		if (!Map[object->Center_Coord()].Is_Sensed(House->HeapID)
			&& House != object->House) return(false);
	}
	if (!object->IsInPlayfield) return(false);
	if (object->Current_Mission_Control().IsNoThreat) return(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!submerged && object->Layer!=LAYER_UNDERGROUND)
#endif
	if (object->HeightAGL < -20) return(false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (zone != -1) {
		Cell objectCell = object->Center_Coord().As_Cell();
		if (!GameExtensions::Battle::SearchZone(*this,*object,weapon,zone,
			Map.Get_Cell_Zone(&objectCell,TClass->MZone,object->IsOnBridge))) return false;
	}
#else
	Coord objectcoord = object->Center_Coord();
	if (zone != -1
		&& Map.Get_Cell_Zone(
			&objectcoord.As_Cell(), TClass->MZone, object->IsOnBridge)
			!= zone) return(false);
#endif

	bool controlled_transport = false;
	HouseClass * controlling_house = NULL;
	if (Transporter != NULL && Transporter->TClass->OpenTopped
		&& Transporter->MindControlledBy != NULL) {
		controlling_house = Transporter->MindControlledBy->House;
		controlled_transport = true;
	}

	if ((RTTI != RTTI_INFANTRY || !((InfantryClass *)this)->IsBerzerk)
		&& !Friendly_Acquisition(*this,*object,weapon) && !Berzerk
		&& !controlled_transport) {
		if (House->Is_Ally(object)) {
			if (Combat_Damage() < 0 || engineer) {
				if (object->HealthRatio == Rule->ConditionGreen
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& (engineer || !GameExtensions::Shield::Repairable(*object,acquisitionWarhead))
#endif
				) return(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (object->In_Air()) {
					if (!Can_Heal_Air(weapon)) return false;
				} else
#endif
				if (object->RTTI == RTTI_AIRCRAFT && RTTI == RTTI_UNIT) {
					if (object->HeightAGL > 0) return(false);
					if (Map[object->Center_Coord()].Cell_Building()) {
						return(false);
					}
				} else if (RTTI == RTTI_UNIT && !object->IsStrange()) {
					return(false);
				}
			} else {
				return(false);
			}
		}
	} else if (controlled_transport && controlling_house != NULL
		&& controlling_house->Is_Ally(object)) {
		return(false);
	}

	if (this == object) return(false);
	if (Scen->Special.IsHarvesterImmune
		&& Rule->HarvesterUnit.Is_In_List(
			(UnitTypeClass const *)object->Class_Of())) return(false);

#ifdef YR_ECS_THREAT_FILTER
	if (!search.InBounds(*this, *object, which, [&] {
		return CurrentMission == MISSION_GUARD_AREA && RTTI == RTTI_INFANTRY &&
			weapon && !engineer && checkFire && static_cast<const InfantryClass*>(this)->Movement_Blocked(false);
	})) return false;
#else
	int dist;
	if (object->In_Air()) {
		double x = object->Center_Coord().X - Center_Coord().X;
		double y = object->Center_Coord().Y - Center_Coord().Y;
		dist = (int)fastmath::sqrt(x * x + y * y);
		if (range > 0 && dist > range) return(false);
	} else {
		Coord separation = Center_Coord() - object->Center_Coord();
		double y = separation.Y;
		double z = separation.Z;
		double x = separation.X;
		dist = (int)fastmath::sqrt(x * x + z * z + y * y);
		if (range > 0 && dist > range) return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A positive GuardRange bounds the search, not the selected weapon.
	// Leave unarmed and special acquisition, and the zero-range path below, alone.
	if (range > 0 && CurrentMission == MISSION_GUARD_AREA && RTTI == RTTI_INFANTRY &&
		weapon && !engineer && !(method & 0x18200) &&
		static_cast<const InfantryClass*>(this)->Movement_Blocked(false) &&
		!In_Range(const_cast<TechnoClass*>(object), which)) return false;
#endif
	if (range == 0) {
		if (!Is_Weapon_Equipped()) {
			if (dist > TClass->ThreatRange) return(false);
		} else {
			if (!In_Range((TechnoClass *)object, which)) return(false);
		}
	}
#endif

	if (House->Is_Player_Control() && !object->IsOwnedByPlayer
		&& !object->IsDiscoveredByPlayer && Session.Type == GAME_NORMAL
		&& object->RTTI != RTTI_AIRCRAFT) return(false);
	if (object->RTTI == RTTI_BUILDING
		&& ((BuildingClass *)object)->Class->IsInvisibleInGame) return(false);

	RTTIType otype = object->RTTI;
#ifdef YR_ECS_THREAT_FILTER
	if (!search.MatchesType(otype,*object)) return false;
#else
	if (!((1 << otype) & mask)
		&& (!(mask & 2) || !object->IsStrange())) return(false);
#endif

	TechnoTypeClass const * tclass = object->TClass;
	if (!tclass->IsLegalTarget) return(false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if ((Session.Type != GAME_NORMAL && object->House->Class->IsMultiplayPassive) ||
		(tclass->IsInsignificant && ((!object->MindControlledBy && !object->MindControlledByAUnit) ||
			!GameExtensions::Battle::OrderRule(YR_B_POLICY_CONTROLLED,*this,1,object,weapon)) &&
			(object->RTTI != RTTI_BUILDING || object->House->Class->IsMultiplayPassive))) {
		if (!tclass->CivilianEnemy && !(mountScan && mountScan->Special(*object)) &&
			!(object->TarCom && object->TarCom->Is_Techno() &&
			(House->Is_Human_Player() ? Rule->PlayerAutoRepel : Rule->AutoRepel) &&
			House->Is_Ally(static_cast<TechnoClass const *>(object->TarCom))) &&
			!Can_Capture_Passive_Target(this, method, object)) return false;
	}
#else
	if (Session.Type != GAME_NORMAL
		&& object->House->Class->IsMultiplayPassive) {
		if (!Can_Capture_Passive_Target(this, object)) return(false);
	}
	if (tclass->IsInsignificant && object->MindControlledBy == NULL
		&& !object->MindControlledByAUnit
		&& (object->RTTI != RTTI_BUILDING
			|| object->House->Class->IsMultiplayPassive)) {
		if (!Can_Capture_Passive_Target(this, object)) return(false);
	}
#endif

	if (tclass->IsTrain && RTTI == RTTI_INFANTRY
		&& ((InfantryClass *)this)->Class->IsVehicleThief) return(false);

	if (object->IsDisguisedAs(House) && !TClass->DetectDisguise) {
		if (object->DisguiseBlinkTimer == 0
			|| House->Is_Human_Player()
			|| Random_Pick(0, 99)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				> House->AI_Rule_Value(Rule->DisabledDisguiseDetectionPercent)) {
#else
				> Rule->DisabledDisguiseDetectionPercent[House->Difficulty]) {
#endif
			return(false);
		}
	}

	if (method & THREAT_CIVILIANS) {
		object->Owner_HouseClass();
		return(false);
	}
	if ((method & THREAT_CAPTURE)
		&& (otype != RTTI_BUILDING
			|| !((BuildingTypeClass const *)tclass)->IsCaptureable)) {
		return(false);
	}

	if ((!Is_Foot() || ((FootClass *)this)->Team == NULL)
		&& otype == RTTI_BUILDING
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (House->Is_Human_Player() || GameExtensions::Battle::Enabled(YR_B_AUTO_STRUCTURE) ||
			(GameExtensions::Battle::Enabled(YR_B_UNIT_RULE) && MegaMissionIsAttackMove()))
#else
		&& House->Is_Human_Player()
#endif
		&& !object->IsStrange()) {
		WeaponDataStruct const * turret = object->GetTurretWeapon();
		if (turret == NULL || turret->Weapon == NULL || object->Risk() == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!engineer) {
				const int allow=GameExtensions::Battle::AutoStructure(*this,*object,weapon);
				if (!allow || (allow<0 && House->Is_Human_Player() &&
					!GameExtensions::Battle::Intent::Stance(YR_B_STANCE_STRUCTURE,
						House,this,object,int(method),weapon ? weapon->Fetch_ID() : -1))) return false;
			}
#else
			if (!engineer) return(false);
#endif
		}
	}

	if (engineer) {
		if (object->RTTI != RTTI_BUILDING
			|| (House->Is_Ally(object->House)
				&& (object->HealthRatio > Rule->ConditionRed
					|| !((BuildingClass *)object)->Class->Cost_Of(House)))) {
			return(false);
		}
	}

	if ((method & THREAT_TIBERIUM) && tclass->Capacity == 0) return(false);

	CellClass * cell_this = &Map[Get_Coord()];
	CellClass * cell_that = &Map[object->Get_Coord()];
	if (cell_this->IsUnderBridge && cell_that->IsUnderBridge
		&& IsOnBridge != object->IsOnBridge
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !(weapon && weapon->Bullet && weapon->Bullet->IsAntiAircraft && object->In_Air())
#endif
	) return(false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (object->MindControlledBy && !GameExtensions::Battle::ControlTarget(YR_B_CONTROL_ACQUIRE,*this,object)) return false;
    if (GameExtensions::Battle::Enabled(YR_B_ELIGIBLE) &&
        !GameExtensions::Battle::Target(YR_B_ELIGIBLE,this,object,1,0,1,weapon ? weapon->Fetch_ID() : -1)) return false;
#endif
	value = (int)Target_Threat((TechnoClass *)object, coord);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::ThreatPriority;
	if (TClass->VHPScan == 1) {
		const int hp = object->EstimatedHealth;
		value = ThreatPriority::Health(value, hp, hp > 0 ? object->TClass->MaxStrength : 0);
	}
	if (House->IsAllToHunt && House->Enemy != HOUSE_NONE && object->House != Houses[House->Enemy])
		value = 1;
	const auto* structure = otype == RTTI_BUILDING ? static_cast<const BuildingTypeClass*>(tclass) : nullptr;
	if (!ThreatPriority::Structure(value, method, structure)) return false;
#else
	if (TClass->VHPScan == 1) {
		if (object->EstimatedHealth <= 0) value /= 2;
		else if (object->EstimatedHealth <= object->TClass->MaxStrength / 2) {
			value *= 2;
		}
	}

	if (House->IsAllToHunt && House->Enemy != HOUSE_NONE
		&& object->House != Houses[House->Enemy]) value = 1;

	if ((method & THREAT_POWER) && otype == RTTI_BUILDING) {
		if (((BuildingTypeClass const *)tclass)->Power > 0) {
			value += ((BuildingTypeClass const *)tclass)->Power * 1000;
		} else {
			value = 0;
		}
	}
	if (method & 0x8000) {
		if (otype != RTTI_BUILDING
			|| ((BuildingTypeClass const *)tclass)->MaxNumberOccupants <= 0) {
			return(false);
		}
		value += ((BuildingTypeClass const *)tclass)->MaxNumberOccupants * 1000;
	}
	if (method & 0x10000) {
		if (otype != RTTI_BUILDING
			|| !((BuildingTypeClass const *)tclass)->NeedsEngineer) return(false);
		value += 1000;
	}
	if ((method & THREAT_FACTORIES) && otype == RTTI_BUILDING
		&& ((BuildingTypeClass const *)tclass)->ToBuild == RTTI_NONE) value = 0;

#endif
	if (method & THREAT_BASE_DEFENSE) {
		if (object->RTTI == RTTI_BUILDING
			&& As_Building(object)->Class->CanBeOccupied) {
			if (As_Building(object)->GetOccupantCount() == 0) return(false);
		} else {
			WeaponDataStruct const * turret = object->GetTurretWeapon();
			if (turret == NULL || turret->Weapon == NULL
				|| otype != RTTI_BUILDING) return(false);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The turret can differ from the selected weapon. Resolve it after the
	// defense veto, and only ask for a fresh center if there are rings to visit.
	const double area = Suppresses_Area(*this) && Rule->SupressRadius / CELL_LEPTON > 1
		? Suppressed_Area(House, object->Center_Coord().As_Cell()) : 1.0;
	value = ThreatPriority::Area(value, area);
	if (value) {
#else
	double areamod = Area_Modify(object->Center_Coord().As_Cell());
	if (areamod != 1) value = (int)(areamod * value);
	if (value) {
		value = MAX(1, value);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_SEARCH)) {
			value=GameExtensions::Battle::SearchScore(*this,*object,weapon,which,-1,value,true);
			if (!value) return false;
		}
		value = GameExtensions::Aiming::Score(*this,*object,weapon,value);
		if (object->EstimatedHealth<=0 && TClass->VHPScan) {
			value=GameExtensions::Battle::OrderRule(YR_B_POLICY_SCORE,*this,value,object,weapon);
			if (!value) return false;
		}
		if (mountScan) mountScan->Observe(*object,value);
#ifdef YR_ECS_THREAT_TRACE
		++trace.hits;
		trace.Add(value);
#endif
#endif
		return(true);
	}
	value = 0;
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static ObjectClass const * First_Target_Occupant(CellClass const & tile)
{
	FrameCost::Add(FrameCost::ThreatCells);
#ifdef YR_ECS_THREAT_TRACE
	auto& trace = YR::ECS::ThreatProbe::trace;
	trace.Tick();
	++trace.cells;
	trace.Add(tile.CellID.X);
	trace.Add(tile.CellID.Y);
#endif
	// Bridge occupancy takes precedence even if its chain has no valid target.
	auto * bridge = tile.Cell_Occupier(true);
	return bridge ? bridge : tile.Cell_Occupier(false);
}
#endif

// FUNCTION: GAMEMD 0x006F8960
bool TechnoClass::TryAutoTargetObject(ThreatType method, int mask, Cell const & cell, int range, TechnoClass const ** object, int & value, int zone) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return TryAutoTargetOccupant(method, mask, cell, range, object, value, zone, First_Target_Occupant(Map[cell]));
}

bool TechnoClass::TryAutoTargetOccupant(ThreatType method, int mask, Cell const & cell, int range,
	TechnoClass const ** object, int & value, int zone, ObjectClass const * tentative) const
{
#endif
	*object = NULL;
	value = 0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!tentative) return false;
#else
	CellClass * cellptr = &Map[cell];
#endif
	if (zone != -1 && Map.Get_Cell_Zone(&cell, TClass->MZone, true) != zone) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExtensions::Battle::Enabled(YR_B_SEARCH)) return false;
#else
		return(false);
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	else zone=-1; // A matching cell already passed the native zone test.
#endif

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	ObjectClass const * tentative = cellptr->Cell_Occupier(true);
	if (tentative == NULL) {
		tentative = cellptr->Cell_Occupier(false);
	}
#endif
	TechnoClass * tech = NULL;
	bool controlled = false;
	HouseClass * controller = NULL;
	if (Transporter != NULL && Transporter->TClass->OpenTopped) {
		if (Transporter->MindControlledBy != NULL) {
			controller = Transporter->MindControlledBy->House;
			controlled = true;
		}
	}

	while (tentative != NULL) {
		if (tentative != this) {
			tech = (TechnoClass *)As_Techno(tentative);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A linked, untargetable occupant cannot claim the first enemy
			// slot. Continue along this cell so the hull behind it is tested
			// with its own weapon, armor, detection and alliance rules.
			if (tech && tentative->Next && !GameExtensions::Units::Parts::Targetable(*tech))
				tech = nullptr;
#endif
			if (tech) {
				if (Combat_Damage() < 0) {
					if (House->Is_Ally(tech) && (tech->HealthRatio < Rule->ConditionGreen
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| GameExtensions::Shield::CanRepair(*this,*tech)
#endif
					)) break;
				} else {
					if ((!House->Is_Ally(tech) && !controlled)
						|| Friendly_Acquisition(*this,*tech)
						|| Berzerk
						|| (controlled && controller != NULL && controller->Is_Ally(tech))
						|| (RTTI == RTTI_INFANTRY
							&& (((InfantryClass *)this)->IsBerzerk
							|| (((InfantryClass *)this)->Class->IsEngineer && !Ordinary_Acquisition(*this)
								&& CurrentMission == MISSION_GUARD_AREA
								&& tech->HealthRatio <= Rule->ConditionRed
								&& tech->RTTI == RTTI_BUILDING
								&& ((BuildingClass *)tech)->Class->Cost_Of(tech->House) > 0)))) {
						break;
					}
				}
			}
		}
		tentative = tentative->Next;
	}

	if (tech == NULL) {
		return(false);
	}
	*object = tech;

	bool result = false;
	if (!House->Is_Ally(tech) || Combat_Damage() < 0
		|| (!House->Is_Human_Player() && this != NULL && RTTI == RTTI_INFANTRY
			&& static_cast<const InfantryClass*>(this)->Class->IsEngineer && !Ordinary_Acquisition(*this))
		|| Friendly_Acquisition(*this,*tech) || Berzerk || controlled) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = CanAutoTargetObject(method, mask, range, tech, value, zone, COORD_NONE);
#else
		result = CanAutoTargetObject(method, mask, range, tech, value, -1, COORD_NONE);
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006F8C10
int TechnoClass::Evaluate_Just_Cell(Cell const & cell) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool nativeWall=!House->Is_Human_Player() && Rule->Diff[House->Difficulty].IsWallDestroyer;
	const int wallPolicy=GameExtensions::Battle::WallRule(*this,nullptr,nullptr,-1);
	if (!(wallPolicy<0 ? nativeWall : wallPolicy!=0)) return 0;
#else
	if (House->Is_Human_Player()) {
		return(0);
	}

	if (!Rule->Diff[House->Difficulty].IsWallDestroyer) {
		return(0);
	}
#endif

	CellClass const * cellptr = &Map[cell];
	if (cellptr->Overlay == OVERLAY_NONE || !OverlayTypes[cellptr->Overlay]->IsWall) {
		return(0);
	}

	int primary = What_Weapon_Should_I_Use(&Map[cell]);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(primary)>=TechnoTypeClass::MAX_WEAPONS || !Is_Valid_Weapon_Index(primary)) return 0;
#endif
	if (!In_Range(cell, primary)) {
		return(0);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto const* data=wallPolicy>0 ? Get_Class_Weapon_Data(primary) : GetTurretWeapon();
#else
	WeaponDataStruct const * data = GetTurretWeapon();
#endif
	if (data == NULL || data->Weapon == NULL || data->Weapon->WarheadPtr == NULL) {
		return(0);
	}

	if (data->Weapon->Bullet != NULL && !data->Weapon->Bullet->IsAntiGround) {
		return(0);
	}

	if (!data->Weapon->WarheadPtr->IsWallDestroyer) {
		return(0);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int mode=GameExtensions::Battle::WallRule(*this,cellptr,data->Weapon,cellptr->Owner!=HOUSE_NONE);
	if (!mode || (cellptr->Owner!=HOUSE_NONE && (unsigned(cellptr->Owner)>=unsigned(Houses.Count()) ||
		!Houses[cellptr->Owner] || House->Is_Ally(Houses[cellptr->Owner])))) return 0;
	if (mode==2) return INT_MAX;
#else
	if (cellptr->Owner == HOUSE_NONE || House->Is_Ally(Houses[cellptr->Owner])) {
		return(0);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (wallPolicy>0) return Weapon_Range(primary)-Distance(cell);
#endif
	return(Weapon_Range(0) - Distance(cell));
}

// FUNCTION: GAMEMD 0x006F8DF0
AbstractClass * TechnoClass::Greatest_Threat(ThreatType method, Coord const & coord, bool onlyenemy) YR_THREAT_CONST
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::SearchTimer threat_cost(FrameCost::ThreatScan);
	if ((method & (THREAT_RANGE|THREAT_AREA)) && GameExtensions::Battle::Enabled(YR_B_STANCE) &&
		(!Is_Foot() || !static_cast<const FootClass*>(this)->Team) &&
		!GameExtensions::Battle::Intent::Stance(YR_B_STANCE_SCAN,House,this,nullptr,int(method),-1)) return nullptr;
#endif
	ObjectClass const * bestobject = NULL;
	int bestval = -1;
	int zone = -1;

#ifdef YR_ECS_THREAT_TRACE
	YR::ECS::ThreatProbe::Scan scan(Fetch_ID(), method, bestobject, bestval);
#endif
	TargetScan++;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* fireType = Techno_Type_Class();
	if ((fireType->IsNoAutoFire && House->Is_Human_Player()) ||
		(GameExtensions::TechnoFlag(fireType, PH_NO_AUTO_FIRE_AI) && !House->Is_Human_Player()))
		return nullptr;
#else
	if (Techno_Type_Class()->IsNoAutoFire && House->Is_Human_Player()) {
		return(NULL);
	}
#endif

	if (!(method & THREAT_RANGE) && RTTI != RTTI_BUILDING && RTTI != RTTI_AIRCRAFT) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Cell centerCell = Center_Coord().As_Cell();
		zone = Map.Get_Cell_Zone(&centerCell, Techno_Type_Class()->MZone, true);
#else
		zone = Map.Get_Cell_Zone(&Center_Coord().As_Cell(), Techno_Type_Class()->MZone, true);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the AA capability supplied by the effective slots. Resolve healing
	// once per search, never once per candidate in the aircraft tracker.
	const bool guardedSite = RTTI == RTTI_BUILDING && CurrentMission == MISSION_GUARD && (method & THREAT_RANGE);
	const bool heals=(RTTI==RTTI_INFANTRY || RTTI==RTTI_UNIT || guardedSite || (method & THREAT_AIR)) && Combat_Damage(-1)<0;
	const bool healAir=heals && (method & THREAT_AIR);
	if (heals && guardedSite) {
		// Keep the building's AG/AA weapon mask. A damaged enemy must never
		// trigger a repair pulse, even if it is the only occupant of a cell.
		method=ThreatType(method | THREAT_ALLIES);
	} else if (heals && (RTTI==RTTI_INFANTRY || RTTI==RTTI_UNIT)) {
		method=ThreatType((RTTI==RTTI_INFANTRY ? THREAT_INFANTRY : THREAT_VEHICLES) |
			THREAT_ALLIES | (method & (THREAT_RANGE|THREAT_AREA|THREAT_AIR)));
	} else if (RTTI==RTTI_INFANTRY && static_cast<const InfantryClass*>(this)->Class->IsEngineer &&
		!Ordinary_Acquisition(*this)) {
		method=ThreatType(method & ~(THREAT_INFANTRY|THREAT_VEHICLES));
	}
#else
	if (RTTI == RTTI_INFANTRY) {
		if (Combat_Damage(-1) < 0) {
			method = ThreatType(THREAT_INFANTRY|THREAT_ALLIES|(method & (THREAT_RANGE|THREAT_AREA)));
		} else if (static_cast<const InfantryClass*>(this)->Class->IsEngineer && !Ordinary_Acquisition(*this)) {
			method = ThreatType(method & ~(THREAT_INFANTRY|THREAT_VEHICLES));
		}
	} else if (RTTI == RTTI_UNIT) {
		if (Combat_Damage(-1) < 0) {
			method = ThreatType(THREAT_VEHICLES|THREAT_ALLIES|(method & (THREAT_RANGE|THREAT_AREA)));
		}
	}
#endif

	int mask = 0;
	if (method & THREAT_CIVILIANS) {
		mask |= ((1 << RTTI_BUILDING)|(1 << RTTI_INFANTRY)|(1 << RTTI_UNIT));
	}
	if (method & THREAT_AIR) {
		mask |= (1 << RTTI_AIRCRAFT);
	}
	if (method & 0x1ba60) {
		mask |= (1 << RTTI_BUILDING);
	}
	if (method & THREAT_INFANTRY) {
		mask |= (1 << RTTI_INFANTRY);
	}
	if (method & (THREAT_VEHICLES|THREAT_TIBERIUM)) {
		mask |= (1 << RTTI_UNIT);
	}

	if (Techno_Type_Class()->DistributedFire) {
		CurrentTargets.Clear();
		CurrentTargetThreatValues.Clear();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A range-only vehicle query has already expanded both effective weapon
	// slots in UnitClass. With no target mask and no wall weapon nothing can
	// score. Keep the timer/RNG, scan counter and distributed list reset above.
	if (method == THREAT_RANGE && !mask && RTTI == RTTI_UNIT &&
		!PrimaryWeapon && !SecondaryWeapon && !Has_Turret_Weapons() &&
		!TClass->IsGattling && !TClass->OpenTopped && !Cargo.How_Many() &&
		!Transporter && !SpawnManager && TClass->LowAmmoSlot(Ammo) < 0 &&
		!static_cast<UnitClass const *>(this)->Class->DeployFire) return nullptr;
#endif

	bool controlled = false;
	if (Transporter != NULL && Transporter->Techno_Type_Class()->OpenTopped && Transporter->MindControlledBy != NULL) {
		controlled = true;
	}

	if (method & (THREAT_AREA|THREAT_RANGE)) {
		int range = 0;
		if (method & THREAT_RANGE) {
			range = Threat_Range(0);
		} else if (method & THREAT_AREA) {
			if (CurrentMission == MISSION_PATROL) {
				range = Threat_Range(2);
			} else {
				range = Threat_Range(1);
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The old two-cell scan never reaches outside a 3x3 depot. Use the
		// weapon range and let In_Range validate the chosen slot as for trucks.
		const bool repairGuard = heals && (guardedSite ||
			(RTTI == RTTI_UNIT && CurrentMission == MISSION_GUARD && (method & THREAT_RANGE)));
		if (repairGuard) {
			range = 0;
		} else
#endif
		if (Combat_Damage(-1) < 0 && CurrentMission == MISSION_GUARD) {
			range = CELL_LEPTON * 2;
		}

		int crange = range / CELL_LEPTON;
		if (range == 0) {
			int reach;
			if (Has_Turret_Weapons() && !Techno_Type_Class()->IsGattling) {
				reach = Weapon_Range(CurrentWeaponNumber);
			} else if (Techno_Type_Class()->Underwater && Techno_Type_Class()->Organic && Techno_Type_Class()->IsSelfHealing) {
				reach = Techno_Type_Class()->ThreatRange;
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				reach = (std::max)(Weapon_Range(0), Weapon_Range(1));
#else
				reach = MAX(Weapon_Range(0), Weapon_Range(1));
#endif
			}
			crange = reach / CELL_LEPTON;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A target 4.5 cells away may already occupy the fifth cell.
			if (repairGuard && reach % CELL_LEPTON > 0) ++crange;
#endif
			crange = crange + Techno_Type_Class()->AirRangeBonus / CELL_LEPTON + 1;
		}
		Cell cell = coord.As_Cell();

		if (CanOccupyFire()) {
			crange = GetOccupyRangeBonus() + Rule->OccupyWeaponRange + 1;
		}

		if (method & THREAT_AIR) {
			int _mask = mask|(1 << RTTI_INFANTRY)|(1 << RTTI_UNIT);
			AircraftTracker.FillCurrentVector(&Map[cell], crange);
			FootClass * object;
			while ((object = AircraftTracker.Get()) != NULL) {
				int value = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((healAir || !House->Is_Ally(object) || Friendly_Acquisition(*this,*object) || Berzerk || controlled) &&
#else
				if ((!House->Is_Ally(object) || Friendly_Acquisition(*this,*object) || Berzerk || controlled) &&
#endif
					(!(method & THREAT_ALLIES) || House->Is_Ally(object->House)) && object->IsDown &&
					object->In_Which_Layer() != LAYER_GROUND && (!onlyenemy || object->House->HeapID == House->Enemy) &&
					CanAutoTargetObject(method, _mask, range, object, value, -1, COORD_NONE)) {

					if (Techno_Type_Class()->DistributedFire) {
						CurrentTargets.Add(object);
						CurrentTargetThreatValues.Add(value);
					}
					if (value > bestval) {
						bestobject = object;
						bestval = value;
					}
				}
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY))
			GameExtensions::Battle::BelowTargets(*this,method,mask,range,onlyenemy,controlled,bestobject,bestval);
#endif
		if (method & THREAT_VEHICLES) {
			mask |= (1 << RTTI_AIRCRAFT);
		}

		if (!(method ^ (THREAT_RANGE|THREAT_AIR))) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Enabled(YR_B_FALL_TARGETS))
				GameExtensions::Battle::FallingTargets(*this,mask,range,onlyenemy,controlled,bestobject,bestval);
#endif
			return((ObjectClass *)bestobject);
		}

		Cell bestcell(0, 0);
		int bestcellvalue = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool score_walls=GameExtensions::Battle::WallRule(*this,nullptr,nullptr,
			!House->Is_Human_Player() && Rule->Diff[House->Difficulty].IsWallDestroyer)!=0;
#if !defined(YR_ECS_THREAT_BASELINE)
		const YR::ECS::ThreatWindow window(Map, cell, crange);
#endif
#endif
		const auto consider = [&](Cell const & newcell) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && !defined(YR_ECS_THREAT_BASELINE)
			auto const *live = window.Lookup(Map, newcell);
			if (!live) return;
			auto const & tile = *live;
#else
			if (!Map.In_Radar(newcell)) return;
#endif

			TechnoClass const * object;
			int value;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Use the live lists, not cached type/visibility flags. Empty cells can
			// still contain walls. Only skip wall evaluation when there is no overlay.
#ifdef YR_ECS_THREAT_BASELINE
			auto const & tile = Map[newcell];
#endif
			auto const * first = First_Target_Occupant(tile);
			const bool found = first && TryAutoTargetOccupant(method, mask, newcell, range, &object, value, zone, first);
#else
			const bool found = TryAutoTargetObject(method, mask, newcell, range, &object, value, zone);
#endif
			if (found && object != NULL &&
				(!onlyenemy || object->House->HeapID == House->Enemy) &&
				(!(method & THREAT_ALLIES) || House->Is_Ally(object->House))) {
				if (Techno_Type_Class()->DistributedFire) {
					CurrentTargets.Add((AbstractClass *)object);
					CurrentTargetThreatValues.Add(value);
				}
				if (bestval < value) {
					bestobject = object;
					bestval = value;
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!score_walls || tile.Overlay == OVERLAY_NONE) return;
#endif
			if (bestobject == NULL) {
				value = Evaluate_Just_Cell(newcell);
				if (bestcellvalue < value) {
					bestcellvalue = value;
					bestcell = newcell;
				}
			}
		};

		const bool fullTargetSearch = GameExtensions::TechnoPolicy::DisableOveroptimizationInTargeting()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| (GameExtensions::Obs::MountScan::Find(*this) && GameExtensions::Obs::MountScan::current->candidates)
#endif
			;
		for (int radius = 0; radius < crange; radius++) {
			// Keep both center visits and tie order for distributed fire.
			for (int x = -radius; x <= radius; x++) {
				consider(cell + Cell(x, -radius));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (bestcellvalue==INT_MAX) return &Map[bestcell];
#endif
				consider(cell + Cell(x, radius));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (bestcellvalue==INT_MAX) return &Map[bestcell];
#endif
			}
			for (int y = -(radius-1); y < radius; y++) {
				consider(cell + Cell(-radius, y));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (bestcellvalue==INT_MAX) return &Map[bestcell];
#endif
				consider(cell + Cell(radius, y));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (bestcellvalue==INT_MAX) return &Map[bestcell];
#endif
			}

			if (bestobject != NULL && !fullTargetSearch) {
				if (radius == crange / 4) {
					return((ObjectClass *)bestobject);
				}
				if (radius == crange / 2) {
					return((ObjectClass *)bestobject);
				}
			}
			if (bestcell != CELL_NONE) {
#ifdef YR_ECS_THREAT_TRACE
				YR::ECS::ThreatProbe::trace.Add(bestcell.X);
				YR::ECS::ThreatProbe::trace.Add(bestcell.Y);
#endif
				return(&Map[bestcell]);
			}
		}

	} else {
		int index;
		if (mask & (1 << RTTI_AIRCRAFT)) {
			for (index = 0; index < Aircraft.Count(); index++) {
				TechnoClass * object = Aircraft[index];
				int value = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((healAir || !House->Is_Ally(object) || Friendly_Acquisition(*this,*object) || Berzerk || controlled) &&
#else
				if ((!House->Is_Ally(object) || Friendly_Acquisition(*this,*object) || Berzerk || controlled) &&
#endif
					(!onlyenemy || object->House->HeapID == House->Enemy) &&
					(!(method & THREAT_ALLIES) || House->Is_Ally(object->House)) &&
					CanAutoTargetObject(method, mask, -1, object, value, -1, COORD_NONE)) {
					if (value > bestval) {
						bestobject = object;
						bestval = value;
					}
				}
			}
		}

		if (method & THREAT_VEHICLES) {
			mask |= (1 << RTTI_AIRCRAFT);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64) && !defined(YR_ECS_THREAT_BASELINE)
		// Cache scanner-wide facts only. A registered provider can choose a
		// different weapon and friendly-target policy for each candidate.
		const bool perTarget = GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY);
		bool checked_allies = false;
		bool allow_allies = false;
#endif
		for (index = 0; index < Technos.Count(); index++) {
			TechnoClass * object = Technos[index];
			int value = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && !defined(YR_ECS_THREAT_BASELINE)
			if (object->Layer != LAYER_GROUND) continue;
			if (House->Is_Ally(object)) {
				if (!checked_allies) {
					allow_allies = Combat_Damage(-1) < 0 ||
						(!House->Is_Human_Player() && RTTI == RTTI_INFANTRY &&
							static_cast<InfantryClass const *>(this)->Class->IsEngineer && !Ordinary_Acquisition(*this));
					checked_allies = true;
				}
				if (!allow_allies && !(perTarget ? Friendly_Acquisition(*this,*object) : fireType->AttackFriendlies)
					&& !Berzerk && !controlled) {
#ifdef YR_ECS_THREAT_BATCH
					// Non-ground entries would also be skipped. No callbacks,
					// object mutations or scores occur in this rejected prefix.
					if (!perTarget && Technos.Count() - index > YR::ECS::ThreatBatch::Width &&
						Technos[index + 1]->House == object->House) {
						const int skip = YR::ECS::ThreatBatch::Prefix(&Technos[index + 1], object->House);
#ifdef YR_ECS_THREAT_TRACE
						YR::ECS::ThreatProbe::Batch(skip);
#endif
						index += skip;
					}
#endif
					continue;
				}
			}
			if ((!onlyenemy || object->House->HeapID == House->Enemy) &&
#else
			if ((!House->Is_Ally(object) || Combat_Damage(-1) < 0 ||
				(!House->Is_Human_Player() && RTTI==RTTI_INFANTRY && static_cast<const InfantryClass*>(this)->Class->IsEngineer && !Ordinary_Acquisition(*this)) ||
				Friendly_Acquisition(*this,*object) || Berzerk || controlled) &&
				object->Layer == LAYER_GROUND &&
				(!onlyenemy || object->House->HeapID == House->Enemy) &&
#endif
				(!(method & THREAT_ALLIES) || House->Is_Ally(object->House)) &&
				CanAutoTargetObject(method, mask, -1, object, value, zone, coord)) {
				if (value > bestval) {
					bestobject = object;
					bestval = value;
				}
			}
		}
	}

	return((ObjectClass *)bestobject);
}

// FUNCTION: GAMEMD 0x006F9DB0
HousesType TechnoClass::Owner(void) const
{
	return(House->HeapID);
}

// FUNCTION: GAMEMD 0x006F9DC0
HouseClass * TechnoClass::Owner_HouseClass(void) const
{
	return(House);
}

// FUNCTION: GAMEMD 0x006F9DD0
void TechnoClass::Clicked_As_Target(int count)
{
	if (!IsDisguisedAs(PlayerPtr) || GetDisguiseHouse(true)) {
		Flashing.FlashCount = count;
	}
}

// FUNCTION: GAMEMD 0x006F9E10
bool TechnoClass::Is_Voxel_Loaded(void) const
{
#ifdef YR_UNIT_GLB
	if (TClass->IsVoxel && YR::Glb::Find(TClass)) return true;
#endif
	if (TClass->Voxel.VoxLib == NULL) {
		return(false);
	}
	if (TClass->Voxel.VoxLib->Load_Failed()) {
		return(false);
	}
	return(true);
}

AudioEvent * __fastcall FUN_00750D40(Coord const & coord, AudioController * controller);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
struct NativeMissionActions {
    static void Lost(TechnoClass& unit) {
        if (GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY))
            GameExtensions::Battle::Rescan(unit,YR_B_SCAN_LOST);
    }
    static bool HasRounds() { return Bullets.Count()!=0; }
    static BulletClass* Incoming(TechnoClass& unit) { return BulletClass::Interception_Target(unit); }
    static void Dispatch(TechnoClass& unit) {
        FrameCost::Timer cost(FrameCost::UnitMission,FrameCost::active && unit.RTTI==RTTI_UNIT);
        unit.MissionClass::AI();
    }
};
}
#endif

// FUNCTION: GAMEMD 0x006F9E50
void TechnoClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool actorLost = false;
	Techno_AI(actorLost);
}

void TechnoClass::Techno_AI(bool& actorLost)
{
	if (GameExtensions::Battle::Enabled(YR_B_SEARCH)) {
		if (TarCom) {
			ExtraThreatLastPoint=TarCom->Is_Object() ? static_cast<ObjectClass*>(TarCom)->Get_Coord() : TarCom->As_Coord();
			ExtraThreatLastValid=true;ExtraThreatLastEmpty=false;ExtraThreatLostTick=0;
		} else if (ExtraThreatLastValid) {
			if (!ExtraThreatLastEmpty) {ExtraThreatLastEmpty=true;ExtraThreatLostTick=uint32_t(Frame);}
			if (uint32_t(Frame)-ExtraThreatLostTick>=45) {
				ExtraThreatLastValid=false;ExtraThreatLastEmpty=false;
				ExtraThreatLastPoint=Coord(0,0,0);ExtraThreatLostTick=0;
			}
		}
	}
	if (GameExtensions::Modules::typeTicksActive) GameExtensions::Modules::TickTypeComponents(*this);
	if (BurstIndex>0 && !TarCom && GameExtensions::Battle::Enabled(YR_B_BURST_CONTROL))
		GameExtensions::Battle::RecountBurst(*this,nullptr,-1,Effects.ROF*GameExtensions::Obs::PAE::Stats(*this).rof);
	if (GameExtensions::Shield::enabled && !GameExtensions::Shield::Tick(*this)) {
		actorLost = true;
		return;
	}
	if (Observations) GameExtensions::Obs::Tick(*this);
	if ((IsUnderEMP() || Deactivated) && TemporalTargetingMe == nullptr)
		GameExtensions::TechnoPolicy::FreezeTimers(*this,true,false);
	const auto *activeType = Techno_Type_Class();
	if (GameExtensions::Sea::enabled && activeType->SeaSensorRadius>0) GameExtensions::Sea::Update(*this);
	if (GameExtensions::Sea::unified && TarCom && TarCom!=this && TarCom->Fetch_RTTI()==RTTI_UNIT &&
		GameExtensions::Sea::Submerged(*static_cast<const TechnoClass*>(TarCom))) {
		const auto& boat=*static_cast<const TechnoClass*>(TarCom);
		bool lost=!GameExtensions::Sea::Visible(boat,House);
		if (!lost) {
			const int slot=What_Weapon_Should_I_Use(TarCom);
			const auto* data=slot>=0 && Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
			lost=!data || !GameExtensions::Sea::CanAim(*this,boat,data->Weapon);
		}
		if (lost) {
			if (SpawnManager) SpawnManager->ResetTarget();
			Assign_Target(nullptr);
		}
	}
	if (activeType->RadarJamRadius > 0 && RTTI != RTTI_BUILDING) AresRadarJam::Synchronize(*this);
	if (const auto work=GameExtensions::Counters::UnitUpdates(*activeType,CounterData)) {
		if (GameExtensions::Counters::DispatchUnit(*this,*activeType,work)<0) {
			actorLost = true;
			return;
		}
		activeType = Techno_Type_Class();
	}
	if (Effects.Head || activeType->Effect.Duration) Effects.Tick(*this);
	if (GameExtensions::Battle::Enabled(YR_B_MOTION)) GameExtensions::Battle::Motion(*this);
#endif
	if (IsMouseHovering) {
		IsMouseHovering = false;
	}
	if (Techno_Type_Class()->IsGattling) {
		FUN_00750D40(PositionCoord, &GattlingSoundController);
	}
	FUN_0070E5A0();
	FUN_0070E920();
	if (QueuedVoiceIndex != -1) {
		if (!QueuedVoiceSoundController.GetEvent()) {
			PlayingVoiceIndex = QueuedVoiceIndex;
			UnitVoice::PlayGlobal(PlayingVoiceIndex, 1.0f, 0x2000, &QueuedVoiceSoundController);
			QueuedVoiceIndex = -1;
		} else if (PlayingVoiceIndex == QueuedVoiceIndex) {
			QueuedVoiceIndex = -1;
		}
	}
	if (Berzerk && --BerzerkDurationLeft <= 0) {
		Berzerk = false;
		BerzerkDurationLeft = 0;
		Assign_Target(NULL);
		if (House->IsHuman) {
			QueueMission(MISSION_GUARD, false);
		} else {
			QueueMission(MISSION_HUNT, false);
		}
	}
	if (EstimatedHealth > Strength) {
		EstimatedHealth = Strength;
	}
	if ((Frame & 4) && EstimatedHealth < Strength) {
		if (EstimatedHealth + 30 < 0) {
			EstimatedHealth = -30;
		}
		++EstimatedHealth;
	}
	if (Techno_Type_Class()->IsTurretEquipped) {
		if (TurretIsRotating) {
			if (IsTurretRotateSoundPlaying) {
				TurretRotateSoundController.Stop();
				VocClass::PlayAt(Techno_Type_Class()->TurretRotateSound, PositionCoord,
								 &TurretRotateSoundController);
				IsTurretRotateSoundPlaying = false;
			}
		} else {
			TurretRotateSoundController.EndLooping();
			IsTurretRotateSoundPlaying = true;
		}
		FUN_00750D40(PositionCoord, &TurretRotateSoundController);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CurrentRanking != Veterancy.Remaining_Levels()) AresStatus::Promotion(*this);
#else
	if (CurrentRanking != Veterancy.Remaining_Levels()) {
		if (CurrentRanking != -1) {
			if (Veterancy.Remaining_Levels() == 0) {
				if (House->Is_Player_Control()) {
					VocClass::PlayAt(Rule->UpgradeEliteSound, PositionCoord);
					VoxClass::Play("EVA_UnitPromoted");
				}
				Flashing.FlashCount = Rule->EliteFlashTimer;
			} else if (Veterancy.Remaining_Levels() == 1 && House->Is_Player_Control()) {
				VocClass::PlayAt(Rule->UpgradeVeteranSound, PositionCoord);
				VoxClass::Play("EVA_UnitPromoted");
			}
		}
		CurrentRanking = Veterancy.Remaining_Levels();
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DrainingMe && Techno_Type_Class()->ResourceDestination)
		GameExtensions::RuleViews::DrainTick(*DrainingMe,*this);
#else
	if (DrainingMe && Techno_Type_Class()->ResourceDestination && Frame % Rule->DrainMoneyFrameDelay == 0) {
		int amount = Rule->DrainMoneyAmount;
		if (House->Available_Money() < amount) {
			amount = House->Available_Money();
		}
		House->Spend_Money(amount);
		DrainingMe->House->Refund_Money(amount);
	}
#endif
	if (DrainTarget && DrainTarget->House->Is_Ally(this)) {
		if (DrainAnim) {
			DrainAnim->Delete_Me();
			DrainAnim = NULL;
		}
		if (DrainTarget) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			TechnoClass* plant = DrainTarget;
			if (plant->Fetch_RTTI() == RTTI_BUILDING) {
				auto* site = static_cast<BuildingClass*>(plant);
				site->Set_Drain_Credit(nullptr, 0);
				site->DrainWeaponName[0] = 0;
			}
#endif
			DrainTarget->DrainingMe = NULL;
			if (DrainTarget->House) {
				DrainTarget->House->RecalcPower = true;
			}
			DrainTarget = NULL;
		}
	}

	if (Is_Voxel_Loaded()) {
		Try_To_Cloak();
		if (!IsActive) {
			return;
		}
	}

	Rect rect;
	Point2D point;
	Cell cell = Center_Coord().As_Cell();
	CellClass & cover = Map[cell];
	if (Techno_Type_Class()->CanBeHidden && cover.FUN_00487E00() && !Is_Target_Aircraft(this)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !InOpenToppedTransport
#endif
	) {
		FUN_0070F1D0(point, rect);
	} else if (BehindAnim) {
		if (RTTI != RTTI_BUILDING) {
			// The type lookup also occurs on the cleanup path.
			Techno_Type_Class();
		}
		BehindAnim->Delete_Me();
		BehindAnim = NULL;
	}
	bool use_controller = false;
	HouseClass * controller = NULL;
	if (Transporter && Transporter->Techno_Type_Class()->OpenTopped && Transporter->MindControlledBy) {
		controller = Transporter->MindControlledBy->House;
		use_controller = true;
	}
	if (((!use_controller && !House->Is_Human_Player()) || (use_controller && !controller->Is_Human_Player())) &&
		TarCom &&
		((!use_controller && House->CanOverpower(TarCom)) ||
		 (use_controller && controller->CanOverpower(TarCom)))) {
		bool infantry = RTTI == RTTI_INFANTRY;
		bool building = TarCom->Fetch_RTTI() == RTTI_BUILDING;
		bool occupy = infantry && building && ((BuildingClass *)TarCom)->CanBeOccupiedBy((InfantryClass *)this);
		bool engineer = infantry && ((InfantryClass *)this)->Class->IsEngineer;
		bool assault = Get_Class_Weapon_Data(1)->Weapon &&
					   Get_Class_Weapon_Data(1)->Weapon->WarheadPtr->ElectricAssault && building &&
					   ((BuildingClass *)TarCom)->Class->Overpowerable;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* friendly = TClass->AttackFriendlies ? TarCom->Owner_HouseClass() : nullptr;
		if (!engineer && !assault && !occupy && !Berzerk && !(friendly && friendly->Is_Ally(House))) {
#else
		if (!engineer && !assault && !occupy && !Berzerk) {
#endif
			Assign_Target(NULL);
		}
	}
	if (TarCom && Frame % 16 == 0 && CurrentMission != MISSION_CAPTURE && CurrentMission != MISSION_SABOTAGE) {
		int error = GetFireErrorWithoutRange(TarCom, What_Weapon_Should_I_Use(TarCom));
		if (error == FIRE_ILLEGAL || error == FIRE_CANT) {
			Assign_Target(NULL);
		}
	}

	if (Techno_Type_Class()->TurretRecoil) {
		TurretRecoil.Update();
		BarrelRecoil.Update();
	}

	if (Techno_Type_Class()->IsChargeTurret && Has_Turret_Weapons() &&
		!Techno_Type_Class()->IsGattling) {
		int n = 0;
		if (ChargeTurretDelay > 0) {
			n = Techno_Type_Class()->TurretCount * Arm.Value() / ChargeTurretDelay;
			if (n >= Techno_Type_Class()->TurretCount) {
				n = Techno_Type_Class()->TurretCount - 1;
			} else if (n < 0) {
				n = 0;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		n=GameExtensions::Battle::ChargeFrame(*this,n);
#endif
		CurrentTurretNumber = n;
	}
	Door.AI();
	if (UnusedCooldown) {
		--UnusedCooldown;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeMissionActions missions;
	if (!YR::ECS::MissionTargeting::Advance(*this,missions)) return;
#else
	if (TarCom && ShouldLoseTargetNow && Is_Passive_Mission()) {
		Assign_Target(NULL);
	}
	++MissionAccumulateTime;
	MissionClass::AI();
	if (TargetingTimer.Value() == 0) {
		if (MegaMissionIsAttackMove()) {
			UpdateAttackMove();
		} else if (Is_Moving_Guarding_Or_Harvesting()) {
			FUN_00709480();
		}
	}
#endif
	if (AttachedBomb && !IsInLimbo && AttachedBomb->Time_To_Explode()) {
		AttachedBomb->Detonate();
	}
	if (SlaveManager) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!EMPLockRemaining)
#endif
		SlaveManager->AI();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (MindControlledBy && MindControlledBy->CaptureManager) {
        auto* captor=MindControlledBy;
        const int limit=GameExtensions::Battle::Special::RuleValue(*captor,YR_B_COMBAT_CONTROL_RANGE,0,0,INT_MAX);
        if (limit>0 && captor->Distance(this)>limit) captor->CaptureManager->FreeUnit(this);
        if (!IsActive) return;
    }
#endif
	if (CaptureManager) {
		CaptureManager->HandleOverload();
	}
	if (!IsActive) {
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Apply_Self_Heal();
#else
	if (Should_Self_Heal_Now()) {
		Strength++;
		if (HealthRatio > Rule->ConditionYellow || HeightAGL < -10) {
			if (ParticleSystems[ATTACHED_PARTICLE_DAMAGE] != NULL) {
				ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
			}
		}
	}

#endif
	bool skip_self_heal = false;
	if (Strength >= Techno_Type_Class()->MaxStrength) {
		skip_self_heal = true;
	}
	if (Strength == 0) {
		skip_self_heal = true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!skip_self_heal && House) {
		const int kind=GameExtensions::RuleViews::HealingKind(Techno_Type_Class());
		const int period=kind==1 ? Rule->SelfHealInfantryFrames : Rule->SelfHealUnitFrames;
		if (kind && period>0 && Frame%period==0) {
			const int amount=kind==1 ? House->GetInfSelfHealStep() : House->GetUnitSelfHealStep();
			if (amount>0) {
				Strength+=(std::min)(amount,Techno_Type_Class()->MaxStrength-Strength);
				if (kind==2 && (HealthRatio>Rule->ConditionYellow || HeightAGL < -10) &&
					ParticleSystems[ATTACHED_PARTICLE_DAMAGE]) ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
			}
		}
	}
#else
	if (RTTI == RTTI_UNIT && !Techno_Type_Class()->Organic && !skip_self_heal) {
		if (Frame % Rule->SelfHealUnitFrames == 0 && House->FUN_0050D9D0()) {
			Strength += (House->GetUnitSelfHealStep() < Techno_Type_Class()->MaxStrength - Strength
							 ? House->GetUnitSelfHealStep()
							 : Techno_Type_Class()->MaxStrength - Strength);
			if ((HealthRatio > Rule->ConditionYellow || HeightAGL < -10) &&
				ParticleSystems[ATTACHED_PARTICLE_DAMAGE]) {
				ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
			}
		}
	} else if ((RTTI == RTTI_INFANTRY || (RTTI == RTTI_UNIT && Techno_Type_Class()->Organic)) && !skip_self_heal &&
			   Frame % Rule->SelfHealInfantryFrames == 0 && House->FUN_0050D9C0()) {
		Strength += (House->GetInfSelfHealStep() < Techno_Type_Class()->MaxStrength - Strength
						 ? House->GetInfSelfHealStep()
						 : Techno_Type_Class()->MaxStrength - Strength);
	}
#endif
	Cloaking_AI();
	if (SpawnManager) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!EMPLockRemaining)
#endif
		SpawnManager->AI();
	}

	if (Cloak == UNCLOAKED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (In_Cloak_Field(Map[Center_Coord()], *House)) {
#else
		if (Map[Center_Coord()].Is_Cloaked(House->HeapID)) {
#endif
			Sensed();
		}
	}

	if (Cloak == CLOAKED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!In_Cloak_Field(Map[Center_Coord()], *House)) {
#else
		if (!Map[Center_Coord()].Is_Cloaked(House->HeapID)) {
#endif
			Sensed();
		}
	}

	if (Session.Type == GAME_NORMAL && !House->Is_Player_Control() && TarCom && !House->CanOverpower(TarCom) &&
		Combat_Damage() < 0) {
		Assign_Target(NULL);
	}
	if (TarCom != NULL && Session.Type != GAME_NORMAL && House->IsHuman) {
		if (Combat_Damage() < 0 && !House->CanOverpower(TarCom)) {
			Assign_Target(NULL);
		}
	}

	if (TarCom != NULL && TarCom->RTTI == RTTI_AIRCRAFT) {
		AircraftClass * tarcom = (AircraftClass *)TarCom;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (RTTI==RTTI_UNIT && Combat_Damage()<0) {
			if (tarcom->In_Air()) {
				const auto* data=Get_Class_Weapon_Data(What_Weapon_Should_I_Use(tarcom));
				if (!data || !Can_Heal_Air(data->Weapon)) Assign_Target(nullptr);
			} else if (tarcom->HeightAGL>0 || Map[tarcom->Get_Coord()].Cell_Building()) {
				Assign_Target(nullptr);
			}
		}
#else
		if (RTTI == RTTI_UNIT && Combat_Damage() < 0 &&
			(tarcom->HeightAGL > 0 || Map[tarcom->Get_Coord()].Cell_Building() != NULL)) {
			Assign_Target(NULL);
		}
#endif
	}

	if (RTTI != RTTI_AIRCRAFT && TarCom != NULL && !Is_In_Team()) {
		FootClass * foot = NULL;
		if (Is_Foot()) {
			foot = (FootClass *)this;
		}
		if (foot == NULL || foot->NavCom == NULL) {
			if (!Is_In_Same_Zone_As((ObjectClass *)TarCom) || InOpenToppedTransport) {
				if (Is_Foot()) {
					foot->Approach_Target();
				}
				if (foot == NULL || foot->NavCom == NULL) {
					int primary = What_Weapon_Should_I_Use(TarCom);
					if (!In_Range(TarCom, primary)) {
						Assign_Target(NULL);
					}
				}
			}
		}
	}

	if (RTTI != RTTI_BUILDING) {
		Animation.Graphic_Logic();
	}

	unsigned int oldflash = Flashing.FlashCount;
	bool was_flash_on = ((oldflash / 2) % 2) == 1;

	if (Flashing.Process()) {
		Mark(MARK_CHANGE);
	}

	if (oldflash != 0 && oldflash != Flashing.FlashCount && RTTI == RTTI_BUILDING) {
		if (was_flash_on != (((Flashing.FlashCount / 2) % 2) == 1)) {
			TacticalMap->Register_Dirty_Area(Get_Render_Rect(), false);
			((BuildingClass *)this)->Update_Anim_Appearance();
		}
	}

	TechnoTypeClass const * tclass = TClass;
	if (tclass->IsDamageSparks && HealthRatio < Rule->ConditionYellow && HeightAGL > -10) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto &sparks = tclass->DamageSparks;
#else
		DynamicVectorClass<ParticleSystemTypeClass const *> sparks;
		for (int i = 0; i < tclass->DamageParticleSystems.Count(); i++) {
			if (tclass->DamageParticleSystems[i]->BehavesLike == PSYS_BEHAVIOR_SPARK) {
				sparks.Add(tclass->DamageParticleSystems[i]);
			}
		}

#endif
		if (ParticleSystems[ATTACHED_PARTICLE_SPARK] == NULL && sparks.Count() > 0) {
			double probability = HealthRatio < Rule->ConditionRed ? Rule->ConditionRedSparkingProbability
																  : Rule->ConditionYellowSparkingProbability;
			if (Random_Double(0.0, 1.0) < probability) {
				ParticleSystems[ATTACHED_PARTICLE_SPARK] = new ParticleSystemClass(
					sparks[Random_Pick(0, sparks.Count() - 1)], Coord(Techno_Type_Class()->GetParticleSysOffset() + Center_Coord()), NULL, this);
			}
		}
	}

	Update_Radar_Position();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPLockRemaining) AresEMP::Tick(*this);
#else
	if ((int)EMPLockRemaining > 0) {
		EMPLockRemaining--;
		if (EMPLockRemaining == 0) {
			if (RTTI == RTTI_BUILDING) {
				BuildingClass * building = (BuildingClass *)this;
				if (building != NULL && !building->Class->IsInvisibleInGame) {
					building->Power_On();
					if (building->Class->IsRadar) {
						building->House->RecalcRadar = true;
					}
				}
			} else if (Is_Foot()) {
				FootClass * foot = (FootClass *)this;
				if (foot->Locomotion != NULL) {
					foot->Locomotion->Power_On();
				}
				for (int i = 0; i < Anims.Count(); i++) {
					AnimClass * anim = Anims[i];
					if (anim != NULL && anim->OwnerObject == this && anim->Type == Rule->EMPulseSparkles) {
						anim->RemainingIterations = 0;
					}
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x006FB010
void TechnoClass::Reload(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::ReloadMagazine(*this,*Techno_Type_Class());
#else
	int max = TClass->MaxAmmo;
	if (max != -1 && Ammo < max && ReloadTimer == 0) {
		Ammo++;
		Mark(MARK_CHANGE);
		StartReloading();
	}
#endif
}

// FUNCTION: GAMEMD 0x006FB080
void TechnoClass::StartReloading(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* source=Techno_Type_Class();
	const int max=source->MaxAmmo;
	const YR::ECS::Magazine magazine(*this);
	// Visit only this cargo chain on reload. Cap even malformed links by the recorded count.
	if (max > 0 && Ammo > 0 && Cargo.How_Many() && source->OpenTopped) {
		const auto* carrier = GameExtensions::RuleViews::Type(source);
		if (carrier && (carrier->mount_rules.present & 16u) && carrier->mount_rules.ammo_shared) {
			int remaining=Cargo.How_Many();
			for (auto* rider = Cargo.Attached_Object(); rider && Ammo > 0 && remaining-- > 0;
				rider = rider->Next && (rider->Next->AbstractFlags & 4) ? static_cast<FootClass*>(rider->Next) : nullptr) {
				const auto* type = rider->Techno_Type_Class();
				if (!type || rider->Ammo >= type->MaxAmmo) continue;
				const auto* v = GameExtensions::RuleViews::Type(type);
				if (v && (v->mount_rules.present & 16u) && v->mount_rules.ammo_shared &&
					GameExtensions::RuleViews::ShareRound(*carrier,*v)) {
					const YR::ECS::Magazine passenger(*rider);
					const int limit=magazine.ShareLimit(passenger,type->MaxAmmo);
					const int amount=GameExtensions::Battle::UnitRule(YR_B_RULE_SHARE_AMOUNT,*this,rider,
						1,0,limit,Ammo,rider->Ammo);
					magazine.Share(passenger,amount);
				}
			}
		}
	}
	if (Ammo < max) {
		const auto delay=magazine.Delay(*source);
		magazine.timer=GameExtensions::Battle::ReloadDuration(*this,delay.ticks,delay.empty);
	}
#else
	int max = TClass->MaxAmmo;
	if (Ammo < max) {
		if (Ammo == 0 && TClass->EmptyReload != -1) {
			ReloadTimer = TClass->EmptyReload;
			return;
		}
		int steps = (TClass->PipWrap == 0) ? 1 : Ammo / TClass->PipWrap;
		int delay = TClass->ReloadIncrement * steps * steps;
		ReloadTimer = TClass->Reload + delay;
	}
#endif
}

// FUNCTION: GAMEMD 0x006FB170
void TechnoClass::CreateGap(void)
{
	if (PlayerPtr != NULL && !GeneratingGap && IsPowerOnline()) {
		if (GapRadius == 0) {
			GapRadius = TClass->GapRadiusInCells;
		}
		GeneratingGap = true;

		Coord coord = Position;
		coord.X += (Tactical::Z_Lepton_To_Pixel(coord.Z) / -30) << 8;
		coord.Y += (Tactical::Z_Lepton_To_Pixel(coord.Z) / -30) << 8;
		Cell center = coord.As_Cell();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int radius = GapRadius < 0 ? 0 : MIN(GapRadius, MAP_CELL_W + MAP_CELL_H);
#else
		int radius = GapRadius;
#endif
		for (int dx = -2 - radius; dx < radius + 2; dx++) {
			for (int dy = -2 - radius; dy < radius + 2; dy++) {
				if (dx * dx + dy * dy < (radius + 1) * (radius + 1)) {
					Cell cell = center + Cell(dx, dy);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (cell.X < 0 || cell.Y < 0 || cell.X >= MAP_CELL_W || cell.Y >= MAP_CELL_H || !Map.Is_Valid(cell) ||
						YR::Game::Is_SpySat_Border_Cell(cell, Map.PlayRect)) continue;
#endif
					if (!Owner_HouseClass()->Is_Player_Control() && !House->Is_Ally(PlayerPtr) && !PlayerPtr->IsDefeated) {
						if (Map[cell].ShroudCounter != 1) {
							if (Map[cell].ShroudCounter >= 0) {
								++Map[cell].ShroudCounter;
							}
						}
						++Map[cell].GapsCoveringThisCell;
						if (Map[cell].ShroudCounter >= 1) {
							Map[cell].IsVisible = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							ShroudChanges::state.Changed(cell);
#endif
							Map[cell].IsMapped = false;
						}
					}
					if (Owner_HouseClass()->Is_Player_Control() || House->Is_Ally(PlayerPtr) || PlayerPtr->IsDefeated) {
						++Map[cell].unknown_13C;
					}
				}
			}
		}

		if (PlayerPtr != NULL) {
			PlayerPtr->IsVisionary = false;
		}
		Map.Complete_Radar_Refresh();
		Map.Flag_To_Redraw(GS_REDRAW_ALL);
	}
}

// FUNCTION: GAMEMD 0x006FB470
void TechnoClass::DestroyGap(void)
{
	if (PlayerPtr != NULL && GeneratingGap) {
		if (GapRadius == 0) {
			GapRadius = TClass->GapRadiusInCells;
		}
		GeneratingGap = false;

		Coord coord = Position;
		coord.X += (Tactical::Z_Lepton_To_Pixel(coord.Z) / -30) << 8;
		coord.Y += (Tactical::Z_Lepton_To_Pixel(coord.Z) / -30) << 8;
		Cell center = coord.As_Cell();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int radius = GapRadius < 0 ? 0 : MIN(GapRadius, MAP_CELL_W + MAP_CELL_H);
#else
		int radius = GapRadius;
#endif
		for (int dx = -2 - radius; dx < radius + 2; dx++) {
			for (int dy = -2 - radius; dy < radius + 2; dy++) {
				if (dx * dx + dy * dy < (radius + 1) * (radius + 1)) {
					Cell cell = center + Cell(dx, dy);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (cell.X < 0 || cell.Y < 0 || cell.X >= MAP_CELL_W || cell.Y >= MAP_CELL_H || !Map.Is_Valid(cell) ||
						YR::Game::Is_SpySat_Border_Cell(cell, Map.PlayRect)) continue;
#endif
					if (!Owner_HouseClass()->Is_Player_Control() && !House->Is_Ally(PlayerPtr) && !PlayerPtr->IsDefeated) {
						--Map[cell].GapsCoveringThisCell;
						if (PlayerPtr->SpySatActive && Map[cell].GapsCoveringThisCell <= 0) {
							--Map[cell].ShroudCounter;
							if (Map[cell].ShroudCounter <= 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								ShroudChanges::state.Changed(cell);
#endif
								Map[cell].IsMapped = true;
								Map[cell].IsVisible = true;
							}
						}
					}
					if (Owner_HouseClass()->Is_Player_Control() || House->Is_Ally(PlayerPtr) || PlayerPtr->IsDefeated) {
						--Map[cell].unknown_13C;
					}
				}
			}
		}

		if (PlayerPtr != NULL) {
			PlayerPtr->IsVisionary = false;
		}
		Map.Complete_Radar_Refresh();
		Map.Flag_To_Redraw(GS_REDRAW_ALL);
	}
}

bool DAT_00843128[16] = {
	true, true, true, true, true, false, false, false, true, true, true, true, true, false, false, false,
};

static inline Rect Moved_Rect(Rect const & rect, Point2D const & point)
{
	return(Rect(rect.Top_Left() + point, rect.Width, rect.Height));
}

static inline bool Overlay_Is_Rock(int overlay)
{
	OverlayTypeClass *otype = OverlayTypes[overlay];
	return otype->IsARock;
}

// FUNCTION: GAMEMD 0x006FB740
void TechnoClass::Cloaking_AI(bool)
{
	if (Cloak == UNCLOAKED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Can_Cloak(false)) {
#else
		if ((Is_Allowed_To_Recloak() && !Is_Immobilized()) || Has_Ability(ABILITY_CLOAK)) {
#endif
			RadioClass * radio = FUN_0065AD30(0);
			if (radio == NULL || !(radio->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)radio)->Class->IsWeaponsFactory)) {
				CloakingDevice.Graphic_Logic();
				if (Is_Ready_To_Cloak()) {
					if (HealthRatio > Rule->ConditionRed) {
						Do_Cloak();
					} else {
						if (Scen->RandomNumber(0, 99) < 4) {
							Do_Cloak();
						}
					}
				}
			}
		}
	} else {
		CloakingDevice.Graphic_Logic();
		if (CloakingDevice.Fetch_Stage() < 0) {
			CloakingDevice.Set_Stage(0);
		}
		switch (Cloak) {
			case UNCLOAKING:
			{
				Mark(MARK_CHANGE);
				switch (Visual_Character(true)) {
					case VISUAL_NORMAL:
						CloakingDevice.Set_Rate(0);
						CloakingDevice.Set_Stage(0);
						Cloak = UNCLOAKED;
						CloakDelay = Rule->CloakDelay * TICKS_PER_MINUTE;
						Mark(MARK_CHANGE);
						break;

					case VISUAL_INDISTINCT:
						if (Is_Ready_To_Cloak()) {
							Do_Cloak(true);
						}
				}
				break;
			}
			case CLOAKING:
				Mark(MARK_CHANGE);
				if (!CloakingDevice.Fetch_Rate()) {
					CloakingDevice.Set_Rate(1);
				}
				switch (Visual_Character(true)) {
					case VISUAL_DARKEN:
						if (HealthRatio <= Rule->ConditionRed
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						&& !GameExtensions::Modules::CloakFlag(*TClass,YR_HIDE_LOW_HP)
#endif
						&& Scen->RandomNumber(0, 99) < 10) {
							Do_Uncloak(true);
						}
						break;
					case VISUAL_SHADOWY:
					case VISUAL_HIDDEN:
						Cloak = CLOAKED;
						CloakingDevice.Set_Rate(0);
						CloakingDevice.Set_Stage(0);
						Mark(MARK_CHANGE);
						if (RTTI == RTTI_UNIT && ((UnitClass *)this)->Flagged != HOUSE_NONE) {
							Do_Shimmer();
						} else {
							int i;
							DynamicVectorClass<TechnoClass *> targeting_me;
							for (i = Technos.Count() - 1; i >= 0; i--) {
								TechnoClass * tech = Technos[i];
								if (tech->TarCom == this) {
									if (Map[Center_Coord()].Is_Sensed(tech->House->HeapID) || tech->House == House) {
										targeting_me.Add(tech);
									}
								}
							}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							YR::View::DetachForCloak(*this);
#else
							Detach_All(false);
#endif
							for (i = targeting_me.Count() - 1; i >= 0; i--) {
								targeting_me[i]->Assign_Target(this);
							}
						}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
						if (RTTI == RTTI_UNIT && !House->Is_Human_Player()) {
							Scatter(COORD_NONE, true);
						}
#endif
						break;
				}
				break;
			case CLOAKED:
				if (Should_Uncloak()) {
					Do_Uncloak();
				}
				break;
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Ares 3.0p1 new/cloak. Loss of self-cloak can still leave generator coverage.
bool TechnoClass::Can_Cloak(bool allowGenerator) const
{
	// A diver already has a sight policy. An independent cloak field would
	// hide a fully surfaced hull and defeat both sonar and surface targeting.
	if (GameExtensions::Sea::Unified(*this)) return false;
	if (Observations && GameExtensions::Obs::PAE::Stats(*this).forceDecloak) return false;
	const bool active = !DriverKilled && !Deactivated && (Is_Allowed_To_Recloak() || Has_Ability(ABILITY_CLOAK)) && AresOperator::Operated(*this);
	if (!active && !allowGenerator) return false;
	const auto * type = Techno_Type_Class();
	if (!type->CloakAllowed || Parachute || (int)SonarLock > 0 || Is_Immobilized()) return false;
	if (active) {
		if (RTTI == RTTI_INFANTRY && type->CloakDeployed) {
			if (static_cast<InfantryClass const *>(this)->IsDeployed()) return true;
		} else if (RTTI == RTTI_BUILDING && type->CloakPowered) {
			if (IsPowerOnline() && static_cast<BuildingClass const *>(this)->IsPoweredOn) return true;
		} else {
			return true;
		}
	}
	return allowGenerator && In_Cloak_Field(Map[Center_Coord()], *House) &&
		Get_Height_AGL() <= (Rule->HasCloakHeight ? Rule->CloakHeight : Rule->HoverHeight);
}
#endif

// FUNCTION: GAMEMD 0x006FBC90
bool TechnoClass::Should_Uncloak(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return !Can_Cloak(true);
#else
	if (!(Is_Allowed_To_Recloak() || IsCloakable) || Is_Immobilized()) {
		if (Has_Ability(ABILITY_CLOAK)) {
			return(false);
		}
		if (!Map[Center_Coord().As_Cell()].Is_Cloaked(House->HeapID)) {
			return(true);
		}
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x006FBDC0
bool TechnoClass::Is_Ready_To_Cloak(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Sea::enabled && TClass->SeaDepth>=0 && GameExtensions::RulesActive()) return false;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Can_Cloak(true)) return false;
#else
	if (!Is_Allowed_To_Recloak() && !Has_Ability(ABILITY_CLOAK)) {
		if (!Map[Center_Coord().As_Cell()].Is_Cloaked(House->HeapID) && !IsCloakable) {
			return(false);
		}
	}
#endif

	if (Cloak == CLOAKED) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Rearm belongs to the last shot. The current target may select another gun.
	if (Arm != 0 && !CanCloakDuringRearm) return false;
	if (TarCom) {
		const int slot=What_Weapon_Should_I_Use(TarCom);
		const auto* data=Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
		if (data && data->Weapon && data->Weapon->DecloakToFire && In_Range(TarCom,slot))
			return false;
	}
#else
	if (Arm != 0) {
		return(false);
	}

	if (TarCom != NULL && IsCloseEnoughToAttack(TarCom)) {
		return(false);
	}
#endif

	if (RTTI != RTTI_BUILDING && CloakingDevice.Fetch_Stage() != 0) {
		return(false);
	}

	if (CloakDelay != 0) {
		return(false);
	}

	FootClass * foot = (FootClass *)this;
	if (LocomotorSource != NULL && foot != NULL && (AbstractFlags & 4) && foot->IsAttackedByLocomotor) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return true;
#else
	bool grounded = Get_Height_AGL() <= 0;
	return(grounded);
#endif
}


void FUN_00637840(TechnoClass * techno);

// FUNCTION: GAMEMD 0x006FBFA0
bool TechnoClass::Select(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SpawnParent>=0 && GameExtensions::Units::MemberSelectionBlocked(*this)) return false;
#endif
	if (!IsDiscoveredByPlayer && !House->Is_Player_Control() && MainWindow) {
		return(false);
	}

	if (BASECLASS::Select()) {
		if (Tag != NULL) {
			Tag->Spring(TEVENT_SELECTED, this);
		}
		if (House->Is_Player_Control() || House->Class->IsMultiplayPassive) {
			if (AllowVoice) {
				Response_Select();
			}
		}
		FUN_00637840(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (SpawnParent>=0 || SquadHead>=0) GameExtensions::Units::SelectSquad(*this);
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006FC030
bool TechnoClass::CanBeSelectedNow(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SpawnParent>=0 && GameExtensions::Units::MemberSelectionBlocked(*this)) return false;
#endif
	if (SlaveOwner != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (Fetch_RTTI()!=RTTI_INFANTRY || GameExtensions::Counters::Gather(*this,-1)<0)
#endif
	) {
		return(false);
	}
	if (Deactivated) {
		return(false);
	}
	if (BunkerLinkedItem != NULL) {
		return(false);
	}
	if (IsTethered) {
		if (Get_Cell_Ptr()->Cell_Building() != NULL) {
			return(false);
		}
	}
	return(ObjectClass::CanBeSelectedNow());
}

// FUNCTION: GAMEMD 0x006FC090
int TechnoClass::GetFireErrorWithoutRange(AbstractClass * target, int which) const
{
	return(Can_Fire(target, which, false));
}

#include "temporal.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// A cursor query must reach target legality checks even during reload.
// Keep virtual Can_Fire dispatch and scope the exception to this shot.
struct CursorFireQuery {
	const TechnoClass* actor;
	const AbstractClass* target;
	int slot;
	static inline thread_local const CursorFireQuery* current = nullptr;
	const CursorFireQuery* previous = current;
	bool checkAsSurfaced=false;

	static bool Matches(const TechnoClass* actor, const AbstractClass* target, int slot)
	{
		return current && current->actor == actor && current->target == target && current->slot == slot;
	}

	~CursorFireQuery() { current = previous; }
};

bool Cursor_Attack_Allowed(const TechnoClass& actor, const ObjectClass* object, int slot)
{
	const CursorFireQuery probe{&actor, object, slot};
	CursorFireQuery::current = &probe;
	return actor.Can_Fire(const_cast<ObjectClass*>(object), slot, true) != FIRE_ILLEGAL;
}
}
namespace GameExtensions::Sea {
bool AwaitSurface(const TechnoClass& actor,AbstractClass* target,int slot,const WeaponTypeClass* weapon)
{
	if (NeedsSurface(weapon)) return true;
	// Borrow only the scoped weapon slot for the existing extra-shot filters.
	// Preview never launches a projectile, sets a cooldown or spends ammo.
	auto& unit=const_cast<TechnoClass&>(actor);
	const auto* list=Obs::Extras(unit,slot);
	return list && Obs::FireExtras(unit,target,slot,*list,true);
}
bool PrepareShot(UnitClass& unit,AbstractClass* target,int slot)
{
	if (!target || slot<0 || !unit.Is_Valid_Weapon_Index(slot)) return false;
	const auto* data=unit.Get_Class_Weapon_Data(slot);
	if (!data || !data->Weapon || !unit.In_Range(target,slot) ||
		!AwaitSurface(unit,target,slot,data->Weapon)) return false;
	// The cursor probe also bypasses rearm. A fresh submerged attack must
	// wait for readiness; on the surface keep the hull up between shots.
	const bool underwater=Submerged(unit);
	if (underwater && unit.Arm.Value()) return false;
	// Reuse the virtual fire check for power, ammo, range and target legality.
	// No cursor or weapon-selection query can itself request ascent.
	CursorFireQuery probe{&unit,target,slot};
	probe.checkAsSurfaced=true;
	CursorFireQuery::current=&probe;
	const auto ready=unit.Can_Fire(target,slot,true);
	return ready==FIRE_OK || ready==FIRE_FACING || ready==FIRE_ROTATING || ready==FIRE_MUST_DEPLOY ||
		(ready==FIRE_REARM && !underwater && !unit.DriverKilled && !int(unit.WeaponLock));
}
}
#endif

// FUNCTION: GAMEMD 0x006FC0B0
FireErrorType TechnoClass::Can_Fire(AbstractClass * target, int weaponIndex, bool check_range) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && target->Is_Techno() && !GameExtensions::Units::Parts::Targetable(*static_cast<TechnoClass*>(target)))
		return FIRE_ILLEGAL;
	if (Hidden_Fire_Blocked() || !AresOperator::Operated(*this) || GameExtensions::Obs::Frozen(*this)) return FIRE_ILLEGAL;
#endif
	if (!target) {
		return FIRE_ILLEGAL;
	}
	if (SlaveOwner
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (Fetch_RTTI()!=RTTI_INFANTRY || GameExtensions::Counters::Gather(*this,-1)<0)
#endif
	) {
		return FIRE_ILLEGAL;
	}
	if (IsWarpingIn()) {
		return FIRE_REARM;
	}
	if (LocomotorTarget == target) {
		return FIRE_REARM;
	}
	if (IsBeingWarpedOut()) {
		return FIRE_ILLEGAL;
	}
	if (Deactivated) {
		return FIRE_ILLEGAL;
	}
	if (IsSinking) {
		return FIRE_ILLEGAL;
	}
	if (target == DrainTarget) {
		return FIRE_ILLEGAL;
	}
	if (target == Transporter) {
		return FIRE_ILLEGAL;
	}
	if (IsWarpingSomethingOut() && TemporalImUsing && target == TemporalImUsing->Target) {
		return FIRE_REARM;
	}
	TechnoClass* techno = ((target->AbstractFlags & 1) ? (TechnoClass *)target : NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool underground=techno && techno->Layer==LAYER_UNDERGROUND;
	if (underground) {
		const auto* slot=unsigned(weaponIndex)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(weaponIndex)
			? Get_Class_Weapon_Data(weaponIndex) : nullptr;
		if (!slot || !GameExtensions::Battle::BelowAllowed(*this,*techno,slot->Weapon)) return FIRE_ILLEGAL;
	}
#endif
	CellClass* cell = &Map[target->Center_Coord()];
	if ((this && (AbstractFlags & 4)) && ((FootClass*)this)->IsAttackedByLocomotor) {
		return FIRE_ILLEGAL;
	}
	if (techno) {
		if (techno->IsInLimbo) {
			return FIRE_ILLEGAL;
		}
		if (Berzerk && techno->Techno_Type_Class()->BerserkFriendly) {
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Berzerk && !GameExtensions::TechnoPolicy::BerzerkTargetAllowed(House, techno->House)) {
			return FIRE_ILLEGAL;
		}
#endif
		if (Techno_Type_Class()->Natural && techno->Techno_Type_Class()->Unnatural) {
			return FIRE_ILLEGAL;
		}
		if (techno->IsImmobilized) {
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE) && !House->IsHuman && techno->IsIronCurtained()) {
#else
		if (!House->IsHuman && techno->IsIronCurtained()) {
#endif
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A general cloak sensor must not grant a submarine attack cursor.
		if (GameExtensions::Sea::unified && GameExtensions::Sea::Submerged(*techno) &&
			!GameExtensions::Sea::Visible(*techno,House)) return FIRE_ILLEGAL;
#endif
		if (techno->Visual_Character(true, House) == VISUAL_HIDDEN && !cell->Is_Sensed(House->HeapID)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!techno->House->Is_Ally(House)) {
#else
			if (Combat_Damage(-1) > 0 || !techno->House->Is_Ally(House)) {
#endif
				return FIRE_CANT;
			}
		}
		if (techno->IsTethered && techno->Techno_Type_Class()->BalloonHover && !techno->In_Air()) {
			return FIRE_ILLEGAL;
		}
	}
	if (IsFalling) {
		return FIRE_ILLEGAL;
	}
	if (IsUnderEMP()) {
		if (Fetch_RTTI() != RTTI_UNIT
			|| (!((UnitClass const *)this)->Class->LargeVisceroid
				&& !((UnitClass const *)this)->Class->SmallVisceroid)) {
			return FIRE_CANT;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* weapon = YR::ECS::WeaponAt(*this, weaponIndex);
	if (!weapon || !weapon->Bullet || !weapon->WarheadPtr) return FIRE_CANT;
#else
	WeaponTypeClass const * weapon = Get_Class_Weapon_Data(weaponIndex)->Weapon;
#endif
	if (!weapon || (weapon->IsIonSensitive && House->IonSensitivesShouldBeOffline())) {
		return FIRE_CANT;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE) &&
		!GameExtensions::Battle::Special::Allowed(*this,target,*weapon,weaponIndex,true)) return FIRE_ILLEGAL;


	if (target && !GameExtensions::Battle::Aim(this,target,weaponIndex,weapon,check_range)) return FIRE_ILLEGAL;
	if (techno && GameExtensions::Battle::Enabled(YR_B_FIRE_ALLOWED) &&
		!GameExtensions::Battle::Target(YR_B_FIRE_ALLOWED,this,techno,1,0,1,weaponIndex)) return FIRE_ILLEGAL;
	if (!GameExtensions::Obs::PAE::Allow(*this,target,*weapon)) return FIRE_CANT;
	if (!GameExtensions::Units::PayloadFireAllowed(*this)) return FIRE_REARM;
	if (InOpenToppedTransport && GameExtensions::Modules::cabinActive && GameExtensions::Units::UsesCabinRules(*this) && !GameExtensions::Modules::CabinAllows(*this,*weapon)) return FIRE_REARM;
	if (RTTI==RTTI_UNIT && static_cast<const UnitClass*>(this)->LiftedUnit>=0 &&
		!GameExtensions::Units::LiftRules(*static_cast<const UnitClass*>(this)).fire) return FIRE_REARM;
	if (GameExtensions::Sea::unified && techno && techno!=this &&
		!GameExtensions::Sea::CanAim(*this,*techno,weapon)) return FIRE_ILLEGAL;
	if (!GameExtensions::Sea::unified && RTTI==RTTI_UNIT && TClass->Underwater && static_cast<const UnitClass*>(this)->DiveDepth) {
		const auto* config=GameExtensions::Units::Traits(TClass->Name());
		const auto* api=GameExtensions::Units::Policy();
		int seen=0,hold=0;
		if (config && api && api->dive && api->dive(config,weapon->Name(),nullptr,0,&seen,&hold) &&
			(!check_range || In_Range(target,weaponIndex))) return FIRE_REARM;
	}
	if (House) {
		const auto* policy = GameExtensions::Units::Policy();
		if (policy && policy->unpowered && GameExtensions::RulesActive() &&
			policy->unpowered(weapon->Name(),House->Power,House->Drain)) return FIRE_CANT;
	}
#endif
	if (weapon->DrainWeapon && techno && techno->DrainingMe) {
		return FIRE_ILLEGAL;
	}
	if (weapon->DrainWeapon && techno && !techno->FUN_0070FED0()) {
		return FIRE_ILLEGAL;
	}
	if (techno && techno->BunkerLinkedItem && techno->Fetch_RTTI() == RTTI_UNIT && weapon->Range < 384.0) {
		return FIRE_ILLEGAL;
	}

	if (this && Fetch_RTTI() == RTTI_UNIT) {
		UnitClass const * unit;
		if (Fetch_RTTI() == RTTI_UNIT) unit = (UnitClass const *)this;
		else unit = NULL;
		if (unit->FUN_00746DB0()) {
			return FIRE_ILLEGAL;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (weapon->WarheadPtr && weapon->WarheadPtr->Psychedelic && techno && techno->Immune_To_Berserk()) {
#else
	if (weapon->WarheadPtr && weapon->WarheadPtr->Psychedelic && techno && techno->Techno_Type_Class()->ImmuneToPsionics) {
#endif
		return FIRE_ILLEGAL;
	}
	if (weapon->WarheadPtr && weapon->WarheadPtr->Psychedelic && techno && techno->BunkerLinkedItem) {
		return FIRE_ILLEGAL;
	}
	if (weapon->WarheadPtr && weapon->WarheadPtr->IsLocomotor && target->Fetch_RTTI() == RTTI_UNIT) {
		UnitClass * unit;
		if (target->Fetch_RTTI() == RTTI_UNIT) unit = (UnitClass *)target;
		else unit = NULL;
		if (unit->FUN_00746DB0()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| unit->BunkerLinkedItem
#endif
		) {
			return FIRE_ILLEGAL;
		}
	}
	if (weapon->WarheadPtr && weapon->WarheadPtr->IsLocomotor && (target->AbstractFlags & 4) && ((ObjectClass*)target)->Techno_Type_Class()->JumpJet) {
		FootClass* foot = ((target->AbstractFlags & 4) ? (FootClass *)target : NULL);
		if (foot->Locomotion == NULL) _com_issue_error(E_POINTER);
		ILocomotion * locomotion = foot->Locomotion;
		if (locomotion->Is_Moving_Now()) {
			return FIRE_ILLEGAL;
		}
	}
	if (weapon->WarheadPtr && weapon->WarheadPtr->IsLocomotor && target->Fetch_RTTI() == RTTI_UNIT
		&& ((target->Fetch_RTTI() == RTTI_UNIT) ? (UnitClass *)target : NULL)->Class->IsSimpleDeployer
		&& ((target->Fetch_RTTI() == RTTI_UNIT) ? (UnitClass *)target : NULL)->CurrentMission == MISSION_UNLOAD) {
		return FIRE_ILLEGAL;
	}
	if (weapon->WarheadPtr && weapon->WarheadPtr->IsLocomotor && techno && techno->Techno_Type_Class()->Organic) {
		return FIRE_ILLEGAL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Changing type cannot add the special weapon managers created in Init().
	if (const auto *wh = weapon->WarheadPtr) {
		if ((wh->Temporal && (!TemporalImUsing || TemporalImUsing->Owner != this)) || (wh->MindControl && !wh->PermanentControl && !CaptureManager) ||
			(wh->Parasite && (!Is_Foot() || !static_cast<FootClass const *>(this)->ParasiteImUsing)))
			return FIRE_ILLEGAL;
	}
#endif
	if (InOpenToppedTransport) {
		bool cabin=true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		cabin=GameExtensions::Units::UsesCabinRules(*this);
		if (cabin && !weapon->FireWhileMoving && Transporter && Transporter->Is_Foot()) {
			const auto* carrier = static_cast<const FootClass*>(static_cast<const TechnoClass*>(Transporter));
			if (carrier->Locomotion && carrier->Locomotion->Is_Really_Moving_Now()) return FIRE_ILLEGAL;
		}
#endif
		if (cabin && !weapon->FireInTransport) {
			return FIRE_ILLEGAL;
		}
	}
	if (InOpenToppedTransport && Transporter && Transporter->IsBeingWarpedOut()) {
		return FIRE_ILLEGAL;
	}
	if (InOpenToppedTransport && Transporter && Transporter->Transporter) {
		return FIRE_ILLEGAL;
	}
	if (techno && weapon->WarheadPtr && techno->IsBeingWarpedOut() && !weapon->WarheadPtr->Temporal) {
		return FIRE_ILLEGAL;
	}
	if (weapon->Spawner) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!SpawnManager) return FIRE_ILLEGAL;
		if (!In_Air() && Is_Z_Fudge_Bridge()) return FIRE_REARM;
		if (IsParalyzed()) return FIRE_CANT;
#else
		if (Is_Z_Fudge_Bridge() || IsParalyzed()) {
			return FIRE_CANT;
		}
#endif
		if (!SpawnManager->CountAliveSpawns()) {
			return FIRE_REARM;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (weapon->WarheadPtr->Temporal && techno && techno->Has_Ability(ABILITY_UNWARPABLE)) return FIRE_ILLEGAL;
#endif
	if (weapon->WarheadPtr->Temporal && techno && techno->Fetch_RTTI() == RTTI_AIRCRAFT && techno->Techno_Type_Class()->Spawned) {
		return FIRE_ILLEGAL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* other = YR::ECS::WeaponAt(*this, weaponIndex == 0);
#else
	WeaponTypeClass const * other = Get_Class_Weapon_Data(weaponIndex == 0)->Weapon;
#endif
	if (other) {
		if ((other->UseFireParticles && ParticleSystems[0]) || (other->IsRailgun && ParticleSystems[4])
			|| (other->UseSparkParticles && ParticleSystems[1]) || (other->IsSonic && Wave)) {
			return FIRE_CANT;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (BulletClass::At_Capacity(*this,weapon->Bullet))
        return weapon->Attack>=0 || (techno && (techno->HealthRatio<Rule->ConditionGreen || GameExtensions::Shield::Repairable(*techno,weapon->WarheadPtr))) ? FIRE_REARM : FIRE_ILLEGAL;
    if (weapon->Bullet->IsAntiAircraft && TClass->LandTargeting!=1 && !target->In_Air()) {
		const auto* payload=GameExtensions::Phase3Rules::Payload(weapon->Bullet);
		if (payload && (payload->present&YR_PAYLOAD_AA_ONLY) &&
			!Aggressive_Spawn_Warhead(*this,weapon,techno)) return FIRE_ILLEGAL;
	}
#endif
	if (target->In_Air() && !weapon->Bullet->IsAntiAircraft) {
		return LocomotorTarget != target ? FIRE_ILLEGAL : FIRE_REARM;
	}
	if ((target->AbstractFlags & 4) && ((ObjectClass*)target)->In_Which_Layer() != LAYER_GROUND && !weapon->Bullet->IsAntiAircraft) {
		return FIRE_ILLEGAL;
	}
	if (techno) {
		CellClass* below = techno->Get_Cell_Ptr();
#ifdef YR_ECS_THREAT_FILTER
		bool onWater = YR::ECS::WaterOrBeach(*below);
#else
		bool onWater = below->Land_Type() == LAND_WATER || techno->Get_Cell_Ptr()->Land_Type() == LAND_BEACH;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* navalApi=GameExtensions::Units::Policy();
		const bool selectedNaval=GameExtensions::Sea::unified ? GameExtensions::Sea::Submerged(*techno) :
			navalApi && navalApi->naval && GameExtensions::Sea::PerWeaponNaval(GameExtensions::Sea::Submerged(*techno),TClass->NavalTargeting);
#endif
		if (techno->In_Air()) {
			onWater = false;
		}
		if (techno->IsOnBridge) {
			onWater = false;
		} else if (onWater &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Extra slots use the selected weapon, not the primary/secondary veto.
			!selectedNaval &&
#endif
			SelectNavalTargeting(target) == -1) {
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExtensions::Sea::unified && onWater && !techno->IsOnBridge && techno->TClass->Underwater && techno->Fetch_RTTI()==RTTI_UNIT) {
			if (GameExtensions::Sea::Submerged(*techno) && !GameExtensions::Sea::Visible(*techno,House)) return FIRE_ILLEGAL;
			const auto* cfg=GameExtensions::Units::Traits(techno->TClass->Name());
			const auto* api=GameExtensions::Units::Policy();
			if (cfg && (cfg->flags&YR_DIVE_ENABLE) && (!cfg->dive_depth ? !int(techno->CloakDelay) : static_cast<UnitClass*>(techno)->DiveDepth>0) &&
				api && api->naval && !api->naval(weapon->Name(),TClass->NavalTargeting)) return FIRE_ILLEGAL;
		}
#endif
		if (((ObjectClass*)target)->On_Ground() && !onWater) {
			if (Techno_Type_Class()->LandTargeting == 1) {
				return FIRE_ILLEGAL;
			}
		}
	} else {
		if (!target->In_Air() && !weapon->Bullet->IsAntiGround
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !underground
			&& !(target->Fetch_RTTI()==RTTI_BULLET && GameExtensions::Obs::Interception())
#endif
		) {
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TClass->LandTargeting == 1 || TClass->NavalTargeting == 6) {
			const auto* point = Weapon_Point_Cell(target);
			if (point && (Naval_Weapon_Cell(*point) ? TClass->NavalTargeting == 6 : TClass->LandTargeting == 1))
				return FIRE_ILLEGAL;
		}
#else
		if (target->Fetch_RTTI() == RTTI_CELL
			&& ((CellClass*)(target->Fetch_RTTI() == RTTI_CELL ? target : 0))->Land_Type() != LAND_WATER
			&& ((CellClass*)(target->Fetch_RTTI() == RTTI_CELL ? target : 0))->Land_Type() != LAND_BEACH) {
			if (Techno_Type_Class()->LandTargeting == 1) {
				return FIRE_ILLEGAL;
			}
		}
#endif
	}
	if (weapon->IsMagBeam && LocomotorTarget && LocomotorTarget != target && Wave && target->Fetch_RTTI() != RTTI_BUILDING) {
		return FIRE_REARM;
	}
	if (weapon->IsMagBeam && LocomotorTarget && LocomotorTarget == target && target->Fetch_RTTI() != RTTI_BUILDING) {
		return FIRE_REARM;
	}
	int phase;
	int syncFrame;

	if (weaponIndex == 0 && this && Fetch_RTTI() == RTTI_UNIT
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (phase = YR::ECS::LaunchPattern::SyncPhase(BurstIndex,weapon->Burst)) < 2
#else
		&& (phase = BurstIndex % weapon->Burst) < 2
#endif
		&& (syncFrame = ((UnitClass const *)this)->Class->FiringSyncFrame[phase]) != -1
		&& ((UnitClass*)this)->FiringSyncDelay != -1) {
		if (((UnitClass*)this)->FiringSyncDelay != syncFrame
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !CursorFireQuery::Matches(this,target,weaponIndex)
			&& !GameExtensions::Battle::PreFire::Pending(*this,target,weaponIndex,1)
#endif
		) {
			return FIRE_REARM;
		}
	} else {
		if (Arm.Value()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !CursorFireQuery::Matches(this,target,weaponIndex)
			&& !GameExtensions::Obs::Borrow::Independent(*this,weaponIndex)
#endif
		) {
			return FIRE_REARM;
		}
	}
	if (weapon->UseFireParticles && ParticleSystems[0]) {
		return FIRE_REARM;
	}
	if (weapon->IsRailgun && ParticleSystems[4]) {
		return FIRE_REARM;
	}
	if (weapon->UseSparkParticles && ParticleSystems[1]) {
		return FIRE_REARM;
	}
	if (weapon->IsSonic && Wave) {
		return FIRE_REARM;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const uint32_t counterCheck=!GameExtensions::Obs::Borrow::Reflected(*this,weaponIndex) && GameExtensions::Counters::Active(YR_CT_CAN_FIRE) ?
		GameExtensions::Counters::Run(YR_CT_CAN_FIRE,House,weapon->Name(),const_cast<TechnoClass*>(this),techno) : 0;
	if (counterCheck & YR_CT_DENY) return FIRE_REARM;
	if (!GameExtensions::Obs::Borrow::Independent(*this,weaponIndex) && !(counterCheck&YR_CT_NO_AMMO) &&
		(RTTI == RTTI_AIRCRAFT ? Ammo == 0 : !weapon->HasAmmo(Ammo))) return FIRE_AMMO;
#else
	if (Ammo == 0) {
		return FIRE_AMMO;
	}
#endif
	if (weapon->DecloakToFire && Cloak != UNCLOAKED &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		!GameExtensions::Sea::Unified(*this) &&
#endif
		(Fetch_RTTI() != RTTI_AIRCRAFT || Cloak == CLOAKED)) {
		return FIRE_CLOAKED;
	}
	if (Techno_Type_Class()->IsHunterSeeker) {
		return FIRE_RANGE;
	}
	if (weapon->WarheadPtr->Parasite && (this && (AbstractFlags & 4))) {
		FootClass* victim = (target->AbstractFlags & 4) ? (FootClass*)target : 0;
		if (!((FootClass const *)this)->ParasiteImUsing->CanInfect(victim)) {
			return FIRE_ILLEGAL;
		}
	}
	if (weapon->WarheadPtr->Parasite && (target->AbstractFlags & 4)
		&& Frame < ((FootClass*)target)->LastBeParasitedStartFrame) {
		return FIRE_ILLEGAL;
	}
	if (techno) {
		if (weapon->WarheadPtr->Parasite && techno->IsIronCurtained()) {
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (weapon->WarheadPtr->MindControl && (weapon->WarheadPtr->PermanentControl
			? !weapon->WarheadPtr->Can_Take_Control(*techno, House) : !CaptureManager->CanCapture(techno) ||
				(GameExtensions::Counters::Slots::Controller(*this) &&
				 !GameExtensions::Counters::Slots::CanLink(*const_cast<TechnoClass*>(this),*techno,weapon->Name())))) {
#else
		if (weapon->WarheadPtr->MindControl && !CaptureManager->CanCapture(techno)) {
#endif
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Orders, retaliation and guard acquisition each check their own permission.
		// A shared firing check must not veto an allowed automatic shot.
		// Manual orders still use the control weapon if no passive payload qualified.
		const auto* spawnWarhead=Aggressive_Spawn_Warhead(*this,weapon,techno);
		const auto* hitWarhead=spawnWarhead ? spawnWarhead : weapon->WarheadPtr;
		if (!hitWarhead->Versus_Flags(ArmorType(GameExtensions::Shield::Armor(*techno,hitWarhead)))) {
#else
		if (weapon->WarheadPtr->Modifier[techno->Techno_Type_Class()->Armor] == 0.0) {
#endif
			return FIRE_ILLEGAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (weapon->WarheadPtr->BombDisarm && (!techno->AttachedBomb || !techno->AttachedBomb->Detachable())) {
#else
		if (weapon->WarheadPtr->BombDisarm && !techno->AttachedBomb) {
#endif
			return FIRE_ILLEGAL;
		}
		if (weapon->WarheadPtr->IvanBomb && techno->AttachedBomb) {
			return FIRE_ILLEGAL;
		}
		if (techno->IsSinking) {
			return FIRE_ILLEGAL;
		}
		if (IsOnBridge != techno->IsOnBridge
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !techno->In_Air()
#endif
		) {
			if (Get_Cell_Ptr() && Get_Cell_Ptr()->IsUnderBridge && !In_Air()
				&& techno->Get_Cell_Ptr() && techno->Get_Cell_Ptr()->IsUnderBridge) {
				return FIRE_ILLEGAL;
			}
			Coord here = Position;
			Coord there = techno->Position;
			if (weapon->WarheadPtr->Parasite && abs(here.Z - there.Z) > LEVEL_LEPTON_H * 2) {
				return FIRE_ILLEGAL;
			}
		}
	}
	if (Techno_Type_Class()->Organic && IsParalyzed()) {
		return FIRE_ILLEGAL;
	}
	if (check_range && !In_Range(target, weaponIndex)) {
		return FIRE_RANGE;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DriverKilled || (int)WeaponLock > 0) return FIRE_REARM;
	if (GameExtensions::Sea::unified && GameExtensions::Sea::Submerged(*this) &&
		!(CursorFireQuery::Matches(this,target,weaponIndex) && CursorFireQuery::current->checkAsSurfaced) &&
		GameExtensions::Sea::AwaitSurface(*this,target,weaponIndex,weapon)) return FIRE_REARM;
#endif
	return FIRE_OK;
}

// FUNCTION: GAMEMD 0x006FCD40
void TechnoClass::Stun(void)
{
	Assign_Target(NULL);
	Assign_Destination(NULL);
	SendToEachLink(RADIO_OVER_OUT);

	FootClass * foot = (FootClass *)this;
	if (foot == NULL || !(AbstractFlags & 4) || !foot->IsAttackedByLocomotor) {
		if (SpawnManager != NULL) {
			SpawnManager->KillNodes();
			SpawnManager->ResetTarget();
		}
		Detach_All(true);
	}
	Unselect();
}

// FUNCTION: GAMEMD 0x006FCDB0
void TechnoClass::Assign_Target(AbstractClass * target)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Is_Foot()) {
		auto& actor=static_cast<FootClass&>(*this);
		if (actor.SpeedHeld) actor.HeldSpeedTarget=nullptr;
	}
#endif
	ShouldLoseTargetNow = false;
	if (target == TarCom) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (target) GameExtensions::Battle::RepeatTarget(*this);
#endif
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI==RTTI_UNIT) static_cast<UnitClass*>(this)->RetainMoveTarget=0;
	if (RTTI == RTTI_BUILDING) {
		BuildingClass * building = static_cast<BuildingClass *>(this);
		if (!building->PrismSupportTarget && building->Prism.Root) AresPrism::Cancel(*building);
	}
#endif
	if (Airstrike != NULL && Airstrike->Owner == this) {
		Airstrike->ClearTarget();
	}

	if (Fetch_RTTI() == RTTI_AIRCRAFT) {
		if (target == NULL) {
			target = NULL;
		} else if (Techno_Type_Class()->Spawned != false && Techno_Type_Class()->MissileSpawn == false && Ammo != 0 && CurrentMission == MISSION_ATTACK && Status > 4 && Status < 10) {
			Ammo = 0;
			target = NULL;
		}
	}

	if (target == NULL) {
		target = NULL;
	} else {
		if (target->AbstractFlags & 1) {
			TechnoClass * techno = (TechnoClass *)target;
			if (techno->BunkerLinkedItem != NULL && techno->Fetch_RTTI() != RTTI_BUILDING) {
				if (TemporalImUsing != NULL) {
					target = techno->BunkerLinkedItem;
				}
				WeaponDataStruct const * data = Get_Class_Weapon_Data(0);
				WeaponTypeClass * weapon = data->Weapon;
				if (weapon != NULL && weapon->WarheadPtr != NULL && weapon->WarheadPtr->IsLocomotor != false) {
					target = techno->BunkerLinkedItem;
				}
				if (Airstrike != NULL && Airstrike->Owner == this) {
					target = techno->BunkerLinkedItem;
				}
			}
		}

		if (target == this) {
			target = &Map[(Coord const &)PositionCoord];
		} else if (target != NULL && (target->AbstractFlags & 2)) {
			ObjectClass * object = (ObjectClass *)target;
			if (object->IsActive == false || (object->Strength == 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !(object->Fetch_RTTI()==RTTI_BULLET && GameExtensions::Obs::Interception())
#endif
			)) {
				target = NULL;
			} else if (object->Is_Foot()) {
				TechnoClass * foot = (TechnoClass *)target;
				if (foot->IsSinking != false) {
					target = NULL;
				}
				if (foot->Fetch_RTTI() == RTTI_INFANTRY && ((InfantryClass *)foot)->Is_Dying()) {
					target = NULL;
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameTrace::effectEvents && target && target!=TarCom && RTTI==RTTI_UNIT)
		std::fprintf(GameTrace::effectEvents,"aim %d %d %d %d %d\n",Frame,Fetch_ID(),target->Fetch_ID(),
			int(CurrentMission),int(TargetingTimer.Value()));
	if (TarCom && TarCom!=target) GameExtensions::Battle::PreFire::Retarget(*this);
	// Release only the old pull. Writing a null target here would also drop
	// the new order and recurse through Assign_Target.
	if (LocomotorTarget && LocomotorTarget != target) ReleaseLocomotor(false);
#endif
	TarCom = target;
	GameExtensions::TechnoPolicy::ResetGattlingOnRetarget(*this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::SequenceTarget(*this);
	GameExtensions::Aiming::Record(*this);
#endif

	if (SpawnManager != NULL && target == NULL) {
		SpawnManager->SetTarget(NULL);
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (TarCom == NULL) {
		BurstIndex = 0;
	}
#endif

	if (ParticleSystems[0] != NULL) {
		if (!IsCloseEnoughToAttack(target)) {
			ParticleSystems[0]->Delete_Me();
			ParticleSystems[0] = NULL;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && target==TarCom) GameExtensions::Obs::Flare(*this,target);
#endif
}

// FUNCTION: GAMEMD 0x006FCFA0
int TechnoClass::Rearm_Delay(int which) const
{
	if (RTTI == RTTI_BUILDING && Ammo > 1) {
		return(1);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* weapon = YR::ECS::WeaponAt(*this,which);
#else
	WeaponTypeClass const * weapon = Get_Class_Weapon_Data(which)->Weapon;
#endif
	if (weapon == NULL) {
		return(1);
	}

	if (weapon->IsSonic
		|| (weapon->UseSparkParticles && ParticleSystems[1])
		|| (weapon->UseFireParticles && ParticleSystems[0])
		|| (weapon->IsRailgun && ParticleSystems[4])) {
		return(weapon->ROF);
	}

	UnitClass const * unit = (this == NULL) ? NULL : ((RTTI == RTTI_UNIT) ? (UnitClass const *)this : NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int burst = GameExtensions::Obs::Borrow::Matches(*this,which) ? 1 : YR::ECS::LaunchPattern::Count(weapon->Burst);
#else
	const int burst=weapon->Burst;
#endif
	if (BurstIndex < burst) {
		int delay = -1;
		if (BurstIndex > 0 && BurstIndex <= 4 && unit != NULL) {
			delay = unit->Class->BurstDelay[BurstIndex - 1];
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		delay=GameExtensions::Battle::WeaponTime(*this,*weapon,which,burst,YR_B_BURST_WAIT,delay);
#endif
		return((delay != -1) ? delay : Random_Pick(3, 5));
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int delay = GameExtensions::Obs::PAE::Truncate(weapon->ROF * House->ROFBias * Effects.ROF *
		GameExtensions::Obs::PAE::Stats(*this).rof +
		GameExtensions::Battle::WeaponTime(*this,*weapon,which,burst,YR_B_JITTER,0));
#else
	int delay = weapon->ROF * House->ROFBias + Random_Pick(0, 2);
#endif

	if (Has_Ability(ABILITY_ROF)) {
		delay = delay * Rule->VeteranROF;
	}

	if (CanOccupyFire()) {
		if (GetOccupantCount() > 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& GameExtensions::Garrison::firing!=this
#endif
		) {
			delay = delay / GetOccupantCount();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const double factor=GameExtensions::RuleViews::OccupyFactor(Techno_Type_Class(),true,Rule->OccupyROFMultiplier);
		if (factor>0.) delay=GameExtensions::Obs::PAE::Truncate(delay/factor);
#else
		if (Rule->OccupyROFMultiplier > 0.0f) {
			delay = delay / Rule->OccupyROFMultiplier;
		}
#endif
	}

	if (BunkerLinkedItem != NULL && RTTI != RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const double factor=GameExtensions::RuleViews::BunkerFactor(Techno_Type_Class(),
			BunkerLinkedItem->Techno_Type_Class(),true,Rule->BunkerROFMultiplier);
		if (factor!=0.) delay=GameExtensions::Obs::PAE::Truncate(delay/factor);
#else
		if (Rule->BunkerROFMultiplier != 0.0f) {
			delay = delay / Rule->BunkerROFMultiplier;
		}
#endif
	}

	return(delay);
}

// FUNCTION: GAMEMD 0x006FD210
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
LaserDrawClass * TechnoClass::CreateLaser(AbstractClass * target, int which, WeaponTypeClass * weapon, Coord const & source_coord, WeaponShot const * shot)
#else
LaserDrawClass * TechnoClass::CreateLaser(AbstractClass * target, int which, WeaponTypeClass * weapon, Coord const & source_coord)
#endif
{
	RGBClass color;
	int duration = weapon->LaserDuration;
	RGBClass const * spread = &weapon->LaserOuterSpread;
	RGBClass const * inner;
	RGBClass const * outer;
	if (weapon->IsHouseColor) {
		inner = &House->LaserColor;
		color.Set_Red(inner->Get_Red() >> 1);
		color.Set_Green(inner->Get_Green() >> 1);
		color.Set_Blue(inner->Get_Blue() >> 1);
		outer = &color;
	} else {
		inner = &weapon->LaserInnerColor;
		outer = &weapon->LaserOuterColor;
	}

	Coord source;
	Coord dest;
	int zadjust = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int64_t muzzleOffset = 0;
#endif

	if (source_coord != COORD_NONE) {
		source = source_coord;
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		source = shot ? shot->Source : Fire_Coord(which, Coord(0, 0, 0));
#else
		source = Fire_Coord(which, Coord(0, 0, 0));
#endif
		if (RTTI == RTTI_BUILDING) {
			Point2D p1 = TacticalMap->Coord_To_Pixel_Absolute(source);
			Point2D p2 = TacticalMap->Coord_To_Pixel_Absolute(Render_Coord());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			muzzleOffset = int64_t(p1.Y) - p2.Y;
#else
			zadjust = p1.Y - p2.Y;
			if (zadjust > 0) {
				zadjust = 0;
			}
#endif
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (shot && shot->Scattered) dest = shot->Impact;
	else
#endif
	if (target != NULL && (target->AbstractFlags & 2)) {
		dest = ((ObjectClass *)target)->Target_Coord();
	} else {
		dest = target->As_Coord();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	zadjust = GameExtensions::Phase3Rules::LaserDepth(weapon,muzzleOffset);
	const auto end=GameExtensions::Battle::VisualEndpoint(YR_B_END_LASER,weapon,
		{source.X,source.Y,source.Z},{dest.X,dest.Y,dest.Z});
	const Coord visualOffset(end.x-dest.X,end.y-dest.Y,0);
	dest=Coord(end.x,end.y,end.z);
#endif
	LaserDrawClass * laser = new LaserDrawClass(source, dest, zadjust, true, *inner, *outer, *spread, duration, false, true, 1.0f, 0.0f);
	if (laser != NULL && weapon->IsHouseColor) {
		laser->IsHouseColor = true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (laser && weapon && weapon->Effects.LaserThickness >= 0) laser->Thickness = weapon->Effects.LaserThickness;
	GameExtensions::Beams::Track(*this,target,weapon,which,laser,shot,visualOffset);
#endif
	return(laser);
}

// FUNCTION: GAMEMD 0x006FD460
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
EBolt * TechnoClass::CreateEBolt(AbstractClass * target, WeaponTypeClass * weapon, Coord const & source_coord, WeaponShot const * shot)
#else
EBolt * TechnoClass::CreateEBolt(AbstractClass * target, WeaponTypeClass * weapon, Coord const & source_coord)
#endif
{
	int zadjust = 0;
	Coord dest;
	EBolt * ebolt = new EBolt();
	if (ebolt == NULL) {
		return(NULL);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int64_t pixels=0;
	if (RTTI == RTTI_BUILDING) {
		const auto p1=TacticalMap->Coord_To_Pixel_Absolute(source_coord);
		const auto p2=TacticalMap->Coord_To_Pixel_Absolute(Render_Coord());
		pixels=int64_t(p1.Y)-p2.Y;
	}
	zadjust=GameExtensions::Phase3Rules::BoltDepth(weapon,pixels);
#else
	if (RTTI == RTTI_BUILDING) {
		Point2D p1 = TacticalMap->Coord_To_Pixel_Absolute(source_coord);
		Point2D p2 = TacticalMap->Coord_To_Pixel_Absolute(Render_Coord());
		zadjust = p1.Y - p2.Y;
		if (zadjust > 0) {
			zadjust = 0;
		}
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (shot && shot->Scattered) dest = shot->Impact;
	else
#endif
	if (target != NULL && (target->AbstractFlags & 2)) {
		dest = ((ObjectClass *)target)->Target_Coord();
	} else {
		dest = target->As_Coord();
	}

	if (weapon != NULL) {
		ebolt->AlternateColor = weapon->IsAlternateColor;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto end=GameExtensions::Battle::VisualEndpoint(YR_B_END_BOLT,weapon,
		{source_coord.X,source_coord.Y,source_coord.Z},{dest.X,dest.Y,dest.Z});
	ebolt->Fire(source_coord,Coord(end.x,end.y,end.z),zadjust,weapon);
#else
	ebolt->Fire(source_coord, dest, zadjust);
#endif
	return(ebolt);
}

// FUNCTION: GAMEMD 0x006FD570
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
EBolt * TechnoClass::FireEBolt(ObjectClass * target, int which, WeaponShot const * shot)
{
	if (which < 0) which = What_Weapon_Should_I_Use(target);
#else
EBolt * TechnoClass::FireEBolt(ObjectClass * target)
{
	int which = What_Weapon_Should_I_Use(target);
#endif
	WeaponTypeClass * weapon = Get_Class_Weapon_Data(which)->Weapon;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Coord source = shot ? shot->Source : Fire_Coord(which, Coord(0, 0, 0));
	EBolt * ebolt = CreateEBolt(target, weapon, source, shot);
#else
	Coord source = Fire_Coord(which, Coord(0, 0, 0));
	EBolt * ebolt = CreateEBolt(target, weapon, source);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool left=GameExtensions::Battle::MuzzleStep(*this,which,shot ? shot->Burst : BurstIndex)%2!=0;
	if (ebolt) ebolt->LeftMuzzle=left;
	// Keep the first vehicle bolt on the native link. Further bolts carry
	// their own validated handle so none can clear another bolt's owner.
	if (ebolt && !ebolt->FollowMode && RTTI==RTTI_UNIT && IsActive && !IsInLimbo &&
		Strength>0 && !IsSinking && static_cast<UnitClass*>(this)->ElectricBolt)
		ebolt->FollowMode=2;
	if (ebolt && ebolt->FollowMode) {
		ebolt->TrackSource(*this,which);
		return ebolt;
	}
#endif
	if (ebolt != NULL && Fetch_RTTI() == RTTI_UNIT && IsActive && ((UnitClass *)this)->ElectricBolt == NULL) {
		((UnitClass *)this)->ElectricBolt = ebolt;
		ebolt->SetOwner(this, which);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ebolt->LeftMuzzle = left;
#endif
	}
	return(ebolt);
}

// FUNCTION: GAMEMD 0x006FD620
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
RadBeam * TechnoClass::CreateRadBeam(ObjectClass * target, int type, int slot, WeaponShot const * shot)
#else
RadBeam * TechnoClass::CreateRadBeam(ObjectClass * target, int type)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!target) return nullptr;
#endif
	RadBeam * beam = RadBeam::Allocate(1);
	int zadjust = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Coord source = shot ? shot->Source : Fire_Coord(slot, Coord(0, 0, 0));
#else
	Coord source = Fire_Coord(0, Coord(0, 0, 0));
#endif
	Coord render = Render_Coord();
	if (source.Y != render.Y) {
		Point2D p1 = TacticalMap->Coord_To_Pixel_Absolute(source);
		Point2D p2 = TacticalMap->Coord_To_Pixel_Absolute(render);
		zadjust = p1.Y - p2.Y;
	}

	Coord dest;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (shot && shot->Scattered) dest = shot->Impact;
	else dest = (target->AbstractFlags & 2) ? target->Target_Coord() : target->As_Coord();
#else
	if (target == NULL) goto none;
	if (!(target->AbstractFlags & 2)) {
none:
		dest = target->As_Coord();
	} else {
		dest = target->Target_Coord();
	}
#endif

	RGBClass color;
	switch (type) {
		case 1:
			color = Rule->ChronoBeamColor;
			break;

		case 2:
			color = Rule->MagnaBeamColor;
			break;

		default:
			color = Rule->RadColor;
			break;
	}

	beam->Set_Source(source);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto *weapon = Get_Class_Weapon_Data(slot)->Weapon;
	const auto end=GameExtensions::Battle::VisualEndpoint(YR_B_END_BEAM,weapon,
		{source.X,source.Y,source.Z},{dest.X,dest.Y,dest.Z});
	beam->Set_Target(Coord(end.x,end.y,end.z));
	beam->Set_Period(weapon && weapon->Effects.BeamDuration > 0 ? weapon->Effects.BeamDuration : 15);
	beam->Set_Amplitude(weapon && weapon->Effects.BeamAmplitude >= 0 ? weapon->Effects.BeamAmplitude : 40.0);
	if (weapon) color = weapon->Effects.BeamTint(color, House->LaserColor);
#else
	beam->Set_Target(dest);
	beam->Set_Period(15);
	beam->Set_Amplitude(40.0);
#endif
	beam->Set_Color(color);
	beam->Set_Z_Adjust(zadjust);
	if (type == 2) {
		beam->FUN_00659540(1);
		beam->FUN_00659550(true);
		if (target != NULL && (target->AbstractFlags & 1)) {
			beam->Owner = As_Techno(target);
			As_Techno(target)->FiringRadBeam = beam;
		}
	}
	return(beam);
}

// FUNCTION: GAMEMD 0x006FD800
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoClass::CreateRadBeams(int spread, WeaponTypeClass const *weapon)
#else
void TechnoClass::CreateRadBeams(int spread)
#endif
{
	Coord source = Center_Coord();
	Cell cell = source.As_Cell();
	RGBClass color = Rule->RadColor;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (weapon) color = weapon->Effects.BeamTint(
		weapon->WarheadPtr && weapon->WarheadPtr->Temporal ? Rule->ChronoBeamColor : color, House->LaserColor);
#endif
	int longest = 0;
	for (int x = -1; x <= 1; x++) {
		for (int y = -1; y <= 1; y++) {
			if (x == 0 && y == 0) continue;
			int ox = x * spread;
			int oy = y * spread;
			Cell offset(ox, oy);
			Cell newcell = cell + offset;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (unsigned(newcell.X) >= MAP_CELL_W || unsigned(newcell.Y) >= MAP_CELL_H || !Map.Is_Valid(newcell)) continue;
#endif
			Coord dest = Map[newcell].Cell_Coord();
			int dx = NonCriticalRandomNumber(-128, 128);
			int dy = NonCriticalRandomNumber(-128, 128);
			dest.X += dx;
			dest.Y += dy;
			RadBeam * beam = RadBeam::Allocate(2);
			beam->Set_Color(color);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int period = weapon && weapon->Effects.BeamDuration > 0 ? weapon->Effects.BeamDuration : 15;
			double amplitude = weapon && weapon->Effects.BeamAmplitude >= 0 ? weapon->Effects.BeamAmplitude : 40.0;
#else
			int period = NonCriticalRandomNumber(5, 20);
			int amplitude = NonCriticalRandomNumber(100, 500);
#endif
			int end = NonCriticalRandomNumber(0, 20);
			beam->Set_Source(source);
			beam->Set_Target(dest);
			beam->Set_Period(period);
			beam->Set_Amplitude(amplitude);
			beam->FUN_00659510(0.0);
			beam->FUN_00659530(end);
			if (longest <= period) longest = period;
		}
	}
}

// FUNCTION: GAMEMD 0x006FDA00
DirType TechnoClass::Barrel_Pitch(AbstractClass * target) const
{
	DirType pitch(Dir256(TClass->FireAngle));
	if (target != NULL) {
		Coord predicted = Predict_Target_Coord();
		int which = TClass->HasMultipleTurrets() ? CurrentWeaponNumber : 0;
		Coord coord = predicted - Turret_Coord(which);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* weapon = YR::ECS::WeaponAt(*this,which);
		if (!weapon || !weapon->Bullet) return pitch;
#else
		WeaponTypeClass const * weapon = Get_Class_Weapon_Data(which)->Weapon;
#endif
		double gravity = Rule->Gravity;
		BulletTypeClass const * bullet = weapon->Bullet;
		if (bullet != NULL && bullet->IsFloater) {
			gravity = Get_Floater_Gravity();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int distance = coord.TPoint2D<int>::Length();
#else
		int distance = fastmath::sqrt(pow(coord.X, 2) + pow(coord.Y, 2));
#endif
		int speed = weapon->Get_Speed(distance);
		if (!Calculate_Projectile_Pitch(Should_Use_High_Arc(which), speed, distance, coord.Z, gravity, pitch)) {
			pitch = DIR_NW;
		}
	}
	return(pitch);
}

// FUNCTION: GAMEMD 0x006FDB80
int TechnoClass::Estimate_Damage(TechnoClass * target, WeaponTypeClass const * weapon) const
{
	if (target == NULL) {
		return(0);
	}
	int damage = weapon->Attack;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!weapon->Deals_Damage()) {
#else
	if (weapon->IsSonic || weapon->UseFireParticles) {
#endif
		return(0);
	}

	if (damage > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		damage = GameExtensions::Obs::PAE::Truncate(House->FirepowerBias * FirepowerBias * Effects.Firepower * damage *
			GameExtensions::Obs::PAE::Stats(*this).firepower);
#else
		damage = (int)(House->FirepowerBias * FirepowerBias * damage);
#endif
		if (Has_Ability(ABILITY_FIREPOWER)) {
			damage = (int)(damage * Rule->VeteranCombat);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		damage = GameExtensions::Obs::PAE::Truncate((double)damage / (target->House->GetArmorMultiplier(Techno_Type_Class()) *
			target->ArmorBias * target->Effects.Armor * GameExtensions::Obs::PAE::Armor(*target,weapon->WarheadPtr,House,GameExtensions::Obs::PAE::ArmorQuery::Estimate)));
#else
		damage = (int)((double)damage / (target->House->GetArmorMultiplier(Techno_Type_Class()) * ArmorBias));
#endif
		if (target->Has_Ability(ABILITY_STRONGER)) {
			damage = (int)(damage / Rule->VeteranArmor);
		}
		if (damage < 1) {
			damage = 1;
		}
		damage = Modify_Damage(damage, weapon->WarheadPtr, target->Class_Of()->Armor, 0);
	}
	return(damage);
}

#include "disklaser.h"

// FUNCTION: GAMEMD 0x006FDD50
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static constexpr unsigned FireAnimIndex(int count, unsigned direction)
{
	// Round once in the native 16-bit direction domain, then rotate by 1/8 turn.
	if (count < 8) return 0;
	const unsigned facings = count >= 32 ? 32 : count >= 16 ? 16 : 8;
	return ((((direction & 0xffffu) * facings + 32768u) >> 16) + facings / 8) & (facings - 1);
}
static_assert(FireAnimIndex(7, 16384) == 0 && FireAnimIndex(8, 0) == 1);
static_assert(FireAnimIndex(15, 57344) == 0 && FireAnimIndex(16, 2048) == 3);
static_assert(FireAnimIndex(31, 0) == 2 && FireAnimIndex(32, 65535) == 4);
void AnimClass::Update_Firing_Anim()
{
	using GameExtensions::Obs::Borrow;
	if (!OwnerObject || !OwnerObject->Is_Techno() || Borrow::current ||
		unsigned(FiringWeapon)>=unsigned(Weapons.Count())) return;
	auto& unit=*static_cast<TechnoClass*>(OwnerObject);
	auto* gun=Weapons[FiringWeapon];
	if (!gun || !unit.TClass || !unit.IsActive || unit.IsInLimbo || !gun->Anim.Count()) return;
	const int slot=FiringSlot&255;
	if (slot>=TechnoTypeClass::MAX_WEAPONS) return;
	const auto* native=unit.Get_Class_Weapon_Data(slot);
	if (!native) return;
	Borrow borrow(unit,slot,*native,gun);
	borrow.onBody=(FiringSlot&256)!=0;
	// The saved lateral offset already includes this shot's burst parity.
	const bool reverse=GameExtensions::Battle::MuzzleStep(unit,slot,unit.BurstIndex)%2!=0;
	borrow.slot.FireFLH=Point3D(FiringX,reverse && FiringY!=INT_MIN ? -FiringY : FiringY,FiringZ);
	const auto direction=unit.Fire_Direction().As_Int();
	const int count=gun->Anim.Count();
	auto* next=gun->Anim[GameExtensions::B3::FiringIndex(unit,gun->Fetch_ID(),count,direction,FireAnimIndex(count,direction),FiringSlot,FiringX,FiringY,FiringZ)];
	if (next) Type=const_cast<AnimTypeClass*>(next);
	Set_Coord(unit.Fire_Coord(slot,Coord(0,0,0))-unit.Center_Coord());
}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Coord PredictShotCoord(const TechnoClass& shooter, AbstractClass* aim, const WeaponTypeClass* gun);
#endif
BulletClass * TechnoClass::Fire_At(AbstractClass * target, int which)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Obs::Frozen(*this)) return nullptr;
	// ExtraFire_UnitFire hooks entry 6FDD50, before the original weapon
	// can return early or cause a synchronous impact. A borrowed shot never
	// dispatches its own mounts. Resolve the original weapon only afterwards.
	if (target && Observations && Observations->mounts && !GameExtensions::Obs::Borrow::current &&
		!GameExtensions::Obs::Mounts(*this,which,target)) return nullptr;
	if (Hidden_Fire_Blocked() || !GameExtensions::Units::PayloadFireAllowed(*this)) return nullptr;
	auto* weapon = YR::ECS::WeaponAt(*this, which);
	if (!weapon || !weapon->Bullet || !weapon->WarheadPtr) return nullptr;
#else
	WeaponTypeClass * weapon = Get_Class_Weapon_Data(which)->Weapon;
#endif
	if (weapon == NULL) {
		return(NULL);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && target->Is_Foot() && static_cast<FootClass*>(target)->Layer==LAYER_UNDERGROUND &&
		!GameExtensions::Battle::BelowAllowed(*this,*static_cast<FootClass*>(target),weapon)) return nullptr;
	if (InOpenToppedTransport && GameExtensions::Modules::cabinActive && GameExtensions::Units::UsesCabinRules(*this) && !GameExtensions::Modules::CabinAllows(*this,*weapon)) return nullptr;
	const bool independent=GameExtensions::Obs::Borrow::Independent(*this,which);
	if (RTTI==RTTI_UNIT && static_cast<UnitClass*>(this)->LiftedUnit>=0 &&
		!GameExtensions::Units::LiftRules(*static_cast<UnitClass*>(this)).fire) return nullptr;
	if (!GameExtensions::Obs::PAE::Allow(*this,target,*weapon)) return nullptr;
	if (GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE) &&
		!GameExtensions::Battle::Special::Allowed(*this,target,*weapon,which,false)) return nullptr;
	if (EMPLockRemaining || DriverKilled || (int)WeaponLock > 0 || !AresOperator::Operated(*this) || (!independent && RTTI != RTTI_AIRCRAFT && !weapon->HasAmmo(Ammo))) return nullptr;
	if (weapon->WarheadPtr && weapon->WarheadPtr->Temporal && (!TemporalImUsing || TemporalImUsing->Owner != this)) return nullptr;
	const bool reflected=GameExtensions::Obs::Borrow::Reflected(*this,which);
	if (!reflected && target && GameExtensions::Counters::Active(YR_CT_CAN_FIRE) &&
		(GameExtensions::Counters::Run(YR_CT_CAN_FIRE,House,weapon->Name(),this,
			target->Is_Techno() ? static_cast<TechnoClass*>(target) : nullptr) & YR_CT_DENY)) return nullptr;
	if (!reflected && GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY) &&
		GameExtensions::Battle::ReleaseDepleted(*this,target,*weapon)) return nullptr;
#endif

	ObjectClass * object = As_Object(target);
	BulletTypeClass const * btype = weapon->Bullet;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* extras=GameExtensions::Obs::Extras(*this,which);
	const YR::Common::Combat::Engine::Identity extraAim(extras ? object : nullptr);
	using YR::ECS::LaunchGeometry;
	using YR::ECS::LaunchPattern;
	const int burst = GameExtensions::Obs::Borrow::Matches(*this,which) ? 1 : LaunchPattern::Count(weapon->Burst);
#else
	const int burst=weapon->Burst;
#endif

	if (Debug_Map || target == NULL) {
		return(NULL);
	}

	if (object != NULL && object->IsInLimbo) {
		return(NULL);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Some delayed/borrowed slots call Fire_At directly. Check again before
	// starting a charge, consuming resources or handing off to a spawner.
	if (GameExtensions::Sea::unified) {
		if (target!=this && target->Is_Techno() &&
			!GameExtensions::Sea::CanAim(*this,*static_cast<TechnoClass*>(target),weapon)) return nullptr;
		if (GameExtensions::Sea::Submerged(*this) &&
			GameExtensions::Sea::AwaitSurface(*this,target,which,weapon)) return nullptr;
	}
	if (BurstIndex>0 && !independent && !reflected && GameExtensions::Battle::Enabled(YR_B_BURST_CONTROL) &&
		GameExtensions::Battle::RecountBurst(*this,weapon,which,Effects.ROF*GameExtensions::Obs::PAE::Stats(*this).rof))
		return nullptr;
	if (RTTI==RTTI_UNIT && !GameExtensions::Obs::Charging(*this,YR_CHARGE_PREPARE,target,weapon)) return nullptr;
	if (GameExtensions::Battle::Enabled(YR_B_PRE_FIRE) && !independent && !reflected &&
		!GameExtensions::Battle::PreFire::Launch::Checked(*this,target,which) &&
		GameExtensions::Battle::PreFire::Gate(*this,target,which,3)) return nullptr;
	if (GameExtensions::Obs::arcEnabled) GameExtensions::Beams::DirectArc(*this,*target,weapon,which);
#endif

	if (weapon->Suicide) {
		int damage = Techno_Type_Class()->MaxStrength;
		Take_Damage(damage, 0, Rule->C4Warhead, NULL, true);
		return(NULL);
	}

	if ((weapon->UseFireParticles && ParticleSystems[0] != NULL)
		|| (weapon->IsRailgun && ParticleSystems[4] != NULL)
		|| (weapon->UseSparkParticles && ParticleSystems[1] != NULL)
		|| (weapon->IsSonic && Wave != NULL)) {

		return(NULL);
	}

	if (weapon->Spawner) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!SpawnManager) return nullptr;
#endif
		SpawnManager->SetTarget(target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Sea::Unified(*this)) GameExtensions::Sea::Fired(*static_cast<UnitClass*>(this),weapon);
		if (independent) GameExtensions::Obs::Borrow::current->assignedSpawn=true;
#endif
		if ((!IsOwnedByPlayer && !IsDiscoveredByPlayer) || ((Map.Is_Shrouded(Center_Coord()) || Map.Is_Fogged(Center_Coord())) && (Fetch_RTTI() != RTTI_AIRCRAFT || !IsOwnedByPlayer))) {
			if (object != NULL) {
				HouseClass * owner = object->Owner_HouseClass();
				if (owner != NULL && owner->Is_Player_Control() && weapon->RevealOnFire) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Coord center = Center_Coord();
					Map.RevealArea1(&center, 3, owner, false, false, false, true, false);
#else
					Map.RevealArea1(&Center_Coord(), 3, owner, false, false, false, true, false);
#endif
				}
				Map.RevealArea3(Center_Coord(), 0, 4, 0);
				return(NULL);
			}
		}
		return(NULL);
	}

	if (weapon->DrainWeapon) {
		if (!(target->AbstractFlags & 1)) {
			return(NULL);
		}
		if (!((TechnoClass *)target)->FUN_0070FED0()) {
			return(NULL);
		}
		FUN_0070FD70((BuildingClass *)target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (target->Fetch_RTTI() == RTTI_BUILDING && DrainTarget == (BuildingClass*)target &&
			GameExtensions::RulesActive()) {
			auto* site = static_cast<BuildingClass*>(target);
			strncpy_s(site->DrainWeaponName, weapon->Name(), _TRUNCATE);
			if (!reflected && GameExtensions::Sea::Unified(*this))
				GameExtensions::Sea::Fired(*static_cast<UnitClass*>(this),weapon);
		}
#endif
		Assign_Target(NULL);
		return(NULL);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Coord target_coord;
	if (Techno_Type_Class()->SprayAttack) {
		SprayOffsetIndex = LaunchPattern::SprayIndex(BurstIndex,burst,SprayOffsetIndex,
			[](int low, int high) { return Scen->RandomNumber(low,high); });
		target_coord = LaunchPattern::SprayPoint(Position,SprayOffsetIndex);
#else
	static Coord _spray_offsets[8] = {
		Coord(256, 0, 0),
		Coord(180, 180, 0),
		Coord(0, 256, 0),
		Coord(-180, 180, 0),
		Coord(-256, 0, 0),
		Coord(-180, -180, 0),
		Coord(0, -256, 0),
		Coord(180, -180, 0)
	};

	Coord target_coord;
	if (Techno_Type_Class()->SprayAttack) {
		int step = 8 / burst;
		if (BurstIndex == 0) {
			SprayOffsetIndex = Scen->RandomNumber(0, 7);
		} else {
			SprayOffsetIndex = (SprayOffsetIndex + step) % 8;
		}
		Coord coord = Position;
		target_coord = coord + _spray_offsets[SprayOffsetIndex];
#endif
	} else if (weapon->AreaFire) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_AREA_POINT)) {
			bool replaced=false;
			auto* chosen=GameExtensions::Battle::FireGeometry::Area(*this,*weapon,*target,which,&replaced);
			if (!chosen) return nullptr;
			target=chosen;
			target_coord=chosen->Center_Coord();
			if (replaced) object=As_Object(chosen);
		} else
#endif
		{
			CellClass * cell = &Map[Cell(Center_Coord())];
			target_coord = cell->Center_Coord();
			target = &Map[target_coord];
		}
	} else if (object != NULL) {
		target_coord = object->Target_Coord();
	} else {
		target_coord = target->As_Coord();
	}

	if (Techno_Type_Class()->SprayAttack) {
		target = &Map[target_coord];
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int firingBurst = BurstIndex;
	const bool leftMuzzle=GameExtensions::Battle::MuzzleStep(*this,which,firingBurst)%2!=0;
#endif
	Coord fire_coord = Fire_Coord(which, Coord(0, 0, 0));

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Only the drop origin is needed before projectile creation. The
	// final heading depends on the post-callback, post-spread displacement.
	if (btype->IsDropping) fire_coord = Center_Coord();
#else
	DirType dir;
	if (btype->ROT != 0 || btype->IsDropping) {
		dir = Fire_Direction();
		if (btype->IsDropping) {
			fire_coord = Center_Coord();
		}
	} else {
		dir = ::Direction(fire_coord, target_coord);
	}
#endif

	int firepower = weapon->Attack;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!weapon->Deals_Damage()) {
#else
	if (weapon->IsSonic || weapon->UseFireParticles) {
#endif
		firepower = 0;
	}
	if (firepower > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		firepower = GameExtensions::Obs::PAE::Truncate(House->FirepowerBias * FirepowerBias * Effects.Firepower *
			weapon->Attack * GameExtensions::Obs::PAE::Stats(*this).firepower);
#else
		firepower = (int)(House->FirepowerBias * FirepowerBias * weapon->Attack);
#endif
		if (Has_Ability(ABILITY_FIREPOWER)) {
			firepower = (int)(firepower * Rule->VeteranCombat);
		}
	}
	if (CanOccupyFire()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		firepower=GameExtensions::Obs::PAE::Truncate(firepower*
			GameExtensions::RuleViews::OccupyFactor(Techno_Type_Class(),false,Rule->OccupyDamageMultiplier));
#else
		firepower = (int)(firepower * Rule->OccupyDamageMultiplier);
#endif
	}
	if (BunkerLinkedItem != NULL && Fetch_RTTI() != RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		firepower=GameExtensions::Obs::PAE::Truncate(firepower*GameExtensions::RuleViews::BunkerFactor(
			Techno_Type_Class(),BunkerLinkedItem->Techno_Type_Class(),false,Rule->BunkerDamageMultiplier));
#else
		firepower = (int)(firepower * Rule->BunkerDamageMultiplier);
#endif
	}
	if (InOpenToppedTransport) {
		bool cabin=true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		cabin=GameExtensions::Units::UsesCabinRules(*this);
#endif
		if (cabin) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Modules::cabinActive)
				firepower=GameExtensions::Modules::CabinDamage(*this,firepower,Rule->OpenToppedDamageMultiplier);
			else
#endif
				firepower = (int)(firepower * Rule->OpenToppedDamageMultiplier);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!reflected && GameExtensions::Battle::Enabled(YR_B_SHOT_DAMAGE))
		firepower=GameExtensions::Battle::ShotDamage(*this,target,*weapon,which,firepower);
	const auto attachOnShot=[&] {
		if (Observations && Observations->ph) {
			const YR::Common::Combat::Engine::EffectRecipient actor(this);
			const YR::Common::Combat::Engine::Identity victim(object);
			GameExtensions::Obs::PAE::Update(*this,YR_AE_FIRE);
			if (!actor.LiveRecipient(this) || !victim.Matches(object)) return false;
		}
		return reflected || GameExtensions::Battle::LayerInput(*this,target,weapon);
	};
#endif
	if (weapon->DiskLaser) {
		DiskLaserClass * disk = new DiskLaserClass;
		if (disk != NULL) {
			BurstIndex++;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			ChargeTurretDelay = GameExtensions::Battle::SequenceRearm(*this,*weapon,which,burst);
#else
			ChargeTurretDelay = Rearm_Delay(which);
#endif
			Arm = ChargeTurretDelay;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			CanCloakDuringRearm = !weapon->DecloakToFire;
			if (!reflected && GameExtensions::Sea::Unified(*this))
				GameExtensions::Sea::Fired(*static_cast<UnitClass*>(this),weapon);
			if (!independent && !reflected) GameExtensions::Battle::BurstFired(*this,*weapon,which,burst);
			if (TClass->IsChargeTurret) GameExtensions::Battle::WeaponTime(*this,*weapon,which,burst,YR_B_CHARGED,ChargeTurretDelay);
			GameExtensions::Obs::Charging(*this,YR_CHARGE_SHOT);
			if (!attachOnShot()) { delete disk; return nullptr; }
#endif
			BurstIndex %= burst;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const YR::Common::Combat::Engine::Identity diskShooter(this),diskTarget(object);
			if (independent) GameExtensions::Obs::Borrow::current->assignedDisk=true;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			disk->Fire(this, target, weapon, firepower);
#else
			disk->Fire(this, (TechnoClass *)target, weapon, firepower);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!reflected && diskShooter.Matches(this) && IsActive && !IsInLimbo && Strength>0)
				GameExtensions::Battle::CombatTrigger(YR_B_AFTER_SHOT,this,
					object && diskTarget.Matches(object) ? object : nullptr,weapon,weapon->WarheadPtr,firepower);
#endif
			return(NULL);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Rotating projectiles use the configured speed regardless of distance.
	int max_speed = weapon->Get_Speed(weapon->Bullet && !weapon->Bullet->ROT
		? LaunchGeometry::Planar(fire_coord,target_coord) : 0);
#else
	Point2D offset = Point2D(target_coord) - Point2D(fire_coord);
	int max_speed = weapon->Get_Speed(fastmath::sqrt(offset.X * offset.X + offset.Y * offset.Y));
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (reflected) {
		const auto power=GameExtensions::Obs::Borrow::current->power;
		firepower=power>0 ? power : weapon->Attack;
	}
#endif
	BulletClass * bullet = Create_Bullet(weapon->Bullet, target, this, firepower, weapon->WarheadPtr, max_speed, weapon->IsBright);
	TVelocity3D<double> velocity;

	if (bullet != NULL) {
		bullet->Set_Weapon_Type(weapon);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const GameExtensions::Beams::DirectShot directArc(bullet);
		bullet->ReflectedShot=reflected;
		if (!reflected && unsigned(which)<TechnoTypeClass::MAX_WEAPONS) bullet->Flow.muzzle=which+1;
		const bool settleShot=!reflected && GameExtensions::Counters::Active(YR_CT_SHOT);
		const uint32_t counterShot=settleShot ?
			GameExtensions::Counters::Shot(House,weapon->Name(),this,target) : 0;
		if (counterShot&YR_CT_DENY) {
			bullet->Release();
			return nullptr;
		}
		if (!attachOnShot()) { bullet->Release(); return nullptr; }
		if (GameExtensions::Environment::bound && !reflected)
			GameExtensions::Environment::Fired(weapon->Name());
		if (!reflected && !settleShot && House) House->Commit_Shot_Power(weapon->Name());
		if (!reflected && GameExtensions::Sea::Unified(*this)) {
			GameExtensions::Sea::Fired(*static_cast<UnitClass*>(this),weapon);
		} else if (!reflected && RTTI==RTTI_UNIT && TClass->Underwater) {
			const auto* cfg=GameExtensions::Units::Traits(TClass->Name());
			const auto* api=GameExtensions::Units::Policy();
			int visible=0,hold=0;
			if (cfg && api && api->dive && api->dive(cfg,weapon->Name(),nullptr,0,&visible,&hold)) {
				if (visible>0 && Cloak==CLOAKED) Do_Uncloak(true);
				if (int(CloakDelay)<visible) CloakDelay=visible;
				auto* boat=static_cast<UnitClass*>(this);
				if (cfg->dive_depth && boat->SurfaceDelay<hold) boat->SurfaceDelay=hold;
			}
		}
		if (weapon->WarheadPtr && weapon->WarheadPtr->Temporal && TemporalImUsing)
			TemporalImUsing->WeaponSlot = which;
		if (weapon->WarheadPtr && weapon->WarheadPtr->Parasite && Is_Foot()) {
			if (auto *infection = static_cast<FootClass *>(this)->ParasiteImUsing) infection->WeaponSlot = which;
		}
#endif
		bullet->Limbo();

		if (Is_Foot() && ((FootClass *)this)->Locomotion->Is_Moving() && !Techno_Type_Class()->JumpJet) {
			bullet->IsInaccurate = true;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The counter borrows a weapon, never the unit's current order.
		// TarCom may be null or refer to an unrelated combatant.
		auto* shotAim = reflected ? target : TarCom;
#else
		auto* shotAim = TarCom;
#endif
		if (!bullet->IsInaccurate && !btype->IsInaccurate) {
			TechnoClass * tarcom = As_Techno(shotAim);
			WeaponTypeClass * bweapon = bullet->Get_Weapon_Type();
			if (tarcom != NULL && bweapon != NULL) {
				tarcom->EstimatedHealth -= Estimate_Damage(tarcom, bweapon);
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Coord displacement = PredictShotCoord(*this,shotAim,reflected ? weapon : nullptr) - fire_coord;
#else
		Coord displacement = Predict_Target_Coord() - fire_coord;
#endif

		if (btype->IsInaccurate && btype->IsArcing) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int low = btype->Scatter_Min(Rule->BallisticScatter);
			const int high = (std::max)(low, btype->Scatter_Max(Rule->BallisticScatter));
#endif
			if (btype->FlakScatter && !btype->IsInvisible) {
				TPoint3D<float> delta = TPoint3D<float>(displacement.X, displacement.Y, displacement.Z);
				float distance = delta.Length();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int range = Weapon_Range(which);
				int scatter{};
				if (!GameExtensions::Battle::Dispersion(*bullet,distance,range,scatter)) {
					// A zero range still consumes the native fallback draw.
					scatter = LaunchGeometry::Flak(Random_Pick(low,high),int(distance),range);
				}
				scatter=GameExtensions::Battle::Spread(*this,*bullet,which,scatter,int(distance),range);
#else
				int scatter = Random_Pick(0, Rule->BallisticScatter);
				scatter *= (int)distance;
				scatter /= Weapon_Range(which);
#endif
				double scatter_angle = Random_Double(0.0, M_PI * 2.0);
				displacement = Move_Coord(displacement, DirType(scatter_angle), scatter);
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int distance=displacement.Distance_To(Coord(0,0,0));
				const int range=Weapon_Range(which);
				int spread{};
				if (!GameExtensions::Battle::Dispersion(*bullet,float(distance),range,spread))
					spread=Scen->RandomNumber(low, high);
				spread=GameExtensions::Battle::Spread(*this,*bullet,which,spread,distance,range);
#else
				int spread = Scen->RandomNumber(Rule->BallisticScatter / 2, Rule->BallisticScatter);
#endif
				double scatter_angle = Random_Double(0.0, M_PI * 2.0);
				displacement = Move_Coord(displacement, DirType(scatter_angle), spread);
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		DirType dir;
#endif
		if (btype->ROT != 0 || btype->IsDropping) {
			dir = Fire_Direction();
			if (btype->IsDropping) {
				fire_coord = Center_Coord();
			}
		} else {
			dir = fastmath::atan2((double)-displacement.Y, (double)displacement.X);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int segments = Techno_Type_Class()->RadialFireSegments;
		const bool powered = weapon->Bullet->ROT > 0 || weapon->Bullet->Vertical;
		max_speed = LaunchGeometry::Speed(max_speed,displacement,powered,segments);
		if (powered) bullet->MaxSpeed = weapon->MaxSpeed;
#else
		if (max_speed > displacement.Length() / 2) {
			max_speed = displacement.Length() / 2;
		}

		int segments = Techno_Type_Class()->RadialFireSegments;
		if (weapon->Bullet->ROT > 0 || weapon->Bullet->Vertical) {
			if (segments == 0) {
				max_speed = 1;
			}
			bullet->MaxSpeed = weapon->MaxSpeed;
		}
#endif

		velocity.Set(0.0, 0.0, 0.0);
		velocity.Nonzero_Check();
		velocity *= max_speed / velocity.Speed();
		if (segments > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			velocity.Set_Yaw(LaunchPattern::Radial(PrimaryFacing.Current(),segments,unknown_43C));
#else
			double angle = M_PI / segments * unknown_43C - M_PI / 2;
			DirType facing = PrimaryFacing.Current();
			velocity.Set_Yaw(DirType(facing.As_Radian() + angle));
			unknown_43C++;
			if (unknown_43C >= segments) {
				unknown_43C = 0;
			}
#endif
		} else {
			velocity.Set_Yaw(dir);
		}

		DirType pitch(0x3FFF);
		bool valid_arc = true;
		if (bullet->Class->IsArcing) {
			double gravity = Rule->Gravity;
			if (bullet->Class->IsFloater) {
				gravity = Get_Floater_Gravity();
			}

			int planar = Point2D(displacement).Length();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool high = reflected ? (weapon->IsLobber || LaunchGeometry::HighArc(Get_Coord(),shotAim->Center_Coord()))
			                            : Should_Use_High_Arc(which);
#else
			const bool high = Should_Use_High_Arc(which);
#endif
			valid_arc = Calculate_Projectile_Pitch(high, max_speed, planar, displacement.Z, gravity, pitch);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if (GameExtensions::Modules::InitialFacing(*bullet->Class)) {
#else
		} else if (bullet->Class->IsVoxel) {
#endif
			if (target->Center_Coord().Z < Center_Coord().Z) {
				pitch = DirType(DIR_S);
			} else {
				pitch = DirType(DIR_E);
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (displacement.Z > 200 || displacement.Z < -200) {
				if (const auto* building = As_Building(shotAim)) {
					const Coord turret = Turret_Coord(which);
					displacement.Z = 200 * building->Class->ZHeight - turret.Z;
				}
				pitch = LaunchGeometry::DirectPitch(displacement);
			}
#else
			int abs_z = abs(displacement.Z);
			if (abs_z > 200) {
				double y = 20.0;
				BuildingClass * building = As_Building(TarCom);
				if (building != NULL) {
					Coord turret_coord = Turret_Coord(which);
					displacement.Z = 200 * building->Class->ZHeight - turret_coord.Z;
					abs_z = abs(displacement.Z);
					if ((double)abs_z < y) {
						y = 0.0;
					}
				}

				double planar = Point2D(displacement).Length();
				if (planar < 0.05) {
					planar = 0.05;
				}
				double angle = fastmath::atan2f((double)abs_z - y, planar);
				if (displacement.Z < 0) {
					angle = -angle;
				}
				pitch = angle;
			}
#endif
		}

		velocity.Set_Pitch(pitch);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (bullet->Class->IsArcing && GameExtensions::Battle::Enabled(YR_B_PITCH)) {
			const auto aim=fire_coord+displacement;
			if (GameExtensions::Battle::Pitch(*bullet,{fire_coord.X,fire_coord.Y,fire_coord.Z},
				{aim.X,aim.Y,aim.Z},velocity.X,velocity.Y,velocity.Z,valid_arc)) valid_arc=true;
		}
#endif

		if (valid_arc) {
			if (!bullet->Unlimbo(fire_coord, velocity)) {
				bullet->Release();
				bullet = NULL;
			} else {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Unlimbo already resolved scatter and obstacles. Occupant and burst
				// selection can advance before any of the visual effects are created.
				const bool virtualLaser=bullet->Flow.beamUntil!=0;
				const WeaponShot shot{fire_coord, bullet->PositionCoord, firingBurst,
					bullet->Class->IsInvisible && bullet->Class->FlakScatter};
#endif
				if (CanOccupyFire() && As_Building(this) != NULL) {
					BuildingClass * building = As_Building(this);
					building->FiringOccupantIndex++;
					building->FiringOccupantIndex %= building->GetOccupantCount();
				}

				if (bullet->Class->IsInvisible && object != NULL && object->IsOnBridge) {
					bullet->IsOnBridge = true;
				}

				if (Is_Turret_Equipped() && Techno_Type_Class()->TurretRecoil
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& GameExtensions::Battle::Recoil(*this,*weapon,which)
#endif
				) {
					TurretRecoil.Fire();
					BarrelRecoil.Fire();
				}

				if (weapon->UseFireParticles && ParticleSystems[0] == NULL) {
					ParticleSystems[0] = new ParticleSystemClass(weapon->AttachedParticleSystem, fire_coord, target, this);
				}
				if (weapon->UseSparkParticles && ParticleSystems[1] == NULL) {
					ParticleSystems[1] = new ParticleSystemClass(weapon->AttachedParticleSystem, fire_coord, target, this);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((weapon->IsRailgun && !ParticleSystems[4]) || weapon->Effects.DetachedRailgun) {
#else
				if (weapon->IsRailgun && ParticleSystems[4] == NULL) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const bool tracked = target == TarCom;
					auto* original = As_Object(target);
					const YR::Common::Combat::Engine::Identity shooter(this), aim(original);
					Coord end = Railgun_Beam_Damage(fire_coord, target, weapon);
					if (!shooter.Matches(this)) return nullptr;
					// A synchronous hit may detach the target before the remaining effects are built.
					if ((tracked && target != TarCom) || !aim.Matches(original)) target = &Map[end];
#else
					Coord end = Railgun_Beam_Damage(fire_coord, target, weapon);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (weapon->AttachedParticleSystem) {
						auto *trail = new ParticleSystemClass(weapon->AttachedParticleSystem, fire_coord, NULL, this, end);
						if (!weapon->Effects.DetachedRailgun) ParticleSystems[4] = trail;
					}
#else
					ParticleSystems[4] = new ParticleSystemClass(weapon->AttachedParticleSystem, fire_coord, NULL, this, end);
#endif
				}

				BurstIndex++;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				int arm = GameExtensions::Battle::SequenceRearm(*this,*weapon,which,burst);
#else
				int arm = Rearm_Delay(which);
#endif
				if (Berzerk) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					arm = Berserk_Delay(arm);
#else
					arm /= 2;
#endif
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((counterShot & YR_CT_NO_ROF) && BurstIndex>=burst) arm=0;
#endif
				ChargeTurretDelay = arm;
				Arm = arm;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				CanCloakDuringRearm = !weapon->DecloakToFire;
				if (!independent && !reflected) GameExtensions::Battle::BurstFired(*this,*weapon,which,burst);
				if (TClass->IsChargeTurret) GameExtensions::Battle::WeaponTime(*this,*weapon,which,burst,YR_B_CHARGED,ChargeTurretDelay);
				GameExtensions::Obs::Charging(*this,YR_CHARGE_SHOT);
#endif
				BurstIndex %= burst;

				AnimTypeClass const * a = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int count = weapon->Anim.Count();
				if (count > 0 && !CanOccupyFire()) {
					int index=0;
					if (count>1) {
						const int direction=Fire_Direction().As_Int();
						index=GameExtensions::B3::InitialIndex(*this,weapon->Fetch_ID(),count,direction,
							count<8 ? 0 : FireAnimIndex(count,direction),which,fire_coord);
					}
					a=weapon->Anim[index];
				}
#else
				if (weapon->Anim.Count() == 8) {
					a = weapon->Anim[(Fire_Direction().As_Dir8() + FACING_NE) % FACING_COUNT];
				} else if (weapon->Anim.Count() > 0) {
					a = weapon->Anim[0];
				}
#endif
				if (CanOccupyFire()) {
					a = weapon->OccupantAnim;
				}
				if (a == NULL && InOpenToppedTransport && weapon->OpenToppedAnim != NULL) {
					a = weapon->OpenToppedAnim;
				}

				if (weapon->Sound.Count() > 0 && !Techno_Type_Class()->IsGattling) {
					VocClass::PlayAt(weapon->Sound.Pick(SoundRandomSeed), fire_coord);
				}

				if (a != NULL) {
					AnimClass * anim = new AnimClass(a, fire_coord);
					Mark_Bright_Anim(anim, weapon->WarheadPtr, weapon->IsBright);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					using namespace GameExtensions;
					if (anim) GameExtensions::Battle::BindInvoker(*anim,this);
					if (anim && Fetch_RTTI()==RTTI_BUILDING && !anim->Owner) {
						const int policy=Battle::FireOwner(*this,weapon->Fetch_ID(),a->Name(),a->Makes_Infantry());
						if (policy&32) anim->Set_Firing_Owner(House,policy&7,(policy&16)!=0);
						else if (policy) {
							if (a->Makes_Infantry()) anim->Set_Infantry_Owner(House,House,House,false);
							else anim->Owner=House;
						}
					}
					if (anim && count && unsigned(which)<TechnoTypeClass::MAX_WEAPONS &&
						!Obs::movingAnims.empty() && !CanOccupyFire()) {
						const auto it=Obs::movingAnims.find(weapon);
						if (it!=Obs::movingAnims.end()) {
							const auto flh=Get_Class_Weapon_Data(which)->FireFLH;
							anim->FiringWeapon=it->second;
							anim->FiringSlot=which|(Obs::Borrow::Matches(*this,which) && Obs::Borrow::current->onBody ? 256 : 0);
							anim->FiringX=flh.X;
							anim->FiringY=leftMuzzle && flh.Y!=INT_MIN ? -flh.Y : flh.Y;
							anim->FiringZ=flh.Z;
							if (Fetch_RTTI()==RTTI_BUILDING) anim->Attach_To(this);
						}
					}
					if (anim && Fetch_RTTI() == RTTI_BUILDING) {
#else
					if (Fetch_RTTI() == RTTI_BUILDING) {
#endif
						int zadjust = (fire_coord - Render_Coord()).Y / -4;
						anim->ZAdjust = min(zadjust, 0);
						if (GetOccupantCount() > 0) {
							anim->ZAdjust = -200;
						}
					}
					if (anim != NULL && Fetch_RTTI() != RTTI_BUILDING) {
						anim->Attach_To(this);
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// A sonic weapon delivers its damage through the wave, even
				// against another hull less than one cell away.
				auto canDrawWave = [&]() {
					const long long dx = fire_coord.X - target_coord.X;
					const long long dy = fire_coord.Y - target_coord.Y;
					return weapon->IsSonic ? (dx != 0 || dy != 0) : dx * dx + dy * dy >= 240 * 240;
				};
				if ((weapon->IsSonic || weapon->HasLaserWave()) && canDrawWave()) {
					// The documented Wave.IsLaser uses the wider of the two legacy shapes.
					const auto style = weapon->IsSonic ? WAVE_SONIC : weapon->Effects.BigWaveLaser ? WAVE_LASER : WAVE_BIG_LASER;
					Wave = new WaveClass(target_coord, fire_coord, this, style, target, which, weapon);
#else
				if (weapon->IsSonic) {
					Wave = new WaveClass(target_coord, fire_coord, this, WAVE_SONIC, (TechnoClass *)target);
#endif
				}

				if (Techno_Type_Class()->IsTargetLaser && House->Is_Player_Control()) {
					TargetingLaserTimer = TICKS_PER_SECOND;
				}

				if (weapon->IsLaser) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// A virtual path owns its beam. Do not also draw the direct laser.
					if (!virtualLaser) {
#endif
						if (Fetch_RTTI() == RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							auto &tower = *static_cast<BuildingClass *>(this);
							// A secondary laser owns its colors, lifetime and thickness too.
							LaserDrawClass * laser = CreateLaser(target, which, weapon, COORD_NONE, &shot);
							if (laser && tower.Prism.Root) AresPrism::StyleLaser(*laser, tower, weapon);
#else
							WeaponTypeClass * turret_weapon = GetTurretWeapon()->Weapon;
							LaserDrawClass * laser = CreateLaser(target, which, turret_weapon, COORD_NONE);
							if (laser != NULL && ((BuildingClass *)this)->Class == Rule->PrismType) {
								laser->Thickness = 3;
								if (((BuildingClass *)this)->SupportingPrisms > 0) {
									laser->IsSupported = true;
									laser->Thickness = 5;
								}
							}
#endif
						} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							LaserDrawClass * laser = CreateLaser(target, which, weapon, COORD_NONE, &shot);
#else
							LaserDrawClass * laser = CreateLaser(target, which, weapon, COORD_NONE);
#endif
							if (laser != NULL && weapon->IsHouseColor) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (weapon->Effects.LaserThickness < 0) laser->Thickness = 2;
#else
								laser->Thickness = 2;
#endif
							}
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					}
#endif
				} else if (weapon->IsElectricBolt) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					FireEBolt((ObjectClass *)target, which, &shot);
#else
					FireEBolt((ObjectClass *)target);
#endif
				} else if (weapon->IsRadBeam) {
					if (weapon->WarheadPtr != NULL && weapon->WarheadPtr->Temporal) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						CreateRadBeam((ObjectClass *)target, 1, which, &shot);
#else
						CreateRadBeam((ObjectClass *)target, 1);
#endif
					} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						CreateRadBeam((ObjectClass *)target, 0, which, &shot);
#else
						CreateRadBeam((ObjectClass *)target, 0);
#endif
					}
				} else if (weapon->IsRadEruption) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					CreateRadBeams(weapon->WarheadPtr->SpreadFactor, weapon);
#else
					CreateRadBeams(weapon->WarheadPtr->SpreadFactor);
#endif
				} else if (weapon->IsMagBeam) {
					if (Wave == NULL || (As_Building(target) == NULL && Wave == NULL)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (canDrawWave()) Wave = new WaveClass(target_coord, fire_coord, this, WaveType(3), target, which, weapon);
#else
						Wave = new WaveClass(target_coord, fire_coord, this, WaveType(3), (TechnoClass *)target);
#endif
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (InOpenToppedTransport && Transporter && weapon->DecloakToFire &&
					(!GameExtensions::Units::UsesCabinRules(*this) ||
					 !GameExtensions::Modules::CabinFlag(*Transporter->Techno_Type_Class(),YR_CABIN_NO_DECLOAK))) Transporter->Do_Uncloak();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!independent) YR::Common::Combat::Engine::CommitShot(*this, (counterShot&YR_CT_NO_AMMO) ? 0 : weapon->AmmoCost);
#else
				Reduce_Ammunition();
#endif
				Mark(MARK_CHANGE);

				if ((!IsOwnedByPlayer && !IsDiscoveredByPlayer) || ((Map.Is_Shrouded(Center_Coord()) || Map.Is_Fogged(Center_Coord())) && (Fetch_RTTI() != RTTI_AIRCRAFT || !IsOwnedByPlayer))) {
					ObjectClass * obj = As_Object(target);
					if (obj != NULL) {
						HouseClass * tgt_owner = obj->Owner_HouseClass();
						if (tgt_owner != NULL && tgt_owner->Is_Player_Control() && weapon->RevealOnFire) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							Coord center = Center_Coord();
							Map.RevealArea1(&center, 3, tgt_owner, false, false, false, true, false);
#else
							Map.RevealArea1(&Center_Coord(), 3, tgt_owner, false, false, false, true, false);
#endif
							Map.RevealArea3(Center_Coord(), 0, 4, 0);
						}
					}
				}
			}
		} else {
			bullet->Release();
			bullet = NULL;
		}
	}

	if (bullet != NULL) {
		LastFireBulletFrame = Frame;
	}

	if (weapon->LimboLaunch) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (independent && !bullet) return nullptr;
#endif
		if (Techno_Type_Class()->ReselectIfLimboed && IsSelected && Owner_HouseClass()->Is_Player_Control() && target->Fetch_RTTI() == RTTI_INFANTRY) {
			ShouldBeReselectOnUnlimbo = true;
		}
		if (Techno_Type_Class()->RejoinTeamIfLimboed && As_Foot(this) != NULL && As_Foot(this)->Team != NULL && target->Fetch_RTTI() == RTTI_INFANTRY) {
			OldTeam = As_Foot(this)->Team;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* wh=weapon->WarheadPtr;
		if (wh && wh->UnlimboDetonate && !wh->Parasite && Is_Foot()) {
			if (!bullet) return nullptr;
			const YR::Common::Combat::Engine::Identity source(this),shot(bullet);
			const bool carried=bullet->Carry_Launcher(*this);
			if (!source.Matches(this) || !shot.Matches(bullet)) return nullptr;
			if (carried) Keep_Hidden_Update(HiddenRole::Launch);
		} else if (Limbo() && bullet) Keep_Hidden_Update(HiddenRole::Launch);
#else
		Limbo();
#endif
		if (weapon->WarheadPtr->Parasite) {
			FootClass * foot = As_Foot(target);
			if (foot != NULL) {
				foot->LastBeParasitedStartFrame = Frame + 20;
			}
			bullet->Limbo();
			bullet->Construct(weapon->Bullet, target, this, firepower, weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
			bullet->Unlimbo(fire_coord, velocity);
		}
	}

	if (Techno_Type_Class()->DistributedFire) {
		if (CurrentMission != MISSION_ATTACK || Fetch_RTTI() == RTTI_BUILDING) {
			AttackedTargets.Add(target);
			Assign_Target(NULL);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI==RTTI_BUILDING) {
		auto& site=*static_cast<BuildingClass*>(this);
		GameExtensions::BuildingPresentation::Turret(site,-1);
	}
#endif
	if (weapon->FireOnce) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Battle::SequenceScope bSequence(this,weapon->Fetch_ID());
#endif
		FootClass * foot = As_Foot(this);
		if (foot != NULL && foot->Team != NULL) {
			foot->Team->Assign_Mission_Target(NULL);
			foot->Team->IsNextMission = true;
		}
		Assign_Target(NULL);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (extras && bullet && !weapon->LimboLaunch && extraAim.Matches(object)) {
		const YR::Common::Combat::Engine::Identity fired(bullet);
		const YR::Common::Combat::Engine::Identity shooter(this);
		GameExtensions::Obs::FireExtras(*this,target,which,*extras);
		if (!shooter.Matches(this) || !IsActive || IsInLimbo || Strength<=0) return nullptr;
		if (!fired.Matches(bullet)) return nullptr;
	}
	if (bullet && !reflected && !weapon->LimboLaunch && GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN)) {
		const YR::Common::Combat::Engine::Identity fired(bullet);
		GameExtensions::Battle::CombatTrigger(YR_B_AFTER_SHOT,this,bullet->TarCom,weapon,weapon->WarheadPtr,firepower);
		if (!fired.Matches(bullet)) return nullptr;
	}
	if (bullet && GameExtensions::Battle::Instant(*bullet)) return nullptr;
#endif
	return(bullet);
}


// SYNTHETIC: GAMEMD 0x006FF950 SYMBOL
// _$E284

static inline Rect Target_Laser_Rect(Point2D const & point)
{
	return(Rect(point - Point2D(2, 2), 3, 3));
}

// FUNCTION: GAMEMD 0x006FF960
void TechnoClass::Draw_Target_Laser(void) const
{
	static bool _pattern[16] = {
		true, false, true, false, true, false, true, false,
		true, false, true, false, true, false, true, false
	};

	if (TarCom != NULL) {
		Coord coord = Turret_Coord(0);
		Coord predicted = Predict_Target_Coord();

		Point2D point;
		Point2D point2;

		TacticalMap->Coord_To_Pixel(coord, point);
		TacticalMap->Coord_To_Pixel(predicted, point2);

		point.Y += TacticalRect.Y;
		point2.Y += TacticalRect.Y;

		LogicalSurface->Fill_Rect(Intersect(TacticalRect, Rect(point, 3, 3) - Point2D(2, 2)), NormalDrawer->Convert_Pixel(RED));
		LogicalSurface->Fill_Rect(Intersect(TacticalRect, Target_Laser_Rect(point2)), NormalDrawer->Convert_Pixel(RED));

		Rect tacticalr = TacticalRect;
		if (Clip_Line_To_Rect(point, point2, tacticalr)) {
			LogicalSurface->Draw_Dashed_Line(point, point2, NormalDrawer->Convert_Pixel(RED), _pattern, 7 * Frame % 16);
		}
	}
}

bool FUN_00731BF0(void);
bool Planning_Active(void);
void Planning_Send_Event(EventClass event);

// FUNCTION: GAMEMD 0x006FFBE0
bool TechnoClass::Player_Assign_Mission(MissionType order, AbstractClass * target, AbstractClass * destination, AbstractClass * nearby)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI==RTTI_UNIT && static_cast<UnitClass*>(this)->VerifiedLanding &&
		(CurrentMission==MISSION_UNLOAD || MissionQueue==MISSION_UNLOAD) && GameExtensions::RulesActive()) return false;
	if (GameTrace::effectEvents && order==MISSION_MOVE && RTTI==RTTI_UNIT &&
		destination && destination->Fetch_RTTI()==RTTI_CELL) {
		const auto cell=static_cast<CellClass*>(destination)->Fetch_CellID();
		std::fprintf(GameTrace::effectEvents,"move-request %d %d %d %d\n",Frame,Fetch_ID(),cell.X,cell.Y);
	}
	if (House==PlayerPtr && Is_Foot() && (order==MISSION_MOVE || order==MISSION_ATTACK ||
		order==MISSION_ATTACK_MOVE || order==MISSION_GUARD || order==MISSION_UNLOAD ||
		order==MISSION_ENTER || order==MISSION_GUARD_AREA)) {
		GameExtensions::Heading::SupersedeFormation();
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Fetch_RTTI()==RTTI_BUILDING && PlayerPtr && !Planning_Active() &&
		(order==MISSION_ATTACK || order==MISSION_UNLOAD || order==MISSION_GUARD) &&
		!GameExtensions::Obs::Frozen(*this) && !EMPLockRemaining &&
		!(order==MISSION_ATTACK && Techno_Type_Class()->NoManualFire) &&
		GameExtensions::Garrison::Controls(*static_cast<BuildingClass*>(this),PlayerPtr))
		return OutList.Add(EventClass(PlayerPtr->HeapID,TargetClass(this),order,target,destination,nearby));
	// Group orders can originate from another selected object's cursor.
	if (GameExtensions::Obs::Frozen(*this)) return false;
	if (!YR::Common::Orders::CanOrder(*this)) return false;
	if (order == MISSION_ATTACK && Techno_Type_Class()->NoManualFire) return false;
	if (order == MISSION_ATTACK && DrainTarget && target && target->Is_Techno() &&
		DrainTarget->Fetch_RTTI() == RTTI_BUILDING && GameExtensions::RulesActive()) {
		TechnoClass* plant = DrainTarget;
		const auto* name = static_cast<BuildingClass*>(plant)->DrainWeaponName;
		const auto* policy = GameExtensions::Units::Policy();
		if (*name && policy && policy->block_distant) {
			const Coord from = Center_Coord(), to = target->Center_Coord();
			if (policy->block_distant(name, from.X, from.Y, to.X, to.Y)) return false;
		}
	}
	if (order == MISSION_UNLOAD && Manual_Unload_Blocked()) return false;
	if (House!=PlayerPtr && Session.Type!=GAME_NORMAL) {
		if (nearby || Planning_Active() || !GameExtensions::Battle::SharedOrders::Local(this) ||
			!GameExtensions::Battle::SharedOrders::Allowed(*this,PlayerPtr,order,target,destination)) return false;
		TargetClass aim(target),goal(destination);
		return Queue_Mission(TargetClass(this),order,aim,goal);
	}
#endif
	bool attack_move = FUN_00731BF0() && CanAttackOnTheMove();
	if ((order == MISSION_MOVE || order == MISSION_ATTACK) && attack_move) {
		order = MISSION_ATTACK_MOVE;
	}

	if (Planning_Active()) {
		EventClass event(PlayerPtr->HeapID, TargetClass(this), order, target, destination, nearby);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (order==MISSION_MOVE && !target && destination && destination->Fetch_RTTI()==RTTI_CELL &&
			Keyboard && Keyboard->Down(KN_D) && GameExtensions::Units::WaypointDuration()>0 &&
			GameExtensions::Units::CanPlanDeployment(*this) && !GameExtensions::Units::Policy()->plan &&
			(Fetch_RTTI()!=RTTI_UNIT || TClass->DeploysInto || !TClass->Max_Passengers())) {
			event.Data.MegaMission.IsPlanningEvent=3;
		}
#endif
		Planning_Send_Event(event);
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Aiming::Intent(*this,order==MISSION_ATTACK ? target : nullptr);
#endif

	if (AllowVoice) {
		if (order == MISSION_HARVEST) {
			VoiceHarvest();
		} else if (order == MISSION_ATTACK) {
			Response_Attack(target);
		} else if (order == MISSION_MOVE || order == MISSION_ATTACK_MOVE) {
			Response_Move();
		} else if (order == MISSION_ENTER) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::Battle::Voice(YR_B_ENTER_VOICE,this,target ? target : destination))
#endif
				VoiceEnter();
		} else if (order == MISSION_CAPTURE) {
			VoiceCapture();
		} else if (order == MISSION_UNLOAD) {
			VoiceDeploy();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if (order==MISSION_EATEN &&
			GameExtensions::Battle::Voice(YR_B_GRINDER_VOICE,this,destination ? destination : target)) {
			// A local reply replaces only the sound. Queue the mission below.
#endif
		} else if (Techno_Type_Class()->VoiceSpecialAttack.Count() > 0) {
			QueueVoice(Techno_Type_Class()->VoiceSpecialAttack.Pick(NonCriticalRandomNumber()));
		}
	}

	{
		TargetClass dest(destination);
		TargetClass targ(target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return Queue_Mission(TargetClass(this), order, targ, dest);
#else
		Queue_Mission(TargetClass(this), order, targ, dest);
#endif
	}
	return(true);
}

void __fastcall Planning_Refuse_Event(EventClass * event);

// FUNCTION: GAMEMD 0x006FFE00
bool TechnoClass::ClickedEvent(int event)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::Common::Orders::CanOrder(*this)) return false;
	if (event == EventClass::DEPLOY && Manual_Unload_Blocked()) return false;
#endif
	EventClass ev(PlayerPtr->HeapID, (unsigned char)event, TargetClass(this));
	if (Planning_Active()) {
		Planning_Refuse_Event(&ev);
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return OutList.Add(ev) != 0;
#else
	OutList.Add(ev);
	return(true);
#endif
}

// FUNCTION: GAMEMD 0x006FFEC0
ActionType TechnoClass::What_Action(ObjectClass const * object, bool disallow_force) const
{
	if (Berzerk) {
		return(ACTION_NONE);
	}
	if (DirectRockerLinkedUnit != NULL && !Techno_Type_Class()->Pushy) {
		return(ACTION_NONE);
	}
	if (object == NULL) {
		return(ACTION_NONE);
	}

	if (IsBeingWarpedOut()) {
		if (Is_Weapon_Equipped() && House->Is_Player_Control() && object->Owner() != Owner()) {
			return(ACTION_NONE);
		}
		if (IsALoaner && IsOwnedByPlayer) {
			return(ACTION_NONE);
		}
		if (!object->CanBeSelected() || object->IsSelected) {
			return(ACTION_NONE);
		}
		return(ACTION_SELECT);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object == this && CurrentObject.Count() == 1 && object->AttachedBomb &&
		object->AttachedBomb->Manual() && object->AttachedBomb->OwnerHouse->Is_Player_Control()) {
		return ACTION_DETONATE;
	}
#else
	if (object == this && CurrentObject.Count() == 1 && object->AttachedBomb != NULL && object->AttachedBomb->OwnerHouse->Is_Player_Control()) {
		if (object->AttachedBomb->Is_Death_Bomb() == 1 && Rule->CanDetonateDeathBomb) {
			return(ACTION_DETONATE);
		}
		if (!object->AttachedBomb->Is_Death_Bomb() && Rule->CanDetonateTimeBomb) {
			return(ACTION_DETONATE);
		}
	}
#endif

	bool altdown = !disallow_force && (Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2));
	bool ctrldown = !disallow_force && (Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2));
	bool shiftdown = !disallow_force && (Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2));

	if (shiftdown) {
		if (ctrldown) {
			ctrldown = false;
		} else if (House->Is_Player_Control() && !IsALoaner) {
			return(ACTION_TOGGLE_SELECT);
		}
	}

	if (object == this && CurrentObject.Count() == 1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Manual_Unload_Blocked()) return ACTION_NONE;
#endif
		if (House->Is_Player_Control()) {
			return(ACTION_SELF);
		}
		if (CurrentObject.Count() == 1 && House->IsPlayerControl && Session.Type == GAME_NORMAL) {
			if (this != NULL && RTTI == RTTI_UNIT && ((UnitClass const *)this)->Class->MaxPassengers > 0 && Cargo.How_Many() > 0) {
				return(ACTION_SELF);
			}
			if (this != NULL && RTTI == RTTI_AIRCRAFT && ((AircraftClass const *)this)->Passenger) {
				return(ACTION_SELF);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object->RTTI==RTTI_TERRAIN && !ctrldown && Can_Player_Move() &&
		GameExtensions::RuleViews::PassableTerrain(object)) return ACTION_MOVE;
#endif
	if (House->Is_Player_Control() && House->Is_Ally(object) && RTTI != RTTI_AIRCRAFT && ctrldown) {
		if (altdown && Can_Player_Move()) {
			return(ACTION_GUARD_AREA);
		}
	}
	if (altdown && House->Is_Player_Control() && Can_Player_Move()) {
		return(ACTION_MOVE);
	}

	TechnoTypeClass const * ttype = Techno_Type_Class();
	int primary = What_Weapon_Should_I_Use((ObjectClass *)object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool tunnel=object->Is_Foot() && static_cast<const FootClass*>(object)->Layer==LAYER_UNDERGROUND;
	if (tunnel) {
		const auto* slot=unsigned(primary)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(primary)
			? Get_Class_Weapon_Data(primary) : nullptr;
		if (!slot || !GameExtensions::Battle::BelowAllowed(*this,*static_cast<const FootClass*>(object),slot->Weapon)) return ACTION_NONE;
	}
	// The legacy height cutoff excludes a diving hull just like a buried
	// unit. Admit sonar contacts through the selected weapon's water policy,
	// then let the usual ownership, cursor and Can_Fire checks decide.
	const auto canTargetDiver = [&]() {
		if (object->RTTI != RTTI_UNIT) return false;
		const auto& boat = *static_cast<const UnitClass*>(object);
		if (!GameExtensions::Sea::Submerged(boat)) return false;
		const auto* gun = YR::ECS::WeaponAt(*this, primary);
		if (!gun || !gun->Bullet || !gun->WarheadPtr || gun->Attack < 0) return false;
		if (GameExtensions::Sea::unified) return GameExtensions::Sea::CanAim(*this, boat, gun);
		// Legacy per-weapon naval policy lives in Can_Fire. Ctrl would
		// otherwise skip it below.
		return GameExtensions::Sea::Visible(boat, House) && (!ctrldown || Cursor_Attack_Allowed(*this, object, primary));
	};
	if (tunnel || object->Considered_Vehicle() || canTargetDiver()) {
#else
	if (object->Considered_Vehicle()) {
#endif
		WeaponTypeClass * weapon = Get_Class_Weapon_Data(primary)->Weapon;
		bool enemy;
		bool bomb_ok;
		bool show_attack;
		bool flag;
		bool cursor;
		bool nohouse;
		bool disg;

		if (Rule->AttackCursorOnDisguise || ((object->AbstractFlags & 1) && (object->Techno_Type_Class()->PermaDisguise || ((object->AbstractFlags & 1) && ((TechnoClass const *)object)->DisguiseBlinkTimer)))) {
			cursor = true;
		} else {
			cursor = false;
		}

		if (object->IsDisguisedAs(House) && !cursor) {
			disg = true;
		} else {
			disg = false;
		}
		if (disg && object->GetDisguiseHouse(true) == NULL) {
			nohouse = true;
		} else {
			nohouse = false;
		}
		bool can_disguise = CanDisguiseAs((ObjectClass *)object);

		if (!disg || (nohouse && can_disguise)) {
			show_attack = true;
		} else {
			show_attack = false;
		}

		bomb_ok = (weapon != NULL && weapon->WarheadPtr->IvanBomb && object->Techno_Type_Class() != NULL && object->Techno_Type_Class()->MaxPassengers > 0);

		if (weapon != NULL && weapon->WarheadPtr->Sonic && object->Is_Foot() && ((FootClass const *)object)->ParasiteEatingMe) {
			flag = true;
		} else {
			flag = false;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool friendly=TClass->AttackFriendlies;
		if (weapon && object->Is_Techno() && GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY)) {
			const auto& focus=*static_cast<const TechnoClass*>(object);
			friendly=GameExtensions::Battle::FriendlyWeapon(*this,focus,false,friendly,weapon);
			flag=GameExtensions::Battle::FriendlyWeapon(*this,focus,true,
				flag || friendly || (TClass->AttackCursorOnFriendlies && !bomb_ok),weapon);
		} else
#endif
			flag = (Techno_Type_Class()->AttackFriendlies || (Techno_Type_Class()->AttackCursorOnFriendlies && !bomb_ok) || flag);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A ranged or rearming repair vehicle can report FIRE_RANGE or
		// FIRE_REARM before it checks the recipient's health. Suppress
		// the automatic friendly attack cursor, keeping force and escort.
		if (RTTI == RTTI_UNIT && flag && weapon && weapon->Attack < 0 &&
			object->Is_Techno() && object->HealthRatio >= Rule->ConditionGreen)
			flag = false;
#endif
		enemy = (!House->Is_Ally(object) || flag);

		if (disg && flag) {
			flag = true;
		} else {
			flag = false;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (enemy && GameExtensions::Battle::SharedOrders::Local(this) &&
			GameExtensions::Battle::SharedOrders::Allowed(*this,PlayerPtr,MISSION_ATTACK,object,nullptr) &&
			Cursor_Attack_Allowed(*this,object,primary)) return ACTION_ATTACK;
#endif
		if (House->Is_Player_Control()) {
			if (ctrldown || (enemy && (show_attack || flag) && (object->Class_Of()->IsLegalTarget || can_disguise))) {
				flag = (RTTI == RTTI_INFANTRY && ((InfantryTypeClass const *)ttype)->IsCapture);
				if ((Is_Weapon_Equipped() || flag) && (Can_Player_Move() || In_Range((ObjectClass *)object, primary))) {
					bool infil_ok = false;
					if (flag) {
						if ((!((InfantryClass const *)this)->Class->IsAgent && object->RTTI == RTTI_BUILDING && ((BuildingClass const *)object)->Class->IsCaptureable) ||
							(((InfantryClass const *)this)->Class->IsAgent && object->RTTI == RTTI_BUILDING && ((BuildingClass const *)object)->Class->Spyable) ||
							(((InfantryClass const *)this)->Class->IsBomber && object->RTTI == RTTI_BUILDING && ((BuildingClass const *)object)->Class->CanC4)) {
							infil_ok = true;
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const bool direct = !ttype->NoManualFire && (!weapon || !weapon->WarheadPtr || !object->Is_Techno()
						|| weapon->WarheadPtr->Can_Force_Fire(ArmorType(GameExtensions::Shield::Armor(*static_cast<const TechnoClass*>(object),weapon->WarheadPtr))));
					if (infil_ok || (direct && (ctrldown || Cursor_Attack_Allowed(*this,object,primary)))) {
#else
					if (Can_Fire((ObjectClass *)object, primary, true) != (FireErrorType)5 || infil_ok || ctrldown) {
#endif
						return(ACTION_ATTACK);
					}
				}
			}
		}
	}

	if (Is_Weapon_Equipped() && House->Is_Player_Control() && object->Owner() != Owner()) {
		return(ACTION_NONE);
	}
	if (IsALoaner && IsOwnedByPlayer) {
		return(ACTION_NONE);
	}
	if (!object->CanBeSelected() || object->IsSelected || object->IsBeingWarpedOut()) {
		return(ACTION_NONE);
	}
	return(ACTION_SELECT);
}

// FUNCTION: GAMEMD 0x00700600
ActionType TechnoClass::What_Action(Cell const & cell, bool check_fog, bool disallow_force) const
{
	if (Berzerk) {
		return(ACTION_NONE);
	}
	if (DirectRockerLinkedUnit != NULL && !Techno_Type_Class()->Pushy) {
		return(ACTION_NONE);
	}

	CellClass const * cellptr = &Map[cell];
	OverlayTypeClass const * optr = NULL;

	bool ctrldown = !disallow_force && (Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2));
	bool shiftdown = !disallow_force && (Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2));
	bool altdown = !disallow_force && (Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2));
	if (shiftdown && ctrldown) {
		shiftdown = false;
		ctrldown = false;
	}

	OverlayType overlay = OVERLAY_NONE;
	bool legal = false;
	if (IsBeingWarpedOut()) {
		return(ACTION_NONE);
	}
	if (IsWarpingIn()) {
		return(ACTION_NONE);
	}
	if (Scen->Special.IsFogOfWar && check_fog) {
		if (cellptr->FoggedObjects != NULL) {
			for (int index = 0; index < cellptr->FoggedObjects->Count(); index++) {
				FoggedObjectClass * fogged = (*cellptr->FoggedObjects)[index];
				if (fogged->CanDraw) {
					if (fogged->RTTI == RTTI_OVERLAY) {
						overlay = fogged->Overlay;
					} else if (fogged->RTTI == RTTI_BUILDING && (fogged->House == NULL || !PlayerPtr->Is_Ally(fogged->House)) && (fogged->Get_Head_Record_Object_Type() == NULL || fogged->Get_Head_Record_Object_Type()->IsLegalTarget)) {
						legal = true;
					}
				}
			}

			if (overlay != OVERLAY_NONE) {
				optr = OverlayTypes[overlay];
				goto overlay_done;
			}
		}
	}
	if (cellptr->Overlay != OVERLAY_NONE) {
		optr = OverlayTypes[cellptr->Overlay];
	}
overlay_done:

	bool renovator = Is_Renovator();
	if (House->Is_Player_Control() && ((ctrldown && altdown) || IsOnWaypointPatrol) && Can_Player_Move() && (Can_Player_Fire() || renovator)) {
		if (PlayerPtr->Waypoint_At(cell) != NULL || IsOnWaypointPatrol) {
			return(ACTION_PATROL_WAYPOINT);
		}
		return(ACTION_GUARD_AREA);
	}

	WeaponDataStruct const * wdata;
	if (House->Is_Player_Control() &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		!Techno_Type_Class()->NoManualFire &&
#endif
		(wdata = GetTurretWeapon()) != NULL && wdata->Weapon != NULL) {
		int primary = What_Weapon_Should_I_Use(&Map[cell]);

		bool destroyable = Map[cell].Is_Tile_Destroyable_Cliff();
		if (destroyable) {
			WeaponTypeClass * w = GetTurretWeapon()->Weapon;
			if (w->WarheadPtr->IsFire) {
				destroyable = false;
			}
		}

		if (ctrldown || (optr != NULL && optr->IsLegalTarget) || destroyable || legal) {
			WarheadTypeClass const * warhead = GetTurretWeapon()->Weapon->WarheadPtr;
			bool isally;
			if (cellptr->Owner != HOUSE_NONE) {
				isally = !Houses[cellptr->Owner]->Is_Ally(House);
			} else {
				isally = false;
			}

			VeinholeMonsterClass * monster = VeinholeMonsterClass::Get_Monster_At(cell);
			bool isvein = (monster != NULL && !monster->IsDead && monster->Strength > 0);

			if (ctrldown || optr == NULL || isvein || (isally && optr->IsWall && (warhead->IsWallDestroyer || (warhead->IsWoodDestroyer && optr->Armor == ARMOR_WOOD)))) {
				if (Can_Player_Move() || In_Range(Coord(cell, 0), primary)) {
					return(ACTION_ATTACK);
				}
			}
		}
		if (CanDisguiseAs(const_cast<CellClass *>(cellptr))) {
			if (Can_Player_Move() || In_Range(Coord(cell, 0), primary)) {
				return(ACTION_ATTACK);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::SharedOrders::Local(this)) {
		if (!Map.In_Local_Radar(cell,true) || !GameExtensions::Battle::SharedOrders::CanMove(*this))
			return ACTION_NOMOVE;
		if (ctrldown && altdown && Is_Weapon_Equipped()) return ACTION_GUARD_AREA;
		return check_fog || Can_Enter_Cell(&Map[cell],FACING_NONE,-1,0,true)<=MOVE_CLOAK ?
			ACTION_MOVE : ACTION_NOMOVE;
	}
#endif
	if (House->Is_Player_Control() && (Can_Player_Move() || Is_Move_Override())) {
		if (Map.In_Local_Radar(cell, true)) {
			if (shiftdown) {
				return(ACTION_MOVE);
			}

			if (Is_Move_Override() && altdown) {
				return(ACTION_MOVE);
			}

			if (Can_Player_Move()) {
				if (check_fog || Can_Enter_Cell(&Map[cell], FACING_NONE, -1, 0, true) <= MOVE_CLOAK) {
					return(ACTION_MOVE);
				}
				if (this != NULL && RTTI == RTTI_BUILDING && Techno_Type_Class()->UndeploysInto != NULL && Techno_Type_Class()->UndeploysInto->ResourceGatherer) {
					return(ACTION_MOVE);
				}
				if (Techno_Type_Class()->IsSubterranean && Can_Enter_Cell(&Map[cell], FACING_NONE, -1, 0, false) <= MOVE_CLOAK) {
					return(ACTION_MOVE);
				}
			}
		}
		return(ACTION_NOMOVE);
	}

	return(ACTION_NONE);
}

// FUNCTION: GAMEMD 0x00700C40
bool TechnoClass::Can_Player_Move(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return House->Is_Player_Control() && GameExtensions::Battle::SharedOrders::CanMove(*this);
#else
	if (!House->Is_Player_Control()) {
		return(false);
	}
	if (IsUnderEMP()) {
		return(false);
	}
	if (BunkerLinkedItem != NULL) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Is_Foot() && static_cast<const FootClass*>(this)->Movement_Blocked(false)) return false;
	const auto* moveType = Techno_Type_Class();
	if (moveType->Spawned || GameExtensions::TechnoFlag(moveType, PH_NO_MANUAL_MOVE)) return false;
#else
	if (Techno_Type_Class()->Spawned) {
		return(false);
	}
#endif
	if (IsParalyzed()) {
		return(false);
	}
	if (!IsNotWarping()) {
		return(false);
	}
	if (SlaveOwner != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (Fetch_RTTI()!=RTTI_INFANTRY || GameExtensions::Counters::Gather(*this,-1)<0)
#endif
	) {
		return(false);
	}
	if (Deactivated) {
		return(false);
	}
	if (SpawnManager != NULL && SpawnManager->CountLaunchingSpawns() > 0) {
		if (SpawnManager->CountLaunchingSpawns() < Techno_Type_Class()->SpawnsNumber) {
			return(false);
		}
	}
	return(true);
#endif
}

// FUNCTION: GAMEMD 0x00700D10
bool TechnoClass::Can_Attack_Now(void) const
{
	if (this != NULL && Fetch_RTTI() == RTTI_UNIT) {
		FootClass const * foot = (FootClass const *)this;
		if ((foot->CurrentTube >= 0 && foot->Deploy_To_Fire()) || IsUnderEMP()) {
			return(false);
		}
	}
	return(true);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool TechnoClass::Manual_Unload_Blocked() const
{
	auto const *type = Techno_Type_Class();
	if (!type->NoManualUnload || BunkerLinkedItem) return false;
	return Fetch_RTTI() == RTTI_AIRCRAFT || (Fetch_RTTI() == RTTI_UNIT && type->MaxPassengers > 0);
}

bool TechnoClass::Holds_Fire_On_Guard() const
{
	auto const *type = Techno_Type_Class();
	if ((type->PassiveGuard && type->PassiveCloak) || Get_Mission() != MISSION_GUARD ||
		Fetch_RTTI() == RTTI_BUILDING || !House->Is_Human_Player()) return false;
	return !type->PassiveGuard || IsCloakable || CrateCloakable || Has_Ability(ABILITY_CLOAK);
}
#endif

// FUNCTION: GAMEMD 0x00700D50
bool TechnoClass::Can_Deploy_Now(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Fetch_RTTI()!=RTTI_UNIT && Cargo.How_Many() && GameExtensions::Counters::Slots::Carrier(*this))
		return !IsInLimbo && !IsWarpingIn() && !IsUnderEMP() && !IsSinking;
#endif
	Cell cell = PositionCell;
	CellClass * cellptr = &Map[cell];
	if (cellptr != NULL && cellptr->Is_Near_Tunnel_NW()) return(false);

	switch (Fetch_RTTI()) {
		case RTTI_BUILDING:
			return(((BuildingClass const *)this)->Class->FUN_00465D30());
		case RTTI_UNIT: {
			UnitClass const * unit = (UnitClass const *)this;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::RuleViews::DeploymentAllowed(*unit,false)) return false;
			const bool slotCarrier=GameExtensions::Counters::Slots::Carrier(*unit);
			if (IsWarpingIn() && (unit->Class->Max_Passengers() > 0 || slotCarrier)) return false;
#endif
			if (IsUnderEMP() || unit->CurrentTube >= TUBE_FIRST) return(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (unit->LiftedUnit>=0 && unit->Cargo.Is_Something_Attached() && !IsWarpingIn()) return true;
#endif
			if (unit->Class->DeploysInto == NULL && unit->Class->Max_Passengers() == 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !slotCarrier
#endif
				&& !unit->Class->IsSimpleDeployer && BunkerLinkedItem == NULL && !unit->FUN_00746D00()) return(false);
			if (unit->Class->DeploysInto != NULL && unit->ParasiteEatingMe != NULL) return(false);
			if (unit->Class->DeploysInto != NULL && unit->Class->DeploysInto->IsConstructionYard && MindControlledBy != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV)
#endif
			) return(false);
			if (unit->Class->Max_Passengers() > 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| slotCarrier
#endif
			) {
				if (IsOnBridge) return(false);
				Cell here = PositionCell;
				CellClass * hereptr = &Map[here];
				if (hereptr != NULL) {
					CellClass * south = &Map[Adjacent_Cell(here, FACING_S)];
					CellClass * north = &Map[Adjacent_Cell(here, FACING_N)];
					CellClass * east = &Map[Adjacent_Cell(here, FACING_E)];
					CellClass * west = &Map[Adjacent_Cell(here, FACING_W)];
					if (hereptr->IsUnderBridge ||
						south != NULL && south->IsUnderBridge ||
						west != NULL && west->IsUnderBridge ||
						east != NULL && east->IsUnderBridge ||
						north != NULL && north->IsUnderBridge) return(false);
				}
				if (House->IsHuman && hereptr->Land_Type() == LAND_WATER) return(false);
				if (Get_Cell_Ptr()->Cell_Building() != NULL && !Get_Cell_Ptr()->Cell_Building()->Class->Bunker) return(false);
			}
			break;
		}
		case RTTI_INFANTRY: {
			InfantryClass const * infantry = (InfantryClass const *)this;
			if (infantry->Has_Undeploy_Delay() && (infantry->Is_Deploying() || infantry->Doing == 0x1f)) return(false);
			if (infantry->Has_Undeploy_Delay() && infantry->Arm) return(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Modules::Interested(YR_PARAM_DEPLOY_ALLOWED) && !IsUnderEMP() &&
				!IsWarpingIn() && !IsInLimbo && !IsSinking)
				return GameExtensions::Modules::Parameter(*this,YR_PARAM_DEPLOY_ALLOWED,infantry->FUN_005224E0(),0,1)!=0;
#endif
			return(infantry->FUN_005224E0());
		}
		default:
			if (IsUnderEMP() || TClass->Max_Passengers() == 0) return(false);
			break;
	}
	return(true);
}

// FUNCTION: GAMEMD 0x007010D0
bool TechnoClass::Can_Player_Fire(void) const
{
	if (!Deactivated && House->Is_Player_Control()) {
		WeaponDataStruct const * weapon = GetTurretWeapon();
		if (weapon != NULL && weapon->Weapon != NULL && !IsUnderEMP()) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00701120
bool TechnoClass::Is_Weapon_Equipped(void) const
{
	WeaponDataStruct const * weapon = GetTurretWeapon();
	return(weapon != NULL && weapon->Weapon != NULL);
}

// FUNCTION: GAMEMD 0x00701140
bool TechnoClass::Can_Repair(void) const
{
	if (Fetch_RTTI() != RTTI_BUILDING) {
		return(false);
	}
	return(Techno_Type_Class()->IsRepairable && Strength != Class_Of()->MaxStrength);
}

// FUNCTION: GAMEMD 0x00701190
bool TechnoClass::IsPowerOnline(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x007011A0
int TechnoClass::Elevation_Bonus(void)
{
	if (In_Air()) {
		return(0);
	}
	int increment = Rule->ElevationIncrement;
	if (increment == 0) {
		return(0);
	}
	double bonus = Rule->ElevationIncrementBonus;
	Cell where = Center_Coord().As_Cell();
	CellClass * cell = &Map[where];
	int lowest = Map.Get_Max_Level();
	int diff = (cell->Height - lowest) / increment;
	double scaled = diff * bonus;
	double cap = Rule->ElevationBonusCap;
	scaled = (scaled < cap) ? scaled : Rule->ElevationBonusCap;
	int height = cell->Height * LEVEL_LEPTON_H;
	int lift = (int)scaled << 8;
	return((int)fastmath::sqrt(lift * lift + height * height));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int GameExtensions::Modules::ProjectileRange(const TechnoClass& actor,const WeaponTypeClass& weapon,int base)
{
    const int range=GameExtensions::Battle::FireGeometry::Reach(actor,weapon,nullptr,base);
    return GameExtensions::Obs::PAE::Range(actor,weapon,range);
}
#endif
static inline int Passenger_Range(TechnoClass const * transport)
{
	int range = 0x7FFFFFFF;
	TechnoClass * passenger = transport->Cargo.Attached_Object();
	if (passenger != NULL) {
		do {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int index = passenger->TClass->OpenTransportWeapon;
			if (index == -1) index = passenger->What_Weapon_Should_I_Use(transport->TarCom);
			const auto* data = unsigned(index) < TechnoTypeClass::MAX_WEAPONS ? passenger->Get_Class_Weapon_Data(index) : nullptr;
			if (data && data->Weapon && data->Weapon->FireInTransport) {
				const int reach = Effective_Weapon_Range(*passenger, *data->Weapon);
				if (reach < range) range = reach;
			}
#else
			WeaponTypeClass * weapon = passenger->GetTurretWeapon()->Weapon;
			if (weapon != NULL && weapon->Range < range) {
				range = weapon->Range;
			}
#endif
			passenger = (TechnoClass *)passenger->Next;
		} while (passenger != NULL && (passenger->AbstractFlags & 4));
	}
	return(range);
}

// FUNCTION: GAMEMD 0x007012C0
int TechnoClass::Weapon_Range(int which) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* weapon = YR::ECS::WeaponAt(*this, which);
#else
	WeaponTypeClass * weapon = Get_Class_Weapon_Data(which)->Weapon;
#endif
	if (weapon != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int range = Effective_Weapon_Range(*this, *weapon);
#else
		int range = weapon->Range;
#endif
		if (Techno_Type_Class()->OpenTopped) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const auto* policy=GameExtensions::Modules::cabinActive ? GameExtensions::Modules::CabinFor(*Techno_Type_Class()) : nullptr) {
				if (policy->flags&YR_CABIN_IGNORE_RANGE) return range;
			} else if (GameExtensions::RuleViews::IgnorePassengerRange(Techno_Type_Class())) return range;
			const int passenger_range = Passenger_Range(this);
			return range < passenger_range ? range : passenger_range;
#else
			return((range < Passenger_Range(this)) ? range : Passenger_Range(this));
#endif
		}
		return(range);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x007013A0
void TechnoClass::Override_Mission(MissionType mission, AbstractClass * tarcom, AbstractClass * navcom)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::MissionState::Override(*this,mission,tarcom,navcom);
#else
	SuspendedTarCom = TarCom;
	MissionClass::Override_Mission(mission, tarcom, navcom);
	Assign_Target(tarcom);
#endif
}

// FUNCTION: GAMEMD 0x007013E0
bool TechnoClass::Restore_Mission(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::ECS::MissionState::Resume(*this);
#else
	if (MissionClass::Restore_Mission()) {
		Assign_Target(SuspendedTarCom);
		return(true);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x00701410
void TechnoClass::Renovate(void)
{
	Mark(MARK_CHANGE);
	int max_strength = Techno_Type_Class()->MaxStrength;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool damaged=Fetch_RTTI()==RTTI_BUILDING && HealthRatio<=Rule->ConditionYellow;
	YR::Common::Combat::Engine::SetHealth(*this, max_strength, YR::Common::Combat::Change::Repair);
#else
	Strength = max_strength;
#endif
	EstimatedHealth = max_strength;
	if (Fetch_RTTI() == RTTI_BUILDING) {
		Repair(0);
		((BuildingClass *)this)->Set_Anim_Damage_State(HealthRatio <= Rule->ConditionYellow);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (damaged && HealthRatio>Rule->ConditionYellow && ParticleSystems[ATTACHED_PARTICLE_DAMAGE])
			ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
#endif
		VocClass::PlayAt(Rule->BuildingRepairedSound, Center_Coord(), NULL);
	}
}


extern void __fastcall Planning_Cancel_Token(TechnoClass * techno);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// The score screen has a fixed number of slots, independent of the map's houses.
template <size_t N>
static void CountKillByHouse(int (&kills)[N], HousesType victim)
{
	if (unsigned(victim) < N) ++kills[victim];
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void ReleaseOwnerReservations(TechnoClass& object)
{
	if (GameExtensions::Modules::claimed) GameExtensions::Modules::ForgetClaims(object.Fetch_ID());
	// Production records may report a unit type without a mobile instance.
	if (!object.Is_Foot()) return;
	static_cast<FootClass&>(object).Clear_Speed_Hold();
	// A transfer back before AI runs must not revive the former owner's
	// waypoint. Keep non-local deployments on their existing path.
	if (GameExtensions::RulesActive()) {
		if (object.Fetch_RTTI()==RTTI_INFANTRY) {
			static_cast<InfantryClass&>(object).AutoDeployCell=0;
		} else if (object.Fetch_RTTI()==RTTI_UNIT) {
			auto& unit=static_cast<UnitClass&>(object);
			unit.AutoDeployCell=0;
			unit.DeploySiteOnly=0;
		}
	}
	if (object.Fetch_RTTI()!=RTTI_UNIT) return;
	auto& carrier=static_cast<UnitClass&>(object);
	// Pending pickups are orders from the previous owner. A rider already
	// attached to the sling remains part of the real cargo chain.
	carrier.LiftRequest=carrier.BoardingRider=-1;
	carrier.VerifiedLanding=false;
}
#endif

// FUNCTION: GAMEMD 0x007014A0
bool TechnoClass::Captured(HouseClass * newowner, bool announce)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!newowner || !House) return false;
#endif
	if (newowner != House) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Common::Engine::OwnerTransfer::EnterCapture(*this);
#endif
		if (House == PlayerPtr && IsSelected) {
			Unselect();
		}
		Assign_Target(NULL);
		Assign_Destination(NULL, true);
		if (!(this != NULL && Fetch_RTTI() == RTTI_UNIT && As_Unit(this)->FUN_00746DB0())) {
			ArchivedTarget = NULL;
		}
		if (CurrentMission != MISSION_DECONSTRUCTION) {
			if (!(this != NULL && Fetch_RTTI() == RTTI_UNIT && As_Unit(this)->Class->IsSimpleDeployer) || CurrentMission != MISSION_UNLOAD) {
				QueueMission(MISSION_GUARD, true);
			}
		}
		if (SpawnManager != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* owner=House;
			const YR::ECS::CaptureTurn carrier(*this);
#endif
			SpawnManager->KillNodes();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!carrier.Current(owner)) return false;
#endif
		}
		Planning_Cancel_Token(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* previousHouse=House;
		YR::ECS::CaptureExit departure(*this);
#endif
		if (!IsInLimbo) {
			House->Tracking_Active_Remove(this, false);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			// A capture loss may itself raise a lethal map action. Never
			// transfer a replacement, or continue after a nested transfer.
			YR::Common::Combat::Engine::CaptureLoss capture(*this);
			RegisterDestruction(NULL);
			if (!departure.Current(previousHouse)) return false;
		}
		// A callback can also restore the old owner's active membership.
		if (!IsInLimbo && !departure.Debited()) House->Tracking_Active_Remove(this, false);
#else
		RegisterDestruction(NULL);
#endif
		newowner->PointTotal += Techno_Type_Class()->Cost_Of(House);
		House->Tracking_Remove(this);
		newowner->Tracking_Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsInLimbo && (Transporter || IsInTransport)) GameExtensions::Placed(*newowner, *this);
#endif
		switch (Fetch_RTTI()) {
			case 6:
				if (!Techno_Type_Class()->DontScore) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					CountKillByHouse(newowner->BuildingsKilled, Owner());
#else
					newowner->BuildingsKilled[Owner()]++;
#endif
				}
				break;
			case 1:
			case 2:
			case 15:
				if (!Techno_Type_Class()->DontScore) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					CountKillByHouse(newowner->UnitsKilled, Owner());
#else
					newowner->UnitsKilled[Owner()]++;
#endif
				}
				break;
			default:
				break;
		}
		House->WhoLastHurtMe = newowner->Class->House;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!IsInLimbo && (!Is_Foot() || static_cast<FootClass*>(this)->CurrentTube==-1)) {
#else
		if (!IsInLimbo) {
#endif
			Mark(MARK_UP);
		}
		BecomeUntargetable();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!departure.Current(previousHouse)) return false;
		if (!IsInLimbo && (!Is_Foot() || static_cast<FootClass*>(this)->CurrentTube==-1)) {
#else
		if (!IsInLimbo) {
#endif
			Mark(MARK_DOWN_FORCED);
		}
		CellClass * cell = NULL;
		if (!IsInLimbo) {
			if (!Is_Foot()) {
				cell = &Map[Coord(Position)];
			} else {
				cell = &Map[((FootClass *)this)->LastAdjacencyCell];
			}
			if (cell != NULL) {
				cell->Adjust_Threat(Owner(), -ThreatPosed);
				ThreatPosed = 0;
			}
			vt_entry_48C(0, 0, 0, 0);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (CounterData) GameExtensions::Counters::Slots::Removed(*this,false,newowner);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (House!=newowner) {
            if (CounterData) GameExtensions::Counters::CancelPendingAwards(*this);
            ReleaseOwnerReservations(*this);
        }
		GameExtensions::Units::DeathOwner(*this,newowner);
		GameExtensions::Obs::PAE::OwnerChange(*this,newowner);
#endif
		House = newowner;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		departure.PendingArrival(newowner);
        GameExtensions::Counters::InvalidateEchoSources();
		if (GameExtensions::Sea::enabled) GameExtensions::Sea::Update(*this);
		GameExtensions::Units::OwnerChanged(*this);
		if (GameExtensions::Counters::Active(YR_CT_CAPTURE)) {
			GameExtensions::Counters::Run(YR_CT_CAPTURE,newowner,TClass->Name(),this,nullptr,1,previousHouse);
			if (!departure.Current(newowner)) return false;
		}
		if (DrainTarget && DrainTarget->House) DrainTarget->House->RecalcPower = true;
		if (Effects.Head) Effects.OwnerChanged(newowner);
		if (SlaveManager) {
			auto* manager=SlaveManager;
			for (int i = manager->SlaveNodes.Count() - 1; i >= 0; --i) {
				if (i >= manager->SlaveNodes.Count()) continue;
				auto* node=manager->SlaveNodes[i];
				auto* slave=node ? node->Slave : nullptr;
				if (slave && slave->SlaveOwner == this && slave->House != newowner) {
					YR::Common::Engine::CaptureDependent(*slave, newowner, false);
					if (!departure.Current(newowner)) return false;
					if (manager!=SlaveManager) break;
				}
			}
		}
#endif
		IsOwnedByPlayer = (House == PlayerPtr && PlayerPtr != NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!IsInLimbo && departure.Debited()) {
#else
		if (!IsInLimbo) {
#endif
			if (cell != NULL) {
				cell->Adjust_Threat(Owner(), ThreatPosed = Risk());
			}
			House->Tracking_Active_Add(this, true);
		}
		OriginallyOwnedByHouse = NULL;
		if (CurrentMission == MISSION_RESCUE || MissionQueue == MISSION_RESCUE) {
			Set_Mission(MISSION_GUARD);
		}
		if (!IsInLimbo) {
			if (!(Fetch_RTTI() == RTTI_BUILDING && CurrentMission == MISSION_UNLOAD && ((BuildingClass *)this)->Class->IsWeaponsFactory)) {
				TechnoClass * radio;
				if (FUN_0065AD30(0) == NULL || (radio = FUN_0065AD30(0))->Fetch_RTTI() != RTTI_BUILDING || !((BuildingClass *)radio)->Class->IsWeaponsFactory) {
					Assign_Destination(NULL, true);
					Assign_Target(NULL);
					Enter_Idle_Mode(false, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!departure.Current(newowner)) return false;
#endif
				}
			}
			if (IsRadarTracked) {
				Radar_Untrack();
				Radar_Track();
			}
			UpdateSight(0, 0, 0, 0, 0);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!departure.Current(newowner)) return false;
		if (Cargo.Is_Something_Attached()) {
			Sync_Passengers();
			if (!departure.Current(newowner)) return false;
		}
#endif
		return(true);
	}
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// A rider changes allegiance without combat credit, production totals or
// active map counts. On exit this runs before Tracking_Active_Add.
void TechnoClass::Transfer_Passenger_Owner(HouseClass* next)
{
	if (!next || !House || House==next) return;
	YR::Common::Engine::OwnerTransfer notice(*this,next,YR::Common::OwnerReason::Dependent);
	const bool counted=CountedAsOwned;
	if (counted) House->Tracking_Remove(this);
	Set_Owner(next);
	if (counted) next->Tracking_Add(this,false);
	notice.Commit();
}

void TechnoClass::Restore_Passenger_Owner()
{
	auto* origin=PassengerOriginalHouse;
	PassengerOriginalHouse=nullptr;
	const auto* prior=GameExtensions::Units::restoringPassenger;
	GameExtensions::Units::restoringPassenger=this;
	Transfer_Passenger_Owner(origin);
	GameExtensions::Units::restoringPassenger=prior;
}

void TechnoClass::Sync_Passengers(FootClass* first,int count)
{
	if (!House || !Cargo.Is_Something_Attached()) return;
	const auto* type=Techno_Type_Class();
	if (!type) return;
	bool revert=true;
	const auto* cabin=GameExtensions::Modules::cabinActive ? GameExtensions::Modules::CabinFor(*type) : nullptr;
	if (cabin && (cabin->flags&YR_CABIN_NO_SYNC_OWNER)) return;
	if (cabin && (cabin->flags&YR_CABIN_SYNC_OWNER)) revert=!(cabin->flags&YR_CABIN_KEEP_OWNER);
	else if (!GameExtensions::RuleViews::SyncPassengerOwner(type,revert)) return;

	// A new rider may receive its Transporter link from the caller after
	// AddPassenger. Subsequent owner changes require both sides of the link.
	using YR::Common::Combat::Engine::Identity;
	const Identity host(this);
	auto* owner=House;
	auto* rider=first ? first : Cargo.Attached_Object();
	int left=Cargo.How_Many();
	if (count>=0 && count<left) left=count;
	while (rider && left-->0) {
		if (rider==this || !rider->Is_Foot()) break;
		auto* next=left && rider->Next && rider->Next->Is_Foot() ? static_cast<FootClass*>(rider->Next) : nullptr;
		const Identity following(next);
		if (rider->IsActive && rider->IsInLimbo && rider->House &&
			(rider->Transporter==this || (first && !rider->Transporter))) {
			if (!revert) rider->PassengerOriginalHouse=nullptr;
			else if (!rider->PassengerOriginalHouse) rider->PassengerOriginalHouse=rider->House;
			rider->Transfer_Passenger_Owner(owner);
			if (!host.Matches(this) || House!=owner || !following.Matches(next)) return;
		}
		rider=next;
	}
}
#endif

// FUNCTION: GAMEMD 0x007018C0
void TechnoClass::Set_Owner(HouseClass * newowner)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House != newowner) {
        GameExtensions::Counters::InvalidateEchoSources();
#if defined(YR_X64_DX11)
		if (auto* motion = YR::ECS::RenderMotion::active) motion->Remove(ID);
#endif
		if (CounterData) GameExtensions::Counters::Slots::Removed(*this);
		GameExtensions::Aiming::Forget(*this);
		GameExtensions::Forget(*this);
		if (newowner && (!IsInLimbo || Transporter || IsInTransport)) GameExtensions::Placed(*newowner, *this);
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House!=newowner) {
            if (CounterData) GameExtensions::Counters::CancelPendingAwards(*this);
            ReleaseOwnerReservations(*this);
        }
	GameExtensions::Units::DeathOwner(*this,newowner);
	GameExtensions::Obs::PAE::OwnerChange(*this,newowner);
#endif
	House = newowner;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Sea::enabled) GameExtensions::Sea::Update(*this);
	GameExtensions::Units::OwnerChanged(*this);
	if (DrainTarget && DrainTarget->House) DrainTarget->House->RecalcPower = true;
	if (Effects.Head) Effects.OwnerChanged(newowner);
#endif
	IsOwnedByPlayer = (newowner == PlayerPtr && PlayerPtr != NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Cargo.Is_Something_Attached()) Sync_Passengers();
#endif
}

static inline void Stop_Drain(TechnoClass * drainer);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_hit_reaction.inc"
#include "game/engine_death_effects.inc"
#include "game/engine_hit_outcome.inc"
#include "game/engine_hit_protection.inc"
#include "game/engine_hit_intake.inc"
#endif

// FUNCTION: GAMEMD 0x00701900
ResultType TechnoClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool no_crew, HouseClass * house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const GameExtensions::AchievementCombat::Damage achievementHit(*this,warhead,source);
	bool negative=damage<0;
	const GameExtensions::Directional::ImpactArt* impactArt=nullptr;
	const GameExtensions::Directional::Shot* credit=nullptr;
	const auto* projectile=GameExtensions::Directional::Hit::Take(this,damage,&impactArt,&credit);
	using Intake=YR::ECS::HitIntake;
	Intake intake{forced};
	NativeHitIntake incoming{*this,source,house,warhead,projectile,credit,distance,forced,no_crew,
		GameExtensions::Obs::echo==&damage};
	switch (intake.Admit(incoming,damage)) {
		case Intake::Route::Blocked:return RESULT_NONE;
		case Intake::Route::Removed:return RESULT_ALREADY_DESTROYED;
		case Intake::Route::Accept:break;
	}
#if defined(YR_X64_DX11)
	// Snapshot visible art before a lethal hit can detach the target. Do
	// not keep the target, its owner, firer or weapon in the render queue.
	YR_ImpactV1 visibleHit{};
	if (YR::Display::weatherPanel.owner && warhead && !forced && Strength>0 && damage>0 &&
		source!=this && (source || impactArt) && !IsInLimbo && IsDown && !IsInTransport &&
		TacticalMap && !GameExtensions::Obs::echo && Cloak==UNCLOAKED) {
		const auto flags=YR::Display::weatherPanel.options.flags;
		if (RTTI==RTTI_INFANTRY && (flags & YR_WEATHER_BLOOD)) {
			const auto* type=static_cast<InfantryClass*>(this)->Class;
			if (type && !type->IsCyborg && !type->NotHuman) visibleHit.kind=YR_IMPACT_BLOOD;
		} else if ((RTTI==RTTI_UNIT || RTTI==RTTI_AIRCRAFT) && (flags & YR_WEATHER_RICOCHETS) &&
			impactArt && impactArt->kinetic &&
			(impactArt->target ? impactArt->target==Fetch_ID() : distance<=64) &&
			Techno_Type_Class() && !Techno_Type_Class()->Organic) {
			visibleHit.kind=YR_IMPACT_RICOCHET;
		}
		if (visibleHit.kind) {
			const auto center=Center_Coord();
			const auto cell=center.As_Cell();
			Point2D pixel;
			if (!Map.Is_Valid(cell) || Map[cell].Is_Shrouded() || Map[cell].Is_Fogged() ||
				Visual_Character()!=VISUAL_NORMAL || !TacticalMap->Coord_To_Pixel(center,pixel) ||
				unsigned(pixel.X)>=unsigned(TacticalRect.Width) || unsigned(pixel.Y)>=unsigned(TacticalRect.Height)) {
				visibleHit.kind=0;
			} else {
				visibleHit.x=pixel.X+TacticalMap->TacPixelX;
				visibleHit.y=pixel.Y+TacticalMap->TacPixelY-(RTTI==RTTI_INFANTRY ? 8 : 5);
				visibleHit.tick=unsigned(Frame);
				float dx=impactArt ? impactArt->dx : 0.f,dy=impactArt ? impactArt->dy : 0.f;
				if (!(dx || dy) && source) {
					const auto from=TacticalMap->Coord_To_Pixel_Absolute(source->Center_Coord());
					dx=float(visibleHit.x-from.X);
					dy=float(visibleHit.y-from.Y);
				}
				const float norm=std::sqrt(dx*dx+dy*dy);
				if (norm>0.f && std::isfinite(norm)) {
					visibleHit.dx=dx/norm;
					visibleHit.dy=dy/norm;
				}
			}
		}
	}
	// An armor impact survives mitigation (even zero HP loss). Do not
	// scale the visible energy by the victim's Verses or remaining HP.
	if (visibleHit.kind==YR_IMPACT_RICOCHET) {
		visibleHit.intensity=(std::min)(255u,unsigned(damage));
		GameExtensions::Rendering::EmitImpact(visibleHit);
	}
#endif
	if (!intake.Receive(incoming,damage)) return RESULT_ALREADY_DESTROYED;
	if (incoming.rejected) return RESULT_NONE;
	negative=incoming.negative;
	const int beforeDirection=incoming.beforeDirection;
	if (forced && !damage) GameExtensions::Obs::FinishBlockedHit(*this,damage);
	// The legacy receive hook counts the contact after sharing and before
	// mitigation, including zero, healing and self hits. A blocked action 32
	// retry is still working on the same contact.
	if (GameExtensions::Counters::Active(YR_CT_HIT) && warhead && IsActive && Strength>0) {
		const auto* attempt=forced && !damage ? YR::Common::Combat::Engine::DestroyAttempt::Match(damage) : nullptr;
		if (!attempt || !attempt->retry)
			GameExtensions::Counters::Run(YR_CT_HIT,source && source->House ? source->House : house,
				warhead->Name(),source,this,1);
	}
	using Protection=YR::ECS::HitProtection;
	NativeHitProtection defender{*this,source,house,warhead,incoming.policy.allied};
	switch (Protection{forced,negative,intake.relative}.Resolve(defender,damage,incoming.protection)) {
		case Protection::Route::Blocked:return RESULT_NONE;
		case Protection::Route::Removed:return RESULT_ALREADY_DESTROYED;
		case Protection::Route::Frenzy:return RESULT_LIGHT;
		case Protection::Route::Hull:break;
	}

	YR::Common::Combat::HealthChange hullChange{};
	const YR::Common::Combat::Engine::HitSource hitSource(source);
	const double rebate=intake.Prepare(incoming,damage);
	ResultType result = Take_Hull_Damage(damage,distance,warhead,source,forced,house,
		incoming.pending.floor ? &incoming.pending : nullptr,&hullChange);
	if (result==RESULT_ALREADY_DESTROYED) return result;
	const YR::ECS::HitOutcome receipt{{result,hullChange},damage,negative,forced};
#if defined(YR_X64_DX11)
	if (visibleHit.kind==YR_IMPACT_BLOOD && hullChange.Lost()) {
		visibleHit.intensity=(std::min)(255u,unsigned(receipt.Loss()));
		GameExtensions::Rendering::EmitImpact(visibleHit);
	}
#endif
	achievementHit.Complete(result,hullChange.before,hullChange.after);
	NativeHitOutcome target{*this,source,house,warhead,projectile,credit,incoming.bearing,hitSource,beforeDirection,distance,forced,rebate};
	const auto decision=receipt.Resolve(target);
	result=decision.result;
	if (decision.path==YR::ECS::HitOutcome::Path::Stop) return result;
	if (decision.path==YR::ECS::HitOutcome::Path::Death) {
		NativeDeathEffects death{*this,source,house,warhead,projectile,forced,hitSource};
		if (!YR::ECS::DeathEffects::Resolve(death,hullChange.before)) return RESULT_ALREADY_DESTROYED;
	} else {
		NativeHitReaction reaction{*this,source,warhead};
		YR::ECS::HitReaction::Apply(reaction,result,negative);
	}
#else
	bool negative = damage < 0;
	if (!forced && !negative) {
		damage = (int)((double)damage / (House->GetArmorMultiplier(Techno_Type_Class()) * ArmorBias));
		if (Has_Ability(ABILITY_STRONGER)) {
			damage = (int)(damage / Rule->VeteranArmor);
		}
		if (damage < 1) {
			damage = 1;
		}
		if (source != NULL) {
			if (Techno_Type_Class()->IsTypeImmune) {
				if (Techno_Type_Class() == source->Techno_Type_Class() && House == source->House) {
					return(RESULT_NONE);
				}
			}
		}
	}

	if (IsIronCurtained() && !forced && !negative
	) {
		if (ForceShielded == 1) {
			Combat_Lighting(Position, damage * 2, warhead, true, 6);
		} else {
			Combat_Lighting(Position, damage * 2, warhead, true, 1);
		}
		damage = 0;
		return(RESULT_NONE);
	}

	if (IsBeingWarpedOut() && !forced) {
		damage = 0;
		return(RESULT_NONE);
	}

	if (Techno_Type_Class()->DamageReducesReadiness) {
		double ratio = (double)damage / Techno_Type_Class()->MaxStrength * Techno_Type_Class()->ReadinessReductionMultiplier;
		Ammo = (int)(Ammo - Techno_Type_Class()->MaxAmmo * ratio);
		if (Ammo < 0) {
			Ammo = 0;
		}
		StartReloading();
	}

	if (BunkerLinkedItem != NULL && !forced) {
		if (Fetch_RTTI() == RTTI_BUILDING) {
			if (warhead != NULL && warhead->PenetratesBunker) {
				damage = 0;
				return(RESULT_NONE);
			}
		} else if (warhead != NULL && !warhead->PenetratesBunker && Get_Cell_Ptr()->Cell_Building() == BunkerLinkedItem) {
			damage = 0;
			return(RESULT_NONE);
		}
	}

	if (warhead != NULL) {
		if (warhead->Radiation && Techno_Type_Class()->ImmuneToRadiation) {
			damage = 0;
			return(RESULT_NONE);
		}
		if (warhead->PsychicDamage && Techno_Type_Class()->ImmuneToPsionicWeapons) {
			damage = 0;
			return(RESULT_NONE);
		}
		if (warhead->Poison && Techno_Type_Class()->ImmuneToPoison) {
			damage = 0;
			return(RESULT_NONE);
		}
		if (!warhead->AffectsAllies && source != NULL && source->House->Is_Ally(House)) {
			damage = 0;
			return(RESULT_NONE);
		}
		if (warhead->Psychedelic) {
			if (House->Is_Ally(house)) {
				return(RESULT_NONE);
			}
			if (Techno_Type_Class()->ImmuneToPsionics) {
				return(RESULT_NONE);
			}
			if (this != NULL && Fetch_RTTI() == RTTI_BUILDING) {
				return(RESULT_NONE);
			}
			BerzerkDurationLeft = damage = Modify_Damage(damage, warhead, Class_Of()->Armor, 0);
			if (!Berzerk) {
				Berzerk = true;
				if (this != NULL && (AbstractFlags & 4)) {
					((FootClass *)this)->Remove_From_Team();
				}
				Assign_Target(NULL);
				QueueMission(MISSION_HUNT, false);
			}
			return(RESULT_LIGHT);
		}
	}

	ResultType result = ObjectClass::Take_Damage(damage, distance, warhead, source, forced, no_crew, house);

	if (source != NULL) {
		House->Add_Anger((int)(Techno_Type_Class()->Raw_Cost() * ((double)damage / Techno_Type_Class()->MaxStrength)), source->House);
	}

	if (result == RESULT_DESTROYED && Fetch_RTTI() == RTTI_BUILDING && warhead != NULL && warhead->CausesDelayKill) {
		BuildingClass * building = (this == NULL) ? NULL : As_Building(this);
		if (building->Class->EligibleForDelayKill) {
			int frames = warhead->DelayKillFrames;
			int delay = (int)(frames + (warhead->DelayKillAtMax * (double)frames - frames) / (double)((int)warhead->SpreadFactor * CELL_LEPTON) * distance);
			if (!building->IsGoingToBlow || delay < building->CountDown) {
				building->IsGoingToBlow = true;
				building->CountDown = delay;
			}
			IsActive = true;
			Strength = 1;
			result = RESULT_ALREADY_DESTROYED;
		}
	}

	if (result == RESULT_ALREADY_DESTROYED) {
		return(RESULT_ALREADY_DESTROYED);
	}

	if (result != RESULT_NONE) {
		RadarFlashTimer = Rule->RadarCombatFlashTime;
	}

	if (result != RESULT_NONE && result != RESULT_DESTROYED && Techno_Type_Class()->CanDisguise && !Techno_Type_Class()->PermaDisguise) {
		if (IsDisguised()) {
			ClearDisguise();
		}
		InfantryBlinkTimer = damage * 2;
	}

	if (Strength == 0) {
		result = RESULT_DESTROYED;
	}
	switch (result) {
		case RESULT_DESTROYED:
			if (SlaveManager != NULL) {
				SlaveManager->Killed(source);
			}
			if (DrainTarget != NULL) {
				Stop_Drain(this);
			}
			if (DrainingMe != NULL) {
				Stop_Drain(DrainingMe);
			}
			if (CaptureManager != NULL) {
				CaptureManager->FreeAll();
			}

			if (Techno_Type_Class()->VoiceDie.Count() > 0 && House->Is_Player_Control()) {
				UnitVoice::PlayAt(Techno_Type_Class()->VoiceDie.Pick(NonCriticalRandomNumber()), PositionCoord);
			}
			if (Techno_Type_Class()->DieSound.Count() > 0) {
				VocClass::PlayAt(Techno_Type_Class()->DieSound.Pick(NonCriticalRandomNumber()), PositionCoord);
			}

			SendToEachLink(RADIO_OVER_OUT);
			Stun();

			if (ParticleSystems[0] != NULL) {
				ParticleSystems[0]->Delete_Me();
				ParticleSystems[0] = NULL;
			}

			if (!(HeightAGL <= 10 && IsToExplode && Map[Get_Coord()].Land_Type() == LAND_WATER)) {
				if (Techno_Type_Class()->MaxDebris > 0) {
					int remaining = Random_Pick(Techno_Type_Class()->MinDebris, Techno_Type_Class()->MaxDebris - 1);
					if (Techno_Type_Class()->DebrisTypes.Count() > 0) {
						int index = 0;
						while (remaining > 0) {
							int count = abs((int)Scen->RandomNumber) % (Techno_Type_Class()->DebrisMaximums[index] + 1);
							if (count >= remaining) {
								count = remaining;
							}
							for (int j = 0; j < count; j++) {
								new VoxelAnimClass(Techno_Type_Class()->DebrisTypes[index], Center_Coord(), House);
							}
							remaining -= count;
							index++;
							if (index >= Techno_Type_Class()->DebrisTypes.Count()) {
								index = 0;
							}
						}
					}
					if (Techno_Type_Class()->DebrisAnims.Count() > 0) {
						for (int i = 0; i < remaining; i++) {
							new AnimClass(Techno_Type_Class()->DebrisAnims[Random_Pick(0, Techno_Type_Class()->DebrisAnims.Count() - 1)], Center_Coord() + Coord(0, 0, 20), 0, 1, ShapeFlags_Type(0x600), 0, false);
						}
					} else if (Techno_Type_Class()->DebrisTypes.Count() == 0
					) {
						for (int i = 0; i < remaining; i++) {
							new AnimClass(Rule->MetallicDebris[Random_Pick(0, Rule->MetallicDebris.Count() - 1)], Center_Coord() + Coord(0, 0, 20), 0, 1, ShapeFlags_Type(0x600), 0, false);
						}
					}
				}

				WeaponTypeClass const * weapon = Get_Class_Weapon_Data(CurrentWeaponNumber)->Weapon;
				if (Techno_Type_Class()->IsExploding || Has_Ability(ABILITY_EXPLODES) || (weapon != NULL && weapon->Suicide)) {
					Kill_Cargo(source);
					FireDeathWeapon(0);
				}
			}

			if (AttachedBomb != NULL) {
				AttachedBomb->Detonate();
			}
			break;

		case RESULT_HALF: {
			TechnoTypeClass const * ttype = Techno_Type_Class();
			if (ttype->VoiceFeedback.Count() > 0 && NonCriticalRandomNumber(0, 99) < 30 && House->Is_Player_Control()) {
				int pick = NonCriticalRandomNumber();
				UnitVoice::PlayAt(ttype->VoiceFeedback.Pick(pick), Center_Coord());
			}
			break;
		}

		case RESULT_NONE:
			break;

		case RESULT_MAJOR:
			break;

		default:
			if (Techno_Type_Class()->DamageSound != -1) {
				VocClass::PlayIndexAtPos(Techno_Type_Class()->DamageSound, PositionCoord, 0);
			}
			if (Techno_Type_Class()->DamageSound != -1) {
				VocClass::PlayIndexAtPos(Techno_Type_Class()->DamageSound, PositionCoord, 0);
			}
			if ((Techno_Type_Class()->IsToProtect || IsNeedingRescue) && !House->Is_Human_Player()) {
				if (source != NULL) {
					Base_Is_Attacked(source);
				}
			}
			break;
	}

	if (result != RESULT_DESTROYED) {
		if (source != NULL) {
			if (!House->Is_Ally(source)) {
				IsTickedOff = true;
			}
		}
		Do_Shimmer();

		if (HealthRatio > Rule->ConditionYellow) {
			if (ParticleSystems[3] != NULL) {
				ParticleSystems[3]->Delete_Me();
			}
		} else if (result == RESULT_HALF || result == RESULT_MAJOR) {
			DynamicVectorClass<ParticleSystemTypeClass const *> systems;

			for (int index = Techno_Type_Class()->DamageParticleSystems.Count() - 1; index >= 0; index--) {
				if (Techno_Type_Class()->DamageParticleSystems[index]->BehavesLike == 0) {
					systems.Add(Techno_Type_Class()->DamageParticleSystems[index]);
				}
			}

			if (ParticleSystems[3] == NULL && systems.Count() > 0 && HeightAGL > -10) {
				Coord spawn = Techno_Type_Class()->GetParticleSysOffset();
				ParticleSystems[3] = new ParticleSystemClass(systems[Scen->RandomNumber(0, systems.Count() - 1)], PositionCoord + spawn, NULL, this, COORD_NONE, NULL);
			}
		}

		if (!negative) {
			if (Is_Allowed_To_Retaliate(source, (WarheadTypeClass *)warhead)) {
				if (source != NULL) {
					int which = What_Weapon_Should_I_Use(source);
					if (In_Range(source, which) || !House->Is_Human_Player() || (double)Distance_To(source) <= ((double)Techno_Type_Class()->SightRange + 0.5) * CELL_LEPTON) {
						Override_Mission(MISSION_ATTACK, source, NULL);
					}
				}

				if (this != NULL && (AbstractFlags & 4)) {
					FootClass * foot = (FootClass *)this;
					if (TarCom == NULL && foot->NavCom == NULL) {
						if (Rule->IsScatter || Has_Ability(ABILITY_SCATTER)) {
							Scatter(COORD_NONE, true, false);
						}
					}
				}
			} else if (this != NULL && (AbstractFlags & 4)) {
				FootClass * foot = (FootClass *)this;
				if (Current_Mission_Control().IsScatter && !IsTethered && !foot->Locomotion->Is_Moving() && TarCom == NULL && foot->NavCom == NULL && Fetch_RTTI() != RTTI_AIRCRAFT) {
					if (!House->Is_Human_Player() || Rule->IsScatter || Has_Ability(ABILITY_SCATTER)) {
						Scatter(COORD_NONE, true, false);
					}
				}
			}
		}
	}
#endif
	return(result);
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoClass::Apply_Hit_Effects(WarheadTypeClass const& wh, bool dealtDamage, bool healing, TechnoClass* source)
{
	if (wh.EffectsRequireDamage && !dealtDamage && !healing) return;
	if (wh.EffectsRequireVerses && wh.Versus(Techno_Type_Class()->Armor) <= 0.0) return;
	if (wh.SonarDuration > (int)SonarLock) {
		SonarLock = wh.SonarDuration;
		if (YR::Common::Combat::ReadStatus(*this).HiddenOrCloaking()) Do_Uncloak();
	}
	if (wh.DisableWeaponsDuration > (int)WeaponLock) WeaponLock = wh.DisableWeaponsDuration;
	if (wh.FlashDuration > 0 && wh.FlashDuration > (int)Flashing.FlashCount) Clicked_As_Target(wh.FlashDuration);
	if (wh.Effect.Duration) Effects.Apply(*this, wh, source);
	if (wh.KillDriver) AresStatus::Neutralize(*this, wh, source);
}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace GameExtensions {
static bool Growth(TechnoClass& unit, unsigned reason, double amount, const HouseClass* other = nullptr)
{
	const auto* api = Lookup<YR_GrowthV1>(YR_GROWTH_SERVICE,1);
	if (!api || !api->enabled || !api->advance || !RulesActive() || !unit.House || !Rule) return false;
	const auto* type = unit.Techno_Type_Class();
	if (!type || !type->IsTrainable) return false;
	if (unit.Observations) Obs::Tick(unit);
	const auto* effects=unit.Observations && unit.Observations->experience ? Obs::Policy() : nullptr;
	if (!effects && !(api->enabled(type->Name()) & (1u << reason))) return false;
	unsigned relation = 0;
	if (other) {
		if (unit.House == other) relation = YR_XP_OWNER;
		else if (unit.House->Is_Ally(other)) relation = YR_XP_ALLIES;
		else if (other->Class && !_stricmp(other->Class->IniName,"Neutral")) relation = YR_XP_NEUTRAL;
		else if (other->Class && !_stricmp(other->Class->IniName,"Special")) relation = YR_XP_SPECIAL;
		else relation = YR_XP_ENEMIES;
	}
	const double cap = (std::min)(2.,double(Rule->VeteranCap));
	const YR_GrowthInputV1 input{sizeof(input),reason,relation,type->Cost_Of(unit.House),
		type->Name(),unit.Veterancy.Experience,amount,Rule->VeteranRatio,cap};
	if (effects) return Obs::Advance(unit,*effects,input);
	const double result = api->advance(&input);
	if (!std::isfinite(result) || result < 0. || result > cap || result < input.progress) return false;
	unit.Veterancy.Experience = float(result);
	return true;
}
bool CreditHealthChange(TechnoClass*& source, ObjectClass& target, int before,HouseClass** credit)
{
	if (before==target.Strength || !target.Is_Techno()) return true;
	auto& unit=static_cast<TechnoClass&>(target);
	// Nested hits have their own credit. Keep this commit's signed change.
	const double delta = double(before) - (std::max)(0,target.Strength);
	if (unit.Strength>0 && Obs::PAE::Find(unit)) {
		// Activation can synchronously spring 606 on damage or healing.
		// Refresh both endpoints before credit, without advancing unit AI.
		const YR::Common::Combat::Engine::EffectRecipient recipient(&unit);
		const YR::Common::Combat::Engine::HitSource attacker(source);
		Obs::PAE::Update(unit,0,false);
		if (!recipient.LiveRecipient(&unit)) return false;
		attacker.Refresh(source,unit,credit);
	}
	if (!source || source==&target || !source->IsActive || !unit.House) return true;
	if (delta>0 && before>0) Obs::Contribution(unit,*source);
	if (delta) Growth(*source,delta > 0 ? YR_XP_DAMAGE : YR_XP_REPAIR,std::abs(delta),unit.House);
	return true;
}
bool CreditDamage(TechnoClass*& source,ObjectClass& target,int before,const WarheadTypeClass* wh,HouseClass*& house)
{
	if (!target.Is_Techno() || before<=target.Strength) return true;
	const int loss=before-(std::max)(0,target.Strength);
	if (!CreditHealthChange(source,target,before,&house)) return false;
	auto& unit=static_cast<TechnoClass&>(target);
	if (!unit.Observations && !(source && source->Observations)) return true;
	return Obs::PAE::Responses::Received(unit,source,wh,house,loss);
}
}
// Ares 3.0p1, new/customizableveterancy. A proxy changes the XP recipient,
// while score and kill statistics still belong to the original attacker.
void TechnoClass::Credit_Kill_Experience(TechnoClass &killer, int points) const
{
	if (points <= 0 || Rule->VeteranRatio <= 0 || TClass->DontScore) return;
	using YR::ECS::KillExperience;
	const auto plan=KillExperience::Resolve(killer,House,points);
	plan.Apply([](TechnoClass& unit,KillExperience::Grant grant) {
		// Resolve has already applied the native whole-point split for this recipient.
		const int base=grant.base;
		// Mix Techno experience hooks modify progress before Veterancy::Add rounds to float.
		const double gain=GameExtensions::Obs::PAE::Stats(unit).experience;
		if (!(gain>0.) || !unit.TClass->IsTrainable) return;
		if (GameExtensions::Growth(unit,YR_XP_KILL,base*gain)) return;
		const int cost=unit.TClass->Cost_Of(unit.House);
		if (cost<=0) return;
		if (gain==1.) {
			unit.Veterancy.Made_A_Kill(cost,base);
			return;
		}
		const double required=cost*Rule->VeteranRatio;
		if (required>0. && std::isfinite(required)) {
			const auto progress=unit.Veterancy.Experience+(double(base)/required)*gain;
			unit.Veterancy.Experience=float((std::min)(progress,double(Rule->VeteranCap)));
		}
	},[](TechnoClass& unit) { AresStatus::Promotion(unit,true); });
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
using YR::ECS::DeathSettlement;
struct NativeDeath {
	using Path=DeathSettlement::Path;
	using Kind=DeathSettlement::Kind;
	static constexpr auto Attacked=TEVENT_ATTACKED,Discovered=TEVENT_DISCOVERED;
	static constexpr auto Destroyed=TEVENT_DESTROYED,DestroyedAny=TEVENT_DESTROYED_ANY;
	static constexpr auto DestroyedAnyX=TEVENT_DESTROYED_ANY_X;

	TechnoClass& victim;
	TechnoClass* actor;
	HouseClass* credited;
	HouseClass* owner=victim.House;
	bool capture=false;
	bool watching=false;
	YR::Common::Combat::Engine::HitWatch identities{};

	bool Claim(Path path) {
		capture=path==Path::Capture;
		return YR::Common::Combat::Engine::BeginSettlement(victim,path!=Path::House && !actor);
	}
	bool Vehicle() const { return victim.Fetch_RTTI()==RTTI_UNIT; }
	bool Tagged() const { return victim.IsActive && victim.Tag; }
	bool Inherits() const { return victim.EnteredByInfType!=INFANTRY_NONE && victim.Tag->Is_To_Inherit(); }
	bool Sourced() const { return actor || credited; }
	bool Attacker() const { return actor!=nullptr; }

	void Watch() {
		if (watching) return;
		watching=true;
		identities.Start(victim,actor);
	}
	bool Resume() {
		if (!identities.Resume(victim,actor)) return false;
		if (capture && (victim.DestructionSettled || victim.House!=owner)) return false;
		// A house may retain its kill, but a removed or captured shooter
		// cannot earn XP for a different owner or issue team rewards.
		if (actor && actor->House!=credited) actor=nullptr;
		return true;
	}
	bool Spring(TEventType event) {
		Watch();
		victim.Tag->Spring(event,&victim);
		return Resume();
	}
	void Confirm() const {
		if (actor && credited && GameExtensions::Counters::Active(YR_CT_KILL))
			GameExtensions::Counters::Kill(victim,*actor,victim.TClass->Cost_Of(owner),true);
		GameExtensions::AchievementCombat::Died(victim);
		GameExtensions::Control::ConfirmedDeath(victim,credited,actor);
	}
	void ForgetClaims() const {
		if (GameExtensions::Modules::claimed) GameExtensions::Modules::ForgetClaims(victim.Fetch_ID());
	}
	bool Expire() {
		const auto* p=GameExtensions::Obs::PAE::Find(victim);
		if (!p || p->effects.empty()) return true;
		Watch();
		GameExtensions::Battle::EndingLayers(victim);
		return Resume();
	}
	void Report(Path path) const {
		GameExtensions::Battle::Kill(&victim,actor,credited,capture);
		const bool enabled=owner && GameExtensions::Counters::Active(YR_CT_LOSS);
		const bool report=enabled && (!capture ||
			GameExtensions::Battle::UnitRule(YR_B_RULE_COUNTER_EVENT,victim,actor,0,0,1,1));
		if (capture && GameTrace::effectEvents)
			std::fprintf(GameTrace::effectEvents,"capture %d %d %d %d\n",Frame,victim.Fetch_ID(),int(enabled),report);
		if (report)
			GameExtensions::Counters::Run(YR_CT_LOSS,owner,victim.TClass->Name(),&victim,actor,
				victim.TClass->Cost_Of(owner),path==Path::House ? credited : nullptr);
	}
	void Reward() const {
		GameExtensions::TeamCombat::Killed(*actor,victim);
		if (!victim.BountyAwarded) AresBounty::Award(victim,*actor);
	}
	int Cost() const { return victim.Techno_Type_Class()->Cost_Of(owner); }
	void Drop() const { GameExtensions::DropCrate::OnDeath(victim); }

	DeathSettlement::Tally Counts(Path path) const {
		if (!owner) return {};
		Kind kind=Kind::Other;
		bool hurt=false;
		switch (victim.Fetch_RTTI()) {
		case RTTI_BUILDING:
			kind=Kind::Building;
			hurt=static_cast<const BuildingClass&>(victim).WhoLastHurtMe!=HOUSE_NONE;
			break;
		case RTTI_AIRCRAFT: kind=Kind::Aircraft;break;
		case RTTI_INFANTRY: kind=Kind::Infantry;break;
		case RTTI_UNIT: kind=Kind::Vehicle;break;
		}
		const auto* type=victim.Techno_Type_Class();
		return DeathSettlement::Counts(path,kind,credited!=nullptr,type->DontScore,type->IsInsignificant,hurt);
	}
	bool Allied() const { return credited->Is_Ally(owner); }
	bool Veteran() const { return victim.Veterancy.Is_Veteran(); }
	bool Elite() const { return victim.Veterancy.Is_Elite(); }
	void Experience(int points,bool alliedKill) const {
		int experience=points;
		const auto* events=GameExtensions::Lookup<YR_SettlementEventsV1>(YR_SETTLEMENT_SERVICE,1);
		if (!alliedKill && events && events->price_experience && GameExtensions::RulesActive()) {
			const YR_ExperienceInputV1 input{sizeof(input),2-victim.Veterancy.Remaining_Levels(),
				2-actor->Veterancy.Remaining_Levels(),points,victim.TClass->Name(),
				actor->Techno_Type_Class()->Name()};
			const int value=events->price_experience(&input);
			if (value>=0) experience=value;
		}
		if (!alliedKill) GameExtensions::Control::EnemyKilled(victim,*actor);
		const bool enabled=GameExtensions::Counters::Active(YR_CT_KILL);
		const bool report=enabled && (!alliedKill ||
			GameExtensions::Battle::UnitRule(YR_B_RULE_COUNTER_EVENT,victim,actor,0,0,1,2));
		if (GameTrace::effectEvents)
			std::fprintf(GameTrace::effectEvents,"kill %d %d %d %d %d %d\n",Frame,victim.Fetch_ID(),
				actor->Fetch_ID(),int(alliedKill),int(enabled),report);
		if (report)
			GameExtensions::Counters::Kill(victim,*actor,victim.TClass->Cost_Of(owner),false);
		if (alliedKill || !GameExtensions::Obs::Share(victim,*actor,experience))
			victim.Credit_Kill_Experience(*actor,experience);
		if (!alliedKill) GameExtensions::Growth(*actor,YR_XP_BONUS,0);
	}
	void Score(int points) const {
		owner->WhoLastHurtMe=credited->HeapID;
		credited->PointTotal=int(unsigned(credited->PointTotal)+unsigned(points));
	}
	void Loss() const {
		if (victim.Fetch_RTTI()==RTTI_BUILDING) ++owner->BuildingsLost;
		else ++owner->UnitsLost;
	}
	void Kill() const {
		switch (victim.Fetch_RTTI()) {
		case RTTI_BUILDING:
			credited->DestroyedBuildings.Increment_Unit_Total(static_cast<BuildingClass&>(victim).Class->HeapID);
			CountKillByHouse(credited->BuildingsKilled,owner->HeapID);
			return;
		case RTTI_AIRCRAFT:
			credited->DestroyedAircraft.Increment_Unit_Total(static_cast<AircraftClass&>(victim).Class->HeapID);
			break;
		case RTTI_INFANTRY:
			credited->DestroyedInfantry.Increment_Unit_Total(static_cast<InfantryClass&>(victim).Class->HeapID);
			break;
		case RTTI_UNIT:
			credited->DestroyedUnits.Increment_Unit_Total(static_cast<UnitClass&>(victim).Class->HeapID);
			break;
		default: return;
		}
		CountKillByHouse(credited->UnitsKilled,owner->HeapID);
	}
	void Radar() const { if (Map.Is_Player_Names()) Map.Redraw_Radar(false); }
};
} // namespace
#endif

// FUNCTION: GAMEMD 0x00702D40
void TechnoClass::RegisterDestruction(TechnoClass * destroyer)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool capture=!destroyer && YR::Common::Combat::Engine::captureLoss==this;
	NativeDeath death{*this,destroyer,destroyer ? destroyer->House : nullptr};
	DeathSettlement::Resolve(death,capture ? DeathSettlement::Path::Capture : DeathSettlement::Path::Registered);
#else
	int total_recorded = 0;
	int points = Techno_Type_Class()->Cost_Of(House);
	if (IsActive && Tag && destroyer) Tag->Spring(TEVENT_ATTACKED, this);
	if (IsActive && Tag && destroyer) Tag->Spring(TEVENT_DISCOVERED, this);
	if (IsActive && Fetch_RTTI() != RTTI_UNIT) {
		if (IsActive && Tag && destroyer) Tag->Spring(TEVENT_DESTROYED, this);
		if (IsActive && Tag) Tag->Spring(TEVENT_DESTROYED_ANY, this);
		if (IsActive && Tag) Tag->Spring(TEVENT_DESTROYED_ANY_X, this);
	}
	if (!Techno_Type_Class()->DontScore) {
		if (destroyer != NULL) {
			const bool alliedKill = destroyer->House->Is_Ally(this);
			if (alliedKill) {
				points = 0;
			} else if (Veterancy.Is_Veteran()) {
				points += points;
			} else if (Veterancy.Is_Elite()) {
				points *= 3;
			}
			if (destroyer->InOpenToppedTransport && destroyer->Transporter != NULL && destroyer->Transporter->Techno_Type_Class()->IsTrainable) {
				destroyer->Transporter->Veterancy.Made_A_Kill(destroyer->Transporter->Techno_Type_Class()->Cost_Of(House), points);
			} else if (destroyer->Techno_Type_Class()->IsTrainable) {
				destroyer->Veterancy.Made_A_Kill(destroyer->Techno_Type_Class()->Cost_Of(House), points);
			} else if (destroyer->Techno_Type_Class()->MissileSpawn) {
				if (destroyer->SpawnOwner != NULL && destroyer->SpawnOwner->Techno_Type_Class()->IsTrainable) {
					destroyer->SpawnOwner->Veterancy.Made_A_Kill(destroyer->SpawnOwner->Techno_Type_Class()->Cost_Of(House), points);
				}
			} else if (destroyer->CanOccupyFire() && destroyer->Fetch_RTTI() == RTTI_BUILDING) {
				BuildingClass * building = (BuildingClass *)((destroyer->Fetch_RTTI() == RTTI_BUILDING) ? destroyer : NULL);
				InfantryClass * occupant = building->Occupants[building->FiringOccupantIndex];
				occupant->Veterancy.Made_A_Kill(occupant->Class->Cost_Of(House), points);
			}
			House->WhoLastHurtMe = destroyer->Owner();
			destroyer->House->PointTotal += points;
		}
		switch (Fetch_RTTI()) {
			case RTTI_BUILDING:
				if (!Techno_Type_Class()->IsInsignificant) {
					if (((BuildingClass *)this)->WhoLastHurtMe != HOUSE_NONE) {
						House->BuildingsLost++;
					}
					if (destroyer != NULL && !Techno_Type_Class()->DontScore) {
						destroyer->House->DestroyedBuildings.Increment_Unit_Total(((BuildingClass *)this)->Class->HeapID);
						destroyer->House->BuildingsKilled[Owner()]++;
					}
					if (Map.Is_Player_Names()) {
						Map.Redraw_Radar(false);
					}
				}
				break;
			case RTTI_AIRCRAFT:
				if (destroyer != NULL && !Techno_Type_Class()->DontScore) {
					destroyer->House->DestroyedAircraft.Increment_Unit_Total(((AircraftClass *)this)->Class->HeapID);
					total_recorded++;
				}
			case RTTI_INFANTRY:
				if (destroyer != NULL && !total_recorded && !Techno_Type_Class()->DontScore) {
					destroyer->House->DestroyedInfantry.Increment_Unit_Total(((InfantryClass *)this)->Class->HeapID);
					total_recorded++;
				}
			case RTTI_UNIT:
				if (destroyer != NULL && !total_recorded && !Techno_Type_Class()->DontScore) {
					destroyer->House->DestroyedUnits.Increment_Unit_Total(((UnitClass *)this)->Class->HeapID);
					total_recorded++;
				}
				House->UnitsLost++;
				if (destroyer != NULL && !Techno_Type_Class()->DontScore) {
					destroyer->House->UnitsKilled[Owner()]++;
				}
				if (Map.Is_Player_Names()) {
					Map.Redraw_Radar(false);
				}
				break;
			default:
				break;
		}
	}
#endif
}


// FUNCTION: GAMEMD 0x00703230
void TechnoClass::Record_The_Kill(HouseClass * source)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeDeath death{*this,nullptr,source};
	DeathSettlement::Resolve(death,DeathSettlement::Path::House);
#else
	int total_recorded = 0;
	int points = Techno_Type_Class()->Cost_Of(House);
	if (IsActive && Tag && source) Tag->Spring(TEVENT_ATTACKED, this);
	if (IsActive && Tag && source) Tag->Spring(TEVENT_DISCOVERED, this);
	if (IsActive && Fetch_RTTI() != RTTI_UNIT) {
		if (IsActive && Tag && source) Tag->Spring(TEVENT_DESTROYED, this);
		if (IsActive && Tag) Tag->Spring(TEVENT_DESTROYED_ANY, this);
		if (IsActive && Tag) Tag->Spring(TEVENT_DESTROYED_ANY_X, this);
	}
	if (source != NULL) {
		if (source->Is_Ally(this)) {
			points = 0;
		} else if (Veterancy.Is_Veteran()) {
			points += points;
		} else if (Veterancy.Is_Elite()) {
			points *= 3;
		}
		House->WhoLastHurtMe = source->HeapID;
		source->PointTotal += points;
	}
	switch (Fetch_RTTI()) {
		case RTTI_BUILDING:
			if (!Techno_Type_Class()->IsInsignificant) {
				if (((BuildingClass *)this)->WhoLastHurtMe != HOUSE_NONE) {
					House->BuildingsLost++;
				}
				if (source != NULL) {
					if (!Techno_Type_Class()->DontScore) {
						source->DestroyedBuildings.Increment_Unit_Total(((BuildingClass *)this)->Class->HeapID);
						source->BuildingsKilled[Owner()]++;
					}
				}
				if (Map.Is_Player_Names()) {
					Map.Redraw_Radar(false);
				}
			}
			break;
		case RTTI_AIRCRAFT:
			if (source != NULL && !Techno_Type_Class()->DontScore) {
				source->DestroyedAircraft.Increment_Unit_Total(((AircraftClass *)this)->Class->HeapID);
				total_recorded++;
			}
		case RTTI_INFANTRY:
			if (source != NULL && !total_recorded && !Techno_Type_Class()->DontScore) {
				source->DestroyedInfantry.Increment_Unit_Total(((InfantryClass *)this)->Class->HeapID);
				total_recorded++;
			}
		case RTTI_UNIT:
			if (source != NULL && !total_recorded && !Techno_Type_Class()->DontScore) {
				source->DestroyedUnits.Increment_Unit_Total(((UnitClass *)this)->Class->HeapID);
				total_recorded++;
			}
			House->UnitsLost++;
			if (source != NULL && !Techno_Type_Class()->DontScore) {
				source->UnitsKilled[Owner()]++;
			}
			if (Map.Is_Player_Names()) {
				Map.Redraw_Radar(false);
			}
			break;
		default:
			break;
	}
#endif
}

// FUNCTION: GAMEMD 0x00703590
Cell TechnoClass::Nearby_Location(TechnoClass const * techno) const
{
	SpeedType speed = Techno_Type_Class()->Speed;
	if (speed == SPEED_WINGED) {
		speed = SPEED_TRACK;
	}
	Cell cell;
	if (techno != NULL) {
		cell = techno->Center_Coord().As_Cell();
	} else {
		cell = Center_Coord().As_Cell();
	}
	MZoneType mzone = Techno_Type_Class()->MZone;
	int zone = mzone != MZONE_NONE ? Map.Get_Cell_Zone(&cell, mzone, IsOnBridge) : -1;
	return(Map.Nearby_Location(cell, speed, zone, mzone, IsOnBridge));
}

// FUNCTION: GAMEMD 0x007036C0
void TechnoClass::Do_Uncloak(bool silent)
{
	if (Cloak == CLOAKED || Cloak == CLOAKING) {
		Cloak = UNCLOAKING;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		CloakingDevice.Set_Stage(Techno_Type_Class()->Cloaking_Stages() - 1);
#else
		CloakingDevice.Set_Stage(Rule->CloakingStages - 1);
#endif
		CloakingDevice.Set_Rate(Techno_Type_Class()->CloakingSpeed);
		CloakingDevice.Set_Step(-1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Modules::cloakActive && !IsInLimbo && IsActive) {
			const int index=GameExtensions::Modules::CloakAnimation(*TClass,false);
			if (index>=0) new AnimClass(AnimTypes[index],PositionCoord);
		}
#endif
		if (!silent) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			VocClass::PlayAt(Techno_Type_Class()->Cloaking_Sound(true), PositionCoord);
#else
			VocClass::PlayAt(Rule->CloakSound, PositionCoord);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x00703770
void TechnoClass::Do_Cloak(bool silent)
{
	if (Cloak == UNCLOAKED || Cloak == UNCLOAKING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::View::DetachForCloak(*this);
#else
		Detach_All(false);
#endif
		Cloak = CLOAKING;
		CloakingDevice.Set_Stage(0);
		CloakingDevice.Set_Rate(Techno_Type_Class()->CloakingSpeed);
		CloakingDevice.Set_Step(1);
		if (!silent) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			VocClass::PlayAt(Techno_Type_Class()->Cloaking_Sound(false), PositionCoord);
#else
			VocClass::PlayAt(Rule->CloakSound, PositionCoord);
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsSelected && House != PlayerPtr && !YR::View::SharesCloak(*this)) {
#else
		if (House != PlayerPtr && IsSelected) {
#endif
			Unselect();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Modules::cloakActive && !IsInLimbo && IsActive) {
			const int index=GameExtensions::Modules::CloakAnimation(*TClass,true);
			if (index>=0) new AnimClass(AnimTypes[index],PositionCoord);
			if (Is_Foot() && GameExtensions::Modules::CloakFlag(*TClass,YR_HIDE_EJECT)) {
				auto* parasite=static_cast<FootClass*>(this)->ParasiteEatingMe;
				if (parasite && parasite->ParasiteImUsing && parasite->ParasiteImUsing->Victim==this)
					parasite->ParasiteImUsing->ExitUnit();
			}
		}
#endif
	}
}

// FUNCTION: GAMEMD 0x00703850
void TechnoClass::Do_Shimmer(void)
{
	Do_Uncloak();
}

// FUNCTION: GAMEMD 0x00703860
VisualType TechnoClass::Visual_Character(bool raw, HouseClass const * house) const
{
	if (Techno_Type_Class()->IsInvisible && IsOwnedByPlayer) return(VISUAL_NORMAL);
	if (Techno_Type_Class()->IsInvisible && !IsOwnedByPlayer && !Debug_Map) return(VISUAL_HIDDEN);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Sea::enabled && !Debug_Map && GameExtensions::Sea::Submerged(*this)) {
		if (!raw && (!GameExtensions::Sea::unified || !house) &&
			(!MainWindow || YR::View::SharesCloak(*this))) return VISUAL_SHADOWY;
		return GameExtensions::Sea::Visible(*this,house ? house : PlayerPtr) ? VISUAL_SHADOWY : VISUAL_HIDDEN;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Sea::Unified(*this)) return VISUAL_NORMAL;
	// Raw sight/targeting and explicit viewers must never use local art.
	if (!raw && !house && Cloak==UNCLOAKED && !Debug_Map && GameExtensions::Battle::Enabled(YR_B_DEFAULT_VISUAL))
		return VisualType(GameExtensions::Battle::DefaultVisual(*this));
#endif
	if (Cloak == UNCLOAKED || Debug_Map || Fetch_RTTI() == RTTI_BUILDING) return(VISUAL_NORMAL);
	if (Cloak == CLOAKED) {
		if (raw && house != NULL && Map[PositionCoord.As_Cell()].Is_Sensed(house->HeapID)) return(VISUAL_SHADOWY);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!raw && (!MainWindow || YR::View::SharesCloak(*this) ||
			(PlayerPtr && Map[PositionCoord.As_Cell()].Is_Sensed(PlayerPtr->HeapID)))) return(VISUAL_SHADOWY);
#else
		if (!raw && !MainWindow) return(VISUAL_SHADOWY);
		if (!raw && IsOwnedByPlayer) return(VISUAL_SHADOWY);
		if (!raw && Map[PositionCoord.As_Cell()].Is_Sensed(PlayerPtr->HeapID)) return(VISUAL_SHADOWY);
		if (!raw && (Session.Type != GAME_NORMAL && House != NULL && PlayerPtr != NULL && PlayerPtr->Is_Ally(House) && House->Is_Ally(PlayerPtr))) return(VISUAL_SHADOWY);
#endif
		return(VISUAL_HIDDEN);
	}
	int stage = CloakingDevice.Fetch_Stage();
	if (stage <= 0) {
		return(VISUAL_NORMAL);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	stage = int(double(stage) / Techno_Type_Class()->Cloaking_Stages() * 256);
#else
	stage = double(stage) / Rule->CloakingStages * 256;
#endif
	if (stage < 0x0040) return(VISUAL_INDISTINCT);
	if (stage < 0x0080) return(VISUAL_DARKEN);
	if (stage < 0x00C0) return(VISUAL_SHADOWY);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!raw && YR::View::SharesCloak(*this)) return(VISUAL_SHADOWY);
#else
	if (!raw && IsOwnedByPlayer) return(VISUAL_SHADOWY);
#endif
	if (stage < 0x00FF) return(VISUAL_RIPPLE);
	return(VISUAL_HIDDEN);
}

// FUNCTION: GAMEMD 0x00703B10
bool TechnoClass::Is_Z_Fudge_Bridge(void) const
{
	Cell cell = Get_Cell();
	CellClass * cptr = &Map[cell];

	if (cptr != NULL && !IsOnBridge) {
		CellClass * south = &Map[Adjacent_Cell(cell, FACING_S)];
		CellClass * north = &Map[Adjacent_Cell(cell, FACING_N)];
		CellClass * east = &Map[Adjacent_Cell(cell, FACING_E)];
		CellClass * west = &Map[Adjacent_Cell(cell, FACING_W)];

		if (cptr->IsUnderBridge ||
			(south != NULL && south->IsUnderBridge && south->IsBridgeEastWest) ||
			(west != NULL && west->IsUnderBridge && !west->IsBridgeEastWest) ||
			(east != NULL && east->IsUnderBridge && !east->IsBridgeEastWest) ||
			(north != NULL && north->IsUnderBridge && north->IsBridgeEastWest)) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00703CC0
bool TechnoClass::Was_Z_Fudge_Bridge(void) const
{
	Cell cell = Get_Cell();
	CellClass * cptr = &Map[cell];

	if (cptr != NULL && !IsOnBridge) {
		CellClass * south = &Map[Adjacent_Cell(cell, FACING_S)];
		CellClass * north = &Map[Adjacent_Cell(cell, FACING_N)];
		CellClass * east = &Map[Adjacent_Cell(cell, FACING_E)];
		CellClass * west = &Map[Adjacent_Cell(cell, FACING_W)];

		if (cptr->WasUnderBridge ||
			(south != NULL && south->WasUnderBridge && south->IsBridgeEastWest) ||
			(west != NULL && west->WasUnderBridge && !west->IsBridgeEastWest) ||
			(east != NULL && east->WasUnderBridge && !east->IsBridgeEastWest) ||
			(north != NULL && north->WasUnderBridge && north->IsBridgeEastWest)) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00703E70
int TechnoClass::Get_Z_Fudge_Column(void) const
{
	Cell cell = Get_Cell();
	int fudge = 0;
	CellClass * cptr = &Map[cell];

	if (cptr != NULL && (Is_Z_Fudge_Bridge() || Was_Z_Fudge_Bridge())) {
		CellClass * south = &Map[Adjacent_Cell(cell, FACING_S)];
		CellClass * east = &Map[Adjacent_Cell(cell, FACING_E)];
		CellClass * south_east = &Map[Adjacent_Cell(cell, FACING_SE)];

		if (south != NULL && east != NULL && south_east != NULL) {
			if (south->ITType != (IsometricTileType)0xFFFF && south->ITType != (IsometricTileType)0xFF) {
				int tile = south->ITType - IsometricTileTypeClass::BridgeSet + 1;
				if (tile >= 7 && tile <= 16) {
					fudge = 1;
				}
			}
			if (east->ITType != (IsometricTileType)0xFFFF && east->ITType != (IsometricTileType)0xFF) {
				int tile = east->ITType - IsometricTileTypeClass::BridgeSet + 1;
				if (tile >= 7 && tile <= 16) {
					fudge = 1;
				}
			}
			if (south_east->ITType != (IsometricTileType)0xFFFF && south_east->ITType != (IsometricTileType)0xFF) {
				int tile = south_east->ITType - IsometricTileTypeClass::BridgeSet + 1;
				if (tile >= 7 && tile <= 16) {
					fudge++;
				}
			}
		}
	}
	return(fudge);
}

// FUNCTION: GAMEMD 0x00704000
int TechnoClass::Get_Z_Fudge_Tunnel(void) const
{
	int fudge = 0;
	Cell cell = PositionCell;

	if (!IsOnBridge) {
		CellClass * north = &Map[Adjacent_Cell(cell, DIR_N)];
		CellClass * west = &Map[Adjacent_Cell(cell, DIR_W)];
		Cell tuncell = CELL_NONE;
		CellClass * own = &Map[cell];

		if (north != NULL && west != NULL) {
			if (own->Has_Tunnel()) {
				tuncell = own->Fetch_CellID();
			} else if (north->Has_Tunnel()) {
				tuncell = north->Fetch_CellID();
			} else if (west->Has_Tunnel()) {
				tuncell = west->Fetch_CellID();
			}

			if (tuncell != CELL_NONE) {
				north = &Map[Adjacent_Cell(tuncell, DIR_N)];
				west = &Map[Adjacent_Cell(tuncell, DIR_W)];

				if (north != NULL && west != NULL) {
					north = &Map[Adjacent_Cell(north->Fetch_CellID(), DIR_N)];
					west = &Map[Adjacent_Cell(west->Fetch_CellID(), DIR_W)];

					if (north != NULL && west != NULL) {
						if (west->Has_Tunnel() || north->Has_Tunnel()) {
							fudge = 1;
						}
					}
				}
			}
		}
	}
	return(fudge);
}

// FUNCTION: GAMEMD 0x00704240
int TechnoClass::Get_Z_Fudge_Cliff(void) const
{
	int fudge = 0;
	Cell cell = Get_Cell();
	CellClass * cptr = &Map[cell];

	if (!IsOnBridge) {
		CellClass * south_east = &Map[Adjacent_Cell(Get_Cell(), FACING_SE)];
		if (south_east != NULL) {
			if (south_east->Height - cptr->Height >= 4) {
				fudge = 2;
			}
			south_east = &Map[Adjacent_Cell(south_east->Fetch_CellID(), FACING_SE)];
			if (south_east != NULL) {
				if (south_east->Height - cptr->Height >= 4) {
					fudge = 1;
				}
			}
		}
	}
	return(fudge);
}

// FUNCTION: GAMEMD 0x00704350
int TechnoClass::Get_Z_Adjust(void) const
{
	CellClass *cptrs[3];
	int width;
	int height;
	static int _techno_zadj_ramp1 = -1;
	static int _techno_zadj_ramp2 = -1;
	static int _techno_zadj_rock = 3;
	const int visualHeight = Get_Height();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI == RTTI_UNIT) {
		// Add before projection (the conversion has a break at 728).
		// The last visible water row can already own the -1 plane.
		// Use the same -2 bias as flat foreground art in CellClass.
		if (const int depth = YR::Display::HullOffset(static_cast<const UnitClass &>(*this)))
			return -TacticalMap->Z_Lepton_To_Pixel(visualHeight + depth) - 2;
	}
#endif
	int z = -TacticalMap->Z_Lepton_To_Pixel(visualHeight);
	int zadjust2 = z;
	int zadjust = z;
	Cell cell = PositionCell;
	CellClass *cptr = &Map[cell];
	if (RTTI == RTTI_UNIT) {
		UnitClass const *unit = static_cast<UnitClass const *>(this);
		if (unit->IsTethered) {
			BuildingClass *building = (BuildingClass *)unit->FUN_0065AD40(0);
			if (building && building->RTTI == RTTI_BUILDING && building->Get_Mission() == MISSION_UNLOAD) {
				return zadjust2 - 3;
			}
		}
		if (unit->Class->Harvester) {
			BuildingClass *building = Get_Cell_Ptr()->Cell_Building();
			if (building != 0 && building->Class->IsRefinery) {
				return zadjust2 - 14;
			}
		}
	}
	if (cptr->Ramp) {
		CellClass *cell_s = &Map[Adjacent_Cell(cell, FACING_S)];
		CellClass *cell_e = &Map[Adjacent_Cell(cell, FACING_E)];
		CellClass *cell_se = &Map[Adjacent_Cell(cell, FACING_SE)];
		if (cell_s != 0 && cell_e != 0 && cell_se != 0) {
			bool rock = false;
			if (cell_s->Overlay != -1) {
				if (Overlay_Is_Rock(cell_s->Overlay)) {
					rock = true;
				}
			} else if (cell_e->Overlay != -1) {
				if (Overlay_Is_Rock(cell_e->Overlay)) {
					rock = true;
				}
			} else if (cell_se->Overlay != -1) {
				if (Overlay_Is_Rock(cell_se->Overlay)) {
					rock = true;
				}
			}
			if (rock) {
				return _techno_zadj_rock + zadjust2 - 1;
			}
		}
	}
	const auto direction = PrimaryFacing.Current().As_Dir8();
#if defined(YR_X64_DX11)
	// The two native ramp biases are both -1. After the rock test
	// only an unobscured cardinal view can use the taller tile bias.
	if (cptr->IsOvershadowed || cptr->Ramp ||
		(direction != FACING_N && direction != FACING_S && direction != FACING_E && direction != FACING_W))
		return zadjust - 1;
#endif
	CellClass *ahead_right = &Map[Adjacent_Cell(cell, Facing_Add(direction, FACING_45))];
	CellClass *ahead_left = &Map[Adjacent_Cell(cell, Facing_Sub(direction, FACING_45))];
	CellClass *ahead = &Map[Adjacent_Cell(cell, Facing_Add(direction, FACING_0))];
	CellClass *behind = &Map[Adjacent_Cell(cell, Facing_Sub(direction, FACING_180))];
	CellClass *behind_right = &Map[Adjacent_Cell(cell, Facing_Add(direction, FACING_135))];
	CellClass *behind_left = &Map[Adjacent_Cell(cell, Facing_Sub(direction, FACING_135))];
	bool ramp = false;
	if (ahead_right != 0 && ahead_left != 0 && ahead != 0) {
		if (ahead_right->Ramp == 0 && ahead_left->Ramp == 0 && ahead->Ramp == 0) {
			if (behind != 0 && behind_right != 0 && behind_left != 0) {
				if (behind->Ramp == 0 && behind_right->Ramp == 0 && behind_left->Ramp == 0) {
					if (cptr->Ramp) {
						return zadjust + _techno_zadj_ramp1;
					}
					if (direction == FACING_W || direction == FACING_N) {
						cptrs[0] = behind;
						cptrs[1] = behind_right;
						cptrs[2] = behind_left;
					} else if (direction == FACING_S || direction == FACING_E) {
						cptrs[0] = ahead_right;
						cptrs[1] = ahead_left;
						cptrs[2] = ahead;
					} else {
						return zadjust - 1;
					}
					if (cptr->IsOvershadowed) {
						return zadjust - 1;
					}
					for (int i = 0; i < 3; i++) {
						if (cptrs[i]->IsOvershadowed) {
							return zadjust - 1;
						}
					}
					for (int j = 0; j < 3; j++) {
						IsometricTileType ittype = cptrs[j]->ITType;
						int subtile;
						IsometricTileTypeClass *iptr;
#if defined(YR_X64_DX11)
						// An empty edge cell uses the theater's clear tile. A
						// missing theater, invalid index or failed TMP lookup has
						// no extra height. Never reuse a previous neighbor's size.
						const bool empty = ittype == ISOTILE_NONE || ittype == ISOTILE_NONE_LEGACY;
						const auto tile = empty ? TILE_CLEAR : ittype;
						if (unsigned(tile) >= unsigned(IsometricTileTypes.Count())) continue;
						iptr = IsometricTileTypes[tile];
						subtile = empty ? 0 : cptrs[j]->SubTile;
						if (!iptr || !iptr->Get_Tile_Pixel_Dimensions(subtile, width, height)) continue;
#else
						if (ittype == ISOTILE_NONE || ittype == ISOTILE_NONE_LEGACY) {
							iptr = IsometricTileTypes[TILE_CLEAR];
							subtile = 0;
						} else {
							iptr = IsometricTileTypes[ittype];
							subtile = cptrs[j]->SubTile;
						}
						iptr->Get_Tile_Pixel_Dimensions(subtile, width, height);
#endif
						if (height > 36) {
							return zadjust - 2;
						}
					}
					return zadjust - 1;
				} else {
					ramp = true;
				}
			}
		} else {
			ramp = true;
		}
	}
	if (ramp) {
		return _techno_zadj_ramp2 + zadjust;
	}
	return zadjust - 1;
}

#if defined(YR_X64_DX11)
YR::ECS::OrderLink YR::Display::ProjectOrderLink(const Coord& start, const Coord& end, int pixel)
{
	Point2D a, b;
	TacticalMap->Coord_To_Pixel(start, a);
	TacticalMap->Coord_To_Pixel(end, b);
	return {{a.X, a.Y}, {b.X, b.Y}, pixel, pixel};
}

void YR::Display::SubmitOrderLink(const ECS::OrderLink& link, DSurface& target, const Rect& clip)
{
	const auto draw = [&](int y, int pins, int ink, int offset) {
		Point2D a(link.start.x, link.start.y + clip.Y + y);
		Point2D b(link.end.x, link.end.y + clip.Y + y);
		target.Fill_Rect(Intersect(clip, Rect(a.X - 2, a.Y - 2, 3, 3)), pins);
		target.Fill_Rect(Intersect(clip, Rect(b.X - 2, b.Y - 2, 3, 3)), pins);
		if (!Clip_Line_To_Rect(a, b, clip)) return;
		if (offset < 0) target.Draw_Line(a, b, ink);
		else target.Draw_Masked_Dashed_Line(a, b, ink, DAT_00843128, offset, false);
	};
	if (link.shadow >= 0) draw(1, link.shadow, link.shadow, -1);
	draw(0, link.pins, link.ink, link.offset);
}
#endif

// FUNCTION: GAMEMD 0x007049C0
void TechnoClass::FUN_007049C0(Coord start, Coord end, RGBClass color, unsigned char a, unsigned char b) const
{
#if defined(YR_X64_DX11)
	auto link = YR::Display::ProjectOrderLink(start, end, DSurface::Build_Hicolor_Pixel(color));
	if (b) link.shadow = NormalDrawer->Convert_Pixel(0);
	if (a) link.offset = (0x7FFFFFFF - Frame) % 15;
	YR::Display::SubmitOrderLink(link, *CompositeSurface, TacticalRect);
#else
	Point2D start_point;
	Point2D end_point;
	TacticalMap->Coord_To_Pixel(start, start_point);
	TacticalMap->Coord_To_Pixel(end, end_point);
	start_point.Y += TacticalRect.Y;
	end_point.Y += TacticalRect.Y;
	Point2D shadow_start = start_point;
	shadow_start.Y += 1;
	Point2D shadow_end = end_point;
	shadow_end.Y += 1;
	char shadow = b;
	if (shadow) {
		int black = NormalDrawer->Convert_Pixel(0);
		CompositeSurface->Fill_Rect(Intersect(TacticalRect, Moved_Rect(Rect(-2, -2, 3, 3), shadow_start)), black);
		black = NormalDrawer->Convert_Pixel(0);
		CompositeSurface->Fill_Rect(Intersect(TacticalRect, Moved_Rect(Rect(-2, -2, 3, 3), shadow_end)), black);
	}
	Rect clip = TacticalRect;
	if (shadow && Clip_Line_To_Rect(shadow_start, shadow_end, clip)) {
		CompositeSurface->Draw_Line(shadow_start, shadow_end, NormalDrawer->Convert_Pixel(0));
	}
	int pixel = ((color.Get_Red() >> DSurface::RedLeft) << DSurface::RedRight) | ((color.Get_Blue() >> DSurface::BlueLeft) << DSurface::BlueRight) | ((color.Get_Green() >> DSurface::GreenLeft) << DSurface::GreenRight);
	CompositeSurface->Fill_Rect(Intersect(TacticalRect, Moved_Rect(Rect(-2, -2, 3, 3), start_point)), pixel);
	CompositeSurface->Fill_Rect(Intersect(TacticalRect, Moved_Rect(Rect(-2, -2, 3, 3), end_point)), pixel);
	if (a) {
		int offset = (0x7FFFFFFF - Frame) % 15;
		if (Clip_Line_To_Rect(start_point, end_point, clip)) {
			CompositeSurface->Draw_Masked_Dashed_Line(start_point, end_point, pixel, DAT_00843128, offset, false);
		}
	} else {
		if (Clip_Line_To_Rect(start_point, end_point, clip)) {
			CompositeSurface->Draw_Line(start_point, end_point, pixel);
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00704E40
void TechnoClass::Draw_A_Link_To(Coord src, Coord dst, RGBClass color)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Display::SubmitMindLink({{src.X, src.Y, src.Z}, {dst.X, dst.Y, dst.Z},
		{color.Get_Red(), color.Get_Green(), color.Get_Blue()},
		TacticalMap->TacPixelX, TacticalMap->TacPixelY, unsigned(timeGetTime() >> 4)},
		*CompositeSurface, TacticalRect);
#else
	RGBClass segment_color;
	RGBClass white(255, 255, 255);
	Point2D from;
	Point2D to;
	TacticalMap->Coord_To_Pixel(src, from);
	TacticalMap->Coord_To_Pixel(dst, to);
	from.Y += TacticalRect.Y;
	to.Y += TacticalRect.Y;
	int pixel = DSurface::Build_Hicolor_Pixel(color.Get_Red(), color.Get_Green(), color.Get_Blue());
	CompositeSurface->Fill_Rect(Intersect(TacticalRect, Moved_Rect(Rect(-2, -2, 3, 3), from)), pixel);
	CompositeSurface->Fill_Rect(Intersect(TacticalRect, Moved_Rect(Rect(-2, -2, 3, 3), to)), pixel);
	Rect clip = TacticalRect;
	unsigned time = timeGetTime() >> 4;
	int i = 1;
	int inverse = 31;
	Coord previous = src;
	Coord next;
	while (i <= 32) {
		int weighted_x = src.X * inverse + dst.X * i;
		next.X = weighted_x / 32;
		int weighted_y = src.Y * inverse + dst.Y * i;
		next.Y = weighted_y / 32;
		int weighted_z = src.Z * inverse + dst.Z * i;
		next.Z = weighted_z / 32;
		double t = i;
		t -= 16.0;
		t /= 16.0;
		double height = -t * t;
		height += 1.0;
		next.Z += height * 512.0;
		TacticalMap->Coord_To_Pixel(previous, from);
		TacticalMap->Coord_To_Pixel(next, to);
		from.Y += TacticalRect.Y;
		to.Y += TacticalRect.Y;
		if (Clip_Line_To_Rect(from, to, clip)) {
			segment_color = color;
			unsigned phase = ((i - time) * 8) & 0x1F8;
			if (phase <= 248 && phase != 0) {
				segment_color.Adjust(phase, white);
			}
			CompositeSurface->Draw_Line(from, to, DSurface::Build_Hicolor_Pixel(segment_color));
		}
		i++;
		inverse--;
		previous = next;
	}
#endif
}

// FUNCTION: GAMEMD 0x00705270
void TechnoClass::Draw_Shaded_Line(Coord src, Coord dst, RGBClass color, unsigned char shadow)
{
	RGBClass mixed;
	Point2D start_point;
	Point2D end_point;
	TacticalMap->Coord_To_Pixel(src, start_point);
	TacticalMap->Coord_To_Pixel(dst, end_point);
	start_point.Y += TacticalRect.Y;
	end_point.Y += TacticalRect.Y;
	int pixel = DSurface::Build_Hicolor_Pixel(color);
	int black = DSurface::Build_Hicolor_Pixel(BlackColor);
	Point2D shadow_start = start_point;
	shadow_start.Y += 1;
	Point2D shadow_end = end_point;
	shadow_end.Y += 1;
	if (shadow) {
		CompositeSurface->Fill_Rect(Intersect(TacticalRect, Rect(-2, -2, 3, 3) + shadow_start), pixel);
		CompositeSurface->Fill_Rect(Intersect(TacticalRect, Rect(-2, -2, 3, 3) + shadow_end), black);
	}
	Rect clip = TacticalRect;
	if (shadow && Clip_Line_To_Rect(shadow_start, shadow_end, clip)) {
		CompositeSurface->Draw_Line(shadow_start, shadow_end, NormalDrawer->Convert_Pixel(0));
	}
	CompositeSurface->Fill_Rect(Intersect(TacticalRect, Target_Laser_Rect(start_point)), black);
	CompositeSurface->Fill_Rect(Intersect(TacticalRect, Target_Laser_Rect(end_point)), pixel);
	Coord current = src;
	Coord next;
	int step = 1;
	int inverse = 63;
	while (step <= 64) {
		next.X = (src.X * inverse + dst.X * step) / 64;
		next.Y = (src.Y * inverse + dst.Y * step) / 64;
		next.Z = (src.Z * inverse + dst.Z * step) / 64;
		TacticalMap->Coord_To_Pixel(current, start_point);
		TacticalMap->Coord_To_Pixel(next, end_point);
		start_point.Y += TacticalRect.Y;
		end_point.Y += TacticalRect.Y;
		if (Clip_Line_To_Rect(start_point, end_point, clip)) {
			mixed = color;
			mixed.Adjust(MIN(inverse * 4, 254), BlackColor);
			CompositeSurface->Draw_Line(start_point, end_point, DSurface::Build_Hicolor_Pixel(mixed));
		}
		current = next;
		step++;
		inverse--;
	}
}

// FUNCTION: GAMEMD 0x00705860
void TechnoClass::FUN_00705860(Coord start, Coord end)
{
	Point2D start_point;
	Point2D end_point;

	TacticalMap->Coord_To_Pixel(start, start_point);
	TacticalMap->Coord_To_Pixel(end, end_point);

	int start_height = -32 - Tactical::Z_Lepton_To_Pixel(start.Z);
	int end_height = -32 - Tactical::Z_Lepton_To_Pixel(end.Z);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the whole designator line in front of the higher endpoint.
	start_height=end_height=MIN(start_height,end_height);
#else
	int dx = abs(end_point.X - start_point.X);
	int dy = abs(end_point.Y - start_point.Y);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto * surface = dynamic_cast<DSurface *>(LogicalSurface);
	if (!surface || surface->Bytes_Per_Pixel() != 2) return;
#else
	if (!LogicalSurface->Is_Direct_Draw()) {
		return;
	}

	DSurface * surface = static_cast<DSurface *>(LogicalSurface);
#endif
	int r = NonCriticalRandomNumber(190, 270);
	RGBClass color;
	if (r > 255) {
		color.Set_Red(255);
		color.Set_Green((r - 256) * 110 / 14);
		color.Set_Blue((r - 256) * 30 / 14);
	} else {
		color.Set_Red(r);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int rgb = -1;
	if (GameExtensions::Battle::Enabled(YR_B_AIR_DRAW)) {
		const AirstrikeClass* const strike = Airstrike;
		const auto* const victim = strike ? strike->Target : nullptr;
#if defined(YR_X64_DX11)
		// Revalidate the target as well as the emitter after the tint callback.
		const YR::Display::LinkQuery query;
		const auto* const owner = House;
		const auto position = PositionCoord;
		const auto targetPosition = victim ? victim->PositionCoord : COORD_NONE;
		const auto* const building = victim && victim->RTTI == RTTI_BUILDING ?
			static_cast<const BuildingClass*>(victim) : nullptr;
		const auto* const targetOwner = building ? building->House : nullptr;
		const auto clip = TacticalRect;
#endif
		rgb = GameExtensions::Battle::Special::Color(*this,5,-1,victim);
#if defined(YR_X64_DX11)
		if (!query.Current() || LogicalSurface != surface || TacticalRect != clip ||
			House != owner || PositionCoord != position || Airstrike != strike ||
			(strike && (strike->Owner != this || strike->Target != victim)) ||
			(victim && victim->PositionCoord != targetPosition) || (building && building->House != targetOwner)) return;
#endif
	}
	if (rgb>=0) {
		// Reuse the native local flicker sample. No simulation draw.
		const auto tint=[r](int channel){ return MIN(255,(channel*r+127)/255); };
		color.Set_Red(tint((rgb>>16)&255));
		color.Set_Green(tint((rgb>>8)&255));
		color.Set_Blue(tint(rgb&255));
	}
	YR::Display::SubmitAirstrikeLink({{start_point.X, start_point.Y}, {end_point.X, end_point.Y},
		{color.Get_Red(), color.Get_Green(), color.Get_Blue()}, start_height, rgb >= 0},
		*surface, TacticalRect);
#else
	if (end_point.Y < start_point.Y) {
		int pixel = DSurface::Build_Hicolor_Pixel(255, 0, 0);
		Point2D start_cross;
		Point2D end_cross;
		start_cross.X = end_point.X - 2;
		start_cross.Y = end_point.Y + 1;
		end_cross.X = end_point.X + 1;
		end_cross.Y = end_point.Y + 1;
		surface->Draw_Line(start_cross, end_cross, pixel);
		start_cross.X = end_point.X - 2;
		start_cross.Y = end_point.Y;
		end_cross.X = end_point.X + 1;
		end_cross.Y = end_point.Y;
		surface->Draw_Line(start_cross, end_cross, pixel);
		start_cross.X = end_point.X - 1;
		start_cross.Y = end_point.Y - 1;
		end_cross.X = end_point.X - 1;
		end_cross.Y = end_point.Y + 2;
		surface->Draw_Line(start_cross, end_cross, pixel);
		start_cross.X = end_point.X;
		start_cross.Y = end_point.Y - 1;
		end_cross.X = end_point.X;
		end_cross.Y = end_point.Y + 2;
		surface->Draw_Line(start_cross, end_cross, pixel);
	}

	Point2D delta(end_point.X - start_point.X, end_point.Y - start_point.Y);
	int dH = end_height - start_height;
	int weight = 100;
	Point2D previous = start_point;
	Point2D current;
	Point2D a;
	Point2D b;
	for (int step = 1; step <= 4; weight -= 25, step++) {
		current.X = start_point.X + (delta.X * step) / 4;
		current.Y = start_point.Y + (delta.Y * step) / 4;
		int height = start_height + (dH * step) / 4;

		surface->Draw_Trail_Line(TacticalRect, previous, current, color, 255 - ((step - 1) * 255) / 4, start_height, height);

		if (dx > dy) {
			a.X = previous.X;
			a.Y = previous.Y + 1;
			b.X = current.X;
			b.Y = current.Y + 1;
			surface->Draw_Trail_Line(TacticalRect, a, b, color, weight, start_height, height);
			a.X = previous.X;
			a.Y = previous.Y - 1;
			b.X = current.X;
			b.Y = current.Y - 1;
			surface->Draw_Trail_Line(TacticalRect, a, b, color, weight, start_height, height);
		} else {
			a.X = previous.X + 1;
			a.Y = previous.Y;
			b.X = current.X + 1;
			b.Y = current.Y;
			surface->Draw_Trail_Line(TacticalRect, a, b, color, weight, start_height, height);
			a.X = previous.X - 1;
			a.Y = previous.Y;
			b.X = current.X - 1;
			b.Y = current.Y;
			surface->Draw_Trail_Line(TacticalRect, a, b, color, weight, start_height, height);
		}
		previous = current;
		start_height = height;
	}
#endif
}

// FUNCTION: GAMEMD 0x00705CA0
Coord TechnoClass::GetAttackCoordinates(void) const
{
	if (Get_Mission() == MISSION_ATTACK && TarCom != NULL) {
		return(TarCom->As_Coord());
	}
	return(Position);
}

// FUNCTION: GAMEMD 0x00705D10
void TechnoClass::FUN_00705D10(PlanningTokenClass * token)
{
#if defined(YR_X64_DX11)
	// The first waypoint can be installed after its owner was deselected.
	if (token && !PlanningToken) Wake_Tactical_Marker();
#endif
	PlanningToken = token;
}

// FUNCTION: GAMEMD 0x00705D20
PlanningTokenClass * TechnoClass::FUN_00705D20(void)
{
	return(PlanningToken);
}

// FUNCTION: GAMEMD 0x00705D30
bool TechnoClass::Has_Planning_Nodes(void)
{
	if (PlanningToken == NULL) {
		return(false);
	}
	return(PlanningToken->Node_Count() > 0 ? true : false);
}

// FUNCTION: GAMEMD 0x00705D50
bool TechnoClass::IsNotWarpingIn(void) const
{
	return(IsWarpingIn() ? false : true);
}

// FUNCTION: GAMEMD 0x00705D60
bool TechnoClass::FUN_00705D60(void)
{
	return(TryNextPlanningTokenNode());
}

// FUNCTION: GAMEMD 0x00705D70
LightConvertClass * TechnoClass::GetRemapColour(void) const
{
	TechnoTypeClass const * type = Techno_Type_Class();
	int index = House->Scheme;
	DynamicVectorClass<ColorScheme *> * palette = type->Palette;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool uniform=GameExtensions::SelectionVisuals::config.unified;
	const HouseClass* disguise=nullptr;
	if (PlayerPtr && IsDisguised() && !IsClearlyVisibleTo(PlayerPtr)) {
		const auto* mask=GameExtensions::Modules::DisguiseType(*this);
		palette=mask ? mask->Palette : nullptr;
		disguise=GetDisguiseHouse(true);
		if (disguise && unsigned(disguise->Scheme)<unsigned(ColorSchemes.Count()) &&
			ColorSchemes[disguise->Scheme] && ColorSchemes[disguise->Scheme]->Converter)
			index=disguise->Scheme;
	}
	if (palette && !uniform && unsigned(index)<unsigned(palette->Count()) && (*palette)[index] && (*palette)[index]->Converter)
		return (*palette)[index]->Converter;
	if (PlayerPtr && (uniform || GameExtensions::Battle::Enabled(YR_B_UI_OPTION))) {
		namespace Style=GameExtensions::Battle::RadarStyle;
		const int chosen=Style::Scheme(disguise ? disguise : House,Style::Viewer(PlayerPtr->HeapID),ColorSchemes.Count());
		if (unsigned(chosen)<unsigned(ColorSchemes.Count()) && ColorSchemes[chosen] && ColorSchemes[chosen]->Converter) index=chosen;
	}
	if (palette && unsigned(index)<unsigned(palette->Count()) && (*palette)[index] && (*palette)[index]->Converter)
		return (*palette)[index]->Converter;
#else
	if (palette != NULL) return (*palette)[index]->Converter;
	if (!IsClearlyVisibleTo(PlayerPtr) && GetDisguiseHouse(true) != NULL) {
		return(ColorSchemes[GetDisguiseHouse(true)->Scheme]->Converter);
	}
#endif
	return(ColorSchemes[index]->Converter);
}

#include "msanim.h"

// FUNCTION: GAMEMD 0x00705E00
void TechnoClass::Techno_Draw_Object(ShapeSet const * shapefile, int shapenum, Point2D const & xdrawpoint, Rect const & rect, Dir256 rotation, int scale, int xzadjust, ZGradientType zgrad, bool zwrite, int brightness, unsigned short tint, ShapeSet const * zshapefile, int zshapenum, Point2D zoff, ShapeFlags_Type negflags) const
{
	if (shapefile != NULL) {
		bool shadow = DrawShapeShadows;
		VisualType visual = Visual_Character();

		ShapeFlags_Type flags = SHAPE_NORMAL;
		if (negflags == SHAPE_NORMAL) {
			switch (visual) {
				case VISUAL_RIPPLE:
					{
						int stage = CloakingDevice.Fetch_Stage();
						if (stage == 0) {
							flags = SHAPE_TRANSLUCENT25;
						} else if (stage == 1) {
							flags = SHAPE_TRANSLUCENT50;
						} else {
							flags = SHAPE_TRANSLUCENT50;
						}
					}
					break;

				case VISUAL_INDISTINCT:
					flags = SHAPE_TRANSLUCENT25;
					break;

				case VISUAL_DARKEN:
				case VISUAL_SHADOWY:
					flags = SHAPE_TRANSLUCENT50;
					break;

				case VISUAL_HIDDEN:
					return;
			}
		}

		if (IsBeingWarpedOut() || IsWarpingIn()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| (Observations && Observations->translucent && GameExtensions::RulesActive())
#endif
		) {
			if (this != NULL && RTTI == RTTI_BUILDING && As_Building((TechnoClass *)this)->Class->DoubleThick) {
				flags = ShapeFlags_Type(flags|SHAPE_TRANSLUCENT75);
			} else {
				flags = ShapeFlags_Type(flags|SHAPE_TRANSLUCENT50);
			}
		}

		ConvertClass * converter;
		if (RTTI == RTTI_BUILDING && ((BuildingClass *)this)->Class->IsTerrainPalette) {
			CellClass * cptr = &Map[Center_Coord().As_Cell()];
			converter = cptr->Drawer;
			if (converter == NULL) {
				cptr->Init_Drawer();
				converter = cptr->Drawer;
				if (converter == NULL) return;
			}
			brightness = cptr->TileBrightness;
		} else {
			if (RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette) {
				converter = EightBitDrawer;
			} else {
				converter = GetRemapColour();
#if defined(YR_X64_DX11)
				if (!YR::Display::ActorCurrent(this)) return;
#endif
			}
		}

		Point2D drawpoint = xdrawpoint;
		int zadjust = xzadjust;
#if defined(YR_X64_DX11)
		const auto* mobile=RTTI==RTTI_UNIT ? static_cast<const UnitClass*>(this) : nullptr;
		const bool flying=mobile && YR::Display::Jumpjet_Caster(*mobile);
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool flying=RTTI==RTTI_UNIT && static_cast<const UnitClass*>(this)->Class->JumpJet;
#endif

		switch ((RTTIType)RTTI) {
			case RTTI_UNIT:
				if (((UnitClass *)this)->Class->SmallVisceroid || ((UnitClass *)this)->Class->LargeVisceroid) {
					shadow = false;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (const int depth = YR::Display::HullOffset(static_cast<const UnitClass&>(*this))) {
					// SHP hulls use the same water plane as voxels. Leave the
					// projected position alone. Draw_Shape supplies the -2 bias.
					zadjust -= TacticalMap->Z_Lepton_To_Pixel(Get_Height() + depth);
					zgrad = ZGRAD_GROUND;
					shadow = false;
					break;
				}
				if (flying && HeightAGL > 0) {
					zadjust -= TacticalMap->Z_Lepton_To_Pixel(Get_Height());
					break;
				}
#endif
				// A unit takes the infantry height adjustment as well.

			case RTTI_INFANTRY:
				if (HeightAGL == 0) {
					zadjust += Get_Z_Adjust();
				} else {
					zadjust -= TacticalMap->Z_Lepton_To_Pixel(Get_Height());
					shadow = false;
				}
				break;

			case RTTI_AIRCRAFT:
				drawpoint.Y -= TacticalMap->Z_Lepton_To_Pixel(Get_Height());
				zadjust -= TacticalMap->Z_Lepton_To_Pixel(Get_Height());
				break;
		}

		if (Techno_Type_Class()->NoShadow) {
			shadow = false;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Unit disguises already chose their palette in GetRemapColour. Scenery
		// uses the cell's terrain light and must never reveal a protection tint.
		const auto* mask = PlayerPtr && IsDisguised() && !IsClearlyVisibleTo(PlayerPtr)
			? GetDisguise(true) : nullptr;
		const bool sceneryMask = mask && (mask->Fetch_RTTI()==RTTI_TERRAINTYPE ||
			mask->Fetch_RTTI()==RTTI_OVERLAYTYPE);
		if (sceneryMask) {
			auto* cell = Get_Cell_Ptr();
			if (!cell) return;
			if (!cell->Drawer) cell->Init_Drawer();
			converter = cell->Drawer;
			brightness = cell->TileBrightness;
			if (LogicalSurface!=EightBitSurface && GameExtensions::Battle::Enabled(YR_B_ART_LOCAL)) {
				converter=GameExtensions::Battle::ArtView::Palette(mask->Fetch_RTTI()==RTTI_TERRAINTYPE ? 1 : 2,
					mask->Fetch_Heap_ID(),mask->Name(),brightness,converter);
#if defined(YR_X64_DX11)
				if (!YR::Display::ActorCurrent(this)) return;
#endif
				if (converter && converter!=cell->Drawer) brightness=cell->Brightness;
			}
			if (!converter) return;
			tint = 0;
		}
#else
		if (!IsClearlyVisibleTo(PlayerPtr)) {
			if (GetDisguise(true)->Fetch_RTTI() != RTTI_OVERLAYTYPE && GetDisguise(true)->Fetch_RTTI() != RTTI_TERRAINTYPE) {
				converter = ColorSchemes[GetDisguiseHouse(true)->Scheme]->Converter;
			} else {
				CellClass * cptr = Get_Cell_Ptr();
				converter = cptr->Drawer;
				if (converter == NULL) {
					cptr->Init_Drawer();
					converter = cptr->Drawer;
				}
				brightness = cptr->TileBrightness;
			}
			if (converter == NULL) {
				converter = ColorSchemes[PlayerPtr->Scheme]->Converter;
			}
		}
#endif

		if (zgrad != ZGRAD_NONE) flags = ShapeFlags_Type(flags|SHAPE_ZGRAD);
		if (zwrite) flags = ShapeFlags_Type(flags|SHAPE_ZWRITE);
		flags = ShapeFlags_Type(flags|SHAPE_ALPHA);

		if (RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette) {
			flags = ShapeFlags_Type(flags|SHAPE_NOTRANS);
			shadow = false;
		}

		flags = ShapeFlags_Type(flags & ~negflags);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Battle::ScaleScope scaleScope;
		const double aeScale=RTTI==RTTI_UNIT && !zshapefile ? GameExtensions::PhobosSHPScale(*this) : 1.;
		// TerrainPalette bodies and turrets share one indexed compositor.
		// Its outer pass applies the complete scale exactly once.
		const bool composite=aeScale!=1. && static_cast<const UnitClass*>(this)->TerrainPalette;
		int nativeScale=GameExtensions::ComposePhobosSHPScale(1000,aeScale);
		const bool aircraftBody=RTTI==RTTI_AIRCRAFT && GameExtensions::Battle::Enabled(YR_B_UNIT_ART) &&
			Techno_Type_Class() && shapefile==Techno_Type_Class()->Get_Image_Data();
		if (!sceneryMask && shapefile && (aircraftBody || GameExtensions::Battle::Enabled(YR_B_SHP))) {
			const auto opt=GameExtensions::Battle::Picture(YR_B_SHP,this,shapenum,brightness,aeScale);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
			if (!opt.visible) return;
			if (aircraftBody && !zshapefile && visual==VISUAL_NORMAL && IsClearlyVisibleTo(PlayerPtr)) {
				auto* image=GameExtensions::Battle::UnitArt(*this,false,opt.frame);
#if defined(YR_X64_DX11)
				if (!YR::Display::ActorCurrent(this)) return;
#endif
				if (image) {
					auto* alt=static_cast<const ShapeSet*>(image->Get_Image_Data());
					if (alt && opt.frame>=0 && opt.frame<alt->Get_Count()/(shadow?2:1)) shapefile=alt;
				}
			}
			if (opt.image>0 && !zshapefile && visual==VISUAL_NORMAL && IsClearlyVisibleTo(PlayerPtr) &&
				Techno_Type_Class() && shapefile==Techno_Type_Class()->Get_Image_Data()) {
				const int k=opt.image-1;
				const TechnoTypeClass* image=nullptr;
				switch (RTTI) {
				case RTTI_UNIT: if (k<UnitTypes.Count()) image=UnitTypes[k]; break;
				case RTTI_AIRCRAFT: if (k<AircraftTypes.Count()) image=AircraftTypes[k]; break;
				case RTTI_INFANTRY: if (k<InfantryTypes.Count()) image=InfantryTypes[k]; break;
				case RTTI_BUILDING: if (k<BuildingTypes.Count()) image=BuildingTypes[k]; break;
				default: break;
				}
				if (image && !image->IsVoxel && opt.frame>=0) {
					auto* alt=static_cast<const ShapeSet*>(image->Get_Image_Data());
					if (alt && opt.frame<alt->Get_Count()/(shadow?2:1)) shapefile=alt;
				}
			}
			if (opt.palette>0 && opt.palette<=ColorSchemes.Count() && IsClearlyVisibleTo(PlayerPtr) &&
				ColorSchemes[opt.palette-1] && ColorSchemes[opt.palette-1]->Converter)
				converter=ColorSchemes[opt.palette-1]->Converter;
			if (opt.frame>=0 && opt.frame<shapefile->Get_Count() &&
				(!shadow || opt.frame+shapefile->Get_Count()/2<shapefile->Get_Count())) shapenum=opt.frame;
			nativeScale=opt.scale;
			drawpoint.X+=opt.dx;
			drawpoint.Y+=opt.dy;
			brightness=opt.brightness;
		}
		if (!zshapefile && !composite) scaleScope.set(shapefile,nativeScale,aeScale!=1.);
#endif

		if (RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette) {
			Rect shaperect = ((SHPStruct const *)shapefile)->GetFrameBounds(shapenum);
			Rect drawrect;
			drawrect.X = drawpoint.X + shaperect.X - shapefile->Get_Width() / 2;
			drawrect.Y = drawpoint.Y + shaperect.Y - shapefile->Get_Height() / 2;
			drawrect.Width = shaperect.Width;
			drawrect.Height = shaperect.Height;
			UnitCompositeDirtyRect = Union(UnitCompositeDirtyRect, drawrect);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			scaleScope.bounds(UnitCompositeDirtyRect,shaperect,drawpoint.X,drawpoint.Y,shapefile->Get_Width(),shapefile->Get_Height());
		} else if (auto* pass=GameExtensions::Battle::Marker::ArtPass::active;
			pass && pass->actor==this && shapefile && unsigned(shapenum)<unsigned(shapefile->Get_Count())) {
			const Rect frame=static_cast<const SHPStruct*>(static_cast<const void*>(shapefile))->GetFrameBounds(shapenum);
			Rect box=RECT_NONE;
			scaleScope.bounds(box,frame,drawpoint.X,drawpoint.Y,shapefile->Get_Width(),shapefile->Get_Height());
			if (box.Width>0) pass->include(box.X,box.Width,false);
			else pass->include(drawpoint.X+frame.X-shapefile->Get_Width()/2,frame.Width,false);
#endif
		}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool blink = GameExtensions::Modules::BlinkVisible(*this);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		if (blink) {
#else
		if (House->Is_Player_Control() && IsDisguised()) {
#endif
			flags = ShapeFlags_Type(GetDisguiseFlags(flags));
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!sceneryMask) {
			brightness = Apparent_Brightness(brightness);
			if (IsIronCurtained() || Targeting_Airstrike())
				brightness = GetEffectTintIntensity(brightness);
		}
#else
		brightness = Apparent_Brightness(brightness);
		if (IsIronCurtained()) {
			brightness = GetEffectTintIntensity(brightness);
		} else if (this != NULL && RTTI == RTTI_BUILDING && Targeting_Airstrike() != NULL && Targeting_Airstrike()->Target == As_Building((TechnoClass *)this)) {
			brightness = GetEffectTintIntensity(brightness);
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool indexed=sceneryMask || (RTTI==RTTI_UNIT && static_cast<const UnitClass*>(this)->TerrainPalette);
		if (!indexed && IsIronCurtained()) tint |= YR::View::ProtectionTint(*this);
		if (!indexed && RTTI!=RTTI_BUILDING && Targeting_Airstrike()) tint |= YR::View::AirstrikeTint(*this);
		if (!indexed && RTTI==RTTI_UNIT && Berzerk) tint |= YR::View::ColorAddTint(Rule->BerserkColor);
		if (!indexed && GameExtensions::Battle::Enabled(YR_B_TINT)) {
			tint=GameExtensions::Battle::Tint(*this,tint);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
		}
#endif
		const bool shrouded = Map[Center_Coord().As_Cell()].Is_Shrouded();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!indexed && GameExtensions::Battle::Enabled(YR_B_COLORIZE)) {
			GameExtensions::Battle::Colorize(*this,YR_B_COLOR_SHP,shrouded,brightness,tint);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
		}
#endif
		if (shrouded) {
			tint = 0;
		}

#if defined(YR_X64_DX11)
		if (shadow && YR::Display::sunLight.shadows && (RTTI==RTTI_INFANTRY || mobile) &&
			visual==VISUAL_NORMAL && !shrouded && Cloak==UNCLOAKED && !IsInTransport && (flying || !HeightAGL) &&
			!IsBeingWarpedOut() && !IsWarpingIn() && !IsDisguised() &&
			aeScale==1.) {
			YR::ECS::ActorPassScope cast(YR::ECS::ActorPass::Shadow);
			if (YR::Display::Draw_Mobile_Shadow(*LogicalSurface,rect,drawpoint,-4-TacticalMap->Z_Lepton_To_Pixel(Get_Height()),
				shapefile,shapenum,RTTI==RTTI_INFANTRY,-1,flying ? mobile : nullptr)) shadow=false;
		}
		const bool body = RTTI == RTTI_BUILDING && shapefile != static_cast<BuildingClass const *>(this)->Class->BibShape;
		const bool facadeLighting = shadow && YR::Display::sunLight.shadows;
		const bool measuredBib = RTTI == RTTI_BUILDING && !body &&
			(YR::Display::requestedRenderInputs & YR_RENDER_SURFACES);
		const bool facadeHeight = (body || measuredBib) && (YR::Display::requestedRenderInputs & YR_RENDER_BUILDING_HEIGHT) &&
			(YR::Display::RenderDevicePublication::Read().capabilities & YR_RENDER_BUILDING_HEIGHT);
		YR::Display::FacadeScope light(((body && facadeLighting) || facadeHeight) &&
			!shrouded && visual==VISUAL_NORMAL ?
			YR::Display::Building_Facade(*static_cast<const BuildingClass*>(this),shapefile,
				drawpoint.X+rect.X,drawpoint.Y+rect.Y,body && facadeLighting,facadeHeight) : YR::Display::FacadeView{});
		if (body && shadow && !shrouded && visual == VISUAL_NORMAL &&
			YR::Display::Replaces_Building_Shadow(*static_cast<const BuildingClass*>(this),shapefile,shapenum))
			shadow = false;
		YR::Display::WaterReflectionScope visibleBody(!shrouded && visual == VISUAL_NORMAL &&
			(RTTI != RTTI_BUILDING || body) ? YR::Display::waterProfile : YR::Display::WaterProfile{});
		YR::Display::BloomEmissionScope emission(YR::Display::Building_Bloom_Emission(body, !shrouded && visual == VISUAL_NORMAL), body);
		YR::Display::ShroudCullScope candidate(YR::Display::ShroudCullScope::sprite,
			shrouded && visual == VISUAL_NORMAL && (RTTI == RTTI_INFANTRY || RTTI == RTTI_UNIT));
#endif
		switch (visual) {
			case VISUAL_NORMAL:
				Draw_Shape(*LogicalSurface, *converter, shapefile, shapenum, drawpoint, rect, ShapeFlags_Type(flags|SHAPE_CENTER|SHAPE_WIN_REL), NULL, zadjust - 2, zgrad, brightness, tint, zshapefile, zshapenum, zoff);
				if (shadow) {
#if defined(YR_X64_DX11)
					YR::ECS::ActorPassScope cast(YR::ECS::ActorPass::Shadow);
#endif
					zadjust = -2 - TacticalMap->Z_Lepton_To_Pixel(Get_Height());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (flying)
						drawpoint.Y += TacticalMap->Z_Lepton_To_Pixel(Get_Height_AGL());
#endif
					if (IsInTransport) {
						drawpoint.Y -= 14;
					}
					Draw_Shape(*LogicalSurface, *converter, shapefile, shapenum + shapefile->Get_Count() / 2, drawpoint, rect, ShapeFlags_Type((flags & ~SHAPE_TRANSLUCENT75)|SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL), NULL, zadjust - 2);
				}
				break;

			case VISUAL_INDISTINCT:
				Draw_Shape(*LogicalSurface, *converter, shapefile, shapenum, drawpoint, rect, ShapeFlags_Type(flags|SHAPE_CENTER|SHAPE_WIN_REL), NULL, zadjust - 2, zgrad, brightness, tint, zshapefile, zshapenum, zoff);
				if (shadow) {
#if defined(YR_X64_DX11)
					YR::ECS::ActorPassScope cast(YR::ECS::ActorPass::Shadow);
#endif
					zadjust = -2 - TacticalMap->Z_Lepton_To_Pixel(Get_Height());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (flying)
						drawpoint.Y += TacticalMap->Z_Lepton_To_Pixel(Get_Height_AGL());
#endif
					flags = ShapeFlags_Type(flags & ~SHAPE_TRANSLUCENT75);
					if (IsInTransport) {
						drawpoint.Y -= 14;
					}
					Draw_Shape(*LogicalSurface, *converter, shapefile, shapenum + shapefile->Get_Count() / 2, drawpoint, rect, ShapeFlags_Type(flags|SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL), NULL, zadjust - 2);
				}
				break;

			case VISUAL_DARKEN:
			case VISUAL_RIPPLE:
				Draw_Shape(*LogicalSurface, *converter, shapefile, shapenum, drawpoint, rect, ShapeFlags_Type(flags|SHAPE_CENTER|SHAPE_WIN_REL), NULL, zadjust - 2, zgrad, brightness, tint, zshapefile, zshapenum, zoff);
				break;

			case VISUAL_SHADOWY:
				Draw_Shape(*LogicalSurface, *converter, shapefile, shapenum, drawpoint, rect, ShapeFlags_Type(flags|SHAPE_CENTER|SHAPE_WIN_REL), NULL, zadjust - 2, zgrad, brightness, tint, zshapefile, zshapenum, zoff);
				break;
		}
	}
}

#if defined(YR_X64_DX11)
// The owner alone resolves native appearance, palette callbacks, and
// locomotor depth. A clipped pose does not consult the locomotor. Refusal
// leaves the waterline untouched for the native draw below.
static bool Queue_Techno_Voxel(const TechnoClass& actor, Surface& target, const VoxelDataStruct& model,
	int frame, const Matrix3D& matrix, const YR::Display::CachedUnitVoxelPart* pose,
	const VoxelIndexClass* cache, int key, const Rect& clip, const Point2D& point,
	ShapeFlags_Type flags, int brightness, unsigned short tint, bool shrouded)
{
	const YR::ECS::VoxelPlacement view{clip, point, TacticalRect.Width,
		TacticalMap ? TacticalMap->TacPixelY : 0, actor.SinkingYOffset, actor.IsSinking, shrouded};
	YR::Display::WorldVoxelProjection projection{model, matrix, cache, key};
	if (!projection.Prepare(target, frame, pose, view, !pose && actor.Techno_Type_Class()->UseBuffer)) return false;

	LightConvertClass* palette = nullptr;
	if (projection.needsBinding) {
		palette = actor.GetRemapColour();
		if (!YR::Display::ActorCurrent(&actor)) return true;
		if (!palette) return false;
		projection.PrepareLight();
		const bool visible = projection.area.visible;
		if (!projection.Queue(target, visible ? palette->RLEBlitter_From_Flags(flags) : nullptr,
				visible ? actor.Get_Z_Adjust() : 0, visible ? actor.Get_Z_Gradient() : ZGRAD_90DEG,
				brightness, tint)) return false;
	}
	if (projection.area.establishesWaterline)
		const_cast<TechnoClass&>(actor).SinkingYOffset = static_cast<short>(projection.area.waterline);
	if (palette && !pose) palette->Set_Remap(nullptr);
	return true;
}
#endif

// FUNCTION: GAMEMD 0x00706640
void TechnoClass::Draw_Voxel(VoxelDataStruct const & nativeVoxel, int frame, int key, VoxelIndexClass * cache, Rect const & xcliprect, Point2D const & nativePoint, Matrix3D const & nativeMatrix, int brightness, unsigned short tint, ShapeFlags_Type negflags) const
{
#if defined(YR_X64_DX11)
	// FootClass may just have called an external locomotor for its origin.
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	ShapeFlags_Type flags = SHAPE_ZGRAD;
	if (negflags == SHAPE_NORMAL) {
		switch (Visual_Character()) {
			case VISUAL_RIPPLE:
				{
					int stage = CloakingDevice.Fetch_Stage();
					if (stage == 0) {
						flags = ShapeFlags_Type(SHAPE_TRANSLUCENT25|SHAPE_PREDATOR|SHAPE_ZGRAD);
					} else if (stage == 1) {
						flags = ShapeFlags_Type(SHAPE_TRANSLUCENT50|SHAPE_PREDATOR|SHAPE_ZGRAD);
					} else {
						flags = ShapeFlags_Type(SHAPE_TRANSLUCENT50|SHAPE_PREDATOR|SHAPE_ZGRAD);
					}
				}
				break;

			case VISUAL_INDISTINCT:
				flags = ShapeFlags_Type(SHAPE_TRANSLUCENT25|SHAPE_ZGRAD);
				break;

			case VISUAL_DARKEN:
			case VISUAL_SHADOWY:
				flags = ShapeFlags_Type(SHAPE_TRANSLUCENT50|SHAPE_ZGRAD);
				break;

			case VISUAL_HIDDEN:
				return;
		}
	}

	if (IsBeingWarpedOut() || IsWarpingIn()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| (Observations && Observations->translucent && GameExtensions::RulesActive())
#endif
	) {
		if (!(RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette)) {
			if (this != NULL && RTTI == RTTI_BUILDING && As_Building((TechnoClass *)this)->Class->DoubleThick) {
				flags = ShapeFlags_Type(flags|SHAPE_TRANSLUCENT75|SHAPE_ZGRAD);
			} else {
				flags = ShapeFlags_Type(flags|SHAPE_TRANSLUCENT50|SHAPE_ZGRAD);
			}
		}
	}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool blink = GameExtensions::Modules::BlinkVisible(*this);
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	if (blink) {
#else
	if (House->Is_Player_Control() && IsDisguised()) {
#endif
		if (!(RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette)) {
			flags = ShapeFlags_Type(GetDisguiseFlags(flags));
		}
	}

	flags = ShapeFlags_Type(~negflags & (flags|SHAPE_ALPHA));

	Rect cliprect = xcliprect;

	brightness = Apparent_Brightness(brightness);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsIronCurtained() || Targeting_Airstrike()) brightness = GetEffectTintIntensity(brightness);
#else
	if (IsIronCurtained() || (this != NULL && RTTI == RTTI_BUILDING && Targeting_Airstrike() != NULL && Targeting_Airstrike()->Target == As_Building((TechnoClass *)this))) {
		brightness = GetAirstrikeTintIntensity(GetInvulnerabilityTintIntensity(brightness));
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool indexedPart=RTTI==RTTI_UNIT && static_cast<const UnitClass*>(this)->TerrainPalette;
	if (!indexedPart && IsIronCurtained()) tint |= YR::View::ProtectionTint(*this);
	if (!indexedPart && RTTI!=RTTI_BUILDING && Targeting_Airstrike()) tint |= YR::View::AirstrikeTint(*this);
	if (!indexedPart && GameExtensions::Battle::Enabled(YR_B_TINT)) {
		tint=GameExtensions::Battle::Tint(*this,tint);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}
	Point2D point=nativePoint;
	std::optional<Matrix3D> adjusted;
#ifdef YR_UNIT_GLB
	std::optional<Matrix3D> adjustedGun;
	auto* rigid=YR::Glb::RigidScope::current;
	if (rigid && rigid->actor!=this) rigid=nullptr;
#endif
	const auto* model=&nativeVoxel;
	const bool aircraftBody=RTTI==RTTI_AIRCRAFT && GameExtensions::Battle::Enabled(YR_B_UNIT_ART) &&
		Techno_Type_Class() && &nativeVoxel==&Techno_Type_Class()->Voxel;
#if defined(YR_X64_DX11)
	auto* request=indexedPart ? YR::Display::UnitVoxelPictureScope::Take(this) : nullptr;
	if (request && request->replay) {
		// The body and shadow already consumed the decision. Reuse it if
		// this indexed part has to be drawn through the software atlas.
		brightness=request->picture.brightness;
	} else
#endif
	if (aircraftBody || GameExtensions::Battle::Enabled(YR_B_VOXEL)) {
		const auto opt=GameExtensions::Battle::Picture(YR_B_VOXEL,this,frame,brightness);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		if (!opt.visible) return;
		if (aircraftBody && IsClearlyVisibleTo(PlayerPtr) && Visual_Character()==VISUAL_NORMAL) {
			auto* art=GameExtensions::Battle::UnitArt(*this,false,opt.frame);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
			if (art) {
				model=&art->Voxel;
				key=-1;
			}
		}
		if (model==&nativeVoxel && opt.image>0 && Techno_Type_Class() && &nativeVoxel==&Techno_Type_Class()->Voxel &&
			IsClearlyVisibleTo(PlayerPtr) && Visual_Character()==VISUAL_NORMAL) {
			const int k=opt.image-1;
			const TechnoTypeClass* image=nullptr;
			switch (RTTI) {
			case RTTI_UNIT: if (k<UnitTypes.Count()) image=UnitTypes[k]; break;
			case RTTI_AIRCRAFT: if (k<AircraftTypes.Count()) image=AircraftTypes[k]; break;
			case RTTI_INFANTRY: if (k<InfantryTypes.Count()) image=InfantryTypes[k]; break;
			case RTTI_BUILDING: if (k<BuildingTypes.Count()) image=BuildingTypes[k]; break;
			default: break;
			}
			if (image && image->IsVoxel) {
				const auto& v=image->Voxel;
				if (v.VoxLib && v.MotLib && !v.VoxLib->Load_Failed() && !v.MotLib->Load_Failed() &&
					v.VoxLib->Get_Layer_Count()>0 && v.MotLib->Get_Layer_Count()>=v.VoxLib->Get_Layer_Count() &&
					opt.frame>=0 && opt.frame<int(v.MotLib->Get_Frame_Count())) {
					model=&v;
					key=-1;
				}
			}
		}
		int count=model->MotLib ? int(model->MotLib->Get_Frame_Count()) : 0;
#ifdef YR_UNIT_GLB
		if (rigid && model==&nativeVoxel) count=int(rigid->asset.model.parts[0].frames.size());
#endif
		if (opt.frame>=0 && opt.frame<count && opt.frame!=frame) {
			frame=opt.frame;
			key=-1;
		}
		point.X+=opt.dx;
		point.Y+=opt.dy;
		brightness=opt.brightness;
		if (opt.scale!=1000) {
			adjusted.emplace(nativeMatrix).Scale(float(opt.scale)*0.001f);
#ifdef YR_UNIT_GLB
			if (rigid && rigid->barrel) adjustedGun.emplace(*rigid->barrel).Scale(float(opt.scale)*0.001f);
#endif
			key=-1;
		}
	}
	if (!indexedPart && GameExtensions::Battle::Enabled(YR_B_COLORIZE)) {
		GameExtensions::Battle::Colorize(*this,YR_B_COLOR_VOXEL,Map[Center_Coord().As_Cell()].Is_Shrouded(),brightness,tint);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}
	const auto& matrix=adjusted ? *adjusted : nativeMatrix;
	const auto& voxeldata=*model;
#ifdef YR_UNIT_GLB
	if (auto* draw=rigid; draw && model==&nativeVoxel) {
		auto* converter=GetRemapColour();
		if (!converter || !LogicalSurface) return;
		auto& asset=draw->asset;
		const auto* gun=adjustedGun ? &*adjustedGun : draw->barrel;
		auto& image=YR::Glb::Rigid(asset,matrix,frame,gun,draw->cast,false,-1,draw->action);
		if (draw->cast && NormalDrawer) {
			auto* shade=NormalDrawer->Blitter_From_Flags(ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD));
			YR::Glb::Cast(asset,image,draw->receiver,cliprect,shade,
				-2-TacticalMap->Z_Lepton_To_Pixel(draw->receiverZ),draw->altitude);
		}
		const bool hidden=Map[Center_Coord().As_Cell()].Is_Shrouded();
		auto* blit=converter->Blitter_From_Flags(ShapeFlags_Type(flags&~SHAPE_REMAP));
		YR::Glb::Paint(asset,image.image,point,cliprect,blit,Get_Z_Adjust(),Get_Z_Gradient(),
			brightness,hidden ? 0 : tint,hidden,(flags&SHAPE_PREDATOR) ? Get_Predator_Offset() : 0);
		return;
	}
#endif
#if defined(YR_X64_DX11)
	if (request && !request->replay) {
		request->picture={model,frame,key,brightness,point,matrix};
		return;
	}
#endif
#else
	const auto& voxeldata=nativeVoxel;
	const auto& point=nativePoint;
	const auto& matrix=nativeMatrix;
#endif

#if defined(YR_X64_DX11)
	if (key != -1 && (!cache || Techno_Type_Class()->DisableVoxelCache)) key = -1;
	auto* entry = key != -1 ? (*cache)[key] : nullptr;
	const bool worldVoxel = RTTI == RTTI_AIRCRAFT || RTTI == RTTI_BUILDING;
	const bool indexedUnit = RTTI == RTTI_UNIT && static_cast<const UnitClass*>(this)->TerrainPalette;
	const auto* pose = (worldVoxel || (indexedUnit && !entry)) && key != -1
		? (entry ? YR::Display::UnitVoxelPoses.Find(*entry, voxeldata.VoxLib)
		         : YR::Display::UnitVoxelPoses.Find_Direct(*cache, key, voxeldata.VoxLib))
		: nullptr;
	const bool directWorldVoxel = worldVoxel
		&& (!entry || pose)
		&& LogicalSurface && LogicalSurface == CompositeSurface
		&& negflags == SHAPE_NORMAL
		&& !VoxelDrawSystem::EnableZBuffer;
	if (YR::Display::SpriteBatchScope sprites(directWorldVoxel ? LogicalSurface : nullptr);
		directWorldVoxel && YR::Display::Is_Sprite_Capture_Active(LogicalSurface)
		&& Queue_Techno_Voxel(*this, *LogicalSurface, voxeldata, frame, matrix,
			pose, cache, key, cliprect, point, flags, brightness, tint,
			RTTI == RTTI_AIRCRAFT && !tint && YR::Display::ShroudCullScope::world &&
			Map[Center_Coord().As_Cell()].Is_Shrouded() && Visual_Character() == VISUAL_NORMAL)) {
		return;
	}

	if (!entry && pose) {
		entry = YR::Display::Materialize_World_Voxel(*pose, *voxeldata.VoxLib, *cache, key);
	}
	if (entry != NULL) {
		if (auto* pass=GameExtensions::Battle::Marker::ArtPass::active; pass && pass->actor==this && !indexedUnit)
			pass->include(entry->X+point.X,entry->Width,true);
		Techno_Blit_Voxel(*entry, point, cliprect, flags, brightness, tint);
		return;
	}
#else
	if (key != -1) {
		if (cache != NULL && !Techno_Type_Class()->DisableVoxelCache) {
			StaticBufferClass::Entry * entry = (*cache)[key];
			if (entry != NULL) {
				Techno_Blit_Voxel(*entry, point, cliprect, flags, brightness, tint);
				return;
			}
		} else {
			key = -1;
		}
	}
#endif

	if (voxeldata.VoxLib != NULL && voxeldata.MotLib != NULL) {
		SurfaceRegion region = Techno_Render_Voxel_Object(voxeldata, matrix, point, cliprect, frame, flags, brightness, tint);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!region.Bounds.Is_Valid()) return;
#endif
		int width = region.Bounds.Width;
		int height = region.Bounds.Height;
#if defined(YR_X64_DX11)
		if (auto* pass=GameExtensions::Battle::Marker::ArtPass::active; pass && pass->actor==this && !indexedUnit)
			pass->include(region.Point.X+point.X,width,true);
#endif
		if (RTTI == RTTI_UNIT) {
			UnitCompositeDirtyRect = Union(UnitCompositeDirtyRect, Rect(region.Point + point, width, height));
		}

		if (key != -1) {
			StaticBufferClass::Entry * data = VoxelStaticBuffer.Add(*VoxelDrawSystem::Get_Surface(), region);
#if defined(YR_X64_DX11)
			bool added = data != NULL && cache->Add_Index(key, data);
			if (!added) {
				const bool needsNewEntry = data == NULL;
#else
			if (data == NULL || !cache->Add_Index(key, data)) {
#endif
				Class_Of()->Clear_Voxel_Indexes();
				if (data == NULL) {
					data = VoxelStaticBuffer.Add(*VoxelDrawSystem::Get_Surface(), region);
				}
#if defined(YR_X64_DX11)
				added = cache->Add_Index(key, data) && needsNewEntry;
#else
				cache->Add_Index(key, data);
#endif
			}
#if defined(YR_X64_DX11)
			if (added && data && (worldVoxel || (RTTI == RTTI_UNIT && static_cast<const UnitClass*>(this)->TerrainPalette))
				&& voxeldata.VoxLib->Get_Layer_Count() <= YR::Display::VoxelExtraLayers::Max + 1) {
				YR::Display::UnitVoxelPoses.Remember(*data, *voxeldata.VoxLib, region, Techno_Type_Class()->UseBuffer);
			}
#endif
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static thread_local unsigned shadowMotionFrame{};
#endif
// FUNCTION: GAMEMD 0x00706BD0
void TechnoClass::Techno_Draw_Voxel_Shadow(VoxelDataStruct const & voxeldata, int layer_index, int key, VoxelIndexClass * cache, Rect const & cliprect, Point2D const & nativePoint, Matrix3D const & nativeMatrix, bool force_cache, Surface * surface, int shadow_x, int shadow_y) const
{
	if (Cloak != UNCLOAKED || Techno_Type_Class()->NoShadow || voxeldata.VoxLib->Load_Failed()) {
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Point2D point=nativePoint;
	std::optional<Matrix3D> adjusted;
	static thread_local bool redisplay=false;
	const auto* part=GameExtensions::PartShadowScope::active;
	struct RestoreFrame {
		unsigned before=shadowMotionFrame;
		~RestoreFrame() { shadowMotionFrame=before; }
	} restorePart;
	if (part) {
		if (!voxeldata.MotLib || voxeldata.MotLib->Load_Failed()) return;
		const int layers=(std::min)(int(voxeldata.VoxLib->Get_Layer_Count()),int(voxeldata.MotLib->Get_Layer_Count()));
		const int frames=voxeldata.MotLib->Get_Frame_Count();
		int f=unsigned(part->frame)<unsigned(frames) ? part->frame : 0;
		int partScale=1000;
		if (!GameExtensions::Battle::PartShadow(this,part->part,layers,frames,layer_index,f,&partScale)) return;
		if (partScale!=1000) adjusted.emplace(nativeMatrix).Scale(float(partScale)*.001f);
		shadowMotionFrame=unsigned(f);
		key=-1;
	}
	if (!part && !redisplay && GameExtensions::Battle::Enabled(YR_B_SHADOW)) {
		const auto opt=GameExtensions::Battle::Picture(YR_B_SHADOW,this,layer_index,NORMAL_LIGHT);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		if (!opt.visible) return;
		const int count=int(voxeldata.VoxLib->Get_Layer_Count());
		if (opt.frame>=0 && opt.frame<count && opt.frame!=layer_index) {
			layer_index=opt.frame;
			key=-1;
		}
		point.X+=opt.dx;
		point.Y+=opt.dy;
		if (opt.scale!=1000) {
			adjusted.emplace(nativeMatrix).Scale(float(opt.scale)*0.001f);
			key=-1;
		}
	}
	const auto& matrix=adjusted ? *adjusted : nativeMatrix;
	if (!part && !redisplay && GameExtensions::Battle::Enabled(YR_B_SHADOW_LAYERS) &&
		voxeldata.MotLib && !voxeldata.MotLib->Load_Failed()) {
		const int layers=(std::min)(int(voxeldata.VoxLib->Get_Layer_Count()),int(voxeldata.MotLib->Get_Layer_Count()));
		const int frames=voxeldata.MotLib->Get_Frame_Count();
		GameExtensions::Battle::ShadowSelection selection;
		const int n=frames>0 ? selection.Read(this,layer_index,layers,frames) : 0;
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		const int* selected=selection.layers;
		const int* motion=selection.frames;
		if (n<0) return;
		if (n>0 && n<=layers) {
			struct RestoreShadow {
				bool& nested;
				unsigned previous;
				~RestoreShadow() { shadowMotionFrame=previous; nested=false; }
			} restore{redisplay,shadowMotionFrame};
			redisplay=true;
			// -1 follows the live HVA frame, including rotors on a stationary jumpjet.
			const unsigned liveFrame=Is_Foot() ?
				unsigned(static_cast<const FootClass*>(this)->TotalFramesWalked)%unsigned(frames) : 0u;
			// Each selected layer needs one draw with its own motion transform.
			for (int i=0;i<n;++i) {
				if (unsigned(selected[i])>=unsigned(layers) || motion[i]<-1 || motion[i]>=frames) continue;
				shadowMotionFrame=motion[i]<0?liveFrame:unsigned(motion[i]);
				Techno_Draw_Voxel_Shadow(voxeldata,selected[i],-1,cache,cliprect,point,matrix,
					false,surface,shadow_x,shadow_y);
			}
			return;
		}
	}
#else
	const auto& point=nativePoint;
	const auto& matrix=nativeMatrix;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* motion = voxeldata.MotLib;
	if (!motion || motion->Load_Failed() || !motion->Get_Frame_Count() ||
		unsigned(layer_index) >= motion->Get_Layer_Count() ||
		unsigned(layer_index) >= voxeldata.VoxLib->Get_Layer_Count() ||
		VoxelDrawSystem::Is_Hidden_HVA(motion->Get_Layer_Matrix(layer_index, shadowMotionFrame))) return;
#endif
	if (key != -1) {
		if (cache == NULL || Techno_Type_Class()->DisableShadowCache) {
			key = -1;
		} else {
			StaticBufferClass::Entry * entry = (*cache)[key];
			if (entry != NULL) {
				Techno_Blit_Voxel(*entry, point, cliprect, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD), NORMAL_LIGHT, 0);
				return;
			}
#if !defined(YR_X64_DX11)
			if (!force_cache) {
				return;
			}
#endif
		}
	}

#if defined(YR_X64_DX11)
	{
		using namespace YR::Display;
		const auto* cached = key == -1 ? nullptr : ShadowPoses.Find(*cache, key, *voxeldata.VoxLib);
		if (!cached && key != -1 && !force_cache) return;
		auto* contour = surface ? UnitShadowScope::current : nullptr;
		const bool eligible = LogicalSurface && LogicalSurface == CompositeSurface
			&& (cached || !surface || (contour && (contour->body || contour->clipped) && surface == EightBitSurface));
		SpriteBatchScope sprites(eligible ? LogicalSurface : nullptr);
		const auto flags = ShapeFlags_Type(SHAPE_DARKEN | SHAPE_ZGRAD);
		if (eligible && Is_Sprite_Capture_Active(LogicalSurface)) {
			try {
				ShadowPose fresh;
				if (!cached && Prepare_Shadow(fresh, voxeldata, layer_index, matrix,
					Techno_Type_Class()->ConsideredAircraft, shadow_x, shadow_y, key != -1, contour, point, cliprect, shadowMotionFrame)) {
					if (!fresh.input.shadow) return; // Fully clipped, uncached shadow.
					if (key == -1) cached = &fresh;
					else if (ShadowPoses.Remember(*cache, key, *voxeldata.VoxLib, fresh))
						cached = ShadowPoses.Find(*cache, key, *voxeldata.VoxLib);
				}
				if (cached) {
					auto* converter = key == -1 ? NormalDrawer : GetRemapColour();
					if (converter && Queue_Shadow(*cached, *LogicalSurface, cliprect, point,
						converter->RLEBlitter_From_Flags(flags), Get_Z_Adjust(), Get_Z_Gradient())) return;
				}
			} catch (const std::bad_alloc&) {
				// Recover the original first pose or the current contour below.
			}
		}
		if (key != -1 && cached) {
			if (auto* entry = Materialize_Shadow(*cached, *cache, key)) {
				Techno_Blit_Voxel(*entry, point, cliprect, flags, NORMAL_LIGHT, 0);
				return;
			}
		}
		if (contour && surface == EightBitSurface) contour->Restore(*surface);
	}
#endif

	SurfaceRegion region = Techno_Render_Voxel_Shadow(voxeldata, matrix, point, cliprect, layer_index, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD), key != -1, surface, shadow_x, shadow_y);
	if (key != -1) {
		StaticBufferClass::Entry * data = VoxelStaticBuffer.Add(*VoxelDrawSystem::Get_Surface(), region);
		if (data == NULL || !cache->Add_Index(key, data)) {
			Class_Of();
			ObjectTypeClass::Clear_Voxel_Indexes();
			if (data == NULL) {
				data = VoxelStaticBuffer.Add(*VoxelDrawSystem::Get_Surface(), region);
			}
			cache->Add_Index(key, data);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Cached second pass must not re-emit an event or accumulate offsets.
		const bool previous=redisplay;
		redisplay=true;
#endif
		Techno_Draw_Voxel_Shadow(voxeldata, layer_index, key, cache, cliprect, point, matrix, false, NULL, 0, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		redisplay=previous;
#endif
	}
}


// Shared by the live CPU path and off-camera fog captures. The returned
// rectangle refers to the scratch surface until the next projection.
SurfaceRegion VoxelDrawSystem::Project_Object(const VoxelDataStruct& voxeldata, const Matrix3D& matrix, int frame)
{
	Matrix3D mtx = matrix;
	Matrix3D mtx2 = matrix;

	VoxelLibrary * voxlib = voxeldata.VoxLib;
	MotionLibrary * motlib = voxeldata.MotLib;

	VoxelDrawSystem::Precalculate_Light(voxlib, 0, 0, mtx2, VoxelCameraMatrix, VoxelLightSource, 3.0f);
	VoxelDrawSystem::Reset();

	for (unsigned layer = 0; layer < voxlib->Get_Layer_Count(); layer++) {
		if (motlib != NULL) {
			Matrix3D mtx3 = motlib->Get_Layer_Matrix(layer, frame);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (VoxelDrawSystem::Skip_Hidden_HVA(mtx3)) continue;
#endif
			mtx = mtx2 * mtx3;
		}
		VoxelDrawSystem::Prep_For_Object(voxlib, layer, 0, VoxelCameraMatrix * mtx);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (HiddenHVALayers == voxlib->Get_Layer_Count()) return {Point2D(0, 0), RECT_NONE};
#endif
	return VoxelDrawSystem::Render();
}

// FUNCTION: GAMEMD 0x00706ED0
SurfaceRegion TechnoClass::Techno_Render_Voxel_Object(VoxelDataStruct const & voxeldata, Matrix3D const & matrix, Point2D const & point, Rect const & xcliprect, int frame, ShapeFlags_Type flags, int brightness, unsigned short tint) const
{
	if (Techno_Type_Class()->UseBuffer) {
		VoxelDrawSystem::EnableZBuffer = 1;
	}

	SurfaceRegion region = VoxelDrawSystem::Project_Object(voxeldata, matrix, frame);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!region.Bounds.Is_Valid()) {
		if (Techno_Type_Class()->UseBuffer) VoxelDrawSystem::EnableZBuffer = 0;
		return region;
	}
#endif

	if (IsBeingWarpedOut() || IsWarpingIn()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| (Observations && Observations->translucent && GameExtensions::RulesActive())
#endif
	) {
		if (this != NULL && RTTI == RTTI_BUILDING && As_Building((TechnoClass *)this)->Class->DoubleThick) {
			flags = ShapeFlags_Type(flags|SHAPE_TRANSLUCENT75);
		} else {
			flags = ShapeFlags_Type(flags|SHAPE_TRANSLUCENT50);
		}
	}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Modules::BlinkVisible(*this)) {
#else
	if (House->Is_Player_Control() && IsDisguised()) {
#endif
		flags = ShapeFlags_Type(GetDisguiseFlags(flags));
	}

	Rect cliprect = xcliprect;

	if (LogicalSurface != EightBitSurface) {
		if (SinkingYOffset > 0) {
			cliprect = Intersect(cliprect, Rect(0, 0, TacticalRect.Width, SinkingYOffset - TacticalMap->TacPixelY));
		} else if (IsSinking) {
			((TechnoClass *)this)->SinkingYOffset = TacticalMap->TacPixelY + point.Y + region.Point.Y + region.Bounds.Height;
		}
	}

	flags = ShapeFlags_Type(flags & ~SHAPE_REMAP);
	ConvertClass * converter = NULL;
	if (RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette) {
		converter = EightBitDrawer;
	} else {
		converter = GetRemapColour();
	}

	int predoffset = 0;
	if (flags & SHAPE_PREDATOR) {
		predoffset = Get_Predator_Offset();
	}

	Blit_Block(*LogicalSurface, *converter, *VoxelDrawSystem::Get_Surface(), region.Bounds, region.Point + point, cliprect, NULL, converter->Blitter_From_Flags(flags), Get_Z_Adjust(), Get_Z_Gradient(), brightness, tint, predoffset);

	if (Techno_Type_Class()->UseBuffer) {
		VoxelDrawSystem::EnableZBuffer = 0;
	}

	return(region);
}

// FUNCTION: GAMEMD 0x00707280
SurfaceRegion TechnoClass::Techno_Render_Voxel_Shadow(VoxelDataStruct const & voxeldata, Matrix3D const & matrix, Point2D const & point, Rect const & cliprect, int layer_index, ShapeFlags_Type flags, bool cached, Surface * surface, int shadow_x, int shadow_y) const
{
	Matrix3D mtx3;
	#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Matrix3D mtx2 = matrix * Matrix3D(voxeldata.MotLib->Get_Layer_Matrix(layer_index,shadowMotionFrame));
#else
	Matrix3D mtx2 = matrix * Matrix3D(voxeldata.MotLib->Get_Layer_Matrix(layer_index, 0));
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const BOOL previousZBuffer = VoxelDrawSystem::EnableZBuffer;
#endif
	if (Techno_Type_Class()->UseBuffer) {
		VoxelDrawSystem::EnableZBuffer = 1;
	}

	mtx3.Make_Identity();
	if (Techno_Type_Class()->ConsideredAircraft) {
		mtx3.Scale(0.5f);
	}

	VoxelDrawSystem::Reset();
	VoxelDrawSystem::Prep_For_Shadow(voxeldata.VoxLib, layer_index, 0, VoxelCameraMatrix * mtx3, mtx2, VoxelShadowLightVector, surface, shadow_x, shadow_y);
	SurfaceRegion region = VoxelDrawSystem::Render();

	if (!cached) {
		Rect r = VoxelDrawSystem::Get_Surface()->Get_Rect();
		Blit_Block(*LogicalSurface, *NormalDrawer, *VoxelDrawSystem::Get_Surface(), region.Bounds, region.Point + point, cliprect, NULL, NormalDrawer->Blitter_From_Flags(flags), Get_Z_Adjust(), Get_Z_Gradient());
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A cached body may skip Techno_Render_Voxel_Object entirely.
	VoxelDrawSystem::EnableZBuffer = previousZBuffer;
#else
	if (Techno_Type_Class()->UseBuffer) {
		VoxelDrawSystem::EnableZBuffer = 1;
	}
#endif

	return(region);
}

// FUNCTION: GAMEMD 0x00707480
void TechnoClass::Techno_Blit_Voxel(StaticBufferClass::Entry const & entry, Point2D const & point, Rect const & cliprect, ShapeFlags_Type flags, int brightness, unsigned short tint) const
{
	BSurface bsurface(entry.Width, entry.Height, 1, entry.Data);
	flags = ShapeFlags_Type(flags & ~SHAPE_REMAP);

	ConvertClass * converter = NULL;
	if (RTTI == RTTI_UNIT && ((UnitClass const *)this)->TerrainPalette) {
		converter = EightBitDrawer;
	} else {
		converter = GetRemapColour();
	}

	RLEBlitter const * blitter = converter->RLEBlitter_From_Flags(flags);

	int predoffset = 0;
	if (flags & SHAPE_PREDATOR) {
		predoffset = Get_Predator_Offset();
	}

	if (RTTI == RTTI_UNIT) {
		UnitCompositeDirtyRect = Union(UnitCompositeDirtyRect, Rect(entry.X + point.X, entry.Y + point.Y, entry.Width, entry.Height));
	}

	if (blitter != NULL) {
		RLE_Blit(*LogicalSurface, cliprect, Rect(entry.X + point.X, entry.Y + point.Y, entry.Width, entry.Height), bsurface, bsurface.Get_Rect(), bsurface.Get_Rect(), *blitter, Get_Z_Adjust(), Get_Z_Gradient(), brightness, predoffset, NULL, Point2D(0, 0), tint);
	}
}

// FUNCTION: GAMEMD 0x00707750
void TechnoClass::Calculate_Sinking_Offset(short height, int y)
{
	SinkingYOffset = TacticalMap->TacPixelY + height + y - 10;
	FacingType dir = PrimaryFacing.Current().As_Dir8();
	if (dir == FACING_N || dir == FACING_W) {
		SinkingYOffset -= 8;
	} else if (dir == FACING_NW) {
		SinkingYOffset -= 12;
	}
}

static inline void Stop_Drain(TechnoClass * drainer)
{
	if (drainer->DrainAnim != NULL) {
		drainer->DrainAnim->Delete_Me();
		drainer->DrainAnim = NULL;
	}
	if (drainer->DrainTarget != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		TechnoClass* plant = drainer->DrainTarget;
		if (plant->Fetch_RTTI() == RTTI_BUILDING) {
			auto* site = static_cast<BuildingClass*>(plant);
			site->Set_Drain_Credit(nullptr, 0);
			site->DrainWeaponName[0] = 0;
		}
#endif
		drainer->DrainTarget->DrainingMe = NULL;
		if (drainer->DrainTarget->House != NULL) {
			drainer->DrainTarget->House->RecalcPower = true;
		}
		drainer->DrainTarget = NULL;
	}
}

// FUNCTION: GAMEMD 0x007077C0
void TechnoClass::Detach(AbstractClass const * target, bool all)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (TarCom && target==TarCom) GameExtensions::Aiming::Forget(*this);
	if (all && MobileLight == target) MobileLight = nullptr;
	if (all && SquadMarker == target) SquadMarker = nullptr;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && Effects.Head) Effects.Expired(target);
#endif
	BASECLASS::Detach(target, all);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && target && target->Is_Foot()) {
#else
	if (all) {
#endif
		Cargo.Detach((FootClass *)target);
	}

	bool clear_target = true;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && target == SpawnOwner && !YR::Game::PassengerLimbo::Boarding(target)) {
#else
	if (target == SpawnOwner) {
#endif
		SpawnOwner = NULL;
	}
	if (target == OriginallyOwnedByHouse) {
		OriginallyOwnedByHouse = NULL;
	}
	if (target == MindControlledByHouse) {
		MindControlledByHouse = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && target == HijackerHouse) HijackerHouse = nullptr;
	if (all && target == PassengerOriginalHouse) PassengerOriginalHouse = nullptr;
	// Hidden controllers can remain alive and continue controlling the unit.
	if (all && target == MindControlledBy &&
		!(YR::Game::PassengerLimbo::Boarding(target) && GameExtensions::Units::KeepControl())) {
		MindControlledBy = NULL;
	}
#endif
	if (target == TemporalTargetingMe) {
		TemporalTargetingMe = NULL;
	}
	if (target == Airstrike) {
		Airstrike = NULL;
	}
	if (target == BeingManipulatedBy) {
		BeingManipulatedBy = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A sold or directly deleted host can still be active and healthy.
	// Keep these associations across a non-destructive full detach.
	const bool retiring = all && target && target == YR::Common::Engine::retiring;
	if (target == BunkerLinkedItem && (ScenarioInit || retiring)) {
#else
	if (target == BunkerLinkedItem && ScenarioInit) {
#endif
		BunkerLinkedItem = NULL;
	}

	if (target == DrainTarget) {
		Stop_Drain(this);
		DrainTarget = NULL;
	}

	if (target == Transporter && Transporter != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (retiring) {
			Transporter = nullptr;
			IsInTransport = false;
			InOpenToppedTransport = false;
			if (PassengerOriginalHouse) Restore_Passenger_Owner();
		} else
#endif
		if (!Transporter->IsActive || !Transporter->Strength || ScenarioInit) {
			Transporter = NULL;
		}
	}

	TechnoClass * drainer = DrainingMe;
	if (target == drainer) {
		Stop_Drain(drainer);
		DrainingMe = NULL;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target == EMPAnim) EMPAnim = nullptr;
#endif
	if (target == DrainAnim) {
		DrainAnim = NULL;
	}
	if (target == MindControlRingAnim) {
		MindControlRingAnim = NULL;
	}
	if (target == DeployAnim) {
		DeployAnim = NULL;
	}

	if (!all && target != NULL && target->Is_Techno()) {
		CellClass * cptr = &Map[target->Center_Coord()];
		if (cptr->Is_Sensed(House->HeapID)) {
			clear_target = false;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Restore_Mission can assign the suspended target again.
	if (SuspendedTarCom == target && clear_target) {
		SuspendedTarCom = NULL;
	}
#endif
	if (TarCom == target && clear_target) {
		if (all || target->Owner_HouseClass() != House) {
			Shorten_Targeting_Timer();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (CurrentMission==MISSION_GUARD_AREA && !ScenarioInit && Mission_Timer_Value()>10)
				Set_Mission_Timer(TargetingTimer.Value());
#endif
			Assign_Target(NULL);
			if (Has_Suspended_Mission()) {
				Restore_Mission();
				if (RTTI == RTTI_AIRCRAFT && CurrentMission == MISSION_PATROL) {
					Status = 0;
					((AircraftClass *)this)->IsLockedStraight = false;
				}
			}
		}
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (SuspendedTarCom == target && clear_target) {
		SuspendedTarCom = NULL;
	}
#endif

	if (House == target) {
		House = NULL;
		IsOwnedByPlayer = false;
	}

	if (IsDisguised() && GetDisguiseHouse(true) == target) {
		ClearDisguise();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && !target->Is_Techno())
#endif
	{
		for (int i = 0; i < 8; i++) {
			if (ParticleSystems[i] == target) {
				ParticleSystems[i] = NULL;
			}
		}
	}

	if (Wave == target) {
		Wave = NULL;
	}

	if (all) {
		if (QueueUpToEnter == target) {
			QueueUpToEnter = NULL;
		}
		if (ArchivedTarget == target) {
			ArchivedTarget = NULL;
		}
		if (CaptureManager != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !(YR::Game::PassengerLimbo::Boarding(target) && GameExtensions::Units::KeepControl())
#endif
		) {
			CaptureManager->FUN_00471F90((AbstractClass *)target);
		}
	}

	if (SpawnManager != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool removed = all && !YR::Game::PassengerLimbo::Boarding(target);
		if (target != this || removed)
			SpawnManager->UnlinkPointer((AbstractClass *)target, removed);
#else
		SpawnManager->UnlinkPointer((AbstractClass *)target);
#endif
	}

	if (TemporalImUsing != NULL) {
		TemporalImUsing->FUN_0071AB60((AbstractClass *)target);
	}

	if (Airstrike != NULL && Airstrike->Owner == this) {
		Airstrike->InvalidatePointer((AbstractClass *)target);
	}

	if (target == DirectRockerLinkedUnit) {
		DirectRockerLinkedUnit->DirectRockerLinkedUnit = NULL;
		DirectRockerLinkedUnit = NULL;
	}

	if (target == LocomotorTarget) {
		ReleaseLocomotor(true);
		if (LocomotorTarget != NULL) {
			LocomotorTarget->LocomotorSource = NULL;
			LocomotorTarget = NULL;
		}
	}

	if (target == LocomotorSource) {
		LocomotorSource->ReleaseLocomotor(true);
		if (LocomotorSource != NULL) {
			LocomotorSource->LocomotorTarget = NULL;
			LocomotorSource = NULL;
		}
	}

	if (target == OldTeam) {
		OldTeam = NULL;
	}

	if (target == BehindAnim) {
		BehindAnim = NULL;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CurrentTargets.RemoveAll(target, &CurrentTargetThreatValues);
	AttackedTargets.RemoveAll(target);
#else
	int index = -1;
	for (int slot = 0; slot < CurrentTargets.Count(); slot++) {
		if (target == CurrentTargets[slot]) {
			index = slot;
			break;
		}
	}
	if (index != -1) {
		CurrentTargetThreatValues.Delete_Index(index);
		CurrentTargets.Delete((AbstractClass *)target);
	}
	AttackedTargets.Delete((AbstractClass *)target);
#endif
}

// FUNCTION: GAMEMD 0x00707CB0
void TechnoClass::Kill_Cargo(TechnoClass * source)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI == RTTI_BUILDING && As_Building(this)->Class && As_Building(this)->Class->Tunnel.ID)
		BuildingIndex::Remove(As_Building(this));
	if (!Cargo.Is_Something_Attached()) return;
	using YR::Common::Combat::Engine::Identity;
	const Identity holder(this), attacker(source);
	const auto* credit = source ? source->House : nullptr;
	auto killer = [&]() -> TechnoClass* {
		return source && attacker.Matches(source) && source->House == credit ? source : nullptr;
	};
	// A roster or destruction callback can synchronously consume a child,
	// the carrier or the credited unit. Never follow the old Next pointer.
	while (holder.Matches(this) && Cargo.Is_Something_Attached()) {
		auto* foot = Cargo.Attached_Object();
		const Identity member(foot);
		foot->Remove_From_Team();
		if (!holder.Matches(this)) return;
		if (Cargo.Attached_Object() != foot) continue;
		if (!member.Matches(foot)) return;
		Cargo.Detach_Object();
		if (!member.Matches(foot)) continue;
		if (foot->PassengerOriginalHouse) foot->Restore_Passenger_Owner();
		if (!member.Matches(foot)) continue;
		if (foot->Cargo.Is_Something_Attached()) foot->Kill_Cargo(killer());
		if (!member.Matches(foot)) continue;
		foot->RegisterDestruction(killer());
		if (member.Matches(foot) && foot->IsActive) foot->Delete_Me();
	}
#else
	while (Cargo.Is_Something_Attached()) {
		Cargo.Attached_Object()->Remove_From_Team();
		FootClass * foot = Cargo.Detach_Object();
		if (foot != NULL) {
			foot->Kill_Cargo(foot);
			foot->RegisterDestruction(source);
			foot->Delete_Me();
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00707D20
InfantryTypeClass const * TechnoClass::Crew_Type(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto *type = TClass;
	if (!type->IsCrew && (Fetch_RTTI() == RTTI_BUILDING || type->PilotCount <= 0)) return nullptr;
	const int side = House->Class->Side;
	const int chance = type->TechnicianChance >= 0 ? type->TechnicianChance :
		(Fetch_RTTI() == RTTI_BUILDING && type->Weapons[0].Weapon ? 15 : 0);
	const InfantryTypeClass* crew;
	if (side == SIDE_NONE || (chance > 0 && Scen->RandomNumber(1, 100) <= chance))
		crew = House->Default_Technician();
	else if (side >= 0 && side < type->SurvivorBySide.Count() && type->SurvivorBySide[side])
		crew = type->SurvivorBySide[side];
	else
		crew = House->Default_Crew();

	// Apply a country override only at the common return. Keep the native
	// early exit above, technician RNG consumption and building engineer path.
	if (GameExtensions::RulesActive() && InfantryTypes.Count() > 0) {
		const auto* service = GameExtensions::Lookup<YR_CountryCrewV1>(YR_COUNTRY_CREW_SERVICE, 1);
		if (service && service->resolve) {
			const auto cfg = GameExtensions::ConfigView(nullptr, "");
			const auto index = service->resolve(service->state, &cfg, House->Class->Name(),
				[](const char* name) -> int32_t {
					return name && *name ? int32_t(InfantryTypeClass::From_Name(name)) : -1;
				});
			if (index >= 0 && index < InfantryTypes.Count() && InfantryTypes[index]) return InfantryTypes[index];
		}
	}
	const int overrideIndex=GameExtensions::Modules::CountryCrew(House->Class->Name(),House->Fetch_ID(),
		crew ? crew->Fetch_Heap_ID() : -1);
	if (overrideIndex>=0) return InfantryTypes[overrideIndex];
	return crew;
#else
	if (!TClass->IsCrew) {
		return(NULL);
	}
	InfantryTypeClass const * infantry;
	if (House->ActLike == 0) {
		infantry = Rule->AlliedCrew;
	} else if (House->ActLike == 1) {
		infantry = Rule->SovietCrew;
	} else if (House->ActLike == 2) {
		infantry = Rule->ThirdCrew;
	} else {
		infantry = Rule->Technician;
	}
	if (House->Class->Side != -1) {
		if (Is_Weapon_Equipped() && Percent_Chance(15)) {
			infantry = Rule->Technician;
		}
	} else {
		infantry = Rule->Technician;
	}
	return(infantry);
#endif
}

// FUNCTION: GAMEMD 0x00707DD0
int TechnoClass::Value(void) const
{
	int value = 0;

	if (Rule->Diff[House->Difficulty].IsContentScan || House->IQ >= Rule->IQContentScan) {
		if (Cargo.Is_Something_Attached()) {
			FootClass * object = Cargo.Attached_Object();

			while (object != NULL) {
				value += object->Value();
				object = (FootClass *)(ObjectClass *)object->Next;
			}
		}
	}

	return(Risk() + TClass->Reward + value);
}

// FUNCTION: GAMEMD 0x00707E60
int TechnoClass::Threat_Range(int control) const
{
	if (control == -1) return(-1);

	if (control == 0) {
		bool is_renovator = Is_Renovator();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (is_renovator && !Ordinary_Acquisition(*this)) return 0;
		return GameExtensions::Battle::SearchRange(*this,control,TClass->ThreatRange);
#else
		if (TClass->ThreatRange != 0 && !is_renovator) {
			return(TClass->ThreatRange);
		}
		return(0);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Query only the active gunner/turret pair. No all-slot scan or remembered slot.
	const int first=TClass->HasMultipleTurrets() && !TClass->IsGattling ?
		(CurrentWeaponNumber<0 ? 0 : CurrentWeaponNumber) : TClass->IsGattling ? CurrentGattlingStage*2 : 0;
	const auto reach=[&](int slot) {
		return unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot) &&
			Get_Class_Weapon_Data(slot) && Get_Class_Weapon_Data(slot)->Weapon ? Weapon_Range(slot) : 0;
	};
	const int dynamic=(std::max)(0,(std::max)(reach(first),
		TClass->HasMultipleTurrets() && !TClass->IsGattling ? 0 : reach(first+1)));
#endif
	int range = TClass->ThreatRange;
	if (range == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		range = dynamic;
#else
		range = MAX(Weapon_Range(0), Weapon_Range(1));
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	range=int((std::min)(int64_t(INT_MAX),int64_t(range)*2));
#else
	range *= 2;
#endif
	if (control == 2) {
		range = Bound(range, 7 * CELL_LEPTON, 16 * CELL_LEPTON);
	} else {
		range = Bound(range, 0, 16 * CELL_LEPTON);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::Battle::SearchRange(*this,control,range,dynamic);
#else
	return(range);
#endif
}

// FUNCTION: GAMEMD 0x00707F60
bool TechnoClass::Is_In_Same_Zone(Coord const & coord) const
{
	MZoneType zone = TClass->MZone;

	if (zone != MZONE_NONE) {
		if (coord != COORD_NONE) {
			Cell cell1 = coord.As_Cell();
			Cell cell2 = Destination_Coord(NULL).As_Cell();

			return(Map.Is_Same_Cell_Zone(cell2, cell1, zone, ((ObjectClass *)this)->Is_Moving_Onto_Bridge(NULL), Map[cell1].IsUnderBridge, Is_Allowed_To_Leave_Map()));
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00708080
void TechnoClass::Base_Is_Attacked(TechnoClass const * enemy)
{
	FootClass * defender[6];
	memset(defender, '\0', sizeof(defender));

	int value[ARRAY_SIZE(defender)];
	memset(value, '\0', sizeof(value));

	int count = 0;
	int weakest = 0;
	int desired = enemy->Risk() * Rule->ComputerBaseDefenseResponse;
	int risktotal = 0;

	if (enemy == NULL || House->Is_Ally(enemy) || House->Is_Human_Player() || enemy->IsInLimbo) {
		return;
	}

	if (Session.Type == GAME_NORMAL && Is_Weapon_Equipped()) return;

	if (enemy->RTTI != RTTI_INFANTRY && enemy->RTTI != RTTI_UNIT) {
		return;
	}

	if (TClass->IsInsignificant) {
		return;
	}

	if (enemy->Is_Foot() && ((FootClass *)enemy)->BaseAttackTimer != 0) {
		return;
	}

	TeamClass::Suspend_Teams(Rule->SuspendPriority, House);

	int index;
	for (index = 0; index < Infantry.Count() && desired > 0; index++) {
	 	InfantryClass * infantry = Infantry[index];
		if (infantry != NULL && infantry->IsActive && infantry->Owner() == Owner()) {

			bool basedefense = infantry->Team != NULL && infantry->Team->Class->IsBaseDefense;
			if (infantry->Team != NULL && !basedefense) {
				continue;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!basedefense && !GameExtensions::Battle::Advice::Actor(YR_B_ECON_DEFEND,*infantry,enemy)) continue;
#endif

			if (!infantry->IsTeamRecruitable || !infantry->Is_Weapon_Equipped() || !infantry->IsAutocreateRecruitable ||
					(!infantry->Current_Mission_Control().IsRecruitable && Session.Type == GAME_NORMAL)) continue;

			if (infantry->GetFireErrorWithoutRange((AbstractClass *)enemy, 0) == 5) {
				continue;
			}

			if (!Map.Is_Same_Cell_Zone(infantry->Destination_Coord().As_Cell(), Destination_Coord().As_Cell(), infantry->Class->MZone, infantry->Is_Moving_Onto_Bridge(), false, false)) continue;

			int threat = infantry->Rescue_Mission((AbstractClass *)enemy);

			if (!threat) {
				continue;
			}

			if (ArchiveTarget == this) {
				threat *= 100;
			}

			if (threat < 0) {
				desired += threat;
				continue;
			}

			if (count < ARRAY_SIZE(defender)) {
				defender[count] = infantry;
				value[count] = threat;
				count++;
				continue;
			}

			if (threat > weakest) {
				int newweakest = threat;

				for (int lp = 0; lp < count; lp++) {
					if (value[lp] == weakest) {
						value[lp] = threat;
						defender[lp] = (FootClass *) infantry;
						continue;
					}
					if (value[lp] < newweakest) {
						newweakest = value[lp];
					}
				}
				weakest = newweakest;
			}
		}
	}

	int index2;
	for (index2 = 0; index2 < Units.Count() && desired > 0; index2++) {
	 	UnitClass * unit = Units[index2];
		if (unit != NULL && unit->IsActive && unit->Owner() == Owner()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (unit->DriverKilled) continue;
#endif

			bool basedefense = unit->Team != NULL && unit->Team->Class->IsBaseDefense;
			if (unit->Team != NULL && !basedefense) {
				continue;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!basedefense && !GameExtensions::Battle::Advice::Actor(YR_B_ECON_DEFEND,*unit,enemy)) continue;
#endif

			if (!unit->IsTeamRecruitable || !unit->Is_Weapon_Equipped() || !unit->IsAutocreateRecruitable ||
					(!unit->Current_Mission_Control().IsRecruitable && Session.Type == GAME_NORMAL)) continue;

			if (unit->GetFireErrorWithoutRange((AbstractClass *)enemy, 0) == 5) {
				continue;
			}
			if (unit->Class->ResourceGatherer || unit->BunkerLinkedItem != NULL) {
				continue;
			}

			if (!Map.Is_Same_Cell_Zone(unit->Destination_Coord().As_Cell(), Destination_Coord().As_Cell(), unit->Class->MZone, unit->Is_Moving_Onto_Bridge(), false, false)) continue;

			int threat = unit->Rescue_Mission((AbstractClass *)enemy);

			if (!threat) {
				continue;
			}

			if (SlaveOwner != NULL) {
				continue;
			}

			if (threat > 0 && ArchiveTarget == this) {
				threat *= 10;
			}

			if (threat < 0) {
				desired += threat;
				continue;
			}

			if (count < ARRAY_SIZE(defender)) {
				defender[count] = unit;
				value[count] = threat;
				count++;
				continue;
			}
			if (threat > weakest) {
				int newweakest = threat;

				for (int lp = 0; lp < count; lp ++) {
					if (value[lp] == weakest) {
						value[lp] = threat;
						defender[lp] = (FootClass *) unit;
						continue;
					}
					if (value[lp] < newweakest) {
						newweakest = value[lp];
					}
				}
				weakest = newweakest;
			}
		}
	}

	if (desired > 0) {

		int lp;
		for (lp = 0; lp < count - 1; lp ++) {
			for (int lp2 = lp + 1; lp2 < count; lp2++) {
				if (value[lp] < value[lp2]) {

					value[lp] 	^= value[lp2];
					value[lp2]	^= value[lp];
					value[lp]	^= value[lp2];

					FootClass *temp;
					temp				= defender[lp];
					defender[lp]	= defender[lp2];
					defender[lp2]  = temp;
				}
			}
		}

		for (lp = 0; lp < count; lp ++) {
			bool basedefense = defender[lp]->Team != NULL && defender[lp]->Team->Class->IsBaseDefense;
			if (Percent_Chance(66) && !basedefense) {
				defender[lp]->QueueMission(MISSION_RESCUE, false);
				defender[lp]->ArchiveTarget = this;
			} else {
				defender[lp]->QueueMission(MISSION_GUARD_AREA, false);
				defender[lp]->ArchiveTarget = this;
			}
			defender[lp]->Assign_Target((AbstractClass *)enemy);
			risktotal += defender[lp]->Risk();
			if (risktotal > desired) {
				break;
			}
		}
	}

	if (risktotal > desired && enemy->Is_Foot()) {
		((FootClass *)enemy)->BaseAttackTimer = TICKS_PER_MINUTE * Rule->BaseDefenseDelay;
	}
}


// FUNCTION: GAMEMD 0x007087C0
bool TechnoClass::Is_Allowed_To_Retaliate(ObjectClass * attacker, WarheadTypeClass * warhead)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return ReturnFireWeapon(*this,attacker,warhead)>=0;
#else
	if (attacker == NULL) return(false);

	if (!Techno_Type_Class()->CanRetaliate) return(false);

	if (SlaveOwner != NULL || SlaveManager != NULL) return(false);

	if (DrainTarget != NULL && !House->IsHuman) return(false);

	if (CaptureManager != NULL && CaptureManager->CannotControlAnyMore()) return(false);

	if (SpawnManager != NULL) return(false);

	if (House->Is_Human_Player() && TarCom != NULL) return(false);

	if (!Current_Mission_Control().IsRetaliate) return(false);

	if (House->Is_Ally(attacker)) return(false);

	if (attacker->IsDisguisedAs(House)) return(false);

	if (Combat_Damage() <= 0 || !Is_Weapon_Equipped()) return(false);

	TechnoTypeClass const * ttype = Techno_Type_Class();
	int which = What_Weapon_Should_I_Use(attacker);
	FireErrorType error = (FireErrorType)GetFireErrorWithoutRange(attacker, which);
	if (error == FIRE_ILLEGAL || error == FIRE_CANT) return(false);

	if (House->Is_Human_Player() && attacker->RTTI == RTTI_BUILDING &&
			(RTTI == RTTI_INFANTRY && ((InfantryTypeClass const *)ttype)->IsBomber || Has_Ability(ABILITY_C4))) {
		return(false);
	}

	if (House->Is_Human_Player() && RTTI == RTTI_UNIT) {
		BuildingTypeClass const * deploys_into = ((UnitClass const *)this)->Class->DeploysInto;
		if (deploys_into != NULL && deploys_into->IsArtillary) {
			return(false);
		}
	}

	if (House->Is_Human_Player() && !Rule->IsSmartDefense && RTTI != RTTI_BUILDING) {
		if (CurrentMission != MISSION_GUARD_AREA && CurrentMission != MISSION_GUARD && CurrentMission != MISSION_PATROL) {
			return(false);
		}
	}

	if (Is_Foot() && ((FootClass *)this)->Team != NULL && ((FootClass *)this)->Team->Class->IsSuicide) {
		return(false);
	}

	if (!House->Is_Human_Player() && TarCom->Is_Object()
			&& Target_Threat((TechnoClass *)TarCom) > Target_Threat((TechnoClass *)attacker)) {
		return(false);
	}

	if (Is_Foot() && attacker == ((FootClass *)this)->ParasiteEatingMe) {
		return(false);
	}

	WeaponDataStruct const * wdata = Get_Class_Weapon_Data(which);
	WeaponTypeClass const * weapon = wdata->Weapon;
	if (weapon != NULL && weapon->WarheadPtr != NULL) {
		if ((float)weapon->WarheadPtr->Modifier[attacker->Techno_Type_Class()->Armor] > 0.01f) {
			return(true);
		}
		return(false);
	}

	return(true);
#endif
}

// FUNCTION: GAMEMD 0x00708B30
int TechnoClass::Get_Ownable(void) const
{
	return(TClass->Get_Ownable());
}

// FUNCTION: GAMEMD 0x00708B40
int TechnoClass::Risk(void) const
{
	TechnoTypeClass const * ttptr = Techno_Type_Class();
	if (ttptr != NULL) {
		if (Fetch_RTTI() == RTTI_BUILDING) {
			if (GetOccupantCount() > 0) {
				int threat = Rule->ThreatPerOccupant;
				return(threat * GetOccupantCount());
			}
			if (BunkerLinkedItem != NULL) {
				return(BunkerLinkedItem->Techno_Type_Class()->Risk);
			}
		}
		return(ttptr->Risk);
	}

	return(0);
}

// FUNCTION: GAMEMD 0x00708BC0
double TechnoClass::Tiberium_Load(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI==RTTI_INFANTRY) {
		const auto load=GameExtensions::Counters::Gather(*this,-1);
		if (load>=0) return load;
	}
#endif
	if (Techno_Type_Class()->Capacity != 0) {
		double amount = Storage.Get_Total_Amount();
		return(amount / Techno_Type_Class()->Capacity);
	}
	return(0.0);
}

// FUNCTION: GAMEMD 0x00708C10
FacingType TechnoClass::Desired_Load_Dir(ObjectClass * , Cell & moveto) const
{
	moveto = CELL_NONE;
	return(FACING_N);
}

// FUNCTION: GAMEMD 0x00708C30
int TechnoClass::Pip_Count(void) const
{
	double maximum, current;
	switch (Techno_Type_Class()->PipScale) {

		case PIPSCALE_AMMO:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Counters::ReplacesAmmo(*this)) return 0;
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return 0;
#endif
#endif
			current = Ammo;
			maximum = Techno_Type_Class()->Max_Pips();
			break;

		case PIPSCALE_CHARGE:
			if (CaptureManager == NULL) {
				return(0);
			}
			current = CaptureManager->GetControlledCount();
			maximum = Techno_Type_Class()->Max_Pips();
			break;

		case PIPSCALE_PASSENGERS:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (RTTI == RTTI_BUILDING && As_Building(this)->Class->Tunnel.ID)
				return As_Building(this)->Passenger_Cargo().How_Many();
			current = GameExtensions::Units::CabinLoad(*this,false);
#else
			current = Cargo.How_Many();
#endif
			maximum = Techno_Type_Class()->Max_Pips();
			break;

		case PIPSCALE_TIBERIUM:
			current = Storage.Get_Total_Amount();
			maximum = Techno_Type_Class()->Capacity;
			break;

		default:
			return(0);
	}

	int retval = Techno_Type_Class()->Max_Pips() * (current / maximum) + 0.5;
	if (!retval && current > 0) retval = 1;
	return(retval);
}

// FUNCTION: GAMEMD 0x00708D70
DirType TechnoClass::Fire_Direction(void) const
{
	return(Turret_Facing());
}

// FUNCTION: GAMEMD 0x00708D90
void TechnoClass::QueueVoice(int voice)
{
	if (AllowVoice && voice != -1 && House->Is_Player_Control()) {
		QueuedVoiceIndex = voice;
	}
}

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x00708DC0
int TechnoClass::VoiceCapture(void)
{
	if (Techno_Type_Class()->VoiceCapture != -1) {
		QueueVoice(Techno_Type_Class()->VoiceCapture);
	} else {
		VoiceEnter();
	}
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x00708E00
int TechnoClass::VoiceDeploy(void)
{
	if (!unknown_bool_4F8) {
		if (this != NULL && Is_Infantry() && As_Infantry(this)->Is_Deploying()) {
			if (Techno_Type_Class()->VoiceUndeploy != -1) {
				QueueVoice(Techno_Type_Class()->VoiceUndeploy);
			}
		} else if (Techno_Type_Class()->VoiceDeploy != -1) {
			QueueVoice(Techno_Type_Class()->VoiceDeploy);
		}
	}
	unknown_bool_4F8 = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return 0;
#endif
}
#pragma warning(pop)

// FUNCTION: GAMEMD 0x00708EB0
void TechnoClass::Response_Select(void)
{
	if (SlaveOwner != NULL) {
		if (Techno_Type_Class()->VoiceSelectEnslaved.Count()) {
			QueueVoice(Techno_Type_Class()->VoiceSelectEnslaved.Pick(NonCriticalRandomNumber()));
		}
	} else if (Deactivated) {
		if (Techno_Type_Class()->VoiceSelectDeactivated.Count()) {
			QueueVoice(Techno_Type_Class()->VoiceSelectDeactivated.Pick(NonCriticalRandomNumber()));
		}
	} else if (Techno_Type_Class()->VoiceSelect.Count()) {
		QueueVoice(Techno_Type_Class()->VoiceSelect.Pick(NonCriticalRandomNumber()));
	}
}

// FUNCTION: GAMEMD 0x00708FC0
void TechnoClass::Response_Move(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Voice(YR_B_MOVE_VOICE,this,nullptr)) return;
#endif
	if (Techno_Type_Class()->VoiceMove.Count()) {
		QueueVoice(Techno_Type_Class()->VoiceMove.Pick(NonCriticalRandomNumber()));
	}
}

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x00709020
int TechnoClass::VoiceEnter(void)
{
	if (Techno_Type_Class()->VoiceEnter != -1) {
		QueueVoice(Techno_Type_Class()->VoiceEnter);
	} else {
		Response_Move();
	}
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x00709060
int TechnoClass::VoiceHarvest(void)
{
	if (Techno_Type_Class()->VoiceHarvest != -1) {
		QueueVoice(Techno_Type_Class()->VoiceHarvest);
	} else {
		Response_Move();
	}
}
#pragma warning(pop)

// FUNCTION: GAMEMD 0x007090A0
void TechnoClass::Response_Attack(AbstractClass *target)
{
	int voice = What_Weapon_Should_I_Use(target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int slot = voice;
	if (GameExtensions::Battle::Voice(YR_B_ATTACK_VOICE,this,target,slot)) return;
	const auto* data = slot >= 0 ? Get_Class_Weapon_Data(slot) : nullptr;
	const auto* weapon = data ? data->Weapon : nullptr;
#else
	WeaponTypeClass *weapon = Get_Class_Weapon_Data(voice)->Weapon;
#endif

	if (weapon != NULL && weapon->Attack < 0 && Is_Type_Named("FV")) {
		voice = Rule->VoiceIFVRepair;
	} else if (Veterancy.Is_Elite()) {
		if (voice == 0) {
			voice = Techno_Type_Class()->VoicePrimaryEliteWeaponAttack;
		} else {
			voice = Techno_Type_Class()->VoiceSecondaryEliteWeaponAttack;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (voice == -1) {
			voice = slot == 0 ? Techno_Type_Class()->VoicePrimaryWeaponAttack :
				Techno_Type_Class()->VoiceSecondaryWeaponAttack;
		}
#endif
	} else {
		if (voice == 0) {
			voice = Techno_Type_Class()->VoicePrimaryWeaponAttack;
		} else {
			voice = Techno_Type_Class()->VoiceSecondaryWeaponAttack;
		}
	}

	if (Techno_Type_Class()->VoiceAttack.Count() == 0) {
		if (voice != -1) {
		queue:
			QueueVoice(voice);
		}
	} else if (voice != -1) {
		goto queue;
	} else {
		QueueVoice(Techno_Type_Class()->VoiceAttack.Pick(NonCriticalRandomNumber()));
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool YR::ECS::MissionTargeting::Passive(const TechnoClass& actor,Armament known)
{
    if (actor.IsWarpingSomethingOut() || actor.SlaveOwner) return false;
    const auto* type=actor.Techno_Type_Class();
    if (!type || !type->CanPassiveAquire) return false;
    if (actor.RTTI==RTTI_BUILDING && static_cast<const BuildingClass&>(actor).Class->CanBeOccupied &&
        !actor.GetOccupantCount()) return false;
    const bool full=actor.CaptureManager && actor.CaptureManager->CannotControlAnyMore();
    if (actor.Is_Renovator() && actor.House && actor.House->Is_Human_Player() && !Ordinary_Acquisition(actor))
        return false;
    return !full && (known!=Armament::Unknown || actor.Is_Weapon_Equipped());
}

bool YR::ECS::MissionTargeting::Permitted(const TechnoClass& actor,Armament known)
{
    const bool moving=actor.CurrentMission==MISSION_MOVE;
    const auto* foot=actor.Is_Foot() ? static_cast<const FootClass*>(&actor) : nullptr;
    if (moving && !actor.TarCom && foot && foot->Team && foot->Team->Class && actor.House &&
        !actor.House->Is_Human_Player() && !foot->Team->Class->IsSuicide && foot->Team->Class->IsAggressive)
        return true;
    if (!Passive(actor,known)) return false;
    const auto* type=actor.Techno_Type_Class();
    if (moving) {
        if (type->BalloonHover && !foot) return false;
        if (foot && (type->BalloonHover ||
            (actor.RTTI==RTTI_UNIT && static_cast<const UnitClass&>(actor).Class->IsSimpleDeployer)) &&
            foot->NavCom==actor.Get_Cell_Ptr() && (!actor.PlanningToken || actor.PlanningToken->Node_Count()<=0))
            return true;
    }
    if (type->OpportunityFire) return true;
    if (actor.CurrentMission!=MISSION_GUARD &&
        !(actor.CurrentMission==MISSION_UNLOAD && (known==Armament::Factory || FactoryDefense::Armed(actor))))
        return false;
    const int selected=actor.What_Weapon_Should_I_Use(actor.TarCom);
    const int weapon=actor.RTTI==RTTI_INFANTRY ?
        (type->DeployFireWeapon==-1 ? selected : type->DeployFireWeapon) : actor.IsNotSprayAttack();
    if (unsigned(weapon)>=TechnoTypeClass::MAX_WEAPONS || !actor.Is_Valid_Weapon_Index(weapon)) return true;
    const auto* data=actor.Get_Class_Weapon_Data(weapon);
    return !(selected==weapon && data && data->Weapon && data->Weapon->AreaFire);
}

bool YR::ECS::MissionTargeting::Fire(TechnoClass& actor,Armament known)
{
    if (!Permitted(actor,known)) return false;
    const CallbackRegistration change(actor,TargetTracker);
    const auto* previous=actor.TarCom;
    actor.unknown_4FC=::Frame;
    if (!actor.Target_Something_Nearby(actor.Center_Coord(),THREAT_RANGE) ||
        !change.Current(TargetTracker) || !actor.IsActive || actor.DestructionSettled) return false;
    if (actor.TarCom!=previous) actor.ShouldLoseTargetNow=true;
    return true;
}
#endif

// FUNCTION: GAMEMD 0x007091D0
bool TechnoClass::CanPassiveAcquireTargets(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::ECS::MissionTargeting::Passive(*this,YR::ECS::MissionTargeting::Armament::Unknown);
#else
	if (IsWarpingSomethingOut() || SlaveOwner != NULL) {
		return(false);
	}
	if (!Techno_Type_Class()->CanPassiveAquire) {
		return(false);
	}
	if (Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass const *)this)->Class->CanBeOccupied && GetOccupantCount() == 0) {
		return(false);
	}
	bool cannotControl = (CaptureManager != NULL && CaptureManager->CannotControlAnyMore());
	if (Is_Renovator() && House->Is_Human_Player() && !Ordinary_Acquisition(*this)) {
		return(false);
	}
	if (!cannotControl) {
		if (Is_Weapon_Equipped()) {
			return(true);
		}
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x00709290
bool TechnoClass::CanOpportunityFire(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::ECS::MissionTargeting::Permitted(*this,YR::ECS::MissionTargeting::Armament::Unknown);
#else
	if (TarCom == NULL && !House->Is_Human_Player() && Is_Foot() && ((FootClass const *)this)->Team != NULL
		&& !((FootClass const *)this)->Team->Class->IsSuicide && ((FootClass const *)this)->Team->Class->IsAggressive
		&& CurrentMission == MISSION_MOVE) {
		return(true);
	}
	if (!CanPassiveAcquireTargets()) {
		return(false);
	}
	if (CurrentMission == MISSION_MOVE) {
		if (Techno_Type_Class()->BalloonHover) {
			if (!Is_Foot()) {
				return(false);
			}
			if (((FootClass const *)this)->NavCom == Get_Cell_Ptr()) {
				if (PlanningToken == NULL || PlanningToken->Node_Count() <= 0) {
					return(true);
				}
			}
		}
	}
	if (CurrentMission == MISSION_MOVE && this != NULL && Fetch_RTTI() == RTTI_UNIT) {
		UnitClass const * unit = (Fetch_RTTI() == RTTI_UNIT) ? (UnitClass const *)this : NULL;
		if (unit->Class->IsSimpleDeployer) {
			FootClass const * foot = (AbstractFlags & 4) ? (FootClass const *)this : NULL;
			if (foot->NavCom == Get_Cell_Ptr()) {
				if (PlanningToken == NULL || PlanningToken->Node_Count() <= 0) {
					return(true);
				}
			}
		}
	}
	if (Techno_Type_Class()->OpportunityFire) {
		return(true);
	}
	if (CurrentMission != MISSION_GUARD) {
		return(false);
	}
	int weapon = IsNotSprayAttack();
	WeaponDataStruct const * data = Get_Class_Weapon_Data(weapon);
	bool areaFire = (data != NULL && data->Weapon != NULL && data->Weapon->AreaFire);
	bool current = (What_Weapon_Should_I_Use(TarCom) == weapon);
	if (areaFire && current) {
		return(false);
	}
	return(true);
#endif
}

// FUNCTION: GAMEMD 0x00709460
int TechnoClass::FUN_00709460(FireErrorType error) const
{
	if (error == FIRE_ILLEGAL || error == FIRE_CANT || error == FIRE_RANGE) {
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00709480
bool TechnoClass::FUN_00709480(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::ECS::MissionTargeting::Fire(*this,YR::ECS::MissionTargeting::Armament::Unknown);
#else
	bool result = false;
	if (CanOpportunityFire()) {
		AbstractClass * old = TarCom;
		unknown_4FC = ::Frame;
		if ((result = Target_Something_Nearby(Center_Coord(), THREAT_RANGE)) != false) {
			if (TarCom != old) {
				ShouldLoseTargetNow = true;
			}
		}
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x007094E0
bool TechnoClass::Is_Moving_Guarding_Or_Harvesting(void) const
{
	return(CurrentMission == MISSION_MOVE || CurrentMission == MISSION_HARVEST || CurrentMission == MISSION_GUARD);
}

// FUNCTION: GAMEMD 0x00709500
bool TechnoClass::Is_Passive_Mission(void) const
{
	return(CurrentMission == MISSION_SLEEP || CurrentMission == MISSION_ENTER || CurrentMission == MISSION_STOP
		|| CurrentMission == MISSION_AMBUSH || CurrentMission == MISSION_UNLOAD || CurrentMission == MISSION_CONSTRUCTION
		|| CurrentMission == MISSION_DECONSTRUCTION || CurrentMission == MISSION_REPAIR || CurrentMission == MISSION_MISSILE
		|| CurrentMission == MISSION_HARMLESS || CurrentMission == MISSION_WAIT || CurrentMission == MISSION_OPEN);
}

// FUNCTION: GAMEMD 0x00709550
void TechnoClass::Distribute_Fire(void)
{
	if (CurrentTargets.Count() == 0) {
		AttackedTargets.Clear();
		return;
	}

	for (int index = AttackedTargets.Count() - 1; index >= 0; --index) {
		AbstractClass * target = AttackedTargets[index];
		bool found = false;

		for (int current = 0; current < CurrentTargets.Count(); current++) {
			if (target == CurrentTargets[current]) {
				found = true;
				break;
			}
		}

		if (!found) {
			AttackedTargets.Delete_Index(index);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::DistributedChoice choice;
	const int scored = CurrentTargetThreatValues.Count();
	for (int i = 0; i < CurrentTargets.Count(); ++i) {
		choice.Consider(i, i < scored ? CurrentTargetThreatValues[i] : 0, CurrentTargets[i], AttackedTargets);
	}
	if (!choice.hasFresh) AttackedTargets.Clear();
	const int pick = choice.Pick();
	Assign_Target(pick < 0 ? nullptr : CurrentTargets[pick]);
#else
	DynamicVectorClass<AbstractClass *> targets;
	DynamicVectorClass<int> values;

	int attacked = AttackedTargets.Count();
	if (attacked > 0) {
		int count = CurrentTargets.Count();

		for (int index = 0; index < count; index++) {
			AbstractClass * target = CurrentTargets[index];
			bool found = false;

			for (int past = 0; past < attacked; past++) {
				if (target == AttackedTargets[past]) {
					found = true;
					break;
				}
			}

			if (!found) {
				targets.Add(target);
				values.Add(CurrentTargetThreatValues[index]);
			}
		}
	}

	if (targets.Count() == 0) {
		AttackedTargets.Clear();

		int count = CurrentTargets.Count();
		int best = 0;
		AbstractClass * pick = NULL;

		for (int index = 0; index < count; index++) {
			int value = CurrentTargetThreatValues[index];
			if (value > best) {
				best = value;
				pick = CurrentTargets[index];
			}
		}

		Assign_Target(pick);
	} else {
		int best = 0;
		AbstractClass * pick = NULL;
		int index = 0;

		if (index < targets.Count()) {
			do {
				AbstractClass * target = targets[index];

				if (values[index] > best) {
					pick = target;
					best = values[index];
				}

				index++;
			} while (index < targets.Count());
		}

		Assign_Target(pick);
	}
#endif
}

// FUNCTION: GAMEMD 0x00709800
int TechnoClass::Is_Not_Guard_Or_Sticky(FireErrorType error) const
{
	if (error == FIRE_ILLEGAL || error == FIRE_CANT) {
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00709820
bool TechnoClass::Target_Something_Nearby(Coord const & coord, ThreatType threat)
{
	unknown_4FC = ::Frame;
	if (CurrentMission == MISSION_GUARD_AREA) {
		int r = Scen->RandomNumber(0, 2);
		TargetingTimer = Rule->GuardAreaTargetingDelay + r;
	} else {
		int r = Scen->RandomNumber(0, 2);
		TargetingTimer = Rule->NormalTargetingDelay + r;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (GameExtensions::Battle::Enabled(YR_B_SCAN_DELAY))
        TargetingTimer=GameExtensions::Battle::Target(YR_B_SCAN_DELAY,this,nullptr,TargetingTimer.Value(),0,INT32_MAX/2);
#endif
	threat = ThreatType(threat & (THREAT_RANGE|THREAT_AREA));

	if (TarCom != NULL && ShouldLoseTargetNow) {
		int primary = What_Weapon_Should_I_Use(TarCom);
		FireErrorType error = Can_Fire(TarCom, primary, true);
		if (error == FIRE_CANT && SpawnManager != NULL) {
			SpawnManager->ResetTarget();
		} else if (error == FIRE_CANT || error == FIRE_ILLEGAL || error == FIRE_RANGE) {
			Assign_Target(NULL);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!TarCom && GameExtensions::Battle::Enabled(YR_B_SCAN) &&
		!GameExtensions::Battle::Target(YR_B_SCAN,this,nullptr,1,0,1,int(threat))) return false;
	if (GameExtensions::Units::IsPayload(*this)) {
		if (!GameExtensions::Units::PayloadFireAllowed(*this)) return false;
		if (GameExtensions::Units::PayloadSyncTarget(*this)) {
			Assign_Target(Transporter->TarCom);
			return TarCom!=nullptr;
		}
		// Native targeting timer bounds this local search; no extra carrier-side scan.
		threat=THREAT_RANGE;
	}
	const auto* targetingType = Techno_Type_Class();
	if (GameExtensions::TechnoPolicy::AutoTargetOwnPosition(targetingType)) {
		if (GameExtensions::TechnoPolicy::AutoTargetOwnPositionSelf(targetingType)) {
			if (TarCom != this) {
				Assign_Target(NULL);
				TarCom = this;
			}
		} else {
			Assign_Target(&Map[(Coord const &)PositionCoord]);
		}
		return TarCom != NULL;
	}
#endif

	if (TarCom == NULL) {
		AbstractClass * found = Greatest_Threat(threat, coord, false);
		if (Techno_Type_Class()->DistributedFire) {
			Distribute_Fire();
		} else {
			if (found != NULL) {
				Assign_Target(found);
			}
			int weapon = What_Weapon_Should_I_Use(TarCom);
			TechnoClass * target = As_Techno(found);
			WeaponTypeClass const * wp = Get_Class_Weapon_Data(weapon)->Weapon;
			if (target != NULL && wp != NULL && !wp->Bullet->IsInaccurate) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (GameExtensions::Battle::OrderRule(YR_B_POLICY_ESTIMATE,*this,1,target,wp))
#endif
				target->EstimatedHealth -= Estimate_Damage(target, wp);
			}
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (TarCom && GameExtensions::Obs::distributed)
		GameExtensions::Aiming::Rebalance(*this,threat,coord);
#endif
	return(TarCom != NULL);
}

// FUNCTION: GAMEMD 0x007099D0
int TechnoClass::Exit_Object(TechnoClass *, Cell)
{
	return(0);
}

// FUNCTION: GAMEMD 0x007099E0
bool TechnoClass::Is_Ready_To_Random_Animate(void) const
{
	return(IdleTimer == 0);
}

// FUNCTION: GAMEMD 0x00709A20
void TechnoClass::vt_entry_47C(AbstractClass *)
{
}

// FUNCTION: GAMEMD 0x00709A30
void TechnoClass::Assign_Destination(AbstractClass *, bool)
{
}

// FUNCTION: GAMEMD 0x00709A40
bool TechnoClass::Enter_Idle_Mode(bool, bool)
{
	if (TemporalImUsing != NULL && TemporalImUsing->Target != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExtensions::Battle::OrderRule(YR_B_POLICY_KEEP_LOCK,*this,0,TemporalImUsing->Target))
#endif
		TemporalImUsing->LetGo();
	}
	if (!RefreshMegaMission() && IsNotWarpingIn()) {
		TryNextPlanningTokenNode();
	}
	return(false);
}


Point2D Plain_Text_Print_Wide(wchar_t const * text, Surface * surface, Rect const * rect, Point2D const * pt, unsigned fore, unsigned back, TextPrintType flag, int scheme, int unused);

// FUNCTION: GAMEMD 0x00709A90
void TechnoClass::Draw_Pips(Point2D const &point, Point2D const &center, Rect const &window) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::Display::CurrentBattleView;
	using YR::ECS::PipOrder;
	using YR::ECS::PipSlots;
	const auto* type = Techno_Type_Class();
	const bool building = Fetch_RTTI() == RTTI_BUILDING;
	const bool infantry = Fetch_RTTI() == RTTI_INFANTRY;
	const auto* structure = building ? static_cast<const BuildingClass*>(this) : nullptr;
	if (structure && type->PipScale == PIPSCALE_TIBERIUM && !AresIncome::CanStore(*structure->Class)) return;

	const auto generic = GameExtensions::PipSpacing::Generic(building);
	const YR::ECS::PipView view(CurrentBattleView(), {point.X, point.Y}, building, infantry,
		{generic.X, generic.Y}, type->PipScale == PIPSCALE_AMMO);
	const PipPainter paint{static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes),
		static_cast<const ShapeSet*>(ObjectTypeClass::Pip2Shapes), window};

	if (type->SpawnsNumber > 0) {
		const auto* rules = GameExtensions::RuleViews::Type(type);
		const auto step = rules && rules->spawn_step ? Point2D(rules->spawn_step_x, rules->spawn_step_y) : generic;
		const int docked = SpawnManager->CountDockedSpawns();
		view.Spawns(CurrentBattleView(), type->SpawnsNumber, docked, {step.X, step.Y}, paint);
	}
	if (structure && structure->Class->ShowOccupantPips && structure->Class->MaxNumberOccupants > 0) {
		PipSlots seats(structure->Class->MaxNumberOccupants, PipOrder::Garrison);
		const int count = structure->GetOccupantCount();
		// Only occupied indices need sampling. Null entries retain their seat.
		for (int i = 0; i < count && !seats.Full(); ++i) {
			const auto* occupant = structure->Occupants[i];
			seats.Add(occupant ? occupant->Class->OccupyPip : 6);
		}
		view.Seats(CurrentBattleView(), seats, false, paint);
	}

	// Carrier replaces the remaining overlays, never the spawn/garrison rows.
	const bool carrier = GameExtensions::Counters::Slots::Carrier(*this);
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	if (carrier) return;
	if (type->Max_Passengers() > 0) {
		const int capacity = Class_Of()->Max_Pips();
		if (capacity <= 0) return;
		const bool sized = Fetch_RTTI() == RTTI_UNIT && TClass->PassengersBySize;
		const bool absorb = structure && structure->IsAbsorbAllowed();
		PipSlots seats(capacity, absorb ? PipOrder::Absorbed : PipOrder::Cargo);
		// Resolve shared tunnel cargo here. Visit each displayed passenger
		// once without a preliminary size pass or retaining object pointers.
		const auto& manifest = absorb ? structure->Passenger_Cargo() : Cargo;
		const int sling = RTTI == RTTI_UNIT ? static_cast<const UnitClass*>(this)->LiftedUnit : -1;
		auto* passenger = manifest.Attached_Object();
		for (int left=manifest.How_Many(); passenger && left-->0 && !seats.Full();
				passenger=static_cast<FootClass*>(static_cast<ObjectClass*>(passenger->Next))) {
			if (sling>=0 && passenger->Fetch_ID()==sling && passenger->Transporter==this) continue;
			const auto kind = passenger->Fetch_RTTI();
			const int frame = kind == RTTI_INFANTRY ? static_cast<InfantryClass const*>(passenger)->Class->Pip
				: kind == RTTI_UNIT ? (absorb ? 4 : 5) : 1;
			seats.Add(frame, sized ? int(passenger->Techno_Type_Class()->Size) : 1);
		}
		view.Seats(CurrentBattleView(), seats, type->Gunner, paint);
	} else {
		// Pip_Count and ReplacesAmmo have separate extension dispatch points.
		const int count = Pip_Count();
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		const int maximum = type->Max_Pips();
		if (type->PipScale == PIPSCALE_CHARGE) {
			bool flash = false;
			const bool overloaded = CaptureManager && CaptureManager->IsOverloading(&flash);
			view.Charge(CurrentBattleView(), maximum, count, overloaded, flash, paint);
		} else if (type->PipScale == PIPSCALE_TIBERIUM) {
			if (type->Capacity <= 0) return;
			const float gold = Storage.Get_Amount(0), gems = Storage.Get_Amount(2);
			const float ore = Storage.Get_Amount(3), other = Storage.Get_Amount(1);
			view.Minerals(CurrentBattleView(), maximum, type->Capacity, ore, gems, gold, other, paint);
		} else if (type->PipScale == PIPSCALE_AMMO) {
			if (GameExtensions::Counters::ReplacesAmmo(*this)) return;
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
			view.Ammunition(CurrentBattleView(), maximum, count, Ammo, type->PipWrap, paint);
		}
	}

	const int kind = GameExtensions::RuleViews::HealingKind(type);
	if (kind && House && (kind == 1 ? House->FUN_0050D9C0() : House->FUN_0050D9D0())) {
		const int period = kind == 1 ? Rule->SelfHealInfantryFrames : Rule->SelfHealUnitFrames;
		const bool flash = period > 0 && Frame % period <= 5 && Strength < type->MaxStrength;
		int frame = kind == 1 ? 13 : 20;
		Point2D offset = infantry ? Point2D(19, -35) : Point2D(38, -32);
		GameExtensions::RuleViews::HealingPip(type, kind, frame, offset.X, offset.Y);
		if (!building) offset.Y += TClass->PixelSelectionBracketDelta;
		if (period > 0) view.Healing(CurrentBattleView(), frame, {offset.X, offset.Y}, flash, paint);
	}
#else
	int i;
	Point2D offset(4, 2);
	Point2D xy = point + Point2D(6, -1);
	ShapeSet const *pip_shapes = (ShapeSet const *)Class_Of()->PipShapes;
	ShapeSet const *pips1 = (ShapeSet const *)Class_Of()->PipShapes;
	ShapeSet const *pips2 = (ShapeSet const *)Class_Of()->Pip2Shapes;
	bool building = Fetch_RTTI() == RTTI_BUILDING;
	if (!building) {
		xy = point + Point2D(-5, 0);
		offset = Point2D(4, 0);
		pip_shapes = pips2;
	}
	if (Fetch_RTTI() == RTTI_INFANTRY) xy = xy + Point2D(11, 0);
	if (building && Techno_Type_Class()->PipScale == PIPSCALE_TIBERIUM) return;
	int spawns = Techno_Type_Class()->SpawnsNumber;
	if (spawns > 0) {
        const Point2D spawnStep=offset;
		int docked = SpawnManager->CountDockedSpawns();
		for (i = 0; i < spawns; i++) {
			int full = 1;
			int empty = 0;
			Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, i < docked ? full : empty, xy + spawnStep * i, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
		}
	}
	if (building) {
		BuildingClass const *self = static_cast<BuildingClass const *>(this);
		int occupants = self->Class->MaxNumberOccupants;
		int count = self->GetOccupantCount();
		if (self->Class->ShowOccupantPips && occupants > 0) {
			for (i = 0; i < occupants; i++) {
				int frame;
				if (i < count && self->Occupants[i] != NULL) frame = self->Occupants[i]->Class->OccupyPip;
				else frame = 6;
				Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, frame, xy + offset * i, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
			}
		}
	}
	if (Techno_Type_Class()->Max_Passengers() > 0) {
		Point2D shift(0, 0);
		int pips = Class_Of()->Max_Pips();
		Techno_Type_Class();
		int *colors = new int[pips];
		for (int c = 0; c < pips; c++) colors[c] = 0;
		int passengers = Cargo.How_Many();
		int index = Cargo.GetTotalSize() - 1;
		if (this && Fetch_RTTI() == RTTI_BUILDING && As_Building(this)->IsAbsorbAllowed()) {
			ObjectClass const *object = Cargo.Attached_Object();
			for (i = 0; i < passengers && object; i++) {
				if (object->Fetch_RTTI() == RTTI_INFANTRY) colors[i] = static_cast<InfantryClass const *>(object)->Class->Pip;
				else colors[i] = object->Fetch_RTTI() == RTTI_UNIT ? 4 : 1;
				object = object->Next;
			}
		} else {
			if (index >= pips) {
				delete colors;
				return;
			}
			ObjectClass const *object = Cargo.Attached_Object();
			for (i = 0; i < passengers && object; i++) {
				if (object->Fetch_RTTI() == RTTI_INFANTRY) {
					int size = (int)(static_cast<TechnoClass const *>(object)->Techno_Type_Class()->Size - 1.0);
					for (int k = size; k > 0; k--) colors[index--] = 3;
					colors[index] = static_cast<InfantryClass const *>(object)->Class->Pip;
				} else if (object->Fetch_RTTI() == RTTI_UNIT) {
					int size = (int)(static_cast<TechnoClass const *>(object)->Techno_Type_Class()->Size - 1.0);
					for (int k = size; k > 0; k--) colors[index--] = 3;
					colors[index] = 5;
				} else colors[index] = 1;
				object = object->Next;
				index--;
			}
		}
		int start = 0;
		if (Techno_Type_Class()->Gunner) {
			Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, colors[0], xy, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
			start = 1;
			shift = offset * 2;
		}
		for (int j = start; j < pips; j++) {
			Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, colors[j], xy + shift + offset * j, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
		}
		delete colors;
	} else {
		int pips = Pip_Count();
		int maximum = Techno_Type_Class()->Max_Pips();
		if (Techno_Type_Class()->PipScale == PIPSCALE_CHARGE) {
			for (i = 0; i < maximum; i++) {
				int frame = 0;
				if (i < pips) frame = 1;
				Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, frame, xy + offset * i, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
			}
			bool flag = false;
			if (CaptureManager && CaptureManager->IsOverloading(&flag)) {
				int overload_frame = 3;
				int ordinary_frame = 4;
				int frame = flag ? overload_frame : ordinary_frame;
				Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, frame, xy + offset * i, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
			}
		}
		if (Techno_Type_Class()->PipScale == PIPSCALE_TIBERIUM) {
			float gold = Storage.Get_Amount(0);
			float gems = Storage.Get_Amount(2);
			float ore = Storage.Get_Amount(3);
			float other = Storage.Get_Amount(1);
			int greenpips = (int)(maximum * ((double)(ore + gems + gold) / Techno_Type_Class()->Capacity) + 0.5);
			int bluepips = (int)(maximum * ((double)other / Techno_Type_Class()->Capacity) + 0.5);
			for (i = 0; i < maximum; i++) {
				int shape = 0;
				if (bluepips > 0) {
					shape = 5;
					bluepips--;
				} else if (greenpips > 0) {
					shape = 2;
					greenpips--;
				}
				Draw_Shape(*LogicalSurface, *NormalDrawer, pip_shapes, shape, xy + offset * i, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
			}
		} else if (Techno_Type_Class()->PipScale == PIPSCALE_AMMO) {
			int wrap = Techno_Type_Class()->PipWrap;
			if (wrap == 0) {
				int left = pips;
				for (int i = 0; i < maximum; i++) {
					if (left > 0) {
						left--;
						Draw_Shape(*LogicalSurface, *NormalDrawer, pips2, 13, xy + offset * i - Point2D(0, 3), window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
					}
				}
			} else {
				int rows = maximum / wrap;
				for (i = 0; i < wrap; i++) {
					int frame = 14;
					for (int j = rows - 1; j >= 0; j--) {
						if (i + j * wrap < Ammo) {
							frame = j + 15;
							break;
						}
					}
					Draw_Shape(*LogicalSurface, *NormalDrawer, pips2, frame, xy + offset * i - Point2D(0, 3), window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
				}
			}
		}
	}
	bool selfheal = false;
	bool flash = false;
	int healframe = 13;
	Point2D heal_offset(0, 0);
	if (Fetch_RTTI() == RTTI_INFANTRY || (Fetch_RTTI() == RTTI_UNIT && Techno_Type_Class()->Organic)) {
		if (House->FUN_0050D9C0()) {
			selfheal = true;
			if (Frame % Rule->SelfHealInfantryFrames <= 5 && Strength < Techno_Type_Class()->MaxStrength) flash = true;
			healframe = 13;
		}
	}
	if (Fetch_RTTI() == RTTI_UNIT && !Techno_Type_Class()->Organic) {
		if (House->FUN_0050D9D0()) {
			selfheal = true;
			if (Frame % Rule->SelfHealUnitFrames <= 5 && Strength < Techno_Type_Class()->MaxStrength) flash = true;
			healframe = 20;
		}
	}
	if (Fetch_RTTI() == RTTI_UNIT) { heal_offset = Point2D(38, -32); }
	else if (Fetch_RTTI() == RTTI_INFANTRY) { heal_offset = Point2D(19, -35); }
	if (selfheal) {
		if (flash) Draw_Shape(*LogicalSurface, *NormalDrawer, pips1, healframe, heal_offset + xy, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_DARKEN));
		else Draw_Shape(*LogicalSurface, *NormalDrawer, pips1, healframe, heal_offset + xy, window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
	}
#endif
	if (Fetch_RTTI() != RTTI_BUILDING) Draw_Text_Overlay(point + Point2D(-10, 10), point, window);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Mobile badges are drawn by Draw_Health_Bar even when Draw_Pips exits early.
	if (!building) return;
#endif
	if (Group >= 0 && Group < 10) {
		int group = Group + 1;
		if (group == 10) group = 0;
		int yval = Fetch_RTTI() == RTTI_INFANTRY ? -36 : -33;
		wchar_t text[10];
		swprintf(text, L"%d", group < 10 ? group : 0);
		Point2D where = point + Point2D(-4, yval - 3);
		Rect box = Drawing_GetTextDimensions(text, where, 0x49, 2, -2);
		box = Intersect(box, window);
		box.X--;
		box.Width++;
		RGBClass color = House->RemapColorRGB;
		int pixel = DSurface::Build_Hicolor_Pixel(color);
		LogicalSurface->Fill_Rect(box, 0);
		LogicalSurface->Draw_Rect(box, pixel);
		Plain_Text_Print_Wide(text, LogicalSurface, &window, &where, pixel, 0, (TextPrintType)0x49, -1, 1);
	}
}

// FUNCTION: GAMEMD 0x0070A990
void TechnoClass::DrawVeterancyPips(Point2D const & point, Rect const & rect) const
{
	ShapeSet const * shapes = (ShapeSet const *)Class_Of()->PipShapes;
	int frame = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* badgeType=Techno_Type_Class();
	const HouseClass* badgeOwner=House;
	const bool masked=PlayerPtr && !Session.MultiplayerObserver && IsDisguised() &&
		!IsClearlyVisibleTo(PlayerPtr) && !GameExtensions::Modules::BlinkVisible(*this);
	if (masked) {
		badgeType=GameExtensions::Modules::DisguiseType(*this);
		if (!badgeType) return; // Trees and overlays have no rank.
		badgeOwner=GetDisguiseHouse(true);
		shapes=static_cast<const ShapeSet*>(badgeType->PipShapes);
	}
	auto const &icons = badgeType->Insignia;
	if (Veterancy.Is_Dumbass()) {
		frame = 19;
	} else if (Veterancy.Is_Elite()) {
		frame = icons.Elite.Resolve(shapes, 15);
	} else if (Veterancy.Is_Veteran()) {
		frame = icons.Veteran.Resolve(shapes, 14);
	} else {
		if (icons.Rookie.Frame || icons.Rookie.Image)
			frame = icons.Rookie.Resolve(shapes, -1);
	}
	const bool badge=GameExtensions::Battle::Enabled(YR_B_BADGE);
	if (!shapes || frame>=shapes->Get_Count()) frame=-1;
	if (frame<0 && !badge && !GameExtensions::Battle::Enabled(YR_B_INSIGNIA)) return;
	if (!icons.Visible(Rule->EnemyInsignia, Session.MultiplayerObserver) &&
		(!PlayerPtr || !badgeOwner || !badgeOwner->Is_Ally(PlayerPtr))) return;
#else
	if (Veterancy.Is_Veteran()) {
		frame = 14;
	}
	if (Veterancy.Is_Elite()) {
		frame = 15;
	}
	if (Veterancy.Is_Dumbass()) {
		frame = 19;
	} else if (frame == -1) {
		return;
	}
#endif

	Point2D xy = point + Point2D(5, 2);
	if (RTTI != (RTTIType)15) {
		xy.X += 5;
		xy.Y += 4;
	}
#if defined(YR_X64_DX11)
	const GameExtensions::Battle::BadgeView view{*badgeType,badgeOwner,masked};
	if (!GameExtensions::Battle::BadgePosition(*this,view,xy.X,xy.Y,point.X,point.Y)) return;
	if (!YR::Display::ActorCurrent(this)) return;
	if (!masked && GameExtensions::Battle::Enabled(YR_B_INSIGNIA)) {
		const auto opt=GameExtensions::Battle::Picture(YR_B_INSIGNIA,this,frame,1000);
		if (!YR::Display::ActorCurrent(this)) return;
		if (!opt.visible && (frame>=0 || !badge)) return;
		if (shapes && opt.frame>=0 && opt.frame<shapes->Get_Count()) frame=opt.frame;
		xy.X+=opt.dx;
		xy.Y+=opt.dy;
	}
	ConvertClass* drawer=NormalDrawer;
	if (badge) GameExtensions::Battle::Badge(*this,view,shapes,frame,drawer);
	if (!YR::Display::ActorCurrent(this)) return;
	if (frame<0 || !drawer || !shapes) return;
	Draw_Unit_Marker(*drawer, shapes, frame, xy, rect, SHAPE_ALPHA, -2);
#else
	if (frame<0 || !shapes) return;
	Draw_Shape(*LogicalSurface, *NormalDrawer, shapes, frame, xy, rect, ShapeFlags_Type(0xE00), NULL, -2, ZGRAD_GROUND, 1000);
#endif
}

Point2D Simple_Text_Print_Wide(wchar_t const * text, Surface * surface, Rect const * bounds, Point2D const * pt, unsigned fore, unsigned back, TextPrintType flags, int unused);


// FUNCTION: GAMEMD 0x0070AA60
void TechnoClass::Draw_Text_Overlay(Point2D const & point1, Point2D const & point2, Rect const & cliprect) const
{
	wchar_t buffer[128];
	wchar_t const * text;

	if (RTTI == RTTI_BUILDING && ((BuildingClass const *)this)->Class->Power > 0 && !IsLeader) {
		swprintf(buffer, StringTable::LoadString("TXT_POWER_DRAIN2", NULL, "D:\\ra2mdpost\\Techno.CPP", 15483), House->Power_Output(), House->Power_Drain());
		Rect box = Drawing_GetTextDimensions(buffer, point2, 0x149, 4, 2);
		box = Intersect(box, cliprect);
		int color = DSurface::Build_Hicolor_Pixel(House->RemapColorRGB);
		LogicalSurface->Fill_Rect(box, 0);
		LogicalSurface->Draw_Rect(box, color);
		Simple_Text_Print_Wide(buffer, LogicalSurface, &cliprect, &point2, color, 0, (TextPrintType)0x149, 1);
	}

	if (IsLeader) {
		text = StringTable::LoadString("TXT_PRIMARY", NULL, "D:\\ra2mdpost\\Techno.CPP", 15502);
		if (RTTI == RTTI_BUILDING && ((BuildingClass const *)this)->Class->Width() == 1) {
			text = StringTable::LoadString("TXT_PRI", NULL, "D:\\ra2mdpost\\Techno.CPP", 15504);
		}
		Rect box = Drawing_GetTextDimensions(text, point2, 0x149, 4, 2);
		box = Intersect(box, cliprect);
		int color = DSurface::Build_Hicolor_Pixel(House->RemapColorRGB);
		LogicalSurface->Fill_Rect(box, 0);
		LogicalSurface->Draw_Rect(box, color);
		Simple_Text_Print_Wide(text, LogicalSurface, &cliprect, &point2, color, 0, (TextPrintType)0x149, 1);
	}
}

// FUNCTION: GAMEMD 0x0070AD50
Cell TechnoClass::Find_Exit_Cell(TechnoClass const * techno, unsigned) const
{
	return(Docking_Coord((TechnoClass *)techno).As_Cell());
}

// FUNCTION: GAMEMD 0x0070ADA0
int TechnoClass::Refund_Amount(void) const
{
	return(Techno_Type_Class()->GetRefund(House, false));
}

// FUNCTION: GAMEMD 0x0070ADC0
void TechnoClass::Look(bool incremental, bool dontmap)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::SightAudience audience(*this,1,false);
#endif
	if (IsInPlayfield && (!House->Class->IsMultiplayPassive || Session.Type == GAME_NORMAL)) {
		Coord position = PositionCoord;
		int sight_increase = 10 * (position.Z / Rule->LeptonsPerSightIncrease);
		if (sight_increase > SightIncrease) {
			incremental = false;
		}
		SightIncrease = sight_increase;

		int sight_range = Techno_Type_Class()->SightRange * (SightIncrease * 0.01 + 1.0);
		if (Has_Ability(ABILITY_SIGHT) && Rule->VeteranSight != 0.0) {
			sight_range *= Rule->VeteranSight;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		sight_range=GameExtensions::Battle::Target(YR_B_SIGHT,this,nullptr,sight_range,0,MAP_CELL_W);
#endif
		if (sight_range) {
			Coord reveal = PositionCoord;
			Map.RevealArea1(&reveal, sight_range, House, incremental, dontmap, false, true, true);
		}
	}
}

// FUNCTION: GAMEMD 0x0070AF50
void TechnoClass::UpdateSight(bool incremental, bool flag, bool use_house, HouseClass * house, int override_range)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsInPlayfield && House && House->Class && !House->Class->IsMultiplayPassive) {
		const auto *type = Techno_Type_Class();
		if (!type) return;
		GameExtensions::Battle::SightAudience audience(*this,2,use_house);
		if (use_house && house && house==PlayerPtr && type->RevealToAll && !override_range &&
			GameExtensions::Battle::Enabled(YR_B_REVEAL_RADIUS)) {
			const int radius=GameExtensions::Battle::RevealRadius(*this,type->SightRange);
			if (radius==0) return;
			if (radius>0) override_range=radius;
		}
		if (type->SightRange != 0 || override_range != 0) {
#else
	if (IsInPlayfield && !House->Class->IsMultiplayPassive) {
		if (Techno_Type_Class()->SightRange != 0 || override_range != 0) {
#endif
			Coord position = PositionCoord;
			int sight_increase = 10 * (position.Z / Rule->LeptonsPerSightIncrease);
			if (sight_increase > SightIncrease) {
				incremental = false;
			}
			SightIncrease = sight_increase;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int sight_range = type->SightRange * (SightIncrease * 0.01 + 1.0);
#else
			int sight_range = Techno_Type_Class()->SightRange * (SightIncrease * 0.01 + 1.0);
#endif
			if (Has_Ability(ABILITY_SIGHT) && Rule->VeteranSight != 0.0) {
				sight_range *= Rule->VeteranSight;
			}
			if (override_range != 0) {
				sight_range = override_range;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            sight_range=GameExtensions::Battle::Target(YR_B_SIGHT,this,nullptr,sight_range,0,MAP_CELL_W);
#endif

			if (!unknown_bool_250) {
				unknown_bool_250 = true;
				LastSightCoords = PositionCoord;
				LastSightRange = sight_range;
				if (sight_range != 0) {
					if (use_house && house != NULL) {
						Coord reveal = PositionCoord;
						Map.RevealArea2(&reveal, sight_range, house, incremental, flag, false, true, false);
					} else {
						Coord reveal = PositionCoord;
						Map.RevealArea2(&reveal, sight_range, House, incremental, flag, false, true, false);
					}
				}
			} else if (use_house && sight_range != 0 && house != NULL) {
				Coord reveal = PositionCoord;
				Map.RevealArea2(&reveal, sight_range, house, incremental, flag, false, true, false);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0070B1D0
void TechnoClass::vt_entry_48C(bool incremental, bool flag, bool use_house, HouseClass * house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::SightAudience audience(*this,3,use_house);
	if (IsInPlayfield && House && House->Class && !House->Class->IsMultiplayPassive) {
#else
	if (IsInPlayfield && !House->Class->IsMultiplayPassive) {
#endif
		if (unknown_bool_250) {
			int range = LastSightRange;
			unknown_bool_250 = false;
			if (range != 0) {
				if (use_house && house != NULL) {
					Map.RevealArea2(&LastSightCoords, range, house, incremental, flag, false, true, true);
					return;
				}
				if (LastSightRange != 0) {
					Map.RevealArea2(&LastSightCoords, range, House, incremental, flag, false, true, true);
				}
			}
		} else if (use_house && LastSightRange != 0 && house != NULL) {
			Map.RevealArea2(&LastSightCoords, LastSightRange, house, incremental, flag, false, true, true);
		}
	}
}

// FUNCTION: GAMEMD 0x0070B280
void TechnoClass::vt_entry_3D8(Coord const & coord, float force, bool flag)
{
	if (
#ifdef YR_UNIT_GLB
		((RTTI==RTTI_UNIT || RTTI==RTTI_AIRCRAFT) && YR::Glb::Find(Techno_Type_Class())) ||
#endif
		(Techno_Type_Class()->Voxel.VoxLib != NULL && !Techno_Type_Class()->Voxel.VoxLib->Load_Failed())) {
		Coord pos = PositionCoord;
		Vector3 vec1;
		vec1.X = pos.X - coord.X;
		vec1.Y = coord.Y - pos.Y;
		vec1.Z = pos.Z - coord.Z;
		Vector3 vec2 = vec1;

		double theta = PrimaryFacing.Current().As_Radian();
		float sangle = fastmath::sin(theta);
		Vector3 facing(fastmath::cos(theta), sangle, 0.0f);

		float dist1 = (float)fastmath::sqrt((double)vec1.X * vec1.X + (double)vec1.Y * vec1.Y + (double)vec1.Z * vec1.Z);

		float scale = (0.04f - dist1 * 0.000025f) * force / Techno_Type_Class()->Weight;

		if (fabs(dist1) >= 0.00002 && scale >= 0.01f) {
			if (scale > 0.05f) {
				scale = 0.05f;
			}

			vec2.Z = 0.0;
			double len = fastmath::sqrt(vec2.X * vec2.X + vec2.Y * vec2.Y);

			Vector3 normal;
			if (len != 0.0) {
				normal = vec2 / len;
			} else {
				normal = vec2;
			}

			float forward = normal * facing;
			Vector3 side = Vector3::Cross_Product(normal, facing);
			float dist2 = (float)fastmath::sqrt((double)side.X * side.X + (double)side.Y * side.Y + (double)side.Z * side.Z);
			float c2 = facing.X;
			float s2 = sangle;
			float c3 = facing.X;
			float s3 = sangle;
			if (fabs(c2 * forward - s2 * dist2 - normal.X) > 0.0002 || fabs(c3 * dist2 + s3 * forward - normal.Y) > 0.0002) {
				dist2 = -dist2;
			}
			RockingForwardsPerFrame = flag ? forward * scale : forward * scale * 0.5f;
			RockingSidewaysPerFrame = -(dist2 * scale);
		}
	}
}

// FUNCTION: GAMEMD 0x0070B570
void TechnoClass::Try_To_Cloak(void)
{
	bool positive = AngleRotatedSideways > 2e-05;
	bool negative = AngleRotatedSideways < -2e-05;

	if (IsSinking) {
		if ((AngleRotatedForwards < 0.0f ? -AngleRotatedForwards : AngleRotatedForwards) < (float)(M_PI / 4)) {
			switch (PrimaryFacing.Current().As_Dir8()) {
				case 0:
				case 6:
				case 7:
					AngleRotatedForwards -= 0.01;
					return;

				default:
					AngleRotatedForwards += 0.01;
					return;
			}
		}
		return;
	}

	if (IsCrashing) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Is_Foot() && !TClass->TiltCrashJumpjet &&
			JumpjetLocomotionClass::From(static_cast<FootClass*>(this)->Locomotion)) return;
#endif
		AngleRotatedForwards += RockingForwardsPerFrame;
		AngleRotatedSideways += RockingSidewaysPerFrame;
		if (Techno_Type_Class()->BalloonHover) {
			AngleRotatedForwards = MAX(AngleRotatedForwards, (float)(-M_PI / 4));
			AngleRotatedSideways = MAX(AngleRotatedSideways, (float)(-M_PI / 4));
			AngleRotatedSideways = MIN(AngleRotatedSideways, (float)(M_PI / 4));
		}
		return;
	}

	bool over = false;
	if (AngleRotatedSideways > (float)(M_PI / 2)) over = true;
	if (AngleRotatedSideways < (float)(-M_PI / 2)) over = true;

	if (RockingSidewaysPerFrame != 0.0f) {
		float old = AngleRotatedSideways;
		AngleRotatedSideways += RockingSidewaysPerFrame;
		if (AngleRotatedSideways > (float)(M_PI / 4) && DirectRockerLinkedUnit == NULL && !over && old < (float)(M_PI / 4)) {
			AngleRotatedSideways = (float)(M_PI / 4);
			RockingSidewaysPerFrame = 0.0f;
		} else if (AngleRotatedSideways < (float)(-M_PI / 4) && DirectRockerLinkedUnit == NULL && !over && old > (float)(-M_PI / 4)) {
			AngleRotatedSideways = (float)(-M_PI / 4);
			RockingSidewaysPerFrame = 0.0f;
		}

		if (positive) {
			if (RockingSidewaysPerFrame > 0.0f) {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingSidewaysPerFrame -= Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingSidewaysPerFrame += 0.002f;
				} else {
					RockingSidewaysPerFrame -= 0.002f;
				}
			} else {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingSidewaysPerFrame -= Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingSidewaysPerFrame += 0.002f;
				} else {
					RockingSidewaysPerFrame -= 0.002f * 2.5;
				}
			}
		} else {
			if (RockingSidewaysPerFrame < 0.0f) {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingSidewaysPerFrame += Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingSidewaysPerFrame -= 0.002f;
				} else {
					RockingSidewaysPerFrame += 0.002f;
				}
			} else {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingSidewaysPerFrame += Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingSidewaysPerFrame -= 0.002f;
				} else {
					RockingSidewaysPerFrame += 0.002f * 2.5;
				}
			}
		}
	} else {
		AngleRotatedSideways = 0.0f;
	}

	if ((positive && AngleRotatedSideways < 2e-05) || (negative && AngleRotatedSideways > -2e-05)) {
		RockingSidewaysPerFrame = 0.0f;
		AngleRotatedSideways = 0.0f;
	}

	positive = AngleRotatedForwards > 2e-05;
	negative = AngleRotatedForwards < -2e-05;

	over = false;
	if (AngleRotatedForwards > (float)(M_PI / 2)) over = true;
	if (AngleRotatedForwards < (float)(-M_PI / 2)) over = true;

	if (RockingForwardsPerFrame != 0.0f) {
		float old = AngleRotatedForwards;
		float angle = RockingForwardsPerFrame + AngleRotatedForwards;
		AngleRotatedForwards = angle;
		float limit = (float)(M_PI / 4);
		if (Is_Foot() && ((FootClass *)this)->IsCrushing) {
			limit = (float)(M_PI / 10);
		}
		if (angle > limit && DirectRockerLinkedUnit == NULL && !over && old < limit) {
			AngleRotatedForwards = limit;
			RockingForwardsPerFrame = 0.0f;
		} else if (angle < -limit && DirectRockerLinkedUnit == NULL && !over && old > -limit) {
			AngleRotatedForwards = -limit;
			RockingForwardsPerFrame = 0.0f;
		}

		if (positive) {
			if (RockingForwardsPerFrame > 0.0f) {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingForwardsPerFrame -= Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingForwardsPerFrame += 0.002f;
				} else {
					RockingForwardsPerFrame -= 0.002f * 2.5;
				}
			} else {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingForwardsPerFrame -= Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingForwardsPerFrame += 0.002f;
				} else {
					RockingForwardsPerFrame -= 0.002f * 2.5;
				}
			}
		} else {
			if (RockingForwardsPerFrame < 0.0f) {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingForwardsPerFrame += Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingForwardsPerFrame -= 0.002f;
				} else {
					RockingForwardsPerFrame += 0.002f * 2.5;
				}
			} else {
				if (DirectRockerLinkedUnit != NULL && !over) {
					RockingForwardsPerFrame += Rule->FallBackCoefficient * 0.002f;
				} else if (over) {
					RockingForwardsPerFrame -= 0.002f;
				} else {
					RockingForwardsPerFrame += 0.002f * 2.5;
				}
			}
		}
	} else {
		AngleRotatedForwards = 0.0f;
	}

	if ((positive && AngleRotatedForwards < 2e-05) || (negative && AngleRotatedForwards > -2e-05)) {
		RockingForwardsPerFrame = 0.0f;
		AngleRotatedForwards = 0.0f;
	}

	if (AngleRotatedSideways > (float)M_PI || AngleRotatedSideways < (float)-M_PI || AngleRotatedForwards > (float)M_PI || AngleRotatedForwards < (float)-M_PI) {
		int damage = Techno_Type_Class()->MaxStrength;
		Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
	}
}

// FUNCTION: GAMEMD 0x0070BCB0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Coord PredictShotCoord(const TechnoClass& shooter, AbstractClass* aim, const WeaponTypeClass* gun)
{
	if (!aim) return COORD_NONE;
	if (aim->RTTI==RTTI_BUILDING) return static_cast<const BuildingClass*>(aim)->Target_Coord();
	Coord coord = aim->As_Coord();
	if (aim->RTTI!=RTTI_UNIT) return coord;
	auto* unit = static_cast<UnitClass*>(aim);
	if (!unit->Locomotion->Is_Moving()) return coord;
	const int speed = unit->Current_Speed();
	const int distance = shooter.Distance(aim);
	const bool borrowed = gun!=nullptr;
	if (!gun) {
		const auto* slot = shooter.GetTurretWeapon();
		if (!slot || !slot->Weapon) return coord;
		gun = slot->Weapon;
	}
	const int projectileSpeed = gun->Get_Speed(distance);
	if (borrowed && projectileSpeed==0) return coord;
	const int travel = double(distance) / (projectileSpeed * 0.9) * speed;
	return Move_Coord(coord,unit->PrimaryFacing.Current(),travel);
}

Coord TechnoClass::Predict_Target_Coord(void) const
{
	return PredictShotCoord(*this,TarCom,nullptr);
}
#else
Coord TechnoClass::Predict_Target_Coord(void) const
{
	Coord coord = COORD_NONE;

	if (TarCom != NULL) {
		coord = TarCom->As_Coord();

		if (TarCom != NULL && TarCom->RTTI == RTTI_UNIT) {
			UnitClass * unit = (UnitClass *)TarCom;

			if (unit != NULL && unit->Locomotion->Is_Moving()) {
				int speed = unit->Current_Speed();
				int distance = Distance(TarCom);
				WeaponDataStruct const * wdata = GetTurretWeapon();

				if (wdata != NULL) {
					WeaponTypeClass const * weapon = wdata->Weapon;

					if (weapon != NULL) {
						double range = distance;
						int travel = range / (weapon->Get_Speed(distance) * 0.9) * speed;

						coord = Move_Coord(coord, unit->PrimaryFacing.Current(), travel);
					}
				}
			}
		}
	}

	return coord;
}

#endif

// FUNCTION: GAMEMD 0x0070BE50
int TechnoClass::Get_Predator_Offset(void) const
{
	return((Fetch_ID() + (int)WarpFactor) % 400);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoClass::Apply_Self_Heal()
{
	const int amount = Self_Heal_Amount();
	if (!amount) return;
	YR::Common::Combat::Engine::SetHealth(*this, Strength + amount, YR::Common::Combat::Change::Heal);
	const bool healthy = HealthRatio > Rule->ConditionYellow;
	if (healthy && RTTI == RTTI_BUILDING) {
		auto & site = *static_cast<BuildingClass *>(this);
		if (site.IsDamagedAnims) {
			site.Set_Anim_Damage_State(false);
			site.Mark(MARK_CHANGE);
		}
	}
	if ((healthy || HeightAGL < -10) && ParticleSystems[ATTACHED_PARTICLE_DAMAGE])
		ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
}

int TechnoClass::Self_Heal_Amount() const
{
	auto *type = Techno_Type_Class();
	if (Strength <= 0 || Strength >= type->MaxStrength ||
		(!type->IsSelfHealing && !Has_Ability(ABILITY_SELF_HEAL)) || (int)SelfHealDelay > 0) return 0;
	auto const &heal = type->Healing;
	const int interval = heal.Interval ? heal.Interval : AresPayload::SelfHeal::Frames(Rule->RepairRate);
	if (::Frame % interval) return 0;
	const int rank = 2 - Veterancy.Remaining_Levels();
	const int missing = int(type->MaxStrength * heal.Limit[rank]) - Strength;
	return missing > 0 ? MIN(heal.Amount[rank], missing) : 0;
}
#endif

// FUNCTION: GAMEMD 0x0070BE80
bool TechnoClass::Should_Self_Heal_Now(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Self_Heal_Amount() > 0;
#else
	if (!TClass->IsSelfHealing) {
		if (!Has_Ability(ABILITY_SELF_HEAL)) {
			return(false);
		}
	}
	if ((::Frame % (int)(Rule->RepairRate * TICKS_PER_MINUTE)) != 0) {
		return(false);
	}
	int health = Strength;
	if (health == TClass->MaxStrength) {
		return(false);
	}
	if (health != 0) {
		return(true);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x0070BF50
HRESULT STDMETHODCALLTYPE TechnoClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The base read replaces the local RTTI vtable with the writer's image.
	const bool unitImage = Fetch_RTTI() == RTTI_UNIT;
	GameExtensions::Counters::Clear(CounterData);
	CurrentTargetThreatValues.Clear();
	CurrentTargets.Clear();
	AttackedTargets.Clear();
	if (Effects.Head) Effects.Clear();
	GameExtensions::Obs::Clear(*this);
#endif
	HRESULT result = BASECLASS::Load(stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The image contains pointers from the saved process, even if a later
	// radio record was truncated. Never release or follow those addresses.
	new (&CurrentTargetThreatValues) decltype(CurrentTargetThreatValues);
	new (&CurrentTargets) decltype(CurrentTargets);
	new (&AttackedTargets) decltype(AttackedTargets);
	CounterData = nullptr;
	Effects.Head = nullptr;
	Observations = nullptr;
	// Planning tokens belong to the originating command session. The
	// image may already be installed when a trailing radio read fails.
	PlanningToken = nullptr;
	if (FAILED(result)) {
		// These slots would normally be cleared by Swizzle_Pointer below.
		// A partial image owns none of the saved process's objects.
		YR_RAW_LINK(House) = nullptr;
		PassengerOriginalHouse = nullptr;
		HiddenTick=HiddenRole::None;
		YR_RAW_LINK(CaptureManager) = nullptr;
		YR_RAW_LINK(SpawnManager) = nullptr;
		SlaveManager = nullptr;
		YR_RAW_LINK(TemporalImUsing) = nullptr;
		YR_RAW_LINK(Airstrike) = nullptr;
		IncomingAirstrike = nullptr;
		BehindAnim = nullptr;
		DeployAnim = nullptr;
		IsSubmittedToLayer = false;
	}
#endif
	if (SUCCEEDED(result)) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		PlanningToken = NULL;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A failed request latches the batch error. Continue clearing the
		// remaining image pointers so cleanup never observes saved addresses.
		NativeSave::RequestReference(YR_RAW_LINK(House), RTTI_HOUSE);
		NativeSave::RequestReference(InitialOwner, RTTI_HOUSE);
		NativeSave::RequestReference(PassengerOriginalHouse, RTTI_HOUSE);
#else
		Swizzle_Pointer(&YR_RAW_LINK(House));
#endif
		for (int i = 0; i < 8; i++) {
			Swizzle_Pointer(&YR_RAW_LINK(ParticleSystems)[i]);
		}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		Swizzle_Pointer(&InitialOwner);
#endif
		Swizzle_Pointer(&YR_RAW_LINK(BunkerLinkedItem));
		Swizzle_Pointer(&YR_RAW_LINK(ArchivedTarget));
		Swizzle_Pointer(&YR_RAW_LINK(QueueUpToEnter));
		Swizzle_Pointer(&YR_RAW_LINK(TarCom));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&YR_RAW_LINK(MobileLight));
		Swizzle_Pointer(&YR_RAW_LINK(SquadMarker));
#endif
		Swizzle_Pointer(&YR_RAW_LINK(SuspendedTarCom));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Private controller slots own their allocation. Observers (such
		// as TemporalTargetingMe) are ordinary, non-owning references.
		NativeSave::RequestReference(YR_RAW_LINK(CaptureManager), NativeSave::OwnedReference(RTTI_CAPTUREMANAGER));
		Swizzle_Pointer(&OldTeam);
		NativeSave::RequestReference(YR_RAW_LINK(SpawnManager), NativeSave::OwnedReference(RTTI_SPAWNMANAGER));
		NativeSave::RequestReference(SlaveManager, NativeSave::OwnedReference(RTTI_SLAVEMANAGER));
#else
		Swizzle_Pointer(&YR_RAW_LINK(CaptureManager));
		Swizzle_Pointer(&OldTeam);
		Swizzle_Pointer(&YR_RAW_LINK(SpawnManager));
		Swizzle_Pointer(&SlaveManager);
#endif
		Swizzle_Pointer(&SlaveOwner);
		Swizzle_Pointer(&YR_RAW_LINK(MindControlledBy));
		Swizzle_Pointer(&MindControlledByHouse);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (HijackerHouse) Swizzle_Pointer(&HijackerHouse);
#endif
		Swizzle_Pointer(&OriginallyOwnedByHouse);
		Swizzle_Pointer(&YR_RAW_LINK(SpawnOwner));
		Swizzle_Pointer(&Disguise);
		Swizzle_Pointer(&DisguisedAsHouse);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		NativeSave::RequestReference(YR_RAW_LINK(TemporalImUsing), NativeSave::OwnedReference(RTTI_TEMPORAL));
#else
		Swizzle_Pointer(&YR_RAW_LINK(TemporalImUsing));
#endif
		Swizzle_Pointer(&TemporalTargetingMe);
		Swizzle_Pointer(&YR_RAW_LINK(Airstrike));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&IncomingAirstrike);
#endif
		Swizzle_Pointer(&YR_RAW_LINK(DrainTarget));
		Swizzle_Pointer(&YR_RAW_LINK(DrainingMe));
		Swizzle_Pointer(&YR_RAW_LINK(Transporter));
		Swizzle_Pointer(&YR_RAW_LINK(DirectRockerLinkedUnit));
		Swizzle_Pointer(&YR_RAW_LINK(LocomotorTarget));
		Swizzle_Pointer(&YR_RAW_LINK(LocomotorSource));
		Swizzle_Pointer(&YR_RAW_LINK(BeingManipulatedBy));
		Swizzle_Pointer(&ChronoWarpedByHouse);
		Swizzle_Pointer(&Cargo.CargoHold);
		Swizzle_Pointer(&YR_RAW_LINK(Wave));
		Swizzle_Pointer(&YR_RAW_LINK(DeployAnim));
		Swizzle_Pointer(&YR_RAW_LINK(BehindAnim));
		Swizzle_Pointer(&YR_RAW_LINK(MindControlRingAnim));
		Swizzle_Pointer(&YR_RAW_LINK(DrainAnim));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&YR_RAW_LINK(EMPAnim));
#endif
		TurretRotateSoundController.Init();
		IsTurretRotateSoundPlaying = 1;
		TurretIsRotating = 0;
		GattlingSoundController.Init();
		IsGattlingSoundPlaying = false;
		unknown_4BC = 0;
		UnusedGattlingSoundController.Init();
		IsUnusedGattlingSoundPlaying = false;
		unknown_4D8 = 0;
		QueuedVoiceSoundController.Init();
		QueuedVoiceIndex = -1;
		PlayingVoiceIndex = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (HiddenTick>HiddenRole::Launch || (HiddenTick!=HiddenRole::None && !IsInLimbo) ||
			AutoDeathSince < -3 || AutoDeathType < -1 || (AutoDeathSince!=-1 && AutoDeathType<0) ||
			SpawnParent < -1 || SpawnSlot < -1 || SpawnDelay < -2 || SpawnRounds < -1 ||
			SquadHead < -1 || SquadNext < -1 || SquadPlan < -1 ||
			(SpawnParent>=0 && unsigned(SpawnSlot)>191) ||
			// The image still has the writer's vtable until the final NoInit
			// constructor. Only a positive saved ID can form a self-link.
			(ID>0 && (SpawnParent==ID || SquadHead==ID || SquadNext==ID)) ||
			DropCrateOverride < -2 || DropCrateOverride >= CRATE_COUNT ||
			FAILED(result = Effects.Load(stream)) ||
			FAILED(result = GameExtensions::Units::LoadPatrol(*this,stream)) ||
			FAILED(result = GameExtensions::Units::Parts::Load(*this,stream,unitImage)) ||
			FAILED(result = GameExtensions::Units::Deck::Load(*this,stream,unitImage)) ||
			FAILED(result = GameExtensions::Obs::Load(*this,stream)) ||
			FAILED(result = GameExtensions::Counters::Load(stream, CounterData)) ||
			FAILED(result = Load_Reference_Vector(stream, CurrentTargets.data, true)) ||
			FAILED(result = Load_Native_Vector(stream, CurrentTargetThreatValues)) ||
			CurrentTargets.Count() != CurrentTargetThreatValues.Count() ||
			FAILED(result = Load_Reference_Vector(stream, AttackedTargets.data, true))) {
			HiddenTick=HiddenRole::None;
			AutoDeathSince=AutoDeathType=-1;
			SpawnParent=SpawnSlot=SpawnDelay=SquadHead=SquadNext=SquadPlan=-1;
			SpawnMask=SpawnRounds=0;
			GameExtensions::Units::Parts::Forget(*this);
			GameExtensions::Units::Deck::DiscardLoad(*this);
			GameExtensions::Units::ForgetPatrol(*this);
			GameExtensions::Obs::Clear(*this);
			CurrentTargets.Clear();
			CurrentTargetThreatValues.Clear();
			AttackedTargets.Clear();
			return Swizzler.Fail(FAILED(result) ? result : STG_E_INVALIDHEADER);
		}
#endif
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0070C250
HRESULT STDMETHODCALLTYPE TechnoClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CurrentTargets.Count() != CurrentTargetThreatValues.Count()) return STG_E_INVALIDHEADER;
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (FAILED(result) || FAILED(result = Effects.Save(stream)) ||
		FAILED(result = GameExtensions::Units::SavePatrol(*this,stream)) ||
		FAILED(result = GameExtensions::Units::Parts::Save(*this,stream)) ||
		FAILED(result = GameExtensions::Units::Deck::Save(*this,stream)) ||
		FAILED(result = GameExtensions::Obs::Save(*this,stream)) ||
		FAILED(result = GameExtensions::Counters::Save(stream, CounterData)) ||
		FAILED(result = Save_Reference_Vector(stream, CurrentTargets)) ||
		FAILED(result = Save_Native_Vector(stream, CurrentTargetThreatValues))) return result;
	return Save_Reference_Vector(stream, AttackedTargets);
#else
	BASECLASS::Save(stream, cleardirty);
	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x0070C270
void TechnoClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(BountyAwarded); crc(DestructionSettled);
    crc(IsWreckage);crc(WreckPrepared);
    for (int value:WreckPlan) crc(value); crc(StanceOverride); crc(StanceActive); crc(int(DropCrateOverride));
	crc(ShieldProfile); crc(ShieldOverride); crc(ShieldAnimation);
    const auto& shield=ShieldData;
    crc(shield.HP); crc(shield.LastBreakFrame); crc(int(shield.identity));
    crc(shield.Online); crc(shield.Temporal); crc(shield.Attached); crc(shield.IsSelfHealingEnabled);
    crc(shield.LastTechnoHealthRatio);
    crc(shield.SelfHealing_Warhead); crc(shield.SelfHealing_Rate_Warhead);
    crc(shield.SelfHealing_RestartInCombat_Warhead); crc(shield.SelfHealing_RestartInCombatDelay_Warhead);
    crc(shield.Respawn_Warhead); crc(shield.Respawn_Rate_Warhead);
    crc(shield.Respawn_RestartInCombat_Warhead); crc(shield.Respawn_RestartInCombatDelay_Warhead);
    crc(shield.RespawnEffect); crc(shield.RespawnOrigin); crc(shield.InheritArmor);
    const auto clockCRC=[&](const auto& t) { crc(t.StartTime); crc(t.TimeLeft); };
    clockCRC(shield.Timers.SelfHealing_CombatRestart);
    clockCRC(shield.Timers.SelfHealing);
    clockCRC(shield.Timers.SelfHealing_WHModifier);
    clockCRC(shield.Timers.Respawn_CombatRestart);
    clockCRC(shield.Timers.Respawn);
    clockCRC(shield.Timers.Respawn_WHModifier);
	crc(ExtraThreatLastValid); crc(ExtraThreatLastEmpty); crc(int(ExtraThreatLostTick));
	crc(ExtraThreatLastPoint.X);crc(ExtraThreatLastPoint.Y);crc(ExtraThreatLastPoint.Z);
	crc(DriverKilled); crc(SurvivorsDone);
	crc(OperatorDeactivated); crc(PowerDeactivated);
	if (TClass && TClass->Gunner) { crc(CurrentWeaponNumber); crc(CurrentTurretNumber); }
	if (Effects.Head) Effects.CRC(crc);
	if (auto parts=GameExtensions::Units::Parts::Word(*this)) crc(int(parts));
	if (auto deck=GameExtensions::Units::Deck::Word(*this)) crc(int(deck));
	if (Observations) GameExtensions::Obs::CRC(*Observations,crc);
#endif
	crc(Group);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(InitialPayloadApplied);
	crc(CrateCloakable);
	if (HiddenTick!=HiddenRole::None) crc(int(HiddenTick));
	if (const auto roster=YR::Common::HouseSync::Detail::SpawnWord(*this)) crc(int(roster));
	crc(int(EnteredByInfType));
	if (PassengerOriginalHouse) crc(int(PassengerOriginalHouse->HeapID));
	if (EnteredByInfType != INFANTRY_NONE) {
		crc(HijackerHouse ? int(HijackerHouse->HeapID) : -1);
		crc(HijackerHealth);
		crc(HijackerVeterancy);
	}
#endif
	crc(ArmorBias);
	crc(FirepowerBias);
	crc((int)IdleTimer);
	crc((int)SpiedBy);
	crc((int)Cloak);
	crc((int)CloakDelay);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc((int)SonarLock); crc((int)WeaponLock); crc((int)SelfHealDelay);
#endif
	crc(WarpFactor);
	crc(unknown_bool_250);
	crc(LastSightRange);
	crc(PitchAngle);
	crc((int)Arm);
	crc(Ammo);
	crc((int)ReloadTimer);
	crc(PurchasePrice);
	crc(AngleRotatedSideways);
	crc(AngleRotatedForwards);
	crc(RockingSidewaysPerFrame);
	crc(RockingForwardsPerFrame);
	crc(IsSinking);
	crc(IsNeedingRescue);
	crc(IsUseless);
	crc(IsTickedOff);
	crc(IsCloakable);
	crc(IsLeader);
	crc(IsALoaner);
	crc(IsInPlayfield);
	crc(IsTethered);
	crc(IsAlternativeTether);
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		crc(IsOwnedByPlayer);
		crc(IsDiscoveredByPlayer);
		crc(IsDiscoveredByComputer);
	}
	crc(IsALemon);
	crc((int)EMPLockRemaining);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(EMPDeactivated); crc(EMPWasHarvesting);
#endif
	crc((int)UnusedCooldown);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc((int)CanCloakDuringRearm);
#else
	crc((int)Unused1);
#endif
	crc(SightIncrease);
	int count = CurrentTargets.Count();
	crc(count);
	for (int i = 0; i < count; i++) {
		AbstractClass * target = CurrentTargets[i];
		int threat = CurrentTargetThreatValues[i];
		crc(target->Fetch_ID());
		crc(threat);
	}
	count = AttackedTargets.Count();
	crc(count);
	for (int j = 0; j < count; j++) {
		AbstractClass * attacked = AttackedTargets[j];
		crc(attacked->Fetch_ID());
	}
}

// FUNCTION: GAMEMD 0x0070C5A0
bool TechnoClass::Is_Allowed_To_Recloak(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsCloakable || Effects.Cloak || GameExtensions::Obs::PAE::Stats(*this).cloak) {
#else
	if (IsCloakable) {
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070C5B0
bool TechnoClass::IsBeingWarpedOut(void) const
{
	return(BeingWarpedOut);
}

// FUNCTION: GAMEMD 0x0070C5C0
bool TechnoClass::IsWarpingIn(void) const
{
	return(WarpingOut);
}

// FUNCTION: GAMEMD 0x0070C5D0
bool TechnoClass::IsWarpingSomethingOut(void) const
{
	if (TemporalImUsing != NULL && TemporalImUsing->Target != NULL) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070C5F0
bool TechnoClass::IsNotWarping(void) const
{
	if (!BeingWarpedOut && !WarpingOut) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070C610
void TechnoClass::Assign_Archive_Target(AbstractClass * target)
{
	ArchivedTarget = target;
}

// FUNCTION: GAMEMD 0x0070C620
bool TechnoClass::Is_On_Elevation(void) const
{
	Cell cell = TacticalMap->Coord_To_Cell(Get_Coord());
	return(cell != Get_Cell());
}

// FUNCTION: GAMEMD 0x0070C690
Coord TechnoClass::Railgun_Beam_Damage(Coord & coord, AbstractClass *abstract, WeaponTypeClass *weapon)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Coord center = abstract->RTTI==RTTI_BUILDING ? static_cast<const BuildingClass*>(abstract)->Target_Coord() :
		abstract->RTTI==RTTI_CELL ? abstract->As_Coord() : abstract->Center_Coord();
	if (!weapon->AmbientDamage) return center;
#else
	Coord center = abstract->Center_Coord();
#endif

	bool target_found = false;

	Cell final_cell = coord.As_Cell();
	Vector3 start(coord.X, coord.Y, coord.Z);
	Vector3 end(center.X, center.Y, center.Z);

	Coord final_impact = coord;

	Vector3 delta = end - start;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the existing ordered beam list and its duplicate check. Store the
	// registration in the same allocation before the first synchronous hit.
	struct BeamTarget {
		ObjectClass* object;
		YR::Common::Combat::Engine::Identity identity;
		BeamTarget(ObjectClass* p = nullptr) : object(p), identity(p) {}
		bool operator==(const BeamTarget& other) const { return object == other.object; }
	};
	DynamicVectorClass<BeamTarget> targets;
	const YR::Common::Combat::Engine::Identity shooter(this);
	const auto* projectile=weapon->Bullet;
	const bool checkObstacle=projectile && (projectile->SubjectToCliffs || projectile->SubjectToWalls ||
		projectile->SubjectToBuildings);
	const auto* origin=&Map[final_cell];
	const auto* destination=&Map[center];
	const auto* previous=origin;
	CellClass* blocked=nullptr;
#else
	DynamicVectorClass<ObjectClass *> targets;
#endif

	for (int i = 0; i < RAILGUN_STEPS; i++) {
		final_impact = Lerp(coord, center, i * (1.0f / (RAILGUN_STEPS - 1)));

		if (final_impact.As_Cell() != final_cell) {
			final_cell = final_impact.As_Cell();
			CellClass *cptr = &Map[final_cell];

			ObjectClass *optr = cptr->Cell_Occupier(cptr->IsUnderBridge && final_impact.Z >= LEVEL_LEPTON_H * (cptr->Height + BRIDGE_CELL_HEIGHT));

			while (optr != NULL) {
				if (optr != this) {
					if (optr == abstract) {
						target_found = true;
					}
					if (optr->Is_Techno()) {
						float distance = 0.0f;
						if (optr->Fetch_RTTI() != RTTI_BUILDING) {
							// Project the object offset onto the direction perpendicular to the beam.
							// Normalize the projection to test the damage radius.
							Coord obj_coord = optr->PositionCoord;
							Vector3 obj(obj_coord.X, obj_coord.Y, obj_coord.Z);
							Vector3 off = obj - start;
							Vector3 cross;
							Vector3::Cross_Product(off, delta, &cross);
							Vector3 perp;
							Vector3::Cross_Product(cross, delta, &perp);
							distance = fabs((perp * off) / Vector3_Length(perp));
						}

						if (distance < Rule->RailgunDamageRadius || optr == abstract) {
							if (targets.Count() == 0 || targets.ID(optr) == -1) {
								targets.Add(optr);
							}
						}
					}
				}
				optr = optr->Next;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Reuse the ordered beam samples. A rising slope alone does not block the shot.
			if (checkObstacle && TrajectoryHelper::GetObstacle(origin,destination,previous,final_impact,projectile,House)) {
				blocked=cptr;
				center=final_impact;
				break;
			}
			previous=cptr;
#else
			// We hit a cell higher than the impact point, halt gathering targets.
			if (Map.Get_Height_GL(final_impact) > final_impact.Z) {
				// If the impact was a cell and contains a collapseable cliff, try to collapse it.
				if (Map[final_impact].Is_Tile_Destroyable_Cliff()) {
					if (Percent_Chance(Rule->CollapseChance)) {
						Map.Collapse_Cliff(&Map[final_impact]);
					}
				}
				return(final_impact);
			}
#endif
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CellClass *cptr = blocked ? blocked : abstract->Fetch_RTTI() == RTTI_CELL ? static_cast<CellClass *>(abstract) : nullptr;
#else
	CellClass *cptr = (CellClass *)abstract;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!target_found && !blocked) {
#else
	if (!target_found) {
#endif
		ObjectClass *obj = As_Object(abstract);

		if (obj != NULL) {
			if (targets.Count() == 0 || targets.ID(obj) == -1) {
				targets.Add(obj);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const int ambientWarhead=GameExtensions::Battle::Special::RuleValue(*this,YR_B_COMBAT_AMBIENT_WARHEAD,-1,0,Warheads.Count()-1,
        abstract,weapon);
    const auto* ambientWH=unsigned(ambientWarhead)<unsigned(Warheads.Count()) ? Warheads[ambientWarhead] : weapon->WarheadPtr;
#endif
	for (int j = 0; j < targets.Count(); j++) {
		int damage = weapon->AmbientDamage;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto& hit = targets[j];
		if (!hit.identity.Matches(hit.object)) continue;
		if (hit.object==abstract && GameExtensions::Battle::Enabled(YR_B_AMBIENT) &&
			!GameExtensions::Battle::Target(YR_B_AMBIENT,this,
				hit.object->Is_Techno()?static_cast<TechnoClass*>(hit.object):nullptr,1,0,1,weapon->Fetch_ID())) continue;
        hit.object->Take_Damage(damage, 0, ambientWH, this);
		if (!shooter.Matches(this)) return center;
#else
		targets[j]->Take_Damage(damage, 0, weapon->WarheadPtr, this);
#endif
	}

	// If the impact was a cell and contains a collapseable cliff, try to collapse it.
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (cptr && cptr->Is_Tile_Destroyable_Cliff()) {
#else
	if (cptr->Fetch_RTTI() == RTTI_CELL && cptr->Is_Tile_Destroyable_Cliff()) {
#endif
		if (Percent_Chance(Rule->CollapseChance)) {
			Map.Collapse_Cliff(cptr);
		}
	}

	return(center);
}

// FUNCTION: GAMEMD 0x0070CC90
void TechnoClass::Radar_Track(void)
{
	Map.Radar_Track(this, RadarPos);
	IsRadarTracked = true;
}

// FUNCTION: GAMEMD 0x0070CCC0
void TechnoClass::Radar_Untrack(void)
{
	Map.Radar_Untrack(this, RadarPos);
	IsRadarTracked = false;
}

// FUNCTION: GAMEMD 0x0070CCF0
void TechnoClass::Plot_On_Radar(void) const
{
	Map.Radar_Pixel(RadarPos);
}

// FUNCTION: GAMEMD 0x0070CD10
double TechnoClass::Target_Threat(TechnoClass * target, Coord const & firing_coord) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::ThreatRating;
	const auto* type = Techno_Type_Class();
	if (!target || !target->Class_Of()) return 0.0;
	auto rating = House->IsThreatRatingNodeActive ? ThreatRating::ForType(*type) : ThreatRating::ForRules(*Rule);
	const int slot = What_Weapon_Should_I_Use(target);
	const auto* weapon = YR::ECS::WeaponAt(*this,slot);
	int reverseSlot = -1;
	const auto kind = target->RTTI;
	if (kind == RTTI_BUILDING || kind == RTTI_INFANTRY || kind == RTTI_UNIT || kind == RTTI_AIRCRAFT) {
		const int other = target->What_Weapon_Should_I_Use(const_cast<TechnoClass*>(this));
		const auto* reverse = YR::ECS::WeaponAt(*target,other);
		if (reverse && reverse->WarheadPtr) {
			reverseSlot = other;
			const bool attackingMe = target->TarCom == this;
			rating.Reverse(attackingMe,reverse->WarheadPtr->Versus(ArmorType(GameExtensions::Shield::Armor(*this,reverse->WarheadPtr))));
		}
		rating.Special(target->Techno_Type_Class()->SpecialThreatValue);
		if (House->Enemy != HOUSE_NONE && House->Enemy == target->House->HeapID)
			rating.Enemy(Rule->EnemyHouseThreatBonus);
	}
	if (weapon && weapon->WarheadPtr) {
		const auto* payload = Aggressive_Spawn_Warhead(*this,weapon,target);
		const auto* wh=payload ? payload : weapon->WarheadPtr;
		rating.Forward(wh->Versus(ArmorType(GameExtensions::Shield::Armor(*target,wh))));
	}
	rating.Health(target->HealthRatio);
	const bool explicitOrigin = firing_coord != COORD_NONE;
	int separation = 0, reach = 0;
	if (rating.distance != 0.0) {
		reach = weapon ? weapon->Range : Techno_Type_Class()->ThreatRange;
		const auto origin = explicitOrigin ? firing_coord : Center_Coord();
		separation = origin.Distance_To(target->Center_Coord());
	}
	const double native = rating.Finish(separation,reach,explicitOrigin);
	if (GameExtensions::Battle::Enabled(YR_B_SEARCH) || GameExtensions::Battle::Enabled(YR_B_EXTRA_THREAT))
		return GameExtensions::Battle::SearchBonus(*this,*target,weapon,slot,reverseSlot,native);
	return native;
#else
	double target_effectiveness_coefficient;
	double target_special_threat_coefficient;
	double my_effectiveness_coefficient;
	double target_strength_coefficient;
	double target_distance_coefficient;

	TechnoTypeClass const * ttype = Techno_Type_Class();

	if (target->Class_Of() == NULL) {
		return(0);
	}

	if (House->IsThreatRatingNodeActive) {
		my_effectiveness_coefficient = ttype->MyEffectivenessCoefficient;
		target_effectiveness_coefficient = ttype->TargetEffectivenessCoefficient;
		target_special_threat_coefficient = ttype->TargetSpecialThreatCoefficient;
		target_strength_coefficient = ttype->TargetStrengthCoefficient;
		target_distance_coefficient = ttype->TargetDistanceCoefficient;
	} else {
		my_effectiveness_coefficient = Rule->DumbMyEffectivenessCoefficient;
		target_effectiveness_coefficient = Rule->DumbTargetEffectivenessCoefficient;
		target_special_threat_coefficient = Rule->DumbTargetSpecialThreatCoefficient;
		target_strength_coefficient = Rule->DumbTargetStrengthCoefficient;
		target_distance_coefficient = Rule->DumbTargetDistanceCoefficient;
	}

	int my_weapon_index = What_Weapon_Should_I_Use(target);
	WeaponTypeClass const * my_weapon = Get_Class_Weapon_Data(my_weapon_index)->Weapon;
	double threat = 0.0;
	RTTIType target_rtti = target->RTTI;

	if (target_rtti == RTTI_BUILDING || target_rtti == RTTI_INFANTRY || target_rtti == RTTI_UNIT || target_rtti == RTTI_AIRCRAFT) {
		if (target != NULL) {
			int target_weapon_index = target->What_Weapon_Should_I_Use((AbstractClass *)this);
			WeaponTypeClass const * target_weapon = target->Get_Class_Weapon_Data(target_weapon_index)->Weapon;
			WarheadTypeClass const * target_warhead = target_weapon != NULL ? target_weapon->WarheadPtr : NULL;
			if (target_warhead != NULL) {
				if (target->TarCom == (AbstractClass *)this) {
					threat = -target_effectiveness_coefficient * target_warhead->Modifier[ttype->Armor];
				} else {
					threat = target_effectiveness_coefficient * target_warhead->Modifier[ttype->Armor];
				}
			}

			threat += target_special_threat_coefficient * target->Techno_Type_Class()->SpecialThreatValue;

			if (House->Enemy != HOUSE_NONE && House->Enemy == target->House->HeapID) {
				threat += Rule->EnemyHouseThreatBonus;
			}
		}
	}

	if (my_weapon && my_weapon->WarheadPtr) {
		threat += my_effectiveness_coefficient * my_weapon->WarheadPtr->Modifier[target->Class_Of()->Armor];
	}

	threat += target->HealthRatio * target_strength_coefficient;

	int range = my_weapon != NULL ? my_weapon->Range : Techno_Type_Class()->ThreatRange;
	range /= CELL_LEPTON;

	int dist;
	if (firing_coord != COORD_NONE) {
		dist = firing_coord.Distance_To(target->Center_Coord());
	} else {
		dist = Center_Coord().Distance_To(target->Center_Coord()) / CELL_LEPTON;
	}

	threat += MAX(0, dist - range) * target_distance_coefficient;

	return(threat + 100000.0);
#endif
}

// FUNCTION: GAMEMD 0x0070D0D0
bool TechnoClass::Has_Ability(AbilityType ability) const
{
	if (Veterancy.Is_Veteran() || Veterancy.Is_Elite()) {
		TechnoTypeClass const * ttype = Techno_Type_Class();
		if (Veterancy.Is_Veteran() && ttype->VeteranAbilities[ability]) {
			return(true);
		}
		if (Veterancy.Is_Elite() && (ttype->VeteranAbilities[ability] || ttype->EliteAbilities[ability])) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070D150
void TechnoClass::Reset_Action_Line_Timer(void)
{
	ActionLineTimer = 25;
}

// FUNCTION: GAMEMD 0x0070D180
void TechnoClass::Set_Action_Lines(bool on)
{
	ActionLines = on;
}

// FUNCTION: GAMEMD 0x0070D190
int TechnoClass::Apparent_Brightness(int brightness) const
{
	if ((Flashing.FlashCount & 2) == 2) {
		return(brightness > 1500 ? 500 : 2000);
	}
	return(brightness);
}

// FUNCTION: GAMEMD 0x0070D1D0
bool TechnoClass::Is_Radar_Visible(DetectedType & detected) const
{
	TechnoTypeClass const * ttype = Techno_Type_Class();
	if (ttype->IsInvisible || IsSinking || !IsActive || IsInLimbo) {
		return(false);
	}

	if (House->Is_Player_Control()) {
		return(IsDiscoveredByPlayer ? true : false);
	}

	if (!Map.In_Local_Radar(Cell(Center_Coord()), true)) {
		return(false);
	}

	int height = HeightAGL;
	bool ability_radar_invisible = Has_Ability(ABILITY_RADAR_INVISIBLE);
	bool is_shrouded = Map.Is_Shrouded(Get_Coord()) && MainWindow;
	bool is_fogged = Scen->Special.IsFogOfWar && Map.Is_Fogged(Get_Coord());

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Sea::Unified(*this) && !GameExtensions::Sea::Submerged(*this))
		return !is_fogged && !is_shrouded && !ability_radar_invisible && height>=-20;
	if (GameExtensions::Sea::enabled && GameExtensions::Sea::Submerged(*this)) {
		if (is_fogged || is_shrouded || ability_radar_invisible ||
			(!YR::View::SharesCloak(*this) && !GameExtensions::Sea::Visible(*this,PlayerPtr))) return false;
		detected=DETECTED_SUBTERRANEAN;
		return true;
	}
#endif
	if (!is_fogged && Cloak != CLOAKED && height >= -20 && !ability_radar_invisible && !is_shrouded) {
		return(true);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Cloak == CLOAKED && !is_fogged && !is_shrouded && height >= -20 &&
		!ability_radar_invisible && YR::View::SharesCloak(*this)) return true;
#endif
	if (!Is_Sensed_By_Player()) {
		return(false);
	}

	if (!PlayerPtr->Is_Ally(House) && !ability_radar_invisible && !is_fogged && !is_shrouded) {
		detected = (height < -20) ? DETECTED_SUBTERRANEAN : DETECTED_CLOAKED;
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0070D420
bool TechnoClass::Is_Sensed_By_Player(void) const
{
	if (PlayerPtr != NULL) {
#if defined(YR_X64_DX11)
		// A virtual center query may retire the map or the local viewer.
		// In either case avoid indexing a replacement map with the old center.
		const auto world = YR::ECS::WorldLifetime();
		const auto* const viewer = PlayerPtr;
		const Coord center = Center_Coord();
		if (world != YR::ECS::WorldLifetime() || PlayerPtr != viewer) return false;
		if (readingSight && readingSight->subject == this) {
			const auto* tile = YR::Common::Space::Lookup(Map, center);
			if (!tile || !tile->Is_Sensed(viewer->HeapID)) return false;
			readingSight->sensed = tile;
			readingSight->at = center.As_Cell();
			return true;
		}
		return Map[center].Is_Sensed(viewer->HeapID);
#else
		CellClass * cptr = &Map[Center_Coord()];
		return(cptr->Is_Sensed(PlayerPtr->HeapID));
#endif
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070D460
bool TechnoClass::Is_Sensed_By_House(HouseClass const * house) const
{
	if (house != NULL) {
		CellClass * cptr = &Map[Center_Coord()];
		return(cptr->Is_Sensed(house->HeapID));
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070D4A0
void AbstractClass::BecomeUntargetable(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::TargetRelease::Run(*this);
#else
	TechnoClass * self = As_Techno(this);
	for (int i = Technos.Count() - 1; i >= 0; i--) {
		TechnoClass * techno = Technos[i];
		bool allowed = true;
		if (self != NULL && techno->Airstrike != NULL && techno->Airstrike->Target == this && self->Strength > 0 && self->IsActive) {
			allowed = false;
		}
		if (techno->TarCom == this && allowed) {
			techno->Restore_Mission();
			if (techno->Fetch_RTTI() == RTTI_AIRCRAFT && techno->CurrentMission == MISSION_PATROL) {
				techno->Status = 0;
				((AircraftClass *)techno)->IsLockedStraight = false;
			}
			if (techno->TarCom == this) {
				techno->Assign_Target(NULL);
			}
		}
	}
	for (int j = Teams.Count() - 1; j >= 0; j--) {
		TeamClass * team = Teams[j];
		if (team->MissionTarget == this) {
			team->MissionTarget = NULL;
		}
		if (team->Target == this) {
			team->Target = NULL;
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x0070D590
bool TechnoClass::Should_Use_High_Arc(int which) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* weapon = YR::ECS::WeaponAt(*this,which);
	if (!weapon || weapon->IsLobber) return true;
	if (!TarCom) return false;
	const auto aim = TarCom->Center_Coord();
	return YR::ECS::LaunchGeometry::HighArc(Get_Coord(),aim);
#else
	WeaponTypeClass const * weapon = Get_Class_Weapon_Data(which)->Weapon;
	if (weapon == NULL) {
		return(true);
	}

	bool result = weapon->IsLobber;

	if (!result) {
		if (TarCom != NULL) {
			int dz = TarCom->Center_Coord().Z - Get_Coord().Z;
			if (dz > 0) {
				if (Point2D(Get_Coord()).Distance_To(Point2D(TarCom->Center_Coord())) < dz) {
					result = true;
				}
			}
		}
	}

	return(result);
#endif
}

// FUNCTION: GAMEMD 0x0070D670
void TechnoClass::Reduce_Ammunition(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Spend_Ammo(1);
#else
	if (Ammo > 0) {
		Ammo--;
	}
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoClass::Spend_Ammo(int rounds)
{
	if (!YR::ECS::Magazine(*this).Spend(rounds)) return;
	if (!TClass->IsManualReload && (RTTI == RTTI_INFANTRY || RTTI == RTTI_UNIT ||
		(RTTI == RTTI_BUILDING && !static_cast<BuildingClass *>(this)->Class->IsHospital &&
		 !static_cast<BuildingClass *>(this)->Class->IsArmory))) {
		StartReloading();
	}
}
#endif

extern BulletClass * __fastcall Create_Bullet(BulletTypeClass const * type, AbstractClass * target, TechnoClass * payback, int strength, WarheadTypeClass const * warhead, int max_speed, bool bright);

// FUNCTION: GAMEMD 0x0070D690
int TechnoClass::FireDeathWeapon(int additional_damage)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Fetch_RTTI()==RTTI_BUILDING && !GameExtensions::Site::DeathWeapon(*static_cast<BuildingClass*>(this)))
		return 0;
#endif
	WeaponTypeClass const * weapon;
	TechnoTypeClass const * type;
	int damage;
	if (Techno_Type_Class()->DeathWeapon) {
		weapon = Techno_Type_Class()->DeathWeapon;
		type = Techno_Type_Class();
		damage = (int)(weapon->Attack * type->DeathWeaponDamageModifier);
	} else {
		WeaponDataStruct const * data = GetTurretWeapon();
		if (data && data->Weapon) {
			weapon = GetTurretWeapon()->Weapon;
			type = Techno_Type_Class();
			damage = (int)(weapon->Attack * type->DeathWeaponDamageModifier);
		} else {
			weapon = Rule->DeathWeapon;
			damage = (int)(Techno_Type_Class()->MaxStrength * 0.5);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (weapon && GameExtensions::Battle::DeathGate(YR_B_DEATH_GLOBAL_DAMAGE,*this,nullptr,nullptr,false))
				damage=weapon->Attack;
#endif
		}
	}
	if (weapon == NULL) {
		return(0);
	}
	damage += additional_damage;
	BulletClass * bullet = Create_Bullet(weapon->Bullet, this, this, damage, weapon->WarheadPtr, 0, weapon->IsBright);
	if (bullet != NULL) {
		bullet->Set_Weapon_Type((WeaponTypeClass *)weapon);
		bullet->Limbo();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto origin = Center_Coord();
		bullet->Set_Coord(origin);
		bullet->SourceCoords = bullet->TargetCoords = origin;
		const YR::Common::Combat::Engine::Identity shot(bullet);
		bullet->Bullet_Explodes(true);
		if (shot.Matches(bullet)) bullet->Release();
#else
		bullet->Detonate(Center_Coord());
		bullet->Release();
#endif
	}
	return(damage);
}

// FUNCTION: GAMEMD 0x0070D7A0
void TechnoClass::Remove_Damage_Particle(void)
{
	if (HealthRatio > Rule->ConditionYellow || HeightAGL < -10) {
		if (ParticleSystems[3]) {
			ParticleSystems[3]->Delete_Me();
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Waiting_For_Bridge_Transport(const TechnoClass& target)
{
	return target.IsOnBridge && target.RTTI == RTTI_UNIT && target.TClass->MaxPassengers > 0;
}
#endif

// FUNCTION: GAMEMD 0x0070D7E0
bool TechnoClass::Enter_Object_Nearby(void)
{
	TechnoClass * techno = QueueUpToEnter;
	if (techno != NULL) {
		if (techno->IsActive) {
			if (As_Techno(QueueUpToEnter) != NULL) {
				if (Transmit_Message(RADIO_HELLO, techno) == RADIO_ROGER) {
					if (Transmit_Message(RADIO_CAN_LOAD, techno) == RADIO_ROGER) {
						QueueMission(MISSION_ENTER, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Keep the link. RADIO_DOCKING will bring the carrier ashore.
						if (!Waiting_For_Bridge_Transport(*techno))
#endif
							Assign_Destination(techno, true);
						QueueUpToEnter = NULL;
						return(true);
					}
					QueueMission(MISSION_NONE, false);
					Assign_Destination(NULL, true);
					QueueUpToEnter = NULL;
					Transmit_Message(RADIO_OVER_OUT, techno);
					return(true);
				}
				if (techno->Fetch_RTTI() == RTTI_BUILDING && Fetch_RTTI() == RTTI_AIRCRAFT) {
					BuildingTypeClass const * type = ((BuildingClass *)techno)->Class;
					if (type->IsCanUnitReload && !type->IsCanUnitRepair) {
						Transmit_Message(RADIO_DOCKING, techno);
						return(false);
					}
				}
			}
		} else {
			QueueUpToEnter = NULL;
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070D8F0
bool TechnoClass::Move_To_Object_Nearby(void)
{
	TechnoClass * techno = QueueUpToEnter;
	if (techno != NULL) {
		if ((techno->AbstractFlags & 1) && techno->IsActive) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Waiting_For_Bridge_Transport(*techno)) return true;
#endif
			Cell cell = Nearby_Location(techno);
			if (cell != CELL_NONE) {
				Assign_Destination(&Map[cell], true);
				QueueMission(MISSION_MOVE, false);
				return(true);
			}
			return(false);
		}
		QueueUpToEnter = NULL;
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070D980
void TechnoClass::GotHijacked(void)
{
}

// FUNCTION: GAMEMD 0x0070D990
void TechnoClass::Update_Radar_Position(bool force_update)
{
	if (!IsDiscoveredByPlayer && Session.Type == GAME_NORMAL) {
		IsDiscoveredByPlayer = !Map.Is_Shrouded(Center_Coord());
	}

	Point2D point;
	if (Fetch_RTTI() == RTTI_BUILDING && !force_update) {
		point = RadarPos;
	} else {
		point = Map.Coord_To_Radar_Pixel(PositionCoord, false);
	}

	DetectedType detected = DETECTED_NONE;
	bool visible = Is_Radar_Visible(detected);
	Rect radar_rect = Map.RadarSurface->Get_Rect();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!visible || (Is_Foot() && ((FootClass *)this)->CurrentTube >= 0)) detected = DETECTED_NONE;
	if (LastSensorContact != detected) {
		LastSensorContact = detected;
		if (detected != DETECTED_NONE && Techno_Type_Class()->SensorWarn) {
			if (PlayerPtr && PlayerPtr->Allow_Sensor_Announcement(detected == DETECTED_CLOAKED)) {
				VoxClass::Play(detected == DETECTED_CLOAKED ? "EVA_CloakedUnitDetected" : "EVA_SubterraneanUnitDetected");
			}
			RadarEventClass::Create(RADAREVENT_ENEMY_SENSED, Get_Coord().As_Cell());
		}
	}
#else
	if (detected != DETECTED_NONE && visible) {
		if (!Is_Foot() || ((FootClass *)this)->CurrentTube < 0) {
			RadarEventClass::Create(RADAREVENT_ENEMY_SENSED, Get_Coord().As_Cell());
		}
	}
#endif

	if (!radar_rect.Is_Point_Within(point)) {
		if (visible) {
			visible = Map.In_Local_Radar(Get_Target_Cell_Ptr());
			if (visible) {
				point = Map.Coord_To_Radar_Pixel(PositionCoord, true);
			}
		}
	}

	if (IsInLimbo && visible) {
		visible = false;
	}

	if (IsRadarTracked) {
		if (point != RadarPos || !visible) {
			Radar_Untrack();
		}
	}

	RadarPos = point;

	if (!IsRadarTracked && visible) {
		Radar_Track();
	}

	if (House == PlayerPtr && RadarFlashTimer > 0) {
		if (((int)RadarFlashTimer) % Rule->FlashFrameTime == 0) {
			Plot_On_Radar();
		}
	}
}

// FUNCTION: GAMEMD 0x0070DC50
bool TechnoClass::FUN_0070DC50(void) const
{
	return(Techno_Type_Class()->HasTurretTooltips);
}

// FUNCTION: GAMEMD 0x0070DC60
bool TechnoClass::Has_Turret_Weapons(void) const
{
	return(Techno_Type_Class()->HasMultipleTurrets());
}

// FUNCTION: GAMEMD 0x0070DC70
void TechnoClass::Set_Current_Weapon(int which)
{
	if (!Techno_Type_Class()->IsChargeTurret) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (which >= 0 && which < Techno_Type_Class()->WeaponCount) {
#else
		if (which >= 0 && which < 18) {
#endif
			CurrentTurretNumber = Techno_Type_Class()->Get_Turret_Weapon(which);
			CurrentWeaponNumber = which;
		} else {
			CurrentTurretNumber = Techno_Type_Class()->Get_Turret_Weapon(0);
			CurrentWeaponNumber = 0;
		}
	}
}

// FUNCTION: GAMEMD 0x0070DCE0
bool TechnoClass::FUN_0070DCE0(void) const
{
	return(CurrentTurretNumber != -1);
}

// FUNCTION: GAMEMD 0x0070DCF0
int TechnoClass::FUN_0070DCF0(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto const *type = TClass;
	if (type && type->PassengerTurret && type->TurretCount > 0)
		return MIN(type->TurretCount - 1, Cargo.How_Many());
#endif
	return(CurrentTurretNumber);
}

// FUNCTION: GAMEMD 0x0070DD00
int TechnoClass::FUN_0070DD00(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int turret = FUN_0070DCF0();
	int changed = turret != unknown_int_128;
	unknown_int_128 = turret;
#else
	int changed = CurrentTurretNumber != unknown_int_128;
	unknown_int_128 = CurrentTurretNumber;
#endif
	return(changed);
}

// FUNCTION: GAMEMD 0x0070DD20
int TechnoClass::Get_Current_Weapon_Number(void) const
{
	if (Has_Turret_Weapons()) {
		return(CurrentWeaponNumber);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0070DD50
bool TechnoClass::IsAreaFire(void) const
{
	WeaponDataStruct const * weapon = GetDeployWeapon();
	if (weapon != NULL && weapon->Weapon != NULL) {
		return(weapon->Weapon->AreaFire);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070DD70
int TechnoClass::IsNotSprayAttack(void) const
{
	return(!Techno_Type_Class()->SprayAttack);
}

// FUNCTION: GAMEMD 0x0070DD90
int TechnoClass::GetSecondaryWeaponIndex(void) const
{
	return(1);
}

// FUNCTION: GAMEMD 0x0070DDA0
int TechnoClass::IsNotSprayAttack2(void) const
{
	return(!Techno_Type_Class()->SprayAttack);
}

// FUNCTION: GAMEMD 0x0070DDC0
int TechnoClass::FUN_0070DDC0(void) const
{
	return(CurrentGattlingStage);
}

// FUNCTION: GAMEMD 0x0070DDD0
void TechnoClass::SetCurrentWeaponStage(int stage)
{
	if (stage >= 0) {
		CurrentGattlingStage = stage;
	}
}

// FUNCTION: GAMEMD 0x0070DDF0
int TechnoClass::FUN_0070DDF0(void)
{
	return(GattlingValue);
}

// FUNCTION: GAMEMD 0x0070DE00
void TechnoClass::sub_70DE00(int value)
{
	if (value >= 0) {
		GattlingValue = value;
	}
}

// FUNCTION: GAMEMD 0x0070DE20
void TechnoClass::FUN_0070DE20(int amount)
{
	GattlingValue += amount;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Apply_Gattling_Decay(TechnoClass& unit, int amount, int ticks)
{
	const auto* type=unit.Techno_Type_Class();
	if (!type || !type->IsGattling) return false;
	const auto* view=GameExtensions::RuleViews::Type(type);
	if (!view) return false;
	const auto& mount=view->mount_rules;
	const int delay=(mount.present & 1u) ? mount.rate_down_delay : 0;
	int rate=amount;
	const bool cover=GameExtensions::RuleViews::DecayRate(*view,unit.Ammo,rate);
	if (!delay && !cover) return false;
	if (delay<0) return true;
	if (ticks<=0) {
		unit.GattlingValue=0;
		GameExtensions::Obs::ResetRateDown(unit);
		return true;
	}
	if (unit.GattlingValue<=0) return true;
	if (delay>0) {
		auto& elapsed=GameExtensions::Obs::Ensure(unit).rateDownElapsed;
		if (elapsed>=0) {
			const int64_t total=int64_t(elapsed)+ticks;
			if (total<=delay) {
				elapsed=int(total);
				return true;
			}
			ticks=int(total-delay);
			elapsed=-1;
		}
	}
	const int64_t next=int64_t(unit.GattlingValue)-int64_t(rate)*ticks;
	unit.GattlingValue=!rate || next<=0 ? 0 : next>INT_MAX ? INT_MAX : int(next);
	return true;
}
#endif

// FUNCTION: GAMEMD 0x0070DE40
void TechnoClass::FUN_0070DE40(int amount)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Apply_Gattling_Decay(*this,amount,1)) return;
#endif
	GattlingValue -= amount;
	if (GattlingValue < 0 || amount == 0) {
		GattlingValue = 0;
	}
}

// FUNCTION: GAMEMD 0x0070DE70
void TechnoClass::GattlingRateUp(int rate)
{
	TechnoTypeClass const * type = Techno_Type_Class();
	int stages = type->WeaponStages;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (stages <= 0 || stages > int(_countof(type->WeaponStage))) return;
	// Both building and vehicle firing AI normally spin up during FIRE_REARM.
	if ((int)WeaponLock > 0) {
		GattlingRateDown(rate);
		return;
	}
	GameExtensions::Obs::ResetRateDown(*this);
#endif
	int threshold;
	if (Veterancy.Is_Elite()) {
		threshold = Techno_Type_Class()->EliteStage[stages - 1];
	} else {
		threshold = Techno_Type_Class()->WeaponStage[stages - 1];
	}
	int value = FUN_0070DDF0();
	if (value < threshold) {
		FUN_0070DE20(Techno_Type_Class()->RateUp * rate);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else if (type->IsGattling && type->GattlingCycle) {
		// Stage transitions use the counter at the start of the update.
		GattlingValue = value = 0;
		CurrentGattlingStage = 0;
		GattlingSoundController.Stop();
		IsGattlingSoundPlaying = false;
#endif
	}
	int stage = FUN_0070DDC0();
	WeaponTypeClass * weapon = Get_Class_Weapon_Data(stage * 2)->Weapon;
	UnusedGattlingSoundController.Stop();
	IsUnusedGattlingSoundPlaying = false;
	if (stage >= 0 && stage < stages - 1) {
		int next;
		if (Veterancy.Is_Elite()) {
			next = Techno_Type_Class()->EliteStage[stage];
		} else {
			next = Techno_Type_Class()->WeaponStage[stage];
		}
		if (value >= next) {
			stage++;
			SetCurrentWeaponStage(stage);
			weapon = Get_Class_Weapon_Data(stage * 2)->Weapon;
			GattlingSoundController.Stop();
			IsGattlingSoundPlaying = false;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!weapon) return;
#endif
	if (!IsGattlingSoundPlaying && weapon->Sound.Count() > 0) {
		GattlingSoundController.Stop();
		Coord coord = Position;
		VocClass::PlayAt(weapon->Sound.Pick(NonCriticalRandomNumber()), coord, &GattlingSoundController);
		IsGattlingSoundPlaying = true;
	}
}

// FUNCTION: GAMEMD 0x0070E000
void TechnoClass::GattlingRateDown(int rate)
{
	GattlingSoundController.EndLooping();
	IsGattlingSoundPlaying = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int decay=Techno_Type_Class()->RateDown;
	if (!Apply_Gattling_Decay(*this,decay,rate)) {
		const int64_t amount=int64_t(decay)*rate;
		const int64_t next=int64_t(GattlingValue)-amount;
		GattlingValue=!amount || next<=0 ? 0 : next>INT_MAX ? INT_MAX : int(next);
	}
#else
	FUN_0070DE40(Techno_Type_Class()->RateDown * rate);
#endif
	int value = GattlingValue;
	int stage = CurrentGattlingStage;
	if (value == 0 && stage == 0) {
		if (IsUnusedGattlingSoundPlaying || IsGattlingSoundPlaying) {
			GattlingSoundController.Stop();
			UnusedGattlingSoundController.Stop();
			IsUnusedGattlingSoundPlaying = false;
			IsGattlingSoundPlaying = false;
		}
		return;
	}
	Get_Class_Weapon_Data(stage * 2);
	if (stage > 0) {
		int threshold;
		if (Veterancy.Is_Elite()) {
			threshold = Techno_Type_Class()->EliteStage[stage - 1];
		} else {
			threshold = Techno_Type_Class()->WeaponStage[stage - 1];
		}
		if (value < threshold) {
			stage--;
			if (stage >= 0) {
				CurrentGattlingStage = stage;
			}
			Get_Class_Weapon_Data(stage * 2);
			UnusedGattlingSoundController.Stop();
			IsUnusedGattlingSoundPlaying = false;
		}
	}
}

// FUNCTION: GAMEMD 0x0070E120
WeaponDataStruct const * TechnoClass::GetDeployWeapon(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI==RTTI_INFANTRY) {
		const int slot=TClass->DeployFireWeapon==-1 ? What_Weapon_Should_I_Use(TarCom) : TClass->DeployFireWeapon;
		return unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot) ?
			Get_Class_Weapon_Data(slot) : nullptr;
	}
#endif
	return(Get_Class_Weapon_Data(IsNotSprayAttack()));
}

// FUNCTION: GAMEMD 0x0070E140
WeaponDataStruct const * TechnoClass::Get_Class_Weapon_Data(int which) const
{
	if (which == -1) return(NULL);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Obs::Borrow::Matches(*this,which)) return &GameExtensions::Obs::Borrow::current->slot;
	if (InOpenToppedTransport && which==0)
		if (const auto* slot=GameExtensions::Units::PayloadWeapon(*this)) return slot;
	if (Observations) {
		auto* type=const_cast<TechnoTypeClass*>(Techno_Type_Class());
		const auto* slot=Veterancy.Is_Elite() ? type->GetEliteWeapon(which) : nullptr;
		if (!slot || !slot->Weapon) slot=type->GetWeapon(which);
		return GameExtensions::Obs::FinalWeapon(*this,which,slot);
	}
#endif
	if (Veterancy.Is_Elite()) {
		WeaponDataStruct const * weapon = ((TechnoTypeClass *)Techno_Type_Class())->GetEliteWeapon(which);
		if (weapon != NULL && weapon->Weapon != NULL) return(weapon);
	}
	return(((TechnoTypeClass *)Techno_Type_Class())->GetWeapon(which));
}

// FUNCTION: GAMEMD 0x0070E1A0
WeaponDataStruct const * TechnoClass::GetTurretWeapon(void) const
{
	return(Get_Class_Weapon_Data(Has_Turret_Weapons() ? CurrentWeaponNumber : 0));
}

// FUNCTION: GAMEMD 0x0070E1E0
int TechnoClass::Is_Valid_Weapon_Index(int which) const
{
	bool low = which < 2;
	bool valid = Has_Turret_Weapons() && which < Techno_Type_Class()->WeaponCount;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!low && !valid) valid=GameExtensions::Battle::Slots::Extra(*this,which);
#endif
	if (which >= -1 && (low || valid)) {
		return(1);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0070E240
bool TechnoClass::FUN_0070E240(WeaponDataStruct const * weapon) const
{
	return(weapon != NULL && weapon->Weapon != NULL);
}

// FUNCTION: GAMEMD 0x0070E260
bool TechnoClass::FUN_0070E260(void) const
{
	WeaponDataStruct const * weapon = GetTurretWeapon();
	return(weapon != NULL && weapon->Weapon != NULL);
}

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x0070E280
unsigned TechnoClass::DisguiseAs(AbstractClass * target)
{
	if (target != NULL) {
		Disguised = true;
		DisguiseCreationFrame = ::Frame;
	}
	Plot_On_Radar();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return target != nullptr;
#endif
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x0070E2B0
int TechnoClass::IronCurtain(int duration, HouseClass * source, bool force_shield)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    GameExtensions::AchievementCombat::Curtain::Target(duration,force_shield);
#endif
	IronCurtainTimer = duration;
	IronTintStage = 0;
	if (force_shield) {
		ForceShielded = 1;
	} else {
		ForceShielded = 0;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return RESULT_NONE;
#endif
}
#pragma warning(pop)

// FUNCTION: GAMEMD 0x0070E300
void TechnoClass::StartAirstrikeTimer(int duration)
{
	AirstrikeTimer = duration;
	AirstrikeTintStage = 0;
}

// FUNCTION: GAMEMD 0x0070E340
void TechnoClass::StopAirstrikeTimer(void)
{
	AirstrikeTimer = 0;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
unsigned short YR::View::AirstrikeTint(const TechnoClass& object)
{
	const auto* incoming=object.Targeting_Airstrike();
	if (!incoming || incoming->Target!=&object) return 0;
	int index=Rule->LaserTargetColor;
	if (unsigned(index)>=std::size(Rule->ColorAdd)) index=0;
	if (incoming->Owner) index=GameExtensions::Battle::Special::Color(*incoming->Owner,9,index,&object);
	return ColorAddTint(index);
}

unsigned short YR::View::ProtectionTint(const TechnoClass& object)
{
	return ColorAddTint(object.ForceShielded ? Rule->ForceShieldColor : Rule->IronCurtainColor);
}

unsigned short YR::View::ColorAddTint(int index)
{
	if (unsigned(index)>=std::size(Rule->ColorAdd)) return 0;
	const auto& color=Rule->ColorAdd[index];
	const int r=color.Get_Red(),g=color.Get_Green(),b=color.Get_Blue();
	switch (DSurface::Get_Primary_Color_Mode()) {
	case COLORMODE_565: return WORD((((r << 6) | g) << 5) | b);
	case COLORMODE_556: return WORD((((r << 5) | (g >> 1)) << 6) | b);
	default:            return WORD((((r << 5) | (g >> 1)) << 5) | b);
	}
}
#endif

// FUNCTION: GAMEMD 0x0070E360
int TechnoClass::GetEffectTintIntensity(int brightness) const
{
	return(GetAirstrikeTintIntensity(GetInvulnerabilityTintIntensity(brightness)));
}

// FUNCTION: GAMEMD 0x0070E380
int TechnoClass::GetInvulnerabilityTintIntensity(int brightness) const
{
	int t = IronTintTimer.Value();
	int level;

	switch (IronTintStage) {
	case 1:
		level = ((12 - t) << 8) / 6;
		break;
	case 2:
	case 8:
		level = 512;
		break;
	case 3:
		level = (t + 1020 + 460 * t) / 20;
		break;
	case 4:
		level = (1024 - t * 77) / 8;
		break;
	case 5:
		level = (t * 77 + 816) / 16;
		break;
	case 6:
		level = 51;
		break;
	case 7:
		level = (3072 - t * 461) / 6;
		break;
	case 9:
		level = ((t + 20) << 8) / 20;
		break;
	default:
		return brightness;
	}
	level = (level * brightness) >> 8;
	if (level > 2000) level = 2000;
	return level;
}

// FUNCTION: GAMEMD 0x0070E4B0
int TechnoClass::GetAirstrikeTintIntensity(int brightness) const
{
	int level;
	int t = AirstrikeTintTimer;

	switch (AirstrikeTintStage) {
	case 1:
		level = ((12 - t) << 8) / 6;
		break;
	case 2:
		level = 512;
		break;
	case 3:
		level = ((t + 20) << 8) / 20;
		break;
	case 7:
		level = ((12 - t) << 8) / 6;
		break;
	case 8:
		level = 512;
		break;
	case 4:
		level = ((128 - t) << 8) / 64;
		break;
	case 5:
		level = ((t + 64) << 8) / 64;
		break;
	case 6:
		level = 256;
		break;
	case 9:
		level = ((t + 20) << 8) / 20;
		break;
	default:
		return brightness;
	}
	level = (level * brightness) >> 8;
	if (level > 2000) level = 2000;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* incoming=Targeting_Airstrike();
	return GameExtensions::Battle::Special::Color(*this,6,level,incoming ? incoming->Owner : nullptr);
#else
	return level;
#endif
}

// FUNCTION: GAMEMD 0x0070E5A0
void TechnoClass::FUN_0070E5A0(void)
{
	if (IsIronCurtained()) {
	switch (IronTintStage) {
	case 0:
		IronTintStage = 1;
		IronTintTimer = 6;
		break;
	case 1:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 2;
			IronTintTimer = 4;
		}
		break;
	case 2:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 3;
			IronTintTimer = Scen->RandomNumber(-5, 5) + 20;
		}
		break;
	case 3:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 4;
			IronTintTimer = 8;
		}
		break;
	case 4:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 5;
			IronTintTimer = 16;
		}
		break;
	case 5:
		if (IronTintTimer.Value() == 0) {
			if (IronCurtainTimer() < 54) {
				IronTintStage = 6;
			} else {
				IronTintStage = 4;
				IronTintTimer = 8;
			}
		}
		break;
	case 6:
		if (IronCurtainTimer() <= 30) {
			IronTintStage = 7;
			IronTintTimer = 6;
		}
		break;
	case 7:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 8;
			IronTintTimer = 4;
		}
		break;
	case 8:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 9;
			IronTintTimer = 20;
		}
		break;
	case 9:
		if (IronTintTimer.Value() == 0) {
			IronTintStage = 10;
		}
		break;
	default:
		IronTintStage = 10;
		break;
	}
	} else {
		IronTintStage = 0;
	}
}

// FUNCTION: GAMEMD 0x0070E920
void TechnoClass::FUN_0070E920(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Targeting_Airstrike() && Targeting_Airstrike()->Target == this) {
#else
	if (this != NULL && RTTI == RTTI_BUILDING && Targeting_Airstrike() != NULL && Targeting_Airstrike()->Target == ((RTTI == RTTI_BUILDING) ? this : NULL)) {
#endif
	switch (AirstrikeTintStage) {
	case 0:
		AirstrikeTintStage = 1;
		AirstrikeTintTimer = 6;
		break;
	case 1:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 2;
			AirstrikeTintTimer = 4;
		}
		break;
	case 2:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 3;
			AirstrikeTintTimer = Scen->RandomNumber(-5, 5) + 20;
		}
		break;
	case 3:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 4;
			AirstrikeTintTimer = 64;
		}
		break;
	case 4:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 5;
			AirstrikeTintTimer = 64;
		}
		break;
	case 5:
		if (AirstrikeTintTimer.Value() == 0) {
			if (AirstrikeTimer() < 158) {
				AirstrikeTintStage = 6;
			} else {
				AirstrikeTintStage = 4;
				AirstrikeTintTimer = 64;
			}
		}
		break;
	case 6:
		if (AirstrikeTimer() <= 30) {
			AirstrikeTintStage = 7;
			AirstrikeTintTimer = 6;
		}
		break;
	case 7:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 8;
			AirstrikeTintTimer = 4;
		}
		break;
	case 8:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 9;
			AirstrikeTintTimer = 20;
		}
		break;
	case 9:
		if (AirstrikeTintTimer.Value() == 0) {
			AirstrikeTintStage = 10;
		}
		break;
	default:
		AirstrikeTintStage = 10;
		break;
	}
	} else {
		AirstrikeTintStage = 0;
	}
}

// FUNCTION: GAMEMD 0x0070ECE0
void RecoilData::Fire(void)
{
	int travel = Turret.Travel;
	if (travel != 0) {
		State = 1;
		TravelFramesLeft = Turret.CompressFrames;
		if (TravelFramesLeft < 1) {
			TravelFramesLeft = 1;
		}
		TravelPerFrame = (float)travel / TravelFramesLeft;
	}
}

// FUNCTION: GAMEMD 0x0070ED10
void RecoilData::Update(void)
{
	if (State != 0) {
		TravelSoFar += TravelPerFrame;
		TravelFramesLeft--;
		if (TravelFramesLeft <= 0) {
			switch (State) {
			case 1:
				State = 2;
				TravelFramesLeft = Turret.HoldFrames;
				TravelPerFrame = 0;
				if (TravelFramesLeft > 1) {
					break;
				}
			case 2:
				State = 3;
				TravelFramesLeft = Turret.RecoverFrames;
				if (TravelFramesLeft < 1) {
					TravelFramesLeft = 1;
				}
				TravelPerFrame = -((float)Turret.Travel / TravelFramesLeft);
				break;
			case 3:
				State = 0;
				TravelSoFar = 0;
				break;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0070ED80
unsigned TechnoClass::GetDisguiseFlags(unsigned flags) const
{
	unsigned result = flags;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DisguiseBlinkTimer.Value() == 0 || GameExtensions::Modules::BlinkVisible(*this)) {
#else
	if (DisguiseBlinkTimer.Value() == 0 || House->Is_Player_Control()) {
#endif
		int phase = (Frame - (int)DisguiseCreationFrame + 64) % 256;
		if (phase >= 64) {
			if (phase < 68) {
				result |= 2;
			} else if (phase < 76) {
				result |= 4;
			} else if (phase < 80) {
				result |= 2;
			} else if (phase >= 112) {
				if (phase < 116) {
					result |= 2;
				} else if (phase < 124) {
					result |= 4;
				} else if (phase < 128) {
					result |= 2;
				}
			}
		}
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0070EE30
bool TechnoClass::IsClearlyVisibleTo(HouseClass * house) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!house || !House) return false;
	if (GameExtensions::Sea::enabled && GameExtensions::Sea::Submerged(*this)) return GameExtensions::Sea::Visible(*this,house);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int policy=GameExtensions::Modules::DisguiseView(*this,house);
	const bool blink=policy<0 ? House->Is_Player_Control() : policy!=0;
	if (DisguiseBlinkTimer.Value() != 0 && !blink) {
#else
	if (DisguiseBlinkTimer.Value() != 0 && !House->Is_Player_Control()) {
#endif
		return(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if ((blink || (Session.MultiplayerObserver && house == PlayerPtr)) && IsDisguised()) {
		int phase = (Frame - (int)DisguiseCreationFrame + 64) % 256;
#else
	if (House->Is_Player_Control() && IsDisguised()) {
		int phase = (Frame - (int)DisguiseCreationFrame + 64) % 256;
#endif
		if (phase >= 72 && phase <= 119) {
			return(false);
		}
	} else {
		CellClass * cell = Get_Cell_Ptr();
		if (IsDisguised() && cell != NULL && !cell->Is_Disguise_Sensed(house->HeapID)) {
			return(false);
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0070EF00
bool TechnoClass::CanDisguiseAs(AbstractClass * target) const
{
	WeaponTypeClass * weapon = Get_Class_Weapon_Data(What_Weapon_Should_I_Use(target))->Weapon;
	if (weapon != NULL) {
		if (target->RTTI == RTTI_TERRAIN) {
			if (Rule->IsTreeTarget || weapon->TerrainFire) {
				return(true);
			}
		} else if (weapon->TerrainFire) {
			if (target->RTTI == RTTI_CELL) {
				int overlay = ((CellClass *)target)->Overlay;
				if (overlay != -1 && OverlayTypes[overlay]->IsARock) {
					return(true);
				}
			}
			if (target != NULL && (target->AbstractFlags & 2)) {
				ObjectClass * object = (ObjectClass *)target;
				if (object->IsDisguised() && object->GetDisguiseHouse(true) == NULL) {
					return(true);
				}
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0070EFD0
bool TechnoClass::IsUnderEMP(void) const
{
	return((int)EMPLockRemaining > 0);
}

// FUNCTION: GAMEMD 0x0070EFE0
int TechnoClass::Get_Max_Speed(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Obs::Frozen(*this)) return 0;
#endif
	TechnoTypeClass const * type = Techno_Type_Class();
	if (type != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Disguised && GameExtensions::Modules::movementActive && GameExtensions::Modules::Movement(*type,YR_MOVE_DISGUISE_SPEED,0)) {
			if (const auto* mask=GameExtensions::Modules::DisguiseType(*this)) type=mask;
		}
		if (GameExtensions::Modules::Interested(YR_PARAM_MAX_SPEED))
			return GameExtensions::Modules::Parameter(*this,YR_PARAM_MAX_SPEED,type->MaxSpeed,0,INT16_MAX);
#endif
		return(type->MaxSpeed);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0070F000
int TechnoClass::RespondMegaEventMission(void * event)
{
	return(((signed char *)event)[12]);
}

// FUNCTION: GAMEMD 0x0070F010
void TechnoClass::ClearMegaMissionData(void)
{
}

// FUNCTION: GAMEMD 0x0070F020
bool TechnoClass::HaveMegaMission(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x0070F030
bool TechnoClass::HaveAttackMoveTarget(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x0070F040
int TechnoClass::GetMegaMission(void) const
{
	return(-1);
}

// FUNCTION: GAMEMD 0x0070F050
Coord TechnoClass::GetAttackMoveCoords(void)
{
	return(Coord(-1, -1, -1));
}

// FUNCTION: GAMEMD 0x0070F070
bool TechnoClass::CanUseWaypoint(void) const
{
	return(Techno_Type_Class()->CanUseWaypoint());
}

// FUNCTION: GAMEMD 0x0070F090
bool TechnoClass::CanAttackOnTheMove(void) const
{
	return(Techno_Type_Class()->CanAttackMove());
}

// FUNCTION: GAMEMD 0x0070F0B0
int __fastcall Attack_Move_Action(int action, Cell const & cell, ObjectClass * object)
{
	bool held = FUN_00731BF0();
	if (action == 1) {
		if (held) {
			return(62);
		}
	} else if (action == 5) {
		if (held) {
			return(63);
		}
	}
	return(action);
}

// FUNCTION: GAMEMD 0x0070F0E0
bool TechnoClass::MegaMissionIsAttackMove(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x0070F0F0
bool TechnoClass::ContinueMegaMission(void)
{
	return(false);
}

// FUNCTION: GAMEMD 0x0070F100
void TechnoClass::UpdateAttackMove(void)
{
}

// FUNCTION: GAMEMD 0x0070F110
bool TechnoClass::RefreshMegaMission(void)
{
	return(false);
}

// FUNCTION: GAMEMD 0x0070F120
void TechnoClass::Set_Talker(TechnoClass * techno, TalkType bubble)
{
	if (techno != NULL && bubble != TALK_NONE) {
		TalkBubbleType = bubble;
		TalkBubbleOwner = techno;
		TalkBubbleTimer = Rule->TalkBubbleTime;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Coord center = techno->Center_Coord();
		Map.RevealArea1(&center, 2, PlayerPtr, false, false, false, true, true);
#else
		Map.RevealArea1(&techno->Center_Coord(), 2, PlayerPtr, false, false, false, true, true);
#endif
	} else {
		TalkBubbleType = TALK_NONE;
		TalkBubbleOwner = NULL;
		TalkBubbleTimer = 0;
	}
}

// FUNCTION: GAMEMD 0x0070F1D0
void TechnoClass::FUN_0070F1D0(Point2D const &center, Rect const &rect)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Invisible types look normal to their owner only. BehindAnim belongs
	// to the simulation, so every peer must skip its allocation.
	if (Techno_Type_Class()->IsInvisible) return;
#endif
	if (Visual_Character(false, NULL) == VISUAL_NORMAL && !BehindAnim) {
		if (Rule->Behind) {
			BehindAnim = new AnimClass(Rule->Behind, Center_Coord(), 0, 1, ShapeFlags_Type(0x600), 0);
			if (BehindAnim) {
				BehindAnim->Attach_To(this);
				if (!Options.ShowHidden)
					BehindAnim->Invisible = true;
			}
		} else {
			int color = NormalDrawer->Convert_Pixel(12);
			Point2D origin = center;
			int outside, inside;
			if (Frame & 8) {
				outside = 12;
				inside = 8;
			} else {
				outside = 10;
				inside = 6;
			}
			for (int pass = 0; pass < 2; ++pass) {
				LogicalSurface->Draw_Line(origin + Point2D(-outside, -outside), origin + Point2D(-inside, -outside), color);
				LogicalSurface->Draw_Line(origin + Point2D(inside, -outside), origin + Point2D(outside, -outside), color);
				LogicalSurface->Draw_Line(origin + Point2D(outside, -outside), origin + Point2D(outside, -inside), color);
				LogicalSurface->Draw_Line(origin + Point2D(outside, inside), origin + Point2D(outside, outside), color);
				LogicalSurface->Draw_Line(origin + Point2D(outside, outside), origin + Point2D(inside, outside), color);
				LogicalSurface->Draw_Line(origin + Point2D(-inside, outside), origin + Point2D(-outside, outside), color);
				LogicalSurface->Draw_Line(origin + Point2D(-outside, outside), origin + Point2D(-outside, inside), color);
				LogicalSurface->Draw_Line(origin + Point2D(-outside, -inside), origin + Point2D(-outside, -outside), color);
				LogicalSurface->Draw_Line(origin + Point2D(-4, 0), origin + Point2D(4, 0), color);
				LogicalSurface->Draw_Line(origin + Point2D(0, -4), origin + Point2D(0, 4), color);
				++origin.X;
				++origin.Y;
				RGBClass rgb = ColorSchemes[PlayerPtr->Scheme]->HSV;
				color = DSurface::Build_Hicolor_Pixel(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue());
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0070F670
void TechnoClass::Add_Cell_Threat(CellClass * cell)
{
	if (cell != NULL) {
		ThreatPosed = Risk();
		cell->Adjust_Threat(Owner(), ThreatPosed);
	}
}

// FUNCTION: GAMEMD 0x0070F6A0
void TechnoClass::Remove_Cell_Threat(CellClass * cell)
{
	if (cell != NULL) {
		cell->Adjust_Threat(Owner(), -(int)ThreatPosed);
		ThreatPosed = 0;
	}
}

// FUNCTION: GAMEMD 0x0070F6E0
void TechnoClass::UpdateThreatInCell(CellClass * cell)
{
	if (cell != NULL) {
		cell->Adjust_Threat(Owner(), -(int)ThreatPosed);
		ThreatPosed = 0;
		ThreatPosed = Risk();
		cell->Adjust_Threat(Owner(), ThreatPosed);
	}
}

// FUNCTION: GAMEMD 0x0070F740
void TechnoClass::Set_Targeting_Timer(int delay)
{
	TargetingTimer = delay;
}

// FUNCTION: GAMEMD 0x0070F770
void TechnoClass::Shorten_Targeting_Timer(void)
{
	if (TargetingTimer > 10 && !ScenarioInit) {
		TargetingTimer = Scen->RandomNumber(4, 8);
	}
}

// FUNCTION: GAMEMD 0x0070F7E0
bool TechnoClass::TargetingTimerFinished(void)
{
	return(TargetingTimer == 0);
}

// FUNCTION: GAMEMD 0x0070F820
HouseClass * TechnoClass::GetOriginalOwner(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (MindControlledBy && MindControlledBy->CaptureManager) {
#else
	if (MindControlledBy != NULL) {
#endif
		return(MindControlledBy->CaptureManager->GetOriginalOwner((TechnoClass *)this));
	}
	if (MindControlledByHouse != NULL) {
		return(OriginallyOwnedByHouse);
	}
	return(House);
}

// FUNCTION: GAMEMD 0x0070F850
void TechnoClass::Guard(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Power transitions also call Guard. Clearing the borrowed destination
	// in FootClass::Assign_Destination would sever both ends of the link.
	if (!Is_Foot() || !static_cast<FootClass*>(this)->IsAttackedByLocomotor)
#endif
	Assign_Destination(NULL, true);
	Assign_Target(NULL);
	ArchiveTarget = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Set_Mission(DriverKilled ? MISSION_HARMLESS : MISSION_GUARD);
#else
	Set_Mission(MISSION_GUARD);
#endif
}

// FUNCTION: GAMEMD 0x0070F890
void TechnoClass::FUN_0070F890(int duration)
{
	BerzerkDurationLeft = duration;
	if (!Berzerk) {
		Berzerk = true;
		if (this != NULL && (AbstractFlags & 4) && ((FootClass *)this)->Team != NULL) {
			((FootClass *)this)->Team->Remove((FootClass *)this);
		}
		Assign_Target(NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExtensions::Battle::BeginFrenzy(*this))
#endif
		QueueMission(MISSION_HUNT, false);
	}
}

// FUNCTION: GAMEMD 0x0070F8F0
Cell TechnoClass::ScanForTiberium(int rad, bool allow_weighted)
{
	Cell bestcell = CELL_NONE;

	Cell center = Center_Coord().As_Cell();
	if (Map[center].Land_Type() == LAND_TIBERIUM) {
		return(center);
	} else {
		Cell cell(0, 0);
		int bestvalue = -1;
		for (int radius = 1; radius < rad; radius++) {
			for (int x = -radius; x <= radius; x++) {
				cell = center + Cell(x, -radius);
				if (Map[cell].FUN_00487DF0()) {
					int value = Map[cell].Tiberium_Value();
					if (value > bestvalue) {
						bestvalue = value;
						bestcell = cell;
					}
				}

				cell = center + Cell(x, +radius);
				if (Map[cell].FUN_00487DF0()) {
					int value = Map[cell].Tiberium_Value();
					if (value > bestvalue) {
						bestvalue = value;
						bestcell = cell;
					}
				}

				cell = center + Cell(-radius, x);
				if (Map[cell].FUN_00487DF0()) {
					int value = Map[cell].Tiberium_Value();
					if (value > bestvalue) {
						bestvalue = value;
						bestcell = cell;
					}
				}

				cell = center + Cell(+radius, x);
				if (Map[cell].FUN_00487DF0()) {
					int value = Map[cell].Tiberium_Value();
					if (value > bestvalue) {
						bestvalue = value;
						bestcell = cell;
					}
				}
			}
			if (bestvalue != -1) break;
		}
	}
	return(bestcell);
}

// FUNCTION: GAMEMD 0x0070FB50
bool TechnoClass::FUN_0070FB50(void) const
{
	if (!TClass->Bunkerable) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI==RTTI_UNIT) {
		const auto& loco=TClass->Locomotor;
		if (loco==CLSID_HoverLocomotion || loco==CLSID_MechLocomotion || loco==CLSID_FlyerLocomotion ||
			loco==CLSID_BallisticLocomotion || loco==LocomotionClass::CLSIDs::Rocket || loco==CLSID_ShipLocomotion)
			return false;
		const auto* rules=GameExtensions::RuleViews::SiteFor(TClass);
		if (rules && rules->bunkerAny) return !static_cast<const FootClass*>(this)->ParasiteEatingMe;
	}
#endif
	if (!TClass->IsTurretEquipped) {
		return(false);
	}
	WeaponDataStruct const * weapon = GetTurretWeapon();
	if (weapon == NULL ? true : weapon->Weapon == NULL) {
		return(false);
	}
	if (TClass->Speed == SPEED_HOVER) {
		return(false);
	}
	if (this != NULL && (AbstractFlags & 4)) {
		if (((FootClass const *)this)->ParasiteEatingMe != NULL) {
			return(false);
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0070FBD0
bool UnitClass::IsDeactivated(void) const
{
	return(Deactivated);
}

// FUNCTION: GAMEMD 0x0070FBE0
void TechnoClass::Reactivate()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Wreck::KeepInactive(*this)) return;
	const unsigned reasons = YR::Common::Combat::DisabledBy(*this);
	if (reasons & YR::Common::Combat::Driver) return;
	if (RTTI == RTTI_UNIT && !AresOperator::Operated(*this)) {
		if (Deactivated) OperatorDeactivated = true;
		return;
	}
	if (reasons & YR::Common::Combat::Emp) {
		// A powered-unit center may return before the EMP expires.
		if (Deactivated && Techno_Type_Class()->Needs_Power_Center()) EMPDeactivated = true;
		return;
	}
	if (RTTI == RTTI_UNIT) {
		auto *type = Techno_Type_Class();
		if (type && type->PoweredBy.Any() && (!House || !House->GainedPoweredCenter(type))) {
			if (Deactivated) PowerDeactivated = true;
			return;
		}
	}
	OperatorDeactivated = PowerDeactivated = false;
#endif
	Guard();
	if (this != NULL && (AbstractFlags & 4)) {
		((FootClass *)this)->Locomotion->Power_On();
	}
	if (Deactivated && Techno_Type_Class()->ActivateSound != -1) {
		VocClass::PlayAt(Techno_Type_Class()->ActivateSound, PositionCoord, NULL);
	}
	Deactivated = false;
}

// FUNCTION: GAMEMD 0x0070FC90
void TechnoClass::Deactivate(void)
{
	if (IsTethered && FUN_0065AD30(0) != NULL) {
		if (Get_Cell_Ptr()->Cell_Building() == FUN_0065AD30(0)) {
			return;
		}
	}
	Guard();
	Unselect();
	if (this != NULL && (AbstractFlags & 4)) {
		((FootClass *)this)->Locomotion->Power_Off();
	}
	if (!Deactivated && Techno_Type_Class()->DeactivateSound != -1
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& ScenarioActive
#endif
	) {
		VocClass::PlayAt(Techno_Type_Class()->DeactivateSound, PositionCoord, NULL);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool unlink=!Deactivated && Is_Foot() && RadioLinkCount()>0;
	Deactivated=true;
	if (unlink) {
		const auto* contact=FUN_0065AD30(0);
		if (contact && contact->RTTI==RTTI_BUILDING) SendToEachLink(RADIO_OVER_OUT);
	}
#else
	Deactivated = true;
#endif
}

// FUNCTION: GAMEMD 0x0070FD70
void TechnoClass::FUN_0070FD70(BuildingClass * building)
{
	if (building != NULL && Get_Cell_Ptr()->Cell_Building() == building) {
		building->DrainingMe = this;
		DrainTarget = building;
		building->House->RecalcPower = true;
		if (building->CaptureManager != NULL) {
			building->CaptureManager->FreeAll();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* fx=GameExtensions::RuleViews::DrainAnimation(Techno_Type_Class(),Rule->DrainAnimationType);
		AnimClass* anim=fx ? new AnimClass(fx,Center_Coord(),0,1,ShapeFlags_Type(0x600)) : nullptr;
#else
		AnimClass * anim = new AnimClass(Rule->DrainAnimationType, Center_Coord(), 0, 1, ShapeFlags_Type(0x600));
#endif
		DrainAnim = anim;
		if (anim != NULL) {
			anim->Attach_To(this);
		}
		if (this != NULL && (AbstractFlags & 4) && ((FootClass *)this)->Team != NULL) {
			((FootClass *)this)->Team->Remove((FootClass *)this, -1, true);
		}
	}
}

// FUNCTION: GAMEMD 0x0070FE40
void TechnoClass::FUN_0070FE40(TechnoClass * drainer)
{
	DrainingMe = drainer;
}

// FUNCTION: GAMEMD 0x0070FE50
void TechnoClass::FUN_0070FE50(void)
{
	Stop_Drain(this);
}

// FUNCTION: GAMEMD 0x0070FEB0
bool TechnoClass::Is_Draining(void) const
{
	return(DrainTarget != NULL);
}

// FUNCTION: GAMEMD 0x0070FEC0
bool BuildingClass::IsBeingDrained(void) const
{
	return(DrainingMe != NULL);
}

// FUNCTION: GAMEMD 0x0070FED0
bool TechnoClass::FUN_0070FED0(void) const
{
	return(Techno_Type_Class()->Drainable);
}

// FUNCTION: GAMEMD 0x0070FEE0
void TechnoClass::ReleaseLocomotor(bool set_target)
{
	if (LocomotorTarget != NULL) {
		LocomotorTarget->LocomotorSource = NULL;
		if (LocomotorTarget != NULL && (LocomotorTarget->AbstractFlags & 4)) {
			if (LocomotorTarget->Get_Height_AGL() > 0) {
				LocomotorTarget->IsCrashing = true;
				LocomotorTarget->IsBeingManipulated = true;
				LocomotorTarget->BeingManipulatedBy = this;
				LocomotorTarget->ChronoWarpedByHouse = House;
				LocomotorTarget->Stun();
				LocomotorTarget->Assign_Destination(NULL, true);
				LocomotorTarget = NULL;
				if (set_target) {
					Assign_Target(NULL);
				}
				return;
			}
			LocomotorTarget->Assign_Destination(NULL, true);
			FootClass * foot = LocomotorTarget;
			if (foot != NULL) {
				foot = (foot->AbstractFlags & 4) ? foot : NULL;
			}
			foot->IsLetGoByLocomotor = true;
			LocomotorTarget->Assign_Destination(NULL, true);
		}
		LocomotorTarget = NULL;
		if (set_target) {
			Assign_Target(NULL);
		}
	}
}

// FUNCTION: GAMEMD 0x00710000
void TechnoClass::ImbueLocomotor(FootClass * target, CLSID clsid)
{
	if (target != NULL) {
		if (target->SpawnManager != NULL) {
			target->SpawnManager->KillNodes();
		}
		if (target->ParasiteEatingMe != NULL && target->ParasiteEatingMe->ParasiteImUsing != NULL && target->ParasiteEatingMe->Techno_Type_Class()->Naval) {
			target->ParasiteEatingMe->ParasiteImUsing->ExitUnit();
		}

		IPiggybackPtr piggy(target->Locomotion);
		if (target->Techno_Type_Class()->ResourceGatherer && piggy != NULL && target->LocomotorSource == NULL && piggy->Is_Piggybacking()) {
			if (piggy->Is_Ok_To_End()) {
				piggy->End_Piggyback(&target->Locomotion);
			} else {
				target->Locomotion->Stop_Moving();
				target->Set_Mission(MISSION_NONE);
				target->QueueMission(MISSION_STOP, false);
			}
		} else {
			target->Locomotion->Mark_All_Occupation_Bits(0);
			target->Locomotion->Force_Track(-1, COORD_NONE);
			target->Clear_Occupy_Bit(target->Center_Coord());
			target->IsOccupyingCell = true;
			target->Guard();

			IPiggybackPtr other(target->Locomotion);
			ILocomotionPtr locomotion(clsid);
			locomotion->Link_To_Object(target);
			other = IPiggybackPtr(locomotion);
			if (other != NULL) {
				if (LocomotorTarget != NULL) {
					ReleaseLocomotor(false);
				}
				if (target->LocomotorTarget != NULL) {
					target->ReleaseLocomotor(true);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (FAILED(other->Begin_Piggyback(target->Locomotion))) return;
				if (auto* unit = As_Unit(target)) unit->IsDumping = false;
				if (target->IsOnBridge) {
					// Remove the old deck entry while the original locomotor
					// and bridge flag still identify the correct content list.
					target->Mark(MARK_UP);
					target->IsOnBridge = false;
				}
#else
				other->Begin_Piggyback(target->Locomotion);
#endif
				target->Locomotion = locomotion;
				LocomotorTarget = (FootClass *)As_Techno(target);
				As_Techno(target)->LocomotorSource = (FootClass *)this;
				LocomotorTarget->Assign_Destination(this, true);
				LocomotorTarget->Unselect();
				if (target->Team != NULL) {
					target->Team->Remove(target, -1, false);
				}
				target->IsAttackedByLocomotor = true;
				TechnoClass * contact = target->FUN_0065AD30(0);
				if (contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING) {
					target->SendToEachLink(RADIO_OVER_OUT);
				}
				LocomotorTarget->QueueMission(MISSION_GUARD, true);
				if (!LocomotorTarget->House->IsHuman && !LocomotorTarget->Techno_Type_Class()->ResourceGatherer && !LocomotorTarget->House->Class->IsMultiplayPassive) {
					LocomotorTarget->QueueMission(MISSION_HUNT, false);
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00710410
void TechnoClass::AnimPointerExpired(AnimClass * anim)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (anim == SquadMarker) SquadMarker = nullptr;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Effects.Head) Effects.Expired(anim);
#endif
	if (anim == BehindAnim) {
		BehindAnim = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (anim == EMPAnim) EMPAnim = nullptr;
#endif
	if (anim == DrainAnim) {
		DrainAnim = NULL;
	}
	if (anim == MindControlRingAnim) {
		MindControlRingAnim = NULL;
	}
	if (anim == DeployAnim) {
		DeployAnim = NULL;
	}
	ObjectClass::AnimPointerExpired(anim);
}

// FUNCTION: GAMEMD 0x00710460
void TechnoClass::Destroy(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Fetch_RTTI()!=RTTI_UNIT &&
		GameExtensions::Battle::DeathGate(YR_B_DEATH_DESTROY_FX,*this,nullptr,nullptr,false)) {
		const auto* type=Techno_Type_Class();
		if (type && type->Explosion.Count()) {
			const auto* anim=type->Explosion.Pick(Scen->RandomNumber);
			if (anim && (anim->End>=0 || anim->Get_Image_Data())) new AnimClass(anim,PositionCoord);
		}
		if (type && type->DestroyAnim.Count()) {
			using GameExtensions::Battle::DeathArt::Destroy;
			switch (Fetch_RTTI()) {
				case RTTI_INFANTRY: Destroy(*static_cast<InfantryClass*>(this)); break;
				case RTTI_BUILDING: Destroy(*static_cast<BuildingClass*>(this)); break;
				case RTTI_AIRCRAFT: Destroy(*static_cast<AircraftClass*>(this)); break;
				default: break;
			}
		}
	}
#endif
	if (CaptureManager != NULL) {
		CaptureManager->FreeAll();
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
const TechnoTypeClass* YR::ECS::SeatReloadType(const TechnoClass& actor)
{
	const auto kind = actor.Fetch_RTTI();
	if (kind != RTTI_INFANTRY && kind != RTTI_UNIT) return nullptr;
	const auto* type = actor.Techno_Type_Class();
	if (!type || !Magazine::Automatic(*type)) return nullptr;
	const bool allowed = type->ReloadInTransport < 0 ? Rule && Rule->ReloadInTransport : type->ReloadInTransport != 0;
	return allowed ? type : nullptr;
}

bool TechnoClass::Can_Reload_In_Transport() const
{
	return YR::ECS::SeatReloadType(*this) != nullptr;
}

void TechnoClass::Keep_Hidden_Update(HiddenRole role)
{
	if (!Rule || !IsInLimbo || !IsActive || !Is_Foot() || DestructionSettled) return;
	const bool enabled=role==HiddenRole::Occupier ? Rule->UpdateOccupiers :
		role==HiddenRole::Passenger ? Rule->UpdatePassengers :
		role==HiddenRole::Launch && Rule->UpdateParasites;
	// The existing logic layer owns ordering, save/load and deduplication.
	// No world scan and no second tick when EnteredOpenTopped follows.
	if (enabled && Logic.Submit(this,false)) HiddenTick=role;
}
#endif

// FUNCTION: GAMEMD 0x00710470
void TechnoClass::EnteredOpenTopped(TechnoClass * who)
{
	if (who != NULL) {
		who->InOpenToppedTransport = true;
		who->Guard();
		Logic.Submit(who, false);
	}
}

// FUNCTION: GAMEMD 0x007104A0
void TechnoClass::ExitedOpenTopped(TechnoClass * who)
{
	if (who != NULL) {
		who->InOpenToppedTransport = false;
	}
}

// FUNCTION: GAMEMD 0x007104C0
void TechnoClass::MarkPassengersAsExited(void)
{
	TechnoClass * passenger = Cargo.Attached_Object();
	while (passenger != NULL) {
		ExitedOpenTopped(passenger);
		ObjectClass * next = passenger->Next;
		passenger = As_Foot(next);
	}
}

// FUNCTION: GAMEMD 0x007104F0
void FootClass::UpdatePassengerCoords(void)
{
	TechnoClass * passenger = Cargo.Attached_Object();
	Coord coord = Position;
	if (passenger != NULL) {
		do {
			passenger->Set_Coord(coord);
			passenger = (TechnoClass *)passenger->Next;
		} while (passenger != NULL && (passenger->AbstractFlags & 4));
	}
}

// FUNCTION: GAMEMD 0x00710550
void TechnoClass::SetTargetForPassengers(AbstractClass * target)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && GameExtensions::Modules::CabinFlag(*Techno_Type_Class(),YR_CABIN_NO_SHARE)) return;
#endif
	for (TechnoClass * passenger = Cargo.Attached_Object(); passenger != NULL; ) {
		passenger->Assign_Target(target);
		passenger = (TechnoClass *)passenger->Next;
		if (passenger == NULL || !(passenger->AbstractFlags & 4)) {
			break;
		}
	}
}

// FUNCTION: GAMEMD 0x00710590
int TechnoClass::FUN_00710590(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Passenger_Range(this);
#else
	int result = 0x7FFFFFFF;
	TechnoClass * passenger = Cargo.Attached_Object();
	if (passenger != NULL) {
		do {
			WeaponDataStruct const * weapon = passenger->GetTurretWeapon();
			if (weapon->Weapon != NULL && weapon->Weapon->Range < result) {
				result = weapon->Weapon->Range;
			}
			passenger = (TechnoClass *)passenger->Next;
		} while (passenger != NULL && (passenger->AbstractFlags & 4));
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x007105E0
bool TechnoClass::IsMindControlled(void) const
{
	return(MindControlledBy != NULL || MindControlledByAUnit);
}

// FUNCTION: GAMEMD 0x00710600
int TechnoClass::FUN_00710600(void) const
{
	if (Fetch_RTTI() == RTTI_UNIT && !Techno_Type_Class()->Organic) {
		return(1);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x00710630
int TechnoClass::FUN_00710630(void) const
{
	if (Fetch_RTTI() == RTTI_INFANTRY || (Fetch_RTTI() == RTTI_UNIT && Techno_Type_Class()->Organic)) {
		return(1);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x00710670
void TechnoClass::AddPassenger(FootClass * passenger)
{
	Cargo.Attach(passenger);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (passenger && Cargo.Attached_Object()==passenger) {
		const YR::Common::Combat::Engine::Identity host(this),member(passenger);
		passenger->Keep_Hidden_Update(HiddenRole::Passenger);
		Sync_Passengers(passenger,1);
		if (!host.Matches(this) || !member.Matches(passenger)) return;
	}
	if (GameExtensions::Modules::boardingHealActive && passenger)
		GameExtensions::Modules::BoardingHeal(*this,*passenger);
#endif
	if (passenger != NULL && Techno_Type_Class()->EnterTransportSound != -1) {
		VocClass::PlayIndexAtPos(Techno_Type_Class()->EnterTransportSound, PositionCoord, 0);
	}
}


// SYNTHETIC: GAMEMD 0x007106E0
// ??_GTechnoClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00710700
// ??K?$TPoint3D@H@@QBE?BV0@H@Z

// TEMPLATE: GAMEMD 0x00710750
// ?Increase_Table_Size@?$IndexClass@HPAUEntry@StaticBufferClass@@@@AAE_NH@Z

// TEMPLATE: GAMEMD 0x007107E0
// ?Search_For_Node@?$IndexClass@HPAUEntry@StaticBufferClass@@@@ABEPBUNodeElement@1@ABH@Z

// TEMPLATE: GAMEMD 0x00710860
// ?search_compfunc@?$IndexClass@HPAUEntry@StaticBufferClass@@@@CAHPBX0@Z

// TEMPLATE: GAMEMD 0x00710890
// ?Binary_Search@@YIPAUNodeElement@?$IndexClass@HPAUEntry@StaticBufferClass@@@@PAU12@HABU12@@Z

bool TechnoClass::ActionLines = true;

int const TechnoClass::BodyShape[FACING_COUNT * 4] = {28,27,26,25,24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0,31,30,29};

TechnoClass * TechnoClass::TalkBubbleOwner = NULL;

TalkType TechnoClass::TalkBubbleType = TALK_NONE;
