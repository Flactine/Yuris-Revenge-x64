// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "noinit.h"

class FootClass;
class TechnoClass;
class TechnoTypeClass;
class CellClass;
class MonoClass;
class ObjectClass;

class CargoClass {
		friend class TechnoClass;

	public:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Derived from this roster and its host type. Never trust on load.
		mutable signed char OperatorPresent = -1;
		signed char ReloadersPresent = -1;
		void InvalidatePassengerTypes() { OperatorPresent = ReloadersPresent = -1; }
		void Reload_Passengers(TechnoClass &host);
		void Attach_Team(FootClass &transport, FootClass *head);
		CargoClass(CargoClass const &) = delete;
		CargoClass & operator=(CargoClass const &) = delete;
		bool TransferTo(CargoClass & destination);
		FootClass * Detach_Operator(TechnoTypeClass const &host);
		bool TryUnload(FootClass &host, FootClass &rider, CellClass &cell, bool deck);
		template<class Place, class Finish>
		bool TryPlace(TechnoClass &host, FootClass &rider, FootClass *previous, bool originalBridge,
			Place place, Finish finish);
		bool ConsumeSeat(TechnoClass &host, FootClass &rider, bool credit, double factor, int suppression, int* refundValue=nullptr);
#endif

		CargoClass(void) : Quantity(0), CargoHold(0) {};
		CargoClass(NoInitClass const & ) {};
		~CargoClass(void) {};

#ifdef _DEBUG
		void Debug_Dump(MonoClass *mono) const;
#endif
		void AI(void) {};

		int How_Many(void) const {return(Quantity);};
		bool Is_Something_Attached(void) const {return(CargoHold != 0);};
		FootClass * Attached_Object(void) const;
		FootClass * Detach_Object(void);
		void Detach(FootClass * object);
		void Attach(FootClass * object);
		int IndexOf(ObjectClass const * object) const;
		int GetTotalSize(void) const;

	private:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		void RosterChanged(FootClass const* single = nullptr);
#endif

		unsigned Quantity;

		FootClass * CargoHold;
};
