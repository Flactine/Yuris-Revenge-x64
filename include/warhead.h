// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "abstype.h"
#include "typelist.h"

#include "armor.hh"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_armor.h"
#include "game/ares_factories.h"
#include "game/ares_effects.h"
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class HouseClass;
#endif
class AnimTypeClass;
class ParticleSystemTypeClass;
class VoxelAnimTypeClass;

class WarheadTypeClass : public AbstractTypeClass
{
		typedef AbstractTypeClass BASECLASS;

	public:
		WarheadTypeClass(char const * ininame = NULL);
		WarheadTypeClass(NoInitClass const & x);
		virtual ~WarheadTypeClass(void) override;

		virtual HRESULT STDMETHODCALLTYPE GetClassID(CLSID * retval) override;
		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;
		virtual HRESULT STDMETHODCALLTYPE Save(IStream * stream, BOOL cleardirty) override;

		virtual void Detach(AbstractClass const * target, bool all = true) override;
		virtual RTTIType Fetch_RTTI(void) const override;
		virtual int Fetch_Object_Size(void) const override;
		virtual void Compute_CRC(CRCEngine &) const override;

		virtual bool Read_INI(CCINIClass & ini) override;

		static WarheadTypeClass *Find_Or_Make(const char *name);
		static WarheadTypeClass *From_Name(char const * name);

		double Deform;
		double Modifier[ARMOR_COUNT];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		unsigned char ArmorFlags[ARMOR_COUNT], ArmorOverrides[ARMOR_COUNT];
		TypeList<AresArmor::Entry> CustomVerses;

		double Versus(ArmorType armor) const {
			if (static_cast<unsigned>(armor) < ARMOR_COUNT) return Modifier[armor];
			return armor >= ARMOR_COUNT && armor - ARMOR_COUNT < CustomVerses.Count()
				? CustomVerses[armor - ARMOR_COUNT].Value : 0.0;
		}
		unsigned char Versus_Flags(ArmorType armor) const {
			if (static_cast<unsigned>(armor) < ARMOR_COUNT) return ArmorFlags[armor];
			return armor >= ARMOR_COUNT && armor - ARMOR_COUNT < CustomVerses.Count()
				? CustomVerses[armor - ARMOR_COUNT].Flags : 0;
		}
		bool Can_Force_Fire(ArmorType armor) const { return (Versus_Flags(armor) & AresArmor::Force) != 0; }
		bool Can_Retaliate(ArmorType armor) const { return (Versus_Flags(armor) & AresArmor::Retaliate) != 0; }
		bool Can_Passive_Acquire(ArmorType armor) const { return (Versus_Flags(armor) & AresArmor::Passive) != 0; }
#endif
		double ProneDamage;
		int DeformThreshhold;
		TypeList<AnimTypeClass const *> ExplosionSet;
		int InfantryDeath;
		float SpreadFactor;
		float CellInset;
		float PercentAtMax;
		bool CausesDelayKill;
		int DelayKillFrames;
		float DelayKillAtMax;
		float CombatLightSize;
		ParticleSystemTypeClass *Particle;
		bool IsWallDestroyer;
		bool WallAbsoluteDestroyer;
		bool PenetratesBunker;
		bool IsWoodDestroyer;
		bool IsTiberiumDestroyer;
		bool IsOrganic;
		bool IsSparky;
		bool Sonic;
		bool IsFire;
		bool IsConventional;
		bool IsRocker;
		bool DirectRocker;
		bool IsBright;
		bool CLDisableRed;
		bool CLDisableGreen;
		bool CLDisableBlue;
		bool IsEMEffect;
		bool MindControl;
		bool Poison;
		bool IvanBomb;
		bool ElectricAssault;
		bool Parasite;
		bool Temporal;
		bool IsLocomotor;
		CLSID Locomotor;
		bool Airstrike;
		bool Psychedelic;
		bool BombDisarm;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool UnlimboDetonate:1;
		bool ReturnExact:1;
		bool ReturnKeepTarget:1;
		bool ReturnKeepSelected:1;
#endif
		int Paralyzes;
		bool Culling;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool RelativeDamage;
		struct {
			signed char Buildings, Aircraft, Infantry, Vehicles, Terrain;
		} RelativePercent;
		signed char CullingBelowHealth[3];
		signed char CullingChance[3];

		bool Uses_Relative_Damage() const { return RelativeDamage && !Temporal && !Psychedelic; }
		int Relative_Damage(ObjectClass const & victim, int damage) const;
		bool Should_Cull(ObjectClass const & victim, TechnoClass const * source) const;
#endif
		bool MakesDisguise;
		bool NukeMaker;
		bool Radiation;
		bool PsychicDamage;
		bool AffectsAllies;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool AffectsEnemies;
		signed char AffectsOwner;
		bool AllowZeroDamage, Malicious, PreventScatter, SuppressUnitLost;
        bool PreventScatterExplicit;
		bool EffectsRequireDamage, EffectsRequireVerses;
		bool KillDriver, RemoveDriverVeterancy;
		double DriverChance, DriverBelow;
		enum class DriverHouse { Special, Neutral, Civilian } DriverOwner;
		int FlashDuration, SonarDuration, DisableWeaponsDuration;
		int EMPDuration, EMPCap;
		AnimTypeClass const *TemporalWarpAway, *InfDeathAnim;
		double TemporalHealthFactor, DeployedDamage;
		bool PermanentControl;
		int Warp_Time(int strength, int maximum) const;
		int Deployed_Damage(int amount) const;
		bool Can_Take_Control(TechnoClass const &target, HouseClass const *owner) const;
		bool Take_Control(TechnoClass &target, HouseClass *owner) const;
		int CurtainDuration, CurtainCap, CurtainFlash;
		struct ImpactOptions {
			AnimTypeClass const *PreAnim, *Blast, *Beam;
			WarheadTypeClass const *Secondary;
			int Flash, Ripple, Damage, Bridge;
			bool Moves, Cannon, Rock, HasPreAnim, HasBlast, HasBeam, HasSecondary, HasDamage;
			int Frames() const { return Ripple < 0 ? (Cannon ? 79 : 0) : Ripple; }
			bool DestroysBridge(bool fallback) const { return Bridge < 0 ? fallback : Bridge != 0; }
		} Impact;
		int DieOverride, VoiceOverride;
		bool SuppressVehicleDeath, SuppressInfantryDeath;
		AresFactories::Mask SuppressDeaths;
		bool SuppressesDeath(TechnoTypeClass const &type) const;
		bool CurtainLight(bool fallback) const { return CurtainFlash < 0 ? fallback : CurtainFlash != 0; }
		AnimTypeClass const *EMPSparkles;
		AresEffects::Definition Effect;
		bool HasEMPSparkles;
		int DamageAirThreshold, MaxAffect;

		bool Affects_House(HouseClass const* attacker, HouseClass const* victim) const;
		bool Affects_Air(int height, bool aboveBridge, bool useBridge) const;
		bool Has_Hit_Effects() const {
			return Effect.Duration || KillDriver || FlashDuration > 0 || SonarDuration > 0 || DisableWeaponsDuration > 0;
		}
#endif
		bool Bullets;
		bool IsVeinhole;
		int ShakeXlo;
		int ShakeXhi;
		int ShakeYlo;
		int ShakeYhi;
		TypeList<VoxelAnimTypeClass const *> DebrisTypes;
		TypeList<int> DebrisMaximums;
		int MaxDebris;
		int MinDebris;
};
