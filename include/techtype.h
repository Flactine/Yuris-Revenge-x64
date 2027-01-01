// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "_weapon.h"
#include "objtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#include "game/ares_insignia.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_factories.h"
#include "game/ares_defence.h"
#include "game/ares_payload.h"
#include "game/ares_weapon_options.h"
#include "game/ares_conversion.h"
#include "game/ares_effects.h"
#endif
#include "typelist.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_requirements.h"
#endif

#include "category.hh"
#include "mission.hh"
#include "mph.hh"
#include "mzone.hh"
#include "pip.hh"
#include "speed.hh"

class VoxelAnimTypeClass;
class UnitTypeClass;
class ParticleSystemTypeClass;
class AnimTypeClass;
class WeaponTypeClass;
class AircraftTypeClass;
class InfantryTypeClass;
class ColorScheme;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class WarheadTypeClass;
#endif
template<class T> class DynamicVectorClass;

struct YRWeaponDataStruct : public WeaponDataStruct
{
	bool TurretLocked;
};

struct TurretControl
{
	TurretControl(void) {}
	TurretControl(int travel, int compress, int recover, int hold) : Travel(travel), CompressFrames(compress), RecoverFrames(recover), HoldFrames(hold) {}
	int Travel;
	int CompressFrames;
	int RecoverFrames;
	int HoldFrames;

	void FUN_00717A30(int travel);
	int FUN_00717A40(void) const;
	void FUN_00717A50(int frames);
	int FUN_00717A70(void) const;
	void FUN_00717A80(int frames);
	int FUN_00717AA0(void) const;
	void FUN_00717AB0(int frames);
	int FUN_00717AD0(void) const;
};

struct TurretAnimControl : public TurretControl
{
	TurretAnimControl(void) {}
	TurretAnimControl(int travel, int compress, int recover, int hold) : TurretControl(travel, compress, recover, hold), UnknownBool(false) {}
	bool UnknownBool;
};

// One word that its own constructor clears; it has no NoInitClass constructor.
struct UnusedField
{
	UnusedField(void) : Value(0) {}
	int Value;
};

class TechnoTypeClass : public ObjectTypeClass
{
		typedef ObjectTypeClass BASECLASS;

	public:

		enum {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			MAX_WEAPONS = 127, INLINE_WEAPONS = 18
#else
			MAX_WEAPONS = 18, INLINE_WEAPONS = MAX_WEAPONS
#endif
		};

		int WalkRate;
		int IdleRate;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int AirRate;
#endif

		AbilityFlagsType VeteranAbilities;
		AbilityFlagsType EliteAbilities;

		double SpecialThreatValue;

		double MyEffectivenessCoefficient;
		double TargetEffectivenessCoefficient;
		double TargetSpecialThreatCoefficient;
		double TargetStrengthCoefficient;
		double TargetDistanceCoefficient;

		double ThreatAvoidanceCoefficient;

		int SlowdownDistance;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Compiled by the counter provider when this rules type is bound.
		mutable unsigned CounterUpdates;
#endif

		double DeaccelerationFactor;
		double AccelerationFactor;

		int CloakingSpeed;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int CloakStages;
		VocType CloakSound;
		VocType DecloakSound;
		bool CloakAllowed;
		bool SensorWarn;
		bool CloakDeployed;
		bool CloakPowered;
		int Cloaking_Stages() const;
		VocType Cloaking_Sound(bool decloaking) const;
#endif

		TypeList<VoxelAnimTypeClass const *> DebrisTypes;
		TypeList<int> DebrisMaximums;

		CLSID Locomotor;

		double VoxelCenterY;
		double VoxelCenterX;

		double Weight;

		double PhysicalSize;
		double Size;
		double SizeLimit;

		bool HoverAttack;
		int VHPScan;

		MissionType InitialMission;

		double RollAngle;
		double PitchSpeed;
		double PitchAngle;

		int BuildLimit;

		CategoryType Category;

