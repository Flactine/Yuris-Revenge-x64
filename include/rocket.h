// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "face.h"
#include "ftimer.h"
#include "loco.h"
#include "matrix3d.h"
#include "rules.h"
#include "timer.h"

#include "layer.hh"
#include "mark.hh"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace YR::Tests { struct RocketChecks; }
#endif
class RocketLocomotionClass : public LocomotionClass
{
		typedef LocomotionClass BASECLASS;

	public:

		RocketLocomotionClass(void);
		RocketLocomotionClass(NoInitClass const & x) : BASECLASS(x), MissionTimer(x)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			, TrailerTimer(x)
#endif
		{}
		virtual ~RocketLocomotionClass(void) override;

		virtual HRESULT STDMETHODCALLTYPE GetClassID(CLSID * retval) override;
		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;

		virtual boolean STDMETHODCALLTYPE Is_Moving(void) override;
		virtual CoordStruct STDMETHODCALLTYPE Destination(void) override;
		virtual Matrix3DStruct STDMETHODCALLTYPE Draw_Matrix(int * key) override;
		virtual boolean STDMETHODCALLTYPE Process(void) override;
		virtual void STDMETHODCALLTYPE Move_To(CoordStruct to) override;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Preserve the launch state and timers initialized by Move_To.
		void Set_Spawn_Impact(Coord point) { MovingDestination = point; }
#endif
		virtual void STDMETHODCALLTYPE Stop_Moving(void) override;
		virtual LayerType STDMETHODCALLTYPE In_Which_Layer(void) override;
		virtual boolean STDMETHODCALLTYPE Is_Moving_Now(void) override;

		virtual int Fetch_Object_Size(void) const override {return(sizeof(*this));}

	private:

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		friend struct YR::Tests::RocketChecks;
#endif
		Coord MovingDestination;

		ProgressTimerClass<FrameTimerClass> MissionTimer;

		CDTimerClass<FrameTimerClass> TrailerTimer;

		int MissionState;

		int Unknown44;

		double CurrentSpeed;

		bool Unknown50;

		bool IsElite;

		float CurrentPitch;

		int Unknown58;

		Coord Position_At(int distance);
		bool Reached_Target(RocketStruct const * data);
		double Pitch_To_Target(void);
		void Detonate(void);
};
