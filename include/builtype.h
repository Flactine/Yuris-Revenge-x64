// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "face.h"
#include "techtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_prism.h"
#endif

#include "banim.hh"
#include "bsize.hh"
#include "bstate.hh"
#include "struct.hh"
#include "super.hh"

class OverlayTypeClass;
class IsometricTileTypeClass;
class InfantryTypeClass;
class BSurface;
class ShapeSet;

class BuildingTypeClass : public TechnoTypeClass
{
		typedef TechnoTypeClass BASECLASS;
	public:

		bool FUN_00465D30(void) const;
		bool IsVehicle(void) const;
		BuildingTypeClass * FUN_00465D80(void);
		StructType HeapID;

		Cell const * OccupyList;

		void const * BuildupData;

		bool BuildupLoaded;

		int BuildCat;

		Point3D HalfDamageSmokeLocation1;
		Point3D HalfDamageSmokeLocation2;

		double GateCloseDelay;

		int LightVisibility;

		int LightIntensity;

		int LightRedTint;
		int LightGreenTint;
		int LightBlueTint;

		Point2D PrimaryFirePixelOffset;
		Point2D SecondaryFirePixelOffset;

		OverlayTypeClass const * ToOverlay;

		IsometricTileTypeClass const * ToTile;

		TStringID<15> BuildupFilename;

		int BuildupSound;
		int PackupSound;
		int CreateUnitSound;
		int UnitEnterSound;
		int UnitExitSound;
		int WorkingSound;
		int NotWorkingSound;

		TStringID<23> PowersUpBuilding;

		UnitTypeClass const * FreeUnit;

		InfantryTypeClass const * SecretInfantry;
		UnitTypeClass const * SecretUnit;
		BuildingTypeClass const * SecretBuilding;

		FacingType FoundationFace;

		int Adjacent;

		RTTIType ToBuild;

		Coord TargetCoordOffset;

		Coord ExitCoordinate;

		Cell const * ExitList;

		Dir256 StartFace;

		int DeployFacing;

		int Power;
		int Drain;
		int ExtraPower;
		int ExtraDrain;

		BSizeType Size;

		int ZHeight;

		int OccupyHeight;

		int MidPoint;

		int DoorStages;

		struct AnimControlType {
			int	Start;
			int	Count;
			int	Rate;
		};
		AnimControlType Anims[BSTATE_COUNT];

		struct AnimDataType {

			char Anim[16];

			char AnimDamaged[16];

			char AnimGarrisoned[16];

			Point2D Location;

			int ZAdjust;

			int YSort;

			bool Powered;

			bool PoweredLight;

			bool PoweredEffect;

			bool PoweredSpecial;
		};

		AnimDataType AnimData[BANIM_COUNT];

		int Upgrades;

		ShapeSet const * DeployingAnim;
		bool DeployingAnimLoaded;

		ShapeSet const * UnderDoorAnim;
		bool UnderDoorAnimLoaded;

		ShapeSet const * Rubble;
		bool RubbleLoaded;

		ShapeSet const * RoofDeployingAnim;
		bool RoofDeployingAnimLoaded;

		ShapeSet const * UnderRoofDoorAnim;
		bool UnderRoofDoorAnimLoaded;

		ShapeSet const * DoorAnim;

		ShapeSet const * SpecialZOverlay;

		int SpecialZOverlayZAdjust;

		ShapeSet const * BibShape;
		bool BibShapeLoaded;

		int NormalZAdjust;

		int AntiAirValue;
		int AntiArmorValue;
		int AntiInfantryValue;

		Point2D ZShapePointMove;

		Rect DrawRect;

		short ExtraLight;

		bool IsCanTogglePower;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool IsPowerProvider;
		// Network identity and limits survive raw type serialization. The temporary
		// rules registry is not consulted during gameplay or load recovery.
		struct TunnelSettings {
			int ID;
			double MaxSize, OldLimit;
			int OldPassengers;
			PipScaleType OldScale;
			bool OldUnit, OldInfantry, OldCapture, OldImmune;
		} Tunnel;
		bool HasEntranceLimit;
#endif

		bool HasSpotlight;

		bool IsTemple;

		bool IsPlug;

		bool IsHoverPad;

		bool IsBase;

		bool EligibleForAllyBuilding;
		bool EligibleForDelayKill;
		bool NeedsEngineer;

		int CaptureEvaEvent;
		int ProduceCashStartup;
		int ProduceCashAmount;
		int ProduceCashDelay;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool UseStorage;
		bool ProduceCashDisplay;
#endif
		int InfantryGainSelfHeal;
		int UnitsGainSelfHeal;
		int RefinerySmokeFrames;

		bool IsBibbed;

		bool IsWall;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresUI::Name EnemyUIName, CaptureLabel, LostLabel;
		int LostEvaEvent;
		double ShieldModifier, DegradePercentage;
		int DegradeAmount;
		signed char MassSelectable, Returnable;

