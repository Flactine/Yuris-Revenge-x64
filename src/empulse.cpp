// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include <math.h>
#include "empulse.h"
#include "_map.h"
#include "_rules.h"
#include "aircraft.h"
#include "anim.h"
#include "building.h"
#include "ccrand.h"
#include "cell.h"
#include "crc.h"
#include "globals.h"
#include "house.h"
#include "infantry.h"
#include "infatype.h"
#include "mouse.h"
#include "rules.h"
#include "sun.h"
#include "tag.h"
#include "tracker.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ecs/deadline_heap.h"
#include "swizzle.h"
#include <unordered_map>
#endif
#include "unit.h"
#include "unittype.h"

// SYNTHETIC: GAMEMD 0x004C5000 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004C5030 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004C5050 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004C5070 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004C5090 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004C50B0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004C50D0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004C5110 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004C5140 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004C5170 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004C51A0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004C51B0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004C51D0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004C51F0 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x004C5210 SYMBOL
// _$E131
// SYNTHETIC: GAMEMD 0x004C5250 SYMBOL
// _$E128
DynamicVectorClass<EMPulseClass *> EMPulseClass::EMPulses;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// Native EMPulseClass is distinct from Ares' per-actor EMP lock. This
// registry owns only the expiry cursor. It never replays the original hit.
struct PulseSlot {
    EMPulseClass* owner;
    std::uint64_t order;
    std::int64_t due{};
    std::size_t position=std::size_t(-1);
};
std::unordered_map<EMPulseClass*,PulseSlot> pulseOwners;
YR::ECS::DeadlineHeap<PulseSlot,true> expiries;
std::uint64_t lastPulse{};
bool expiring{};
void RegisterPulse(EMPulseClass* owner) {
    // Registration, not reverse-order fixup completion, defines the rank.
    pulseOwners.try_emplace(owner,PulseSlot{owner,++lastPulse});
}
bool Armed(const PulseSlot& entry) { return entry.position!=std::size_t(-1); }
bool KnownCell(Cell cell) {
    return unsigned(cell.X)<MAP_CELL_W && unsigned(cell.Y)<MAP_CELL_H;
}

// Visit only valid cells in the clipped square, in the original row order.
// Use wide products even if an unusually large radius covers the whole map.
template<class Apply>
void VisitPulse(Cell center,int spread,Apply&& apply) {
    if (!KnownCell(center) || spread<0) return;
    const int extent=MIN(spread,MAP_CELL_W+MAP_CELL_H);
    const int x0=MAX(0,center.X-extent), x1=MIN(MAP_CELL_W-1,center.X+extent);
    const int y0=MAX(0,center.Y-extent), y1=MIN(MAP_CELL_H-1,center.Y+extent);
    const auto radius=std::int64_t(spread)*spread;
    for (int y=y0;y<=y1;++y) {
        const auto dy=std::int64_t(y)-center.Y;
        for (int x=x0;x<=x1;++x) {
            const auto dx=std::int64_t(x)-center.X;
            if (dx*dx+dy*dy>radius) continue;
            const Cell cell(x,y);
            if (Map.Is_Valid(cell)) apply(cell,Map[cell]);
        }
    }
}
}

void EMPulseClass::Restore_Clocks()
{
    auto& slot=pulseOwners.at(this);
    auto due=std::int64_t(CreationFrame)+Duration;
    if (expiring && due<=Frame) due=std::int64_t(Frame)+1;
    expiries.Set(slot,due);
}
#endif

// FUNCTION: GAMEMD 0x004C52B0
EMPulseClass::EMPulseClass(Cell cell, int spread, int duration, TechnoClass * source) :
	BASECLASS(),
	CellID(cell),
	Spread(spread),
	CreationFrame(Frame),
	Duration(duration)
{
	Create_ID();
	EMPulses.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    RegisterPulse(this);
    Restore_Clocks();
#endif
	Create(source);
}

// FUNCTION: GAMEMD 0x004C5370
EMPulseClass::EMPulseClass(void) :
	BASECLASS(),
	CellID(CELL_NONE),
	Spread(0),
	CreationFrame(0),
	Duration(0)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    EMPulses.Add(this);
    RegisterPulse(this);
    ObjectLinks::Register(this);
#endif
}