		UnusedField Unused2;

		double DeployTime;

		int FireAngle;

		PipScaleType PipScale;
		bool PipsDrawForAll;
		int LeptonMindControlOffset;
		int PixelSelectionBracketDelta;
		int PipWrap;

		TypeList<BuildingTypeClass const *> Dock;

		BuildingTypeClass *DeploysInto;
		UnitTypeClass *UndeploysInto;
		UnitTypeClass *PowersUnit;
		bool PoweredUnit;

		TypeList<int> VoiceSelect;
		TypeList<int> VoiceSelectEnslaved;
		TypeList<int> VoiceSelectDeactivated;
		TypeList<int> VoiceMove;
		TypeList<int> VoiceAttack;
		TypeList<int> VoiceSpecialAttack;
		TypeList<int> VoiceDie;
		TypeList<int> VoiceFeedback;
		TypeList<int> MoveSound;
		TypeList<int> DieSound;

		VocType AuxSound1;
		VocType AuxSound2;
		int CreateSound;
		int DamageSound;
		int ImpactWaterSound;
		int ImpactLandSound;
		int CrashingSound;
		int SinkingSound;
		int VoiceFalling;
		int VoiceCrashing;
		int VoiceSinking;
		int VoiceEnter;
		int VoiceCapture;
		int TurretRotateSound;
		int EnterTransportSound;
		int LeaveTransportSound;
		int DeploySound;
		int UndeploySound;
		int ChronoInSound;
		int ChronoOutSound;
		int VoiceHarvest;
		int VoicePrimaryWeaponAttack;
		int VoicePrimaryEliteWeaponAttack;
		int VoiceSecondaryWeaponAttack;
		int VoiceSecondaryEliteWeaponAttack;
		int VoiceDeploy;
		int VoiceUndeploy;
		int EnterGrinderSound;
		int LeaveGrinderSound;
		int EnterBioReactorSound;
		int LeaveBioReactorSound;
		int ActivateSound;
		int DeactivateSound;
		int MindClearedSound;

		MZoneType MZone;

		LEPTON ThreatRange;

		int MaxDebris;
		int MinDebris;
		TypeList<AnimTypeClass const *> DebrisAnims;

		int MaxPassengers;
		bool OpenTopped;

		int SightRange;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int BaseSightRange;
#endif

