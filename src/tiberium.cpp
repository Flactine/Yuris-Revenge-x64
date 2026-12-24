// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "globals.h"
#include "geometry.h"
#include "tiberium.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ore.h"
#include "persiststream.h"
#include "warhead.h"
#include <cmath>
#include <memory>
#endif
#include "_map.h"
#include "animtype.h"
#include "astar.h"
#include "ccini.h"
#include "cell.h"
#include "findmake.h"
#include "incdec.h"
#include "overtype.h"
#include "priority.h"
#include "scenario.h"
#include "sun.h"
#include "swizzle.h"
#include "tracker.h"
#define MAX_SPREAD_DELAY	50
#define MAX_GROWTH_DELAY	50
#define MAX_GROWTH_STAGE	11

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Check both the rectangular backing store and the isometric queue-state index.
// Map::operator[] substitutes InvalidCell, which must never become a queued cell.
static int Tiberium_Cell_Index(Cell const &cell, bool require_cell = true)
{
    if (cell.X < 0 || cell.Y < 0 || cell.X >= MAP_CELL_W || cell.Y >= MAP_CELL_H) return -1;
    const int slot = cell.X + cell.Y * MAP_CELL_H;
    if (require_cell && (slot >= Map.Array.Length() || !Map.Array[slot])) return -1;
    const int index = Map_Cell_Index(cell);
    return index >= 0 && index < Map_Cell_Count() ? index : -1;
}

namespace {
// Recalculating from the map loses delays, tie order and cancelled spread
// flags. Store only active heap entries. The image retains the arena high
// water mark so that the next capacity-triggered recalculation stays in sync.
struct OreTask {
    Cell cell;
    float score;
    int marked;
};
static_assert(sizeof(OreTask) == 12);
constexpr int TaskBatch = 128;
using OreQueue = PriorityQueueClass<CellNode>;

HRESULT SaveOreQueue(IStream *stream, const OreQueue *queue, const bool *state, int used)
{
    const int count = queue ? queue->Count() : -1;
    if (queue && (!state || count > used || used > Map_Cell_Count())) return STG_E_INVALIDHEADER;
    HRESULT result = Write_Exact(stream, &count, sizeof(count));
    if (FAILED(result)) return result;
    OreTask tasks[TaskBatch];
    for (int start = 0; start < count; start += TaskBatch) {
        const int size = MIN(count - start, TaskBatch);
        for (int i = 0; i < size; ++i) {
            const auto &node = queue->Heap_Entry(start + i);
            const int index = Tiberium_Cell_Index(node.Element, false);
            if (index < 0 || !std::isfinite(node.Score)) return STG_E_INVALIDHEADER;
            tasks[i] = {node.Element, node.Score, state[index]};
        }
        result = Write_Exact(stream, tasks, size * sizeof(OreTask));
        if (FAILED(result)) return result;
    }
    return S_OK;
}

HRESULT LoadOreQueue(IStream *stream, OreQueue *&queue, CellNode *&nodes, bool *&state, int used)
{
    int count;
    HRESULT result = Read_Exact(stream, &count, sizeof(count));
    if (FAILED(result)) return result;
    if (count == -1) return used == 0 ? S_OK : STG_E_INVALIDHEADER;
    if (Map.PlayRect.Width <= 0 || Map.PlayRect.Width > MAP_CELL_W ||
        Map.PlayRect.Height <= 0 || Map.PlayRect.Height > MAP_CELL_H) return STG_E_INVALIDHEADER;
    const int capacity = Map_Cell_Count();
    if (count < 0 || count >= capacity || count > used || used > capacity) return STG_E_INVALIDHEADER;
    try {
        auto heap = std::make_unique<OreQueue>(capacity);
        std::unique_ptr<CellNode[]> arena(new CellNode[capacity]);
        auto flags = std::make_unique<bool[]>(capacity);
        OreTask tasks[TaskBatch];
        for (int start = 0; start < count; start += TaskBatch) {
            const int size = MIN(count - start, TaskBatch);
            result = Read_Exact(stream, tasks, size * sizeof(OreTask));
            if (FAILED(result)) return result;
            for (int i = 0; i < size; ++i) {
                const auto &task = tasks[i];
                const int index = Tiberium_Cell_Index(task.cell, false);
                const int pos = start + i;
                // Parent first, in saved heap order. Insert never bubbles
                // a valid entry, including ties, and costs O(1) per task.
                if (index < 0 || unsigned(task.marked) > 1 || !std::isfinite(task.score) ||
                    (pos && arena[(pos - 1) / 2].Score > task.score)) return STG_E_INVALIDHEADER;
                arena[pos].Element = task.cell;
                arena[pos].Score = task.score;
                flags[index] = task.marked != 0;
                if (!heap->Insert(arena[pos])) return STG_E_INVALIDHEADER;
            }
        }
        nodes = arena.release();
        state = flags.release();
        queue = heap.release();
        return S_OK;
    } catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
}
}
#endif


