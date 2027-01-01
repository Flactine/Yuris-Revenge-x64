// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "facing.h"
#include "ipiggy.h"
#include "loco.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace YR::Tests { struct JumpjetChecks; }
#endif

class JumpjetLocomotionClass : public LocomotionClass, public IPiggyback
{
		typedef LocomotionClass BASECLASS;

	public:

		JumpjetLocomotionClass(void);
		JumpjetLocomotionClass(NoInitClass const & x) : BASECLASS(x), Facing(x) {}
		virtual ~JumpjetLocomotionClass(void) override;

		virtual HRESULT STDMETHODCALLTYPE GetClassID(CLSID * retval) override;
		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;
		virtual HRESULT STDMETHODCALLTYPE Save(IStream * stream, BOOL cleardirty) override;

		virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, LPVOID * ppvObject) override;
		virtual ULONG STDMETHODCALLTYPE AddRef(void) override;
		virtual ULONG STDMETHODCALLTYPE Release(void) override;

		virtual HRESULT STDMETHODCALLTYPE Link_To_Object(void * object) override;
		virtual boolean STDMETHODCALLTYPE Is_Moving(void) override;
		virtual CoordStruct STDMETHODCALLTYPE Destination(void) override;
		virtual CoordStruct STDMETHODCALLTYPE Head_To_Coord(void) override;
		virtual boolean STDMETHODCALLTYPE Process(void) override;
		virtual void STDMETHODCALLTYPE Move_To(CoordStruct to) override;
		virtual void STDMETHODCALLTYPE Stop_Moving(void) override;
		virtual void STDMETHODCALLTYPE Do_Turn(DirStruct coord) override;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		virtual void STDMETHODCALLTYPE Unlimbo(void) override;
		virtual FireErrorType STDMETHODCALLTYPE Can_Fire(void) override;
		static JumpjetLocomotionClass * From(ILocomotion * motion);
		void Face_Target(DirType dir);
		void Cancel_Deploy_Landing();
		void Take_Off_Here();
		static constexpr int CargoClearance = 16;
		void Hover_In_Place();
        bool Is_Hovering() const { return CurrentState==HOVERING; }
		void Crash_On_Landing() { CurrentState = CRASHING; }
		virtual Point2DStruct STDMETHODCALLTYPE Shadow_Point(void) override;
		DirType Body_Angle() const { return Facing.Current(); }
		void Set_Body_Angle(DirType dir) { Facing.Set(dir); }
#endif
		virtual Matrix3DStruct STDMETHODCALLTYPE Draw_Matrix(int * key) override;
		virtual LayerType STDMETHODCALLTYPE In_Which_Layer(void) override;
		virtual boolean STDMETHODCALLTYPE Is_Moving_Now(void) override;
		virtual void STDMETHODCALLTYPE Mark_All_Occupation_Bits(int mark) override;

		virtual HRESULT STDMETHODCALLTYPE Begin_Piggyback(ILocomotion * pointer) override;
		virtual HRESULT STDMETHODCALLTYPE End_Piggyback(ILocomotion ** pointer) override;
		virtual boolean STDMETHODCALLTYPE Is_Ok_To_End(void) override;
		virtual HRESULT STDMETHODCALLTYPE Piggyback_CLSID(GUID * classid) override;
		virtual boolean STDMETHODCALLTYPE Is_Piggybacking(void) override {return(Piggybacker != NULL);}

		virtual int Fetch_Object_Size(void) const override {return(sizeof(*this));}

		void Process_Grounded(void);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		void Process_Ascent(int flightSpeed);
		void Process_Cruise(int flightSpeed);
		void Movement_AI(int flightSpeed);
		void Movement_AI() { Movement_AI(Flight_Speed(Speed)); }
#else
		void Process_Ascent(void);
		void Process_Cruise(void);
		void Movement_AI(void);
#endif
		void Process_Hover(void);
		void Process_Descent(void);
		void Process_Crashing(void);
		void Process_Unknown(void);
		Coord Closest_Free_Spot(Coord const & to) const;
		int Desired_Flight_Level(void) const;

	private:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		friend struct YR::Tests::JumpjetChecks;
#endif

		int TurnRate;
		int Speed;
		float Climb;
		float Crash;
		int Height;
		float Accel;
		float Wobbles;
		int Deviation;
		bool NoWobbles;

		Coord HeadToCoord;

		bool IsMoving;

		enum ProcessStateType {
			GROUNDED,
			ASCENDING,
			HOVERING,
			CRUISING,
			DESCENDING,
			CRASHING,
			UNKNOWN,
		} CurrentState;

		FacingClass Facing;

		double CurrentSpeed;
		double TargetSpeed;

		int FlightLevel;

		double CurrentWobble;

		bool IsLanding;

		bool IsPiggyReady;

		ILocomotionPtr Piggybacker;
};