		bool CanMassSelect() const { return MassSelectable < 0 ? IsVehicle() : MassSelectable != 0; }
		int ShieldDuration(int frames) const {
			if (!(ShieldModifier > 0) || frames <= 0) return 0;
			double scaled = frames * ShieldModifier;
			return scaled >= INT_MAX ? INT_MAX : int(scaled);
		}
#endif

		bool IsCaptureable;

		bool IsPowered;

		bool PoweredSpecial;

		bool Overpowerable;

		bool Spyable;

		bool CanC4;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool HasSaboteurImmunity, ImmuneToSaboteurs;
		bool Allows_Sabotage() const
		{
			return HasSaboteurImmunity ? !ImmuneToSaboteurs : CanC4 && !(CanBeOccupied && Level == -1);
		}
#endif

		bool WantsExtraSpace;

		bool IsUnsellable;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool UndeploySellable;
		bool CanSellUndeploy() const {
			return UndeploySellable && !IsUnsellable && !IsConstructionYard && UndeploysInto;
		}
#endif

		bool ClickRepairable;

		bool CanBeOccupied;

		bool CanOccupyFire;

		int MaxNumberOccupants;

		bool ShowOccupantPips;

		Point2D MuzzleFlash[10];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Bound both the pip and chrono sparkle loops on malformed rule values.
		static constexpr unsigned MaxGarrisonSlots = 256;
		static constexpr unsigned InlineMuzzles = sizeof(MuzzleFlash)/sizeof(MuzzleFlash[0]);
		Point2D Extra_Muzzle(unsigned seat) const;
		Point2D Occupant_Muzzle(int seat) const {
			if (unsigned(seat) < InlineMuzzles) return MuzzleFlash[seat];
			return Extra_Muzzle(unsigned(seat));
		}
#else
		Point2D Occupant_Muzzle(int seat) const { return MuzzleFlash[seat]; }
#endif

		Point2D DamageFireOffset[8];

		Point2D QueueingCell;

		int NumberImpassableRows;

		Point2D RemoveOccupy[8];

		Point2D AddOccupy[8];

		bool IsRadar;

		bool SpySat;

		bool IsHasChargeAnim;

		bool IsAnimDelayedFire;

		bool IsSiloDamage;

		bool IsCanUnitRepair;

		bool IsCanUnitReload;

		bool Bunker;

		bool Cloning;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresDefence::Structure Fort;
		TypeList<int> ExtraSupers;
		AresRequirements::SpyLab Intelligence;
		AresFactories::Facility FactoryRules;
		AresPrism::Config Prism;
		struct FoundationData;
		FoundationData *CustomFoundation = nullptr;
		void Read_Foundation(CCINIClass const &art, char const *image, char const *id);
		void Clear_Foundation();
		HRESULT Load_Foundation(IStream *stream);
		HRESULT Save_Foundation(IStream *stream) const;
		void Foundation_CRC(CRCEngine &crc) const;
		bool Same_Foundation(BuildingTypeClass const &other) const;
		int Custom_Width() const;
		int Custom_Height() const;
		void Apply_Foundation_Cover(class MapClass &map, Cell origin, bool add) const;
		DynamicVectorClass<Point2D> const &Foundation_Radar(double zoom) const;
		void Detach(AbstractClass const *target, bool all = true) override;
#endif

		bool Grinding;

		bool UnitAbsorb;

		bool InfantryAbsorb;

		bool SecretLab;

		bool DoubleThick;

		bool IsFlat;

		bool IsDockUnload;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Point2D DockUnloadCell;
		int DockUnloadFacing;
		int AIBuildCounts[3], AIExtraCounts[3];
		void Read_Dock(CCINIClass const &ini, char const *image);
		void Read_AI_Counts(CCINIClass const &ini);
		int AI_Additional_Buildings(HouseClass const &owner) const;
#endif

		bool IsRecoilless;

		bool IsHasStupidGuardMode;

		bool IsBridgeRepairHut;

		bool IsGate;

		bool IsSAM;

		bool IsConstructionYard;

		bool IsNukeSilo;

		bool IsRefinery;

		bool IsWeeder;

		bool IsWeaponsFactory;

		bool IsLaserFencePost;

		bool IsLaserFence;

		bool IsFirestormWall;

		bool IsHospital;

		bool IsArmory;

		bool IsEMPulseCannon;

		bool IsTickTank;

		bool IsTurretAnimAVoxel;

		bool IsBarrelAnimAVoxel;

		bool IsCloakGenerator;

		bool IsSensorArray;

		bool IsICBMLauncher;

		bool IsArtillary;

		bool IsHelipad;

		bool OrePurifier;

		bool FactoryPlant;

		float InfantryCostBonus;
		float UnitsCostBonus;
		float AircraftCostBonus;
		float BuildingsCostBonus;
		float DefensesCostBonus;

		bool IsGDIBarracks;

		bool IsNODBarracks;

		bool IsYuriBarracks;

		float ChargedAnimTime;

		int DelayedFireDelay;

		SuperWeaponType SuperWeapon;

		SuperWeaponType SuperWeapon2;

		int GateStages;

		int PowersUpToLevel;

		bool IsDamagedDoor;

		bool IsInvisibleInGame;

		bool IsTerrainPalette;