// FUNCTION: GAMEMD 0x004C53B0
EMPulseClass::EMPulseClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x004C53E0
EMPulseClass::~EMPulseClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const auto it=pulseOwners.find(this);
    const bool active=it!=pulseOwners.end() && Armed(it->second);
    if (it!=pulseOwners.end()) {
        expiries.Remove(it->second);
        pulseOwners.erase(it);
    }
    if (pulseOwners.empty()) lastPulse=0;
    ObjectLinks::Unregister(this);
    if (active && GameActive) {
#else
	if (GameActive) {
#endif
		Destroy();
	}
	Detach_This_From_All(this, true);
	EMPulses.Delete(this);
}

// FUNCTION: GAMEMD 0x004C5470
void EMPulseClass::Reset(void)
{
	while (EMPulses.Count()) {
		delete EMPulses[0];
	}
}

// FUNCTION: GAMEMD 0x004C54A0
void EMPulseClass::Update_All(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (expiring || pulseOwners.empty()) return;
    expiring=true;
    struct Finish { ~Finish() { expiring=false; } } finish;
    // The destructor unlinks the exact heap slot before the cell writes.
    while (auto* due=expiries.Due(Frame)) delete due->owner;
#else
	for (int i = EMPulses.Count() - 1; i >= 0; i--) {
		EMPulseClass * pulse = EMPulses[i];
		if (Frame >= pulse->CreationFrame + pulse->Duration) {
			delete pulse;
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x004C54E0
void EMPulseClass::Create(TechnoClass * source)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (std::int64_t(Duration)+CreationFrame>Frame && KnownCell(CellID) && Spread>=0) {
        const auto aircraftRadius=std::int64_t(Spread)*CELL_LEPTON;
#else
	if (Duration + CreationFrame > Frame) {
		int spread_sq = Spread * Spread;
#endif

		for (int i = 0; i < Aircraft.Count(); i++) {
			AircraftClass * aircraft = Aircraft[i];
			if (aircraft->IsDown && !aircraft->IsInLimbo && !aircraft->In_Air() && aircraft->Strength > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                if (aircraft->Center_Coord().Distance_To(CellID.As_Coord()) < aircraftRadius) {
#else
				if (aircraft->Center_Coord().Distance_To(CellID.As_Coord()) < Spread * CELL_LEPTON) {
#endif
					aircraft->Crash(source);
				}
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        VisitPulse(CellID,Spread,[&](Cell cell,CellClass& cellptr) {
#else
		for (int y = -Spread; y <= Spread; y++) {
			for (int x = -Spread; x <= Spread; x++) {
				Cell cell = Cell(x, y) + CellID;
				if (cell.X >= 0 && cell.X < MAP_CELL_W && cell.Y >= 0 && cell.Y < MAP_CELL_H) {
					if (Map.Is_Valid(cell)) {
						int dx = cell.X - CellID.X;
						int dy = cell.Y - CellID.Y;
						if (dx * dx + dy * dy <= spread_sq) {
							CellClass & cellptr = Map[cell];
#endif
							BuildingClass * building = cellptr.Cell_Building();
							if (building != NULL) {
								if (building->Center_Coord().As_Cell() == cell) {
									if (!building->Class->IsInvisibleInGame) {
										building->Power_Off();
										building->EMPLockRemaining = Duration;
										if (building->Class->IsRadar) {
											building->House->RecalcRadar = true;
										}
									}
								}
							} else {
								TechnoClass * techno = cellptr.Cell_Techno();
								if (techno != NULL) {
									if (techno->RTTI == RTTI_UNIT || techno->RTTI == RTTI_AIRCRAFT) {
										if (techno->Is_Foot() && ((FootClass *)techno)->Locomotion != NULL) {
											if (techno->RTTI != RTTI_UNIT || !((UnitClass *)techno)->Class->LargeVisceroid || !((UnitClass *)techno)->Class->SmallVisceroid) {
												FootClass * foot = (FootClass *)techno;
												foot->Locomotion->Power_Off();
												if (foot->Locomotion->Is_Moving()) {
													foot->Locomotion->Stop_Moving();
												}
												foot->EMPLockRemaining = Duration;
												AnimClass * sparks = new AnimClass(Rule->EMPulseSparkles, foot->Center_Coord(), Random_Pick(0, 25));
												if (sparks != NULL) {
													sparks->Attach_To(foot);
												}
											}
										}
									}
								}
							}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        });
#else
						}
					}
				}
			}
		}
#endif
	}
}

// FUNCTION: GAMEMD 0x004C58C0
void EMPulseClass::Destroy(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    VisitPulse(CellID,Spread,[](Cell,CellClass& tile) { tile.IsAffectedByEMP=false; });
#else
	int spread_sq = Spread * Spread;
	for (int y = -Spread; y <= Spread; y++) {
		for (int x = -Spread; x <= Spread; x++) {
			Cell cell = Cell(x, y) + CellID;
			if (cell.X >= 0 && cell.X < MAP_CELL_W && cell.Y >= 0 && cell.Y < MAP_CELL_H) {
				if (Map.Is_Valid(cell)) {
					int dx = cell.X - CellID.X;
					int dy = cell.Y - CellID.Y;
					if (dx * dx + dy * dy <= spread_sq) {
						CellClass & cellptr = Map[cell];
						cellptr.IsAffectedByEMP = false;
					}
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x004C59A0
void EMPulseClass::Compute_CRC(CRCEngine &crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(CellID.X);
	crc(CellID.Y);
	crc(Spread);
	crc(CreationFrame);
	crc(Duration);
}

// FUNCTION: GAMEMD 0x004C59F0
HRESULT STDMETHODCALLTYPE EMPulseClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_EMPulseClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004C5A30
HRESULT STDMETHODCALLTYPE EMPulseClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // Loading over a live pulse would orphan the old footprint.
    const auto it=pulseOwners.find(this);
    if (it==pulseOwners.end() || Armed(it->second)) return STG_E_INVALIDFUNCTION;
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) EMPulseClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        ObjectLinks::Restoring(this);
        if (!KnownCell(CellID) || Spread<0) return Swizzler.Fail(STG_E_INVALIDHEADER);
#endif

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004C5A80
HRESULT STDMETHODCALLTYPE EMPulseClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const auto it=pulseOwners.find(this);
    if (it==pulseOwners.end() || !Armed(it->second) || !KnownCell(CellID) || Spread<0)
        return STG_E_INVALIDHEADER;
#endif
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004C5AA0
// EMPulseClass::Fetch_Object_Size

// FUNCTION: GAMEMD 0x004C5AB0
// EMPulseClass::Fetch_RTTI

// SYNTHETIC: GAMEMD 0x004C5AC0
// ??_GEMPulseClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004C5B60
// ?Clear@?$DynamicVectorClass@PAVEMPulseClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x004C5B90
// ?ID@?$DynamicVectorClass@PAVEMPulseClass@@@@UAEHPBQAVEMPulseClass@@@Z
// TEMPLATE: GAMEMD 0x004C5BB0
// ?GetItem@?$VectorClass@PAVEMPulseClass@@@@UBEPAVEMPulseClass@@H@Z
// TEMPLATE: GAMEMD 0x004C5BC0
// ??8?$VectorClass@PAVEMPulseClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x004C5C00
// ?Resize@?$VectorClass@PAVEMPulseClass@@@@UAE_NHPBQAVEMPulseClass@@@Z
// TEMPLATE: GAMEMD 0x004C5CB0
// ?Clear@?$VectorClass@PAVEMPulseClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x004C5CE0
// ?ID@?$VectorClass@PAVEMPulseClass@@@@UAEHABQAVEMPulseClass@@@Z
// TEMPLATE: GAMEMD 0x004C5D20
// ?ID@?$VectorClass@PAVEMPulseClass@@@@UAEHPBQAVEMPulseClass@@@Z
// TEMPLATE: GAMEMD 0x004C5D40
// ?Resize@?$DynamicVectorClass@PAVEMPulseClass@@@@UAE_NHPBQAVEMPulseClass@@@Z
// TEMPLATE: GAMEMD 0x004C5DF0
// ?ID@?$DynamicVectorClass@PAVEMPulseClass@@@@UAEHABQAVEMPulseClass@@@Z
// SYNTHETIC: GAMEMD 0x004C5E20
// ??_G?$VectorClass@PAVEMPulseClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x004C5E70
// ??_G?$DynamicVectorClass@PAVEMPulseClass@@@@UAEPAXI@Z
