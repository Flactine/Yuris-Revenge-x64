// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "facing.h"
#include "fuse.h"
#include "object.h"
#include "velocity.h"

#include "draw.hh"

class BulletTypeClass;
class TechnoClass;
class HouseClass;
class WeaponTypeClass;
class AnimClass;
struct VoxelDataStruct;
class Matrix3D;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
struct YR_BFlightRulesV1;
namespace YR::Tests { struct TemporaryReferences; }
#endif
class BulletClass : public ObjectClass
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        friend struct NativeSaveStateCheck;
        friend struct YR::Tests::TemporaryReferences;
#endif
		typedef ObjectClass BASECLASS;

	public:
		YR_COLLECT_LINKS;
		virtual ULONG STDMETHODCALLTYPE AddRef(void) override;
		virtual ULONG STDMETHODCALLTYPE Release(void) override;

	public:

		BulletTypeClass * Class;

	private:

		YR_OBJECT_LINK(TechnoClass, Payback);

	public:

		BulletClass(void);
		BulletClass(NoInitClass const & x) : BASECLASS(x), Fuse(x) {};
		virtual ~BulletClass(void) override;

		virtual HRESULT STDMETHODCALLTYPE GetClassID(CLSID * retval) override;
		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;
		virtual HRESULT STDMETHODCALLTYPE Save(IStream * stream, BOOL cleardirty) override;

		virtual int Fetch_Object_Size(void) const override;
		virtual RTTIType Fetch_RTTI(void) const override;

		void Construct(BulletTypeClass const *type, AbstractClass *target, TechnoClass *payback, int strength, WarheadTypeClass const *warhead, int max_speed, bool bright);
		void LoseTarget(void);
		bool Is_Forced_To_Explode(Coord & coord) const;
		void Set_Weapon_Type(WeaponTypeClass * weapon);
		void Bullet_Explodes(bool forced);
		virtual int Shape_Number(void) const;
		virtual void Assign_Target(AbstractClass * target);
		virtual bool Unlimbo(Coord const & coord, TVelocity3D<double> const & velocity);
		virtual LayerType In_Which_Layer(void) const override;
		virtual ObjectTypeClass const * Class_Of(void) const override;
		virtual void Detach(AbstractClass const * target, bool all = true) override;
		virtual void Draw_It(Point2D const & point, Rect const & cliprect) const override;
		virtual bool Mark(MarkType mark=MARK_CHANGE) override;
		virtual void AI(void) override;
		virtual Cell const * Occupy_List(bool = false) const override;
		bool Is_Homing(void) const;
		void Draw_Voxel(VoxelDataStruct const & voxeldata, Matrix3D const & transform, Point2D const & drawpoint, Rect const & cliprect, int frame, ShapeFlags_Type flags, int brightness) const;
		void Detonate(Coord const & coord);
		void InitScalable(void);
		WeaponTypeClass * Get_Weapon_Type(void) const;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		TechnoClass* Firing_Unit() const { return Payback; }
		unsigned char ReturnMode;
		bool Carry_Launcher(TechnoClass& source);
		void Return_Launcher(Coord const& impact);
		// Native stream fields. NoInit must preserve the loaded values.
		int FiringOwnerSlot;
		int FiringOwnerID;
		// Fallback for a lost firer, independent from an explicit (possibly null) override.
		int LaunchOwnerSlot, LaunchOwnerID;
		HouseClass* Firing_Owner() const;
		virtual void Compute_CRC(CRCEngine&) const override;
#endif
		void Shrapnel(void);
		void NukeMaker(void);
		void ApplyRadiationToCell(Cell cell, int radius, int amount);

		bool IsInaccurate;

	private:

		FuseClass Fuse;

		bool IsBright;

		int field_E4;

	public:

		TVelocity3D<double> Velocity;

		int BounceCount;

		bool field_A4;

		bool IsLaunching;

		int CourseLockCounter;

		YR_OBJECT_LINK(AbstractClass, TarCom);

		int MaxSpeed;

		int InheritedColor;

		int ClosureSamples;

		int field_11C;

		double SmoothedClosure;

		WarheadTypeClass * Warhead;

		unsigned char AnimFrame;

		unsigned char AnimRate;

		WeaponTypeClass * WeaponType;

		Coord SourceCoords;

		Coord TargetCoords;

		Cell LastMapCoords;

		int DamageMultiplier;

		YR_OBJECT_LINK(AnimClass, NextAnim);

		bool SpawnNextAnim;

		int Range;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		struct FlightState {
			int quotaOwner,quotaType,impacts,proximityDamage;
            int trajectoryDistance,attenuationRange;
            int trajectoryX,trajectoryY,shotSlot,shotCount;
            int apexZ,apexRoll; // roll + 1, zero if the host did not sample a height
            int mountID,mountX,mountY,mountZ,mountAngle; // signed ID selects hull (-) or turret (+)
            int beamUntil; // expiry frame, no native pointer survives a restore
            int dropTarget,dropX,dropY,dropZ; // -1 awaiting first sample, 0 inactive, >0 sampled ID
            bool technoTarget;
            bool levelMatch;
            bool dispersed,mirrorSide; // child ordinal is independent of the parent side
            int interceptArmor; // 0 excluded, -1 unarmored, otherwise armor + 1
            int interceptHealth; // projectile hit points, independent of the payload damage
			int active,pass,fire,cycles,left,group,damage,retry,age,barriers,muzzle; // slot + 1 for native shots
			bool air,lost,turned,intercepted;
			double firepower;
			double critFirepower; // full shot-time multiplier, including veterancy
            double facingX,facingY,facingZ; // presentation vector, updated on logic ticks
		} Flow;
		enum class FlightPhase { Acquire, Pass, Disperse, Terminal };
        bool Advance_Flight_Rules(FlightPhase phase,const YR_BFlightRulesV1& rules,unsigned search=0);
        bool Terminal_Flight_Rules();
        static BulletClass* Interception_Target(TechnoClass&);
        static bool At_Capacity(const TechnoClass&, const BulletTypeClass*);
		int MissileIndex;
		bool ReflectedShot;
		bool AntiUndergroundShot; // launch-authorized AU target; persisted independently of Flow
		unsigned char ImpactClipped; // Also preserved while waiting for a pre-impact animation.
#endif

		static DynamicVectorClass<BulletClass *> Array;
		static DynamicVectorClass<BulletClass *> ScalableBullets;

};

BulletClass * __fastcall Create_Bullet(BulletTypeClass const *type, AbstractClass *target, TechnoClass *payback, int strength, WarheadTypeClass const *warhead, int max_speed, bool bright);