		bool IsCanPlaceAnywhere;

		bool IsExtraDamageStage;

		bool CanAIBuildThis;

		bool IsBaseDefense;

		char CloakRadiusInCells;

		bool ConcentricRadialIndicator;

		int PsychicDetectionRadius;

		Dir256 StartPitch;

		char VoxelBarrelFile[19 + 1];

		double VoxelBarrelScale;

		Point3D VoxelBarrelOffsetToPitchPivotPoint;

		Point3D VoxelBarrelOffsetToRotatePivotPoint;

		Point3D VoxelBarrelOffsetToBuildingPivotPoint;

		Point3D VoxelBarrelOffsetToBarrelEnd;

		bool IsDemandLoad;

		bool IsDemandLoadBuildup;

		bool IsFreeBuildup;

		bool IsThreatRatingNode;

		bool PrimaryFireDualOffset;

		bool ProtectWithWall;

		bool CanHideThings;

		bool CrateBeneath;

		bool LeaveRubble;

		bool CrateBeneathIsMoney;

		char TheaterImageFile[18 + 1];

		int NumberOfDocks;

		VectorClass<Point3D> DockingOffsets;

		BuildingTypeClass(NoInitClass const & x);
		BuildingTypeClass(char const * ininame = NULL);
		virtual ~BuildingTypeClass() override;

		virtual HRESULT STDMETHODCALLTYPE GetClassID(CLSID * retval) override;
		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;
		virtual HRESULT STDMETHODCALLTYPE Save(IStream * stream, BOOL cleardirty) override;

		static StructType From_Name(char const * name);
		static StructType From_Given_Name(char const * name);
		static void Init(TheaterType theater);
		static void Fetch_Z_Data(void);
		static void Post_Load_Game(void);
		static void One_Time(void);
		static BuildingTypeClass * Find_Or_Make(char const * name);

		int Width(void) const;
		int Height(bool bib=false) const;

		virtual RTTIType Fetch_RTTI(void) const override;
		virtual int Fetch_Object_Size(void) const override;
		virtual bool CanUseWaypoint(void) const override;
		virtual bool CanAttackMove(void) const override;
		virtual void Compute_CRC(CRCEngine & crc) const override;
		virtual int Fetch_Heap_ID(void) const override;

		virtual bool Read_INI(CCINIClass & ini) override;
		int Flush_For_Placement(Cell const & cell, HouseClass * house) const;
		virtual int Cost_Of(HouseClass * house = NULL) const override;
		virtual Coord const Coord_Fixup(Coord const & coord) const override;
		virtual int Max_Pips(void) const override;
		virtual Point3D Pixel_Dimensions(void) const override;
		virtual Point3D Lepton_Dimensions(void) const override;
		virtual bool Create_And_Place(Cell const & cell, HouseClass * house = NULL) const override;
		virtual ObjectClass * Create_One_Of(HouseClass * house) const override;
		virtual Cell const * Occupy_List(bool placement=false) const override;
		bool FUN_0045F160(ShapeSet const ** shape, int * frame);
		bool FUN_0045F1D0(ShapeSet const ** shape, int * frame);
		virtual void const * Get_Image_Data(void) const override;
		void Fetch_Building_Normal_Image(TheaterType theater);
		void Fetch_Building_Voxel_Image(void);
		virtual void const * Get_Buildup_Data(void) const;
		void Free_Buildup_Data(void);
		void Free_Bib_Shape(void);
		void Free_Deploying_Anim(void);
		void Free_Under_Door_Anim(void);
		void Free_Rubble(void);
		void Free_Roof_Deploying_Anim(void);
		void Free_Under_Roof_Door_Anim(void);
		virtual bool Legal_Placement(Cell const & pos, HouseClass * house = NULL) const override;

		bool Is_Factory(void) const {return(ToBuild != RTTI_NONE);}
		virtual int Raw_Cost(void) const override;

		Cell const * Exit_List(void) const;
		Rect Get_Draw_Rect(void);

		static int Get_Max_Drain(DynamicVectorClass<BuildingTypeClass *> const & list);
		static void Post_Read_Tile_Fixup(void);
		bool Can_Always_Undeploy(void) const;
		bool Is_Mobile_Deployer(void) const;
		Dir256 Deploy_Facing(void) const;
		void Calculate_Base_Defense_Values(void);

	public:

		static void const * BuildingZShape;

		static void const * PowerOffShapes;

		static void const * WrenchShapes;

		static int SizeWidth[BSIZE_COUNT];
		static int SizeHeight[BSIZE_COUNT];

	private:

		static Cell const OccupyLists[BSIZE_COUNT][30];

		static Cell const ExitLists[BSIZE_COUNT][30];

		void Init_Anim(BStateType state, int start, int count, int rate) const;
};

inline BuildingTypeClass * AbstractClass::As_BuildingTypeClass(void) { return(dynamic_cast<BuildingTypeClass *>(this)); }
inline BuildingTypeClass const * AbstractClass::As_BuildingTypeClass(void) const { return(dynamic_cast<BuildingTypeClass const *>(this)); }

extern BSurface * CloakingSurface;