		bool ResourceGatherer;
		bool ResourceDestination;
		bool RevealToAll;
		bool Drainable;
		int SensorsSight;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		mutable int SeaSensorRadius, SeaDepth;
#endif
		int DetectDisguiseRange;
		int BombSight;
		int LeadershipRating;
		int NavalTargeting;
		int LandTargeting;
		float BuildTimeMultiplier;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Negative values inherit the current global or the real type cost.
		struct ProductionTiming {
			double Speed, LowPowerPenalty, MinLowPower, MaxLowPower, MultipleFactory;
			int Cost;
		} BuildTime;
		AnimTypeClass const *ParachuteAnim;
		struct FlightSettings {
			int AttackVoice, AbortVoice;
			int ChuteRate, FreeRate, ChuteMax, FreeMax;
			int DigInSound, DigOutSound;
			AnimTypeClass *DigIn, *DigOut;
			bool HasDigIn, HasDigOut;
			void Read(CCINIClass const &ini, char const *section);
			int Fall_Speed(int speed, bool chute, int global) const;
			int Voice(bool abort, int fallback) const {
				const int sound = abort ? AbortVoice : AttackVoice;
				return sound == -2 ? fallback : sound;
			}
		} Flight;
		AnimTypeClass const *EMPSparkles;
		AresEffects::Definition Effect;
		double EMPModifier;
		double CurtainModifier;
		int RadialIndicatorRadius;
		int SlamSound;
		int EMPThreshold;
		signed char ImmuneToEMP;
		signed char ImmuneToBerserk;
		double BerserkROFMultiplier;
		bool HasEMPSparkles;
		AresDefence::UnitSettings Defence;
		int DesignatorRange, InhibitorRange;
		AresFactories::Product ProductionRules;
		AresPayload::Manifest InitialPayload;
		AresPayload::Boarding Passengers;
		bool PassengersBySize;
		bool Has_Room(CargoClass const &cargo, TechnoTypeClass const *candidate) const;
		AresPayload::SelfHeal Healing;
		char GroupAs[31];
		AresActionCursors Cursors;
		char const *Selection_Group() const { return GroupAs[0] ? GroupAs : Name(); }
		AresFactories::Mask Operators, PoweredBy;
		bool Needs_Power_Center() const { return PoweredUnit || PoweredBy.Any(); }
		int HijackerEnterSound, HijackerLeaveSound, HijackerKillPilots;
		bool HijackerAllowed, HijackerOneTime, HijackerBreakMindControl;
		bool CanDrive, CanBeDriven, AnyOperator;
		AresConversion Conversion;
		int TurretROT, DeployDir;
		int Turret_Rate() const { return TurretROT < 0 ? ROT : TurretROT; }
		int Deploy_Direction(int fallback) const { return DeployDir < 0 ? fallback : DeployDir * 32; }
		struct HarvestSettings {
			int LongScan, ShortScan, ScanCorrection, TooFarDistance, KickDelay;
			int Long(int fallback) const { return LongScan >= 0 ? LongScan : fallback; }
			int Short(int fallback) const { return ShortScan >= 0 ? ShortScan : fallback; }
			int Correction(int fallback) const { return ScanCorrection >= 0 ? ScanCorrection : fallback; }
			bool Due(int now, int then, int fallback) const {
				const int delay = KickDelay < -1 ? fallback : KickDelay;
				return delay >= 0 && static_cast<long long>(now) - then > delay;
			}
		} Harvest;
		void Detach(AbstractClass const *target, bool all = true) override;
		int Build_Time_For(HouseClass const &owner, bool factoryBonus = true) const;
#endif
		int MindControlRingOffset;

		int Cost;
		int Soylent;

		int FlightLevel;
		int AirstrikeTeam;
		int EliteAirstrikeTeam;
		AircraftTypeClass *AirstrikeTeamType;
		AircraftTypeClass *EliteAirstrikeTeamType;
		int AirstrikeRechargeTime;
		int EliteAirstrikeRechargeTime;

		int Level;

		TypeList<int> Prerequisite;
		TypeList<int> PrerequisiteOverride;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresRequirements::Config Requirements;
#endif

		int Risk;
		int Reward;

		MPHType MaxSpeed;

		SpeedType Speed;

		int InitialAmmo;
		int MaxAmmo;
		int IFVMode;
		int AirRangeBonus;
		bool BerserkFriendly;
		bool SprayAttack;
		bool Pushy;
		bool Natural;
		bool Unnatural;
		bool CloseRange;
		int Reload;
		int EmptyReload;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int ReloadAmount;
		int EmptyReloadAmount;
		bool HasEmptyReloadAmount;
		signed char ReloadInTransport; // -1 inherits the last [General] layer
		int NoAmmoWeapon;
		int NoAmmoAmount;

		int LowAmmoSlot(int current) const {
			return MaxAmmo >= 0 && current >= 0 && current <= NoAmmoAmount ? NoAmmoWeapon : -1;
		}
#endif
		int ReloadIncrement;
		int RadialFireSegments;
		int DeployFireWeapon;
		bool DeployFire;
		bool DeployToLand;
		bool MobileFire;
		bool OpportunityFire;
		bool DistributedFire;
		bool DamageReducesReadiness;
		float ReadinessReductionMultiplier;
		UnitTypeClass *UnloadingClass;
		AnimTypeClass *DeployingAnim;
		bool AttackFriendlies;
		bool AttackCursorOnFriendlies;
		int UndeployDelay;
		bool PreventAttackMove;