// SYNTHETIC: GAMEMD 0x00721430 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00721460 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00721480 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x007214A0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x007214C0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x007214E0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00721500 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00721540 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00721570 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x007215A0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x007215D0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x007215E0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00721600 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00721620 SYMBOL
// _$E43

DynamicVectorClass<TiberiumClass *> Tiberiums;

// SYNTHETIC: GAMEMD 0x00721640 SYMBOL
// _$E99
// SYNTHETIC: GAMEMD 0x00721680 SYMBOL
// _$E97

// FUNCTION: GAMEMD 0x007216C0
TiberiumClass::TiberiumClass(char const * ininame) :
	BASECLASS(ininame),
	HeapID(TIBERIUM_NONE),
	SpreadPercentage(0.1),
	GrowthPercentage(0.1),
	SpreadDelay(0),
	GrowthDelay(0),
	CreditValue(0),
	Power(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ContactDamage(-1),
	ExplosionWarhead(nullptr), ExplosionDamage(0), DebrisChance(33), HasExplosionDamage(false),
	ContactWarhead(nullptr),
	HealFrames(0),
	HealStep(-1), HealIStep(-1), HealUStep(-1),
#endif
	Color(0),
	Debris(),
	Overlay(NULL),
	FrameCount(0),
	Variety(0),
	RampVariety(0),
	SpreadCount(0),
	SpreadQueue(NULL),
	SpreadState(NULL),
	SpreadNodes(NULL),
	SpreadTimer(),
	GrowthCount(0),
	GrowthQueue(NULL),
	GrowthState(NULL),
	GrowthNodes(NULL),
	GrowthTimer()
{
	HeapID = (TiberiumType)Tiberiums.Count();
	Tiberiums.Add(this);
	Debris.Clear();
	AbstractTypePtrTracker.Add(this);
}

// FUNCTION: GAMEMD 0x00721880
TiberiumClass::~TiberiumClass(void)
{
	Detach_This_From_All(this);
	AbstractTypePtrTracker.Delete(this);
	Tiberiums.Delete(this);

	delete [] SpreadNodes;
	SpreadNodes = NULL;

	delete [] SpreadState;
	SpreadState = NULL;

	if (SpreadQueue) {
		delete SpreadQueue;
	}
	SpreadQueue = NULL;

	if (GrowthQueue) {
		GrowthQueue->Clear();
		delete GrowthQueue;
		GrowthQueue = NULL;
	}

	if (GrowthNodes) {
		delete [] GrowthNodes;
		GrowthNodes = NULL;
	}

	if (GrowthState) {
		delete [] GrowthState;
		GrowthState = NULL;
	}

	GrowthCount = 0;
}

// FUNCTION: GAMEMD 0x00721A50
bool TiberiumClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
	if (BASECLASS::Read_INI(ini)) {

		SpreadDelay = ini.Get_Int(IniName, "Spread", SpreadDelay);
		SpreadPercentage = ini.Get_Float(IniName, "SpreadPercentage", SpreadPercentage);
		GrowthDelay = ini.Get_Int(IniName, "Growth", GrowthDelay);
		GrowthPercentage = ini.Get_Float(IniName, "GrowthPercentage", GrowthPercentage);
		CreditValue = ini.Get_Int(IniName, "Value", CreditValue);
		Power = ini.Get_Int(IniName, "Power", Power);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ContactDamage = ini.Get_Int(IniName, "Damage", ContactDamage);
		char name[128];
		if (ini.Is_Present(IniName, "ExplosionWarhead")) {
			ini.Get_String(IniName, "ExplosionWarhead", "", name, sizeof(name));
			ExplosionWarhead = WarheadTypeClass::From_Name(name);
		}
		if (ini.Is_Present(IniName, "ExplosionDamage")) {
			ExplosionDamage = ini.Get_Int(IniName, "ExplosionDamage", ExplosionDamage);
			HasExplosionDamage = true;
		}
		DebrisChance = ini.Get_Int(IniName, "Debris.Chance", DebrisChance);
		if (ini.Is_Present(IniName, "Warhead")) {
			ini.Get_String(IniName, "Warhead", "", name, sizeof(name));
			ContactWarhead = WarheadTypeClass::From_Name(name);
		}
		if (ini.Is_Present(IniName, "Heal.Delay"))
			HealFrames = AresOre::Frames(ini.Get_Float(IniName, "Heal.Delay", 0.0));
		HealStep = ini.Get_Int(IniName, "Heal.Step", HealStep);
		HealIStep = ini.Get_Int(IniName, "Heal.IStep", HealIStep);
		HealUStep = ini.Get_Int(IniName, "Heal.UStep", HealUStep);
#endif
		Color = ini.Get_Scheme_Index(IniName, "Color", Color);
		Debris = TGet_TypeList<AnimTypeClass>(ini, IniName, "Debris", Debris);

		switch (ini.Get_Int(IniName, "Image", -1)) {
			case -1:
				break;

			case 2:
				Overlay = OverlayTypes[OVERLAY_LARGE_TIBERIUM01];
				Variety = FrameCount = 12;
				return(true);

			case 3:
				Overlay = OverlayTypes[OVERLAY_TIBERIUM2_01];
				goto ramp;

			case 4:
				Overlay = OverlayTypes[OVERLAY_TIBERIUM3_01];
				goto ramp;

			case 0:
			case 1:
			default:
				Overlay = OverlayTypes[OVERLAY_TIBERIUM01];
			ramp:
				FrameCount = 12;
				RampVariety = 8;
				Variety = 12;
				break;
		}

		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00721D10
bool TiberiumClass::Process(CCINIClass & ini)
{
	char buffer[24];
	int count = ini.Entry_Count("Tiberiums");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A mode or map may redeclare only part of the registry. Its numeric
	// entries cannot identify the omitted sections. Resolve existing names
	// once per INI layer, without a second pass or a temporary name index.
	const int existing=Tiberiums.Count();
	for (int i=0;i<existing;++i) {
		auto* resource=Tiberiums[i];
		if (resource && ini.Is_Present(resource->Name())) resource->Read_INI(ini);
	}
#endif
	for (int i = 0; i < count; i++) {
		char const * index = ini.Get_Entry("Tiberiums", i);
		if (ini.Get_String("Tiberiums", index, "", buffer, sizeof(buffer)) > 0) {
			int tibindex = atoi(index);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (tibindex < existing) continue;
#endif
			TiberiumClass * tib;
			if (tibindex < Tiberiums.Count()) {
				tib = Tiberiums[tibindex];
			} else {
				tib = new TiberiumClass(buffer);
			}
			tib->Read_INI(ini);
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00721DC0
void TiberiumClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(SpreadDelay);
	crc(GrowthDelay);
	crc(CreditValue);
	crc(Power);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ContactDamage);
	crc(HasExplosionDamage); crc(ExplosionDamage); crc(DebrisChance);
	if (ExplosionWarhead) crc(ExplosionWarhead->Name());
	if (ContactWarhead) crc(ContactWarhead->Name());
	crc(HealFrames);
	crc(HealStep);
	crc(HealIStep);
	crc(HealUStep);
#endif
	crc(Color);
	crc(FrameCount);
	crc(Variety);
}

// FUNCTION: GAMEMD 0x00721E40
HRESULT STDMETHODCALLTYPE TiberiumClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TiberiumClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00721E80
HRESULT STDMETHODCALLTYPE TiberiumClass::Load(IStream * stream)
{
	Clear_Spread();
	Clear_Growth();
	Debris.Clear();

	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) TiberiumClass(NoInitClass());

		Swizzle_Pointer(&Overlay);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&ContactWarhead);
		Swizzle_Pointer(&ExplosionWarhead);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = Debris.Load(stream);
		if (SUCCEEDED(result)) result = LoadOreQueue(stream, SpreadQueue, SpreadNodes, SpreadState, SpreadCount);
		if (SUCCEEDED(result)) result = LoadOreQueue(stream, GrowthQueue, GrowthNodes, GrowthState, GrowthCount);
		if (FAILED(result)) {
			Clear_Spread();
			Clear_Growth();
			Debris.Clear();
			return Swizzler.Fail(result);
		}
#else
		Debris.Load(stream);
#endif
		for (int i = 0; i < Debris.Count(); i++) {
			Swizzle_Pointer(&Debris[i]);
		}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		GrowthQueue = NULL;
		GrowthState = NULL;
		GrowthNodes = NULL;
		SpreadQueue = NULL;
		SpreadState = NULL;
		SpreadNodes = NULL;
#endif
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x007220A0
HRESULT STDMETHODCALLTYPE TiberiumClass::GetSizeMax(ULARGE_INTEGER *pcbSize)
{
	HRESULT res = BASECLASS::GetSizeMax(pcbSize);
	if (SUCCEEDED(res)) {
		pcbSize->u.LowPart += sizeof(int) + (Debris.Count() * sizeof(Debris[0]));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		pcbSize->QuadPart += 2 * sizeof(int) + sizeof(OreTask) *
			((SpreadQueue ? SpreadQueue->Count() : 0) + (GrowthQueue ? GrowthQueue->Count() : 0));
#endif
		res = S_OK;
	}
	return(res);
}

// FUNCTION: GAMEMD 0x007220D0
HRESULT STDMETHODCALLTYPE TiberiumClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = Debris.Save(stream);
		if (SUCCEEDED(result)) result = SaveOreQueue(stream, SpreadQueue, SpreadState, SpreadCount);
		if (SUCCEEDED(result)) result = SaveOreQueue(stream, GrowthQueue, GrowthState, GrowthCount);
#else
		Debris.Save(stream);

		result = S_OK;
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00722140
void TiberiumClass::Detach(AbstractClass const * target, bool all)
{
	for (int i = Debris.Count() -1; i >= 0; i--) {
		if (Debris[i] == target) {
			Debris.Delete_Index(i);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (ContactWarhead == target) ContactWarhead = nullptr;
	if (ExplosionWarhead == target) ExplosionWarhead = nullptr;
#endif
	if (Overlay == target) {
		Overlay = NULL;
	}
}

// FUNCTION: GAMEMD 0x007221B0
void TiberiumClass::Tiberium_Spread(void)
{
	if (Scen->IsTibGrowth) {
		for (int i = 0; i < Tiberiums.Count(); i++) {
			if (!Tiberiums[i]->SpreadTimer) {
				Tiberiums[i]->Spread_AI();
				Tiberiums[i]->SpreadTimer = Tiberiums[i]->SpreadDelay;
			}
		}
	}
}


// FUNCTION: GAMEMD 0x00722240
void TiberiumClass::Init_Tiberium_Spread_System(void)
{
	for (int i = 0; i < Tiberiums.Count(); i++) {
		Tiberiums[i]->Init_Spread();
	}
}

// FUNCTION: GAMEMD 0x00722390
void TiberiumClass::Deinit_Tiberium_Spread_System(void)
{
	for (int i = 0; i < Tiberiums.Count(); i++) {
		Tiberiums[i]->Clear_Spread();
	}
}

// FUNCTION: GAMEMD 0x00722440
void TiberiumClass::Spread_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!SpreadQueue || !SpreadState || !SpreadNodes || !SpreadQueue->Count() || !(SpreadPercentage > 0.00001)) return;
    int count = MIN(25, MAX(5, (int)(SpreadQueue->Count() * SpreadPercentage)));
    count = (abs(Scen->RandomNumber()) % count) + 1;
    if (SpreadQueue->Count() > Map_Cell_Count() - 20) Recalc_Spread();
    int processed = 0;
    while (processed < count) {
        auto *node = SpreadQueue->Extract_Min();
        if (!node) break;
        const int index = Tiberium_Cell_Index(node->Element, false);
        if (index < 0) continue;
        if (Tiberium_Cell_Index(node->Element) < 0) {
            SpreadState[index] = false;
            continue;
        }
        auto &cell = Map[node->Element];
        if (cell.Tiberium_Type_Here() != HeapID) {
            SpreadState[index] = false;
            continue;
        }
        int eligible = 0;
        for (FacingType facing = FACING_N; facing < FACING_COUNT; facing++) {
            if (cell.Adjacent_Cell(facing).Can_Tiberium_Germinate(this)) ++eligible;
        }
        // An occupied source may have empty neighbors but cannot actually spread.
        // Count that attempt and retire it instead of requeueing it forever.
        bool keep = false;
        if (eligible) {
            keep = cell.Spread_Tiberium() && eligible > 1;
            ++processed;
        }
        if (keep) {
            // Extraction makes this node free. Reusing it preserves priority and
            // tie order without consuming another slot in the fixed node arena.
            node->Score = 0;
            keep = SpreadQueue->Insert(*node);
        }
        SpreadState[index] = keep;
    }
#else
	if (SpreadQueue && SpreadQueue->Count() && SpreadPercentage > 0.00001) {
		int count = MIN(25, MAX(5, (int)(SpreadQueue->Count() * SpreadPercentage)));
		count = (abs(Scen->RandomNumber()) % count) + 1;

		if (SpreadQueue->Count() > Map_Cell_Count() - 20) {
			Recalc_Spread();
		}

		int index = 0;
		CellNode * node = SpreadQueue->Extract_Min();

		while (index < count && node != NULL) {
			CellClass * cellptr = &Map[node->Element];
			int possible_spreads = 0;

			for (FacingType facing = FACING_N; facing < FACING_COUNT; facing++) {
				CellClass & adjacent = cellptr->Adjacent_Cell(facing);
				if (adjacent.Can_Tiberium_Germinate(NULL)) {
					possible_spreads++;
				}
			}

			if (possible_spreads != 0) {
				cellptr->Spread_Tiberium();
				index++;

				if (possible_spreads > 1) {
					SpreadNodes[SpreadCount].Element = cellptr->CellID;
					SpreadNodes[SpreadCount].Score = 0;
					SpreadQueue->Insert(SpreadNodes[SpreadCount++]);
					SpreadState[Map_Cell_Index(cellptr->CellID)] = true;
				}
			} else {
				SpreadState[Map_Cell_Index(cellptr->CellID)] = false;
			}

			if (index < count) {
				node = SpreadQueue->Extract_Min();
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00722770
void TiberiumClass::Init_Spread(void)
{
	Clear_Spread();

	SpreadNodes = new CellNode[Map_Cell_Count()];
	SpreadState = new bool [Map_Cell_Count()];
	SpreadQueue = new PriorityQueueClass<CellNode>(Map_Cell_Count());

	Recalc_Spread();
}

// FUNCTION: GAMEMD 0x007228B0
void TiberiumClass::Recalc_Spread(void)
{
	SpreadCount = 0;
	SpreadQueue->Clear();

	for (int i = Map_Cell_Count() - 1; i >= 0; i--) {
		SpreadState[i] = false;
	}

	Map.Reset_Iterator();
	CellClass * iter = Map.Iterate();
	while (iter) {

		if (iter->Tiberium_Type_Here() == HeapID && iter->Can_Tiberium_Spread()) {
			SpreadNodes[SpreadCount].Element = iter->CellID;
			SpreadNodes[SpreadCount].Score = 0.0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (SpreadQueue->Insert(SpreadNodes[SpreadCount])) {
                ++SpreadCount;
                SpreadState[Map_Cell_Index(iter->CellID)] = true;
            }
#else
			SpreadQueue->Insert(SpreadNodes[SpreadCount++]);
			SpreadState[Map_Cell_Index(iter->CellID)] = true;
#endif
		}

		iter = Map.Iterate();
	}
}

// FUNCTION: GAMEMD 0x00722A20
void TiberiumClass::Clear_Spread(void)
{
	if (SpreadQueue) {
		SpreadQueue->Clear();
		delete SpreadQueue;
		SpreadQueue = NULL;
	}

	if (SpreadNodes) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		delete [] SpreadNodes;
#else
		delete SpreadNodes;
#endif
		SpreadNodes = NULL;
	}

	if (SpreadState) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		delete [] SpreadState;
#else
		delete SpreadState;
#endif
		SpreadState = NULL;
	}

	SpreadCount = 0;
}

// FUNCTION: GAMEMD 0x00722AB0
void TiberiumClass::Clear_Spread_State(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const int index = Tiberium_Cell_Index(cell, false);
    if (index < 0) return;
    for (int i = 0; i < Tiberiums.Count(); ++i) {
        if (Tiberiums[i]->SpreadState) Tiberiums[i]->SpreadState[index] = false;
    }
#else
	int cellindex = Map_Cell_Index(cell);
	for (int i = 0; i < Tiberiums.Count(); i++) {
		Tiberiums[i]->SpreadState[cellindex] = false;
	}
#endif
}

// FUNCTION: GAMEMD 0x00722AF0
void TiberiumClass::Queue_Spread(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!SpreadQueue || !SpreadState || !SpreadNodes) return;
    const int index = Tiberium_Cell_Index(cell);
    if (index < 0 || SpreadState[index] || !(Map[cell].Can_Tiberium_Spread())) return;
    if (SpreadCount >= Map_Cell_Count()) Recalc_Spread();
    // Recalculation may already have registered this cell, or filled the arena.
    if (SpreadState[index] || SpreadCount >= Map_Cell_Count()) return;
    auto &node = SpreadNodes[SpreadCount];
    node.Element = cell;
    node.Score = float(Frame + abs(Scen->RandomNumber()) % MAX_SPREAD_DELAY);
    if (SpreadQueue->Insert(node)) {
        ++SpreadCount;
        SpreadState[index] = true;
    }
#else
	int cellindex = Map_Cell_Index(cell);
	if (Map[cell].Can_Tiberium_Spread() && !SpreadState[cellindex]) {
		if (SpreadCount >= Map_Cell_Count() - 20) {
			Recalc_Spread();
		}

		SpreadNodes[SpreadCount].Element = cell;
		SpreadNodes[SpreadCount].Score = float(Frame + abs(Scen->RandomNumber()) % MAX_SPREAD_DELAY);
		SpreadQueue->Insert(SpreadNodes[SpreadCount++]);
		SpreadState[Map_Cell_Index(cell)] = true;
	}
#endif
}

// FUNCTION: GAMEMD 0x00722C40
void TiberiumClass::Tiberium_Growth(void)
{
	if (Scen->IsTibGrowth) {
		for (int i = 0; i < Tiberiums.Count(); i++) {
			if (!Tiberiums[i]->GrowthTimer) {
				Tiberiums[i]->Growth_AI();
				Tiberiums[i]->GrowthTimer = Tiberiums[i]->GrowthDelay * (Scen->Special.IsTGrowth ? 0.3 : 1.0);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00722D00
void TiberiumClass::Init_Tiberium_Growth_System(void)
{
	for (int i = 0; i < Tiberiums.Count(); i++) {
		Tiberiums[i]->Init_Growth();
	}
}

// FUNCTION: GAMEMD 0x00722E50
void TiberiumClass::Deinit_Tiberium_Growth_System(void)
{
	for (int i = 0; i < Tiberiums.Count(); i++) {
		Tiberiums[i]->Clear_Growth();
	}
}

// FUNCTION: GAMEMD 0x00722F00
void TiberiumClass::Growth_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!GrowthQueue || !GrowthState || !GrowthNodes || !GrowthQueue->Count() || !(GrowthPercentage > 0.00001)) return;
    int count = MIN(50, MAX(5, (int)(GrowthQueue->Count() * GrowthPercentage)));
    count = (abs(Scen->RandomNumber()) % count) + 1;
    if (GrowthQueue->Count() > Map_Cell_Count() - 2 * count) Recalc_Growth();
    for (int processed = 0; processed < count; ++processed) {
        auto *node = GrowthQueue->Extract_Min();
        if (!node) break;
        const int index = Tiberium_Cell_Index(node->Element, false);
        if (index < 0) continue;
        if (Tiberium_Cell_Index(node->Element) < 0) {
            GrowthState[index] = false;
            continue;
        }
        auto &cell = Map[node->Element];
        bool keep = false;
        if (cell.Tiberium_Type_Here() == HeapID) {
            cell.Grow_Tiberium();
            if (cell.OverlayData < MAX_GROWTH_STAGE) {
                node->Score = float(Frame + abs(Scen->RandomNumber() % MAX_GROWTH_DELAY));
                keep = GrowthQueue->Insert(*node);
                Queue_Spread(node->Element);
            }
        }
        GrowthState[index] = keep;
    }
#else
	if (GrowthQueue && GrowthQueue->Count() && GrowthPercentage > 0.00001) {
		int count = MIN(50, MAX(5, (int)(GrowthQueue->Count() * GrowthPercentage)));
		count = (abs(Scen->RandomNumber()) % count) + 1;

		if (GrowthQueue->Count() > Map_Cell_Count() - 2 * count) {
			Recalc_Growth();
		}

		int index = 0;
		CellNode * node = GrowthQueue->Extract_Min();

		while (index < count && node != NULL) {
			CellClass * cellptr = &Map[node->Element];

			if (cellptr->Tiberium_Type_Here() == HeapID) {
				cellptr->Grow_Tiberium();

				if (cellptr->OverlayData < MAX_GROWTH_STAGE) {
					GrowthNodes[GrowthCount].Element = node->Element;
					GrowthNodes[GrowthCount].Score = float(Frame + abs(Scen->RandomNumber() % MAX_GROWTH_DELAY));
					GrowthState[Map_Cell_Index(node->Element)] = true;
					GrowthQueue->Insert(GrowthNodes[GrowthCount++]);
					Queue_Spread(node->Element);
				} else {
					GrowthState[Map_Cell_Index(node->Element)] = false;
				}
			}

			index++;
			if (index < count) {
				node = GrowthQueue->Extract_Min();
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00723260
void TiberiumClass::Init_Growth(void)
{
	Clear_Growth();

	GrowthNodes = new CellNode[Map_Cell_Count()];
	GrowthState = new bool [Map_Cell_Count()];
	GrowthQueue = new PriorityQueueClass<CellNode>(Map_Cell_Count());

	Recalc_Growth();
}

// FUNCTION: GAMEMD 0x007233A0
void TiberiumClass::Recalc_Growth(void)
{
	GrowthCount = 0;
	GrowthQueue->Clear();

	for (int i = Map_Cell_Count() - 1; i >= 0; i--) {
		GrowthState[i] = false;
	}

	Map.Reset_Iterator();
	CellClass * iter = Map.Iterate();
	while (iter) {
		if (iter->Tiberium_Type_Here() == HeapID && iter->Can_Tiberium_Grow()) {
			GrowthNodes[GrowthCount].Element = iter->CellID;
			GrowthNodes[GrowthCount].Score = 0.0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (GrowthQueue->Insert(GrowthNodes[GrowthCount])) {
                ++GrowthCount;
                GrowthState[Map_Cell_Index(iter->CellID)] = true;
            }
#else
			GrowthQueue->Insert(GrowthNodes[GrowthCount++]);
			GrowthState[Map_Cell_Index(iter->CellID)] = true;
#endif
		}
		iter = Map.Iterate();
	}
}

// FUNCTION: GAMEMD 0x00723510
void TiberiumClass::Clear_Growth(void)
{
	if (GrowthQueue) {
		GrowthQueue->Clear();
		delete GrowthQueue;
		GrowthQueue = NULL;
	}

	if (GrowthNodes) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		delete [] GrowthNodes;
#else
		delete GrowthNodes;
#endif
		GrowthNodes = NULL;
	}

	if (GrowthState) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		delete [] GrowthState;
#else
		delete GrowthState;
#endif
		GrowthState = NULL;
	}

	GrowthCount = 0;
}

// FUNCTION: GAMEMD 0x007235A0
void TiberiumClass::Queue_Growth(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!GrowthQueue || !GrowthState || !GrowthNodes) return;
    const int index = Tiberium_Cell_Index(cell);
    if (index < 0 || GrowthState[index] || !(Map[cell].OverlayData < MAX_GROWTH_STAGE)) return;
    if (GrowthCount >= Map_Cell_Count()) Recalc_Growth();
    // Recalculation may already have registered this cell, or filled the arena.
    if (GrowthState[index] || GrowthCount >= Map_Cell_Count()) return;
    auto &node = GrowthNodes[GrowthCount];
    node.Element = cell;
    node.Score = float(Frame + abs(Scen->RandomNumber()) % MAX_GROWTH_DELAY);
    if (GrowthQueue->Insert(node)) {
        ++GrowthCount;
        GrowthState[index] = true;
    }
#else
	int cellindex = Map_Cell_Index(cell);
	if (Map[cell].OverlayData < MAX_GROWTH_STAGE) {
		if (GrowthCount > Map_Cell_Count() - 10) {
			Recalc_Growth();
		}

		GrowthNodes[GrowthCount].Element = cell;
		GrowthNodes[GrowthCount].Score = float(Frame + abs(Scen->RandomNumber()) % MAX_GROWTH_DELAY);
		GrowthQueue->Insert(GrowthNodes[GrowthCount++]);
		GrowthState[cellindex] = true;
	}
#endif
}

// FUNCTION: GAMEMD 0x007236D0
void TiberiumClass::Post_Load_Game(void)
{
}

// FUNCTION: GAMEMD 0x007236E0
// TiberiumClass::Fetch_Object_Size
// FUNCTION: GAMEMD 0x007236F0
// TiberiumClass::Fetch_RTTI
// FUNCTION: GAMEMD 0x00723700
// TiberiumClass::Fetch_Heap_ID
// SYNTHETIC: GAMEMD 0x00723710
// ??_GTiberiumClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00723730
// ?Clear@?$DynamicVectorClass@PAVTiberiumClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00723760
// ?ID@?$DynamicVectorClass@PAVTiberiumClass@@@@UAEHPBQAVTiberiumClass@@@Z
// TEMPLATE: GAMEMD 0x00723780
// ?GetItem@?$VectorClass@PAVTiberiumClass@@@@UBEPAVTiberiumClass@@H@Z

// TEMPLATE: GAMEMD 0x00723790
// ??8?$VectorClass@PAVTiberiumClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x007237D0
// ?Resize@?$VectorClass@PAVTiberiumClass@@@@UAE_NHPBQAVTiberiumClass@@@Z
// TEMPLATE: GAMEMD 0x00723880
// ?Clear@?$VectorClass@PAVTiberiumClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x007238B0
// ?ID@?$VectorClass@PAVTiberiumClass@@@@UAEHABQAVTiberiumClass@@@Z
// TEMPLATE: GAMEMD 0x007238F0
// ?ID@?$VectorClass@PAVTiberiumClass@@@@UAEHPBQAVTiberiumClass@@@Z

// TEMPLATE: GAMEMD 0x00723910
// ?Resize@?$DynamicVectorClass@PAVTiberiumClass@@@@UAE_NHPBQAVTiberiumClass@@@Z
// TEMPLATE: GAMEMD 0x007239C0
// ?ID@?$DynamicVectorClass@PAVTiberiumClass@@@@UAEHABQAVTiberiumClass@@@Z

// SYNTHETIC: GAMEMD 0x007239F0
// ??_G?$VectorClass@PAVTiberiumClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00723A40
// ??_G?$DynamicVectorClass@PAVTiberiumClass@@@@UAEPAXI@Z