		int Ownable;
		int AIBasePlanningSide;
		bool StupidHunt;

		bool IsAllowedToStartInMultiplayer;

		TStringID<24> CameoFilename;
		const void * CameoData;
		bool CameoAllocated;
		TStringID<24> AltCameoFilename;
		const void * AltCameoData;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresUI::Cameo Icon;
		AresInsignia Insignia;
		bool Use_Alternate_Icon() const;
#endif
		bool AltCameoAllocated;

		int Rotation;

		int ROT;

		LEPTON TurretOffset;
		bool CanBeHidden;

		int Points;

		TypeList<AnimTypeClass const *> Explosion;
		TypeList<AnimTypeClass const *> DestroyAnim;

		ParticleSystemTypeClass const * NaturalParticleSystem;
		TPoint3D<int> NaturalParticleLocation;
		ParticleSystemTypeClass const * RefinerySmokeParticleSystem;

		TypeList<ParticleSystemTypeClass const *> DamageParticleSystems;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using ParticleList = TypeList<ParticleSystemTypeClass const *>;
		ParticleList DamageSmoke, DamageSparks;
		bool HasDamageSmoke, HasDamageSparks, HasSparkFlag;
		void Resolve_Damage_Particles();
#endif
		TypeList<ParticleSystemTypeClass const *> DestroyParticleSystems;
		TPoint3D<int> DamageSmokeOffset;
		bool DamSmkOffScrnRel;
		TPoint3D<int> DestroySmokeOffset;
		TPoint3D<int> RefinerySmokeOffsetOne;
		TPoint3D<int> RefinerySmokeOffsetTwo;
		TPoint3D<int> RefinerySmokeOffsetThree;
		TPoint3D<int> RefinerySmokeOffsetFour;

		int ShadowIndex;

		int Capacity;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool TiberiumSpill;
		bool Bounty;
		signed char BountyDisplay;
		int BountyValues[3];
#endif

		bool TurretNotExportedOnGround;
		bool Gunner;
		bool HasTurretTooltips;
		int TurretCount;
		int WeaponCount;
		bool IsChargeTurret;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool NumberedWeapons; // Explicit MultiWeapon setting, retained across INI layers and saves.
		// Keep the common weapon data inline. Only types using numbered modes
		// allocate a mapping, and only indices past the inline bank use its pair.
		struct GunnerMode {
			int Turret = -1;
			char Label[32]{};
			YRWeaponDataStruct Normal{}, Elite{};
		};
		GunnerMode *GunnerModes; // Preserved by the post-load NoInit constructor.
		void Read_Gunner_Modes(CCINIClass const &ini);
		HRESULT Load_Gunner_Modes(IStream *stream);
		HRESULT Save_Gunner_Modes(IStream *stream) const;
#else
		int TurretWeapon[MAX_WEAPONS];
#endif
		TPoint3D<int> AlternativeFLH[5];

		YRWeaponDataStruct Weapons[INLINE_WEAPONS];
		bool ClearAllWeapons;
		YRWeaponDataStruct EliteWeapons[INLINE_WEAPONS];

		bool IsTypeImmune;

		bool IsMoveToShroud;

		bool IsTrainable;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		struct ExperienceRules {
			bool FromPassengers, PromotePassengers, FromAirstrike;
			double Passenger, Airstrike, MindControlSelf, MindControlVictim, SpawnOwner, Spawn;
		} Experience;
		int PilotCount, TechnicianChance, EngineerChance, LostVoice;
		int PilotChance[3], PassengerChance[3];
		TypeList<InfantryTypeClass const *> SurvivorBySide;
		int Loss_Voice() const;
		bool PromotePassengers, ProtectedDriver;
		int KeepAlive;
		mutable int AresOwnedCount; // Runtime global count for map events 60, 61 and 86.
		bool ImmuneToAbduction, PassengerTurret;
		double DriverMinHealth;
		int PromotionSounds[2], PromotionVoices[2], PromotionFlash[2];
#endif

		bool IsDamageSparks;

		bool IsTargetLaser;

		bool IsImmuneToVeins;

		bool IsTiberiumHeal;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool IsTiberiumProof;
		signed char TiberiumRemains;
		int TiberiumTransmogrify;
#endif

		bool IsCloakStop;

		bool IsTrain;

		bool IsDropship;

		bool IsToProtect;

		bool IsDisableable;

		bool IsUnbuildable;

		bool IsDoubleOwned;

		bool IsInvisible;

		bool IsRadarVisible;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int RadarJamRadius;
#endif

		bool IsLeader;

		bool IsScanner;

		bool IsNominal;
		bool DontScore;
		bool DamageSelf;

		bool IsTurretEquipped;
		bool TurretRecoil;
		TurretAnimControl TurretAnimData;
		TurretAnimControl BarrelAnimData;

		bool IsRepairable;

		bool IsCrew;
		bool Naval;

		bool IsRemappable;

		bool IsCloakable;
		bool GapGenerator;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int GapRadiusInCells;
#else
		char GapRadiusInCells;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int SuperGapRadiusInCells;
#else
		char SuperGapRadiusInCells;
#endif
		bool Teleporter;
		bool IsGattling;
		int WeaponStages;
		int WeaponStage[6];
		int EliteStage[6];
		int RateUp;
		int RateDown;

		bool IsSelfHealing;

		bool IsExploding;
		WeaponTypeClass *DeathWeapon;
		float DeathWeaponDamageModifier;

		bool IsNoAutoFire;
		bool TurretSpins;
		bool TiltCrashJumpjet;
		bool Normalized;

		bool IsManualReload;

		bool IsVisibleLoad;

		bool IsLightningRod;

		bool IsHunterSeeker;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool SeekerIgnore, ShiftAllowed, ShiftVehicle, ShiftCrushable, HSBuilding;
		int SeekerStats[5];
		float RodModifier;
		bool NoManualFire, NoManualUnload, NoManualEnter, NoSelfGuardArea;
		bool PassiveGuard, PassiveCloak, OmniCrusherAggressive, GattlingCycle;
		bool CivilianEnemy, AlternateTheaterArt;
		TechnoTypeClass const *FakeOf;
		bool DrainLocal;
		int DrainAmount;
		int CrushDamage[3];
		WarheadTypeClass const *CrushDamageWarhead;

		// A negative limit is a minimum. Widen before negating INT_MIN.
		long long Limit_Drain(long long amount) const
		{
			if (DrainAmount > 0) return amount > DrainAmount ? DrainAmount : amount;
			const long long floor = -static_cast<long long>(DrainAmount);
			return amount < floor ? floor : amount;
		}
#endif

		bool IsCrusher;
		bool OmniCrusher;
		bool OmniCrushResistant;

		bool IsTiltsWhenCrushes;

		bool IsSubterranean;

		bool IsAutoCrush;
		bool Bunkerable;
		bool CanDisguise;
		bool PermaDisguise;
		bool DetectDisguise;
		bool DisguiseWhenStill;
		bool CanApproachTarget;
		bool CanRecalcApproachTarget;
		bool ImmuneToPsionics;
		bool ImmuneToPsionicWeapons;
		bool ImmuneToRadiation;
		bool Parasiteable;
		bool DefaultToGuardArea;
		bool Warpable;
		bool ImmuneToPoison;
		bool ReselectIfLimboed;
		bool RejoinTeamIfLimboed;
		bool Slaved;
		InfantryTypeClass *Enslaves;
		int SlavesNumber;
		int SlaveRegenRate;
		int SlaveReloadRate;
		int OpenTransportWeapon;
		bool Spawned;
		AircraftTypeClass *Spawns;
		int SpawnsNumber;
		int SpawnRegenRate;
		int SpawnReloadRate;
		bool MissileSpawn;
		bool Underwater;
		bool BalloonHover;
		int SuppressionThreshold;
		int JumpjetTurnRate;
		int JumpjetSpeed;
		float JumpjetClimb;
		float JumpjetCrash;
		int JumpjetHeight;
		float JumpjetAccel;
		float JumpjetWobbles;
		bool JumpjetNoWobbles;
		int JumpjetDeviation;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        // Explicit type keys survive later global layers. Bits 0..9 are jumpjet
        // controls, 10..12 guard mode and the two mind control offsets.
        unsigned short ExplicitTypeKeys;
        bool JumpjetRotateOnCrash;
        int JumpjetCrashROT; // -1 keeps the current locomotor turn rate
        void Read_Jumpjet_Controls(CCINIClass const &ini);
#endif
		bool JumpJet;
		bool Crashable;
		bool ConsideredAircraft;
		bool Organic;
		bool NoShadow;
		bool CanPassiveAquire;
		bool CanRetaliate;
		bool RequiresStolenThirdTech;
		bool RequiresStolenSovietTech;
		bool RequiresStolenAlliedTech;
		DWORD RequiredHouses;
		DWORD ForbiddenHouses;
		DWORD SecretHouses;
		bool UseBuffer;
		TPoint3D<int> SecondSpawnOffset;
		bool IsSelectableCombatant;

		bool IsAccelerates;
		bool DisableVoxelCache;
		bool DisableShadowCache;

		int ZFudgeCliff;
		int ZFudgeColumn;
		int ZFudgeTunnel;
		int ZFudgeBridge;

		char PaletteFile[32];
		DynamicVectorClass<ColorScheme *> * Palette;
		unsigned int : 32;

		TechnoTypeClass(NoInitClass const & x);
		TechnoTypeClass(char const * ininame, SpeedType speed);
		virtual ~TechnoTypeClass() override;

		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;
		virtual HRESULT STDMETHODCALLTYPE Save(IStream * stream, BOOL cleardirty) override;
		virtual HRESULT STDMETHODCALLTYPE GetSizeMax(ULARGE_INTEGER *pcbSize) override;

		virtual bool CanUseWaypoint(void) const;
		virtual bool CanAttackMove(void) const;
		virtual void Compute_CRC(CRCEngine & crc) const override;
		bool Is_Two_Shooter(void) const;
		virtual bool Legal_Placement(Cell const & pos, HouseClass * house) const;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool Legal_Placement_Except(Cell const &pos, HouseClass *house, TechnoClass const *ignore) const;
#endif
		virtual int Raw_Cost(void) const;
		int Max_Passengers(void) const {return(MaxPassengers);}
		virtual int Repair_Cost(void) const;
		virtual int Repair_Step(void) const;
		virtual int GetRefund(HouseClass * house, bool unknown) const;
		virtual int GetFlightLevel(void) const;
		virtual void const * Get_Cameo_Data(void) const override;
		virtual int Cost_Of(HouseClass * house = NULL) const override;
		virtual int Time_To_Build(void) const override;
		virtual int Get_Ownable(void) const override;
		virtual int Max_Pips(void) const override;
		bool In_Range(Coord const & coord, AbstractClass * target, WeaponTypeClass * weapon) const;
		bool HasMultipleTurrets(void) const;
		void Set_Turret_Weapon(int index, int weapon);
		int Get_Turret_Weapon(int weapon) const;
		Coord GetParticleSysOffset(void) const;
		void Load_Palette(void);
		static void FUN_00717840(void);
		virtual bool Read_INI(CCINIClass & ini) override;

		WeaponDataStruct const * Get_Weapon(int which) const;
		YRWeaponDataStruct const * GetWeapon(int index) const;
		YRWeaponDataStruct * GetEliteWeapon(int index);
		void Set_Weapon(WeaponDataStruct const & weapon, int which);

		static void const * WakeShapes;
		static DynamicVectorClass<TechnoTypeClass *> Array;
};
