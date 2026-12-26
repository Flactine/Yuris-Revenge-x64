// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#endif
#include "globals.h"
#include "geometry.h"

#include "base.h"

#include "_map.h"
#include "building.h"
#include "builtype.h"
#include "cell.h"
#include "ccini.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "factory.h"
#endif
#include "session.h"
#include "overtype.h"
#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include "game/extensions/tech_routes.h"
#include "game/production_admission.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/phase3_rules.h"
#include "game/cell_spread.h"
#endif
#include "vector.h"

#include <cstdio>

// SYNTHETIC: GAMEMD 0x0042E430 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0042E460 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0042E480 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0042E4A0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0042E4C0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0042E4E0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0042E500 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0042E540 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0042E570 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0042E5A0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0042E5D0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0042E5E0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0042E600 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0042E620 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x0042E640
bool BaseNodeClass::operator == (BaseNodeClass const & node)
{
	return(Type == node.Type && CellID == node.CellID);
}

// FUNCTION: GAMEMD 0x0042E670
bool BaseNodeClass::operator !=(BaseNodeClass const & node)
{
	return(!(*this == node));
}

// FUNCTION: GAMEMD 0x0042E6C0
bool BaseNodeClass::operator > (BaseNodeClass const &)
{
	return(true);
}

// FUNCTION: GAMEMD 0x0042E6D0
void BaseNodeClass::FUN_0042E6D0(Cell offset)
{
	CellID.X += offset.X;
	CellID.Y += offset.Y;
}

// FUNCTION: GAMEMD 0x0042E6F0
BaseClass::BaseClass(void) :
	Nodes(),
	PercentBuilt(0),
	InnerCells(),
	OuterCells(),
	PlacementCenter(0,0),
	BaseAreaRect(0,0,0,0),
	LastBaseAreaRect(0,0,0,0),
	House(NULL)
{
}

// FUNCTION: GAMEMD 0x0042E780
bool BaseClass::Is_Built(int index) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const int virtualType=Nodes[index].Type;
    if (House && GameExtensions::RulesActive() && unsigned(virtualType)<unsigned(BuildingTypes.Count()) && BuildingTypes[virtualType])
        if (const auto* view=GameExtensions::RuleViews::Type(BuildingTypes[virtualType]); view && view->limbo_build)
            return Nodes[index].Placed && GameExtensions::Counters::VirtualCount(*House,virtualType)>0;
#endif
	if (Get_Building(index) != NULL) {
		return(true);
	}

	StructType build = Nodes[index].Type;
	if (build >= STRUCT_FIRST) {

		BuildingTypeClass const * btype = BuildingTypes[build];
		if (btype->IsWall) {

			CellClass & cellptr = Map[Nodes[index].CellID];
			if (cellptr.Overlay == btype->ToOverlay->HeapID) {
				return(true);
			}

			if (cellptr.Cell_Building() != NULL) {
				return(true);
			}
		}
	}

	return(false);
}

// FUNCTION: GAMEMD 0x0042E800
bool BaseClass::Is_Placed(int index) const
{
	return(Nodes[index].Placed);
}

// FUNCTION: GAMEMD 0x0042E820
BuildingClass * BaseClass::Get_Building(int index) const
{
	int i;

	Cell cell = Nodes[index].CellID;

	if (cell != Cell(0, 0)) {

		StructType build = Nodes[index].Type;
		if (build >= STRUCT_FIRST) {

			BuildingTypeClass const * btype = BuildingTypes[build];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// The origin of an irregular footprint can be an empty tile.
			if (btype->CustomFoundation && !btype->PowersUpBuilding[0]) cell += *btype->OccupyList;
#endif
			BuildingClass * bldg = Map[cell].Cell_Building();

			if (bldg != NULL && bldg->PositionCell == Nodes[index].CellID && bldg->House == House) {

				if (bldg->Class == btype) {
					return(bldg);
				}

				if (btype->PowersUpBuilding[0] != '\0') {

					int upgrades = 0;
					for (int u = 0; u < ARRAY_SIZE(bldg->Upgrades); u++) {
						if (bldg->Upgrades[u] == btype) {
							upgrades++;
						}
					}

					for (i = 0; i < index; i++) {
						build = Nodes[i].Type;
						if (build >= STRUCT_FIRST && BuildingTypes[build] == btype) {
							if (Nodes[i].CellID == bldg->PositionCoord.As_Cell()) {
								upgrades--;
							}
						}
					}

					if (upgrades > 0) {
						return(bldg);
					}
					return(NULL);
				}
			}
		}
	}

	return(NULL);
}


// FUNCTION: GAMEMD 0x0042E990
bool BaseClass::Is_Node(BuildingClass const * obj)
{
	if (Get_Node(obj) != NULL) {
		return(true);
	} else {
		return(false);
	}
}

// FUNCTION: GAMEMD 0x0042EA30
BaseNodeClass * BaseClass::Get_Node(BuildingClass const * obj)
{
	if (obj->House == House) {
		for (int i = 0; i < Nodes.Count(); i++) {
			if (obj->Class->HeapID == Nodes[i].Type && obj->Get_Cell() == Nodes[i].CellID) {
				return(&Nodes[i]);
			}
		}
	}

	return(NULL);
}

// FUNCTION: GAMEMD 0x0042EAD0
BaseNodeClass * BaseClass::Get_Node(Cell const & cell)
{
	for (int index = 0; index < Nodes.Count(); index++) {
		if (cell == Nodes[index].CellID) {
			return(&Nodes[index]);
		}
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x0042EB20
BaseNodeClass * BaseClass::Next_Buildable(StructType type)
{
	int index = Next_Buildable_Index(type);
	if (index != -1) {
		return(&Nodes[index]);
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x0042EB50
int BaseClass::Next_Buildable_Index(StructType type)
{
	for (int i = 0; i < Nodes.Count(); i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Skip disallowed scripted or pre-existing nodes without deleting
		// their placements or excluding the negative control markers.
		const auto id=Nodes[i].Type;
        const auto* virtualView=House && GameExtensions::RulesActive() && unsigned(id)<unsigned(BuildingTypes.Count()) && BuildingTypes[id] ?
            GameExtensions::RuleViews::Type(BuildingTypes[id]) : nullptr;
        const bool virtualBuild=virtualView && virtualView->limbo_build;
		if (type==STRUCT_NONE && Nodes[i].DeferredUntil && House && ProductionAdmission::Enabled()) {
			if (int(unsigned(Frame)-unsigned(Nodes[i].DeferredUntil))<0 &&
			    House->Buildings.Count()==Nodes[i].Roster) continue;
			Nodes[i].DeferredUntil=0;
		}
        if (Nodes[i].DefenseOrder && House) {
            auto* order=House->Primary_ForDefenses;
            if (!order || order->Fetch_ID()!=Nodes[i].DefenseOrder || !ProductionAdmission::DefenseReserved(*House,id))
                Nodes[i].DefenseOrder=0;
            else if (type==STRUCT_NONE) continue;
        }
		// A dispatched carrier holds precisely this node until insertion.
		// Do not clear its coordinates or block a second node of the same type.
		if (House && Nodes[i].Placed && id>=0 &&
		    GameExtensions::Core::ReservedNode(*House,id,Nodes[i].CellID)) continue;
		if (House && unsigned(id)<unsigned(BuildingTypes.Count()) && BuildingTypes[id] &&
		    !GameExtensions::TechRoutes::Allows(*House,*BuildingTypes[id])) continue;
		if (House && id>=0 && (type==STRUCT_NONE || id==type) && GameExtensions::Battle::Enabled(YR_B_NODE) &&
		    !GameExtensions::Battle::Plan(YR_B_NODE,House,{i,Nodes[i].Attempts,0,int(Nodes[i].Placed),YR_TECHNO_BUILDING,int(id)},1,0,1)) continue;
#endif
        if (type!=STRUCT_NONE && Nodes[i].Type!=type) continue;
        bool built=Is_Built(i);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        // A completed site or a generated node without coordinates must never
        // become a new build request because of a distance constraint.
        if (!built && !virtualBuild && House && unsigned(id)<unsigned(BuildingTypes.Count()) &&
            Nodes[i].CellID!=CELL_NONE && BuildingTypes[id]) {
            const int limit=GameExtensions::Phase3Rules::NodeRange(Session.Type==GAME_NORMAL);
            if (limit>=0) {
                const auto* typeInfo=BuildingTypes[id];
                const Cell center=Nodes[i].CellID+Cell(typeInfo->Width()/2,typeInfo->Height(false)/2);
                if (!House->Buildings.Count() || !Map.Is_Valid(center)) continue;
                // Existing spatial index, center first. No retained references.
                AreaDamage::Cells cells(center,limit);
                Cell at;
                bool adjacent=false;
                while (cells.Next(at)) {
                    if (!Map.Is_Valid(at)) continue;
                    auto* site=Map[at].Cell_Building();
                    if (!site || site->House!=House || !site->IsActive || !site->IsDown ||
                        site->IsInLimbo || site->Strength<=0 || site->DestructionSettled ||
                        site->DeliveryNoBase || !site->Class) continue;
                    const auto* t=site->Class;
                    if (t->FactoryRules.ExtendsBase((!t->UndeploysInto || !t->ResourceGatherer) && !site->IsStrange())) {
                        adjacent=true;
                        break;
                    }
                }
                if (!adjacent) continue;
            }
        }
        if (built && House && unsigned(id)<unsigned(BuildingTypes.Count()) && BuildingTypes[id] &&
            GameExtensions::Battle::Enabled(YR_B_NODE_MATCH)) {
            auto e=GameExtensions::Battle::Native(YR_B_NODE_MATCH,1,House);
            const auto* t=BuildingTypes[id];
            e.type_index=int(id);
            e.position={Nodes[i].CellID.X,Nodes[i].CellID.Y,0};
            e.data.plan={i,Nodes[i].Attempts,House->Available_Money(),int(Nodes[i].Placed),
                YR_TECHNO_BUILDING,int(id),t->Width(),t->Height(false),int(Session.Type)};
            built=GameExtensions::Battle::Reduce(e,0,1)!=0;
        }
#endif
		if (type == STRUCT_NONE) {
			if (!built) {
				if (Session.Type == GAME_NORMAL || !Nodes[i].Placed) {
					return(i);
				}
				if (House->FUN_0050CAD0(&Nodes[i])) {
					Nodes[i].CellID = CELL_NONE;
					return(i);
				}
			}
		} else {
			if (!built) {
				return(i);
			}
		}
	}

	return(-1);
}

// FUNCTION: GAMEMD 0x0042EBE0
void BaseClass::Read_INI(CCINIClass & ini, char const * hname)
{
	char buf[128];
	char uname[12];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BaseNodeClass node(STRUCT_NONE, CELL_NONE);
#else
	BaseNodeClass node;
#endif

	ini.Reset();
	PercentBuilt = ini.Get_Int(hname, "PercentBuilt", PercentBuilt);

	int count = ini.Get_Int(hname, "NodeCount", 0);

	for (int i = 0; i < count; i++) {

		sprintf(uname,"%03d",i);
		ini.Get_String(hname, uname, NULL, buf, sizeof(buf));

		if (buf[0] == '-') {
			node.Type = (StructType)atoi(strtok(buf, ","));
		} else {
			node.Type = BuildingTypeClass::From_Name(strtok(buf,","));
		}

		Cell cell;
		cell.X = atoi(strtok(NULL,","));
		cell.Y = atoi(strtok(NULL,","));
		node.CellID = cell;

		Nodes.Add(node);
	}
}

// FUNCTION: GAMEMD 0x0042ED60
void BaseClass::Write_INI(CCINIClass & ini, char const * hname)
{
	ini.Put_Int(hname, "PercentBuilt", PercentBuilt);
	ini.Put_Int(hname, "NodeCount", Nodes.Count());

	for (int i = 0; i < Nodes.Count(); i++) {
		char buf[128];
		char uname[12];

		sprintf(uname,"%03d",i);
		if (Nodes[i].Type >= STRUCT_FIRST) {
			sprintf(buf,"%s,%d,%d",
			(char const *)BuildingTypes[Nodes[i].Type]->IniName,
			Nodes[i].CellID.X,
			Nodes[i].CellID.Y);
		} else {
			sprintf(buf,"%d,%d,%d",
			Nodes[i].Type,
			Nodes[i].CellID.X,
			Nodes[i].CellID.Y);
		}

		ini.Put_String(hname, uname, buf);
	}
}

// FUNCTION: GAMEMD 0x0042EE30
HRESULT STDMETHODCALLTYPE BaseClass::Load(IStream *stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Nodes.Clear();
	InnerCells.Clear();
	OuterCells.Clear();
	HRESULT result = Read_Object_Image(stream, this, sizeof(*this));
	if (FAILED(result)) return result;
	new (this) BaseClass(NoInitClass());
	Swizzle_Pointer(&House);
	if (FAILED(result = Load_Native_Vector(stream, Nodes)) ||
		FAILED(result = Load_Native_Vector(stream, InnerCells))) return result;
	return Load_Native_Vector(stream, OuterCells);
#else
	if (SUCCEEDED(stream->Read(this, sizeof(*this), NULL))) {

		new (this) BaseClass(NoInitClass());

		int index;
		int count = 0;

		if (FAILED(stream->Read(&count, sizeof(count), NULL))) {
			return(S_OK);
		}

		for (index = 0; index < count; index++) {
			BaseNodeClass obj;
			if (FAILED(stream->Read(&obj, sizeof(obj), NULL))) {
				return(S_OK);
			}
			Nodes.Add(obj);
		}

		if (FAILED(stream->Read(&count, sizeof(count), NULL))) {
			return(S_OK);
		}

		for (index = 0; index < count; index++) {
			Cell obj;
			if (FAILED(stream->Read(&obj, sizeof(obj), NULL))) {
				return(S_OK);
			}
			InnerCells.Add(obj);
		}

		if (FAILED(stream->Read(&count, sizeof(count), NULL))) {
			return(S_OK);
		}

		for (index = 0; index < count; index++) {
			Cell obj;
			if (FAILED(stream->Read(&obj, sizeof(obj), NULL))) {
				return(S_OK);
			}
			OuterCells.Add(obj);
		}

		Swizzle_Pointer(&House);
	}
	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x0042F070
HRESULT STDMETHODCALLTYPE BaseClass::Save(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = Write_Exact(stream, this, sizeof(*this));
	if (FAILED(result) || FAILED(result = Save_Native_Vector(stream, Nodes)) ||
		FAILED(result = Save_Native_Vector(stream, InnerCells))) return result;
	return Save_Native_Vector(stream, OuterCells);
#else
	HRESULT hr;

	if (SUCCEEDED(stream->Write(this, sizeof(*this), NULL))) {

		int index;

		int count = Nodes.Count();
		hr = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(S_OK);
		}

		for (index = 0; index < count; index++) {
			hr = stream->Write(&Nodes[index], sizeof(Nodes[index]), NULL);
			if (FAILED(hr)) {
				return(S_OK);
			}
		}

		count = InnerCells.Count();
		hr = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(S_OK);
		}

		for (index = 0; index < count; index++) {
			hr = stream->Write(&InnerCells[index], sizeof(InnerCells[index]), NULL);
			if (FAILED(hr)) {
				return(S_OK);
			}
		}

		count = OuterCells.Count();
		hr = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(S_OK);
		}

		for (index = 0; index < count; index++) {
			hr = stream->Write(&OuterCells[index], sizeof(OuterCells[index]), NULL);
			if (FAILED(hr)) {
				return(S_OK);
			}
		}

		return(hr);
	}
	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x0042F180
void BaseClass::Compute_CRC(CRCEngine & crc) const
{
	crc(Nodes.Count());
	for (int i = 0; i < Nodes.Count(); i++) {
		crc(Nodes[i].Type);
		crc(Nodes[i].CellID.X);
		crc(Nodes[i].CellID.Y);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Nodes[i].Anchor>=0) crc(Nodes[i].Anchor);
        if (Nodes[i].DefenseOrder) crc(Nodes[i].DefenseOrder);
        crc(static_cast<int>(Nodes[i].TemporaryWave));crc(static_cast<int>(Nodes[i].TemporaryWave>>32));
		if (Nodes[i].DeferredUntil) { crc(Nodes[i].DeferredUntil); crc(Nodes[i].Roster); }
#endif
	}
}

// FUNCTION: GAMEMD 0x0042F1E0
BaseClass::BaseClass(NoInitClass const & x)
{
}

// FUNCTION: GAMEMD 0x0042F260
void BaseClass::Mark_Node_Placed(BuildingClass const * obj)
{
	BaseNodeClass * node = Get_Node(obj);

	if (node == NULL && obj->Class->UndeploysInto) {
		StructType type = obj->Class->HeapID;
		for (int i = 0; i < Nodes.Count(); i++) {
			BaseNodeClass * entry = &Nodes[i];
			if (entry->Type == type && !entry->Placed) {
				node = entry;
				break;
			}
		}
	}

	if (node != NULL) {
		node->Placed = true;
		node->Attempts = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (node->TemporaryWave) {
            GameExtensions::AIField::Placed(*const_cast<BuildingClass*>(obj),node->TemporaryWave);
            Nodes.Delete_Index(Nodes.ID(node));
        }
#endif
	}
}

// FUNCTION: GAMEMD 0x0042F340
BaseNodeClass * BaseClass::FUN_0042F340(BuildingTypeClass const * type)
{
	int id = type->HeapID;
	for (int i = 0; i < Nodes.Count(); i++) {
		BaseNodeClass * node = &Nodes[i];
		if (node->Type == id && !node->Placed) {
			return(node);
		}
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x0042F380
int BaseClass::FailedToPlaceNode(BaseNodeClass * node)
{
	if (node == NULL) {
		return(0);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House && GameExtensions::Battle::Enabled(YR_B_BASENODE_FAILED)) {
		auto e=GameExtensions::Battle::Native(YR_B_BASENODE_FAILED,node->Attempts<INT_MAX ? node->Attempts+1 : INT_MAX,House);
		e.position={node->CellID.X,node->CellID.Y,0};
		e.data.plan={-1,node->Attempts,House->Available_Money(),0,YR_TECHNO_BUILDING,int(node->Type)};
		return node->Attempts=GameExtensions::Battle::Reduce(e,0,e.original);
	}
#endif
	return(++node->Attempts);
}

// TEMPLATE: GAMEMD 0x0042F3A0
// ?Clear@?$DynamicVectorClass@VBaseNodeClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0042F3D0
// ?ID@?$DynamicVectorClass@VBaseNodeClass@@@@UAEHPBVBaseNodeClass@@@Z

// TEMPLATE: GAMEMD 0x0042F3F0
// ?GetItem@?$VectorClass@VBaseNodeClass@@@@UBE?AVBaseNodeClass@@H@Z

// TEMPLATE: GAMEMD 0x0042F420
// ?Clear@?$DynamicVectorClass@VCell@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0042F450
// ?ID@?$DynamicVectorClass@VCell@@@@UAEHPBVCell@@@Z

// TEMPLATE: GAMEMD 0x0042F470
// ?GetItem@?$VectorClass@VCell@@@@UBE?AVCell@@H@Z

// TEMPLATE: GAMEMD 0x0042F490
// ??8?$VectorClass@VBaseNodeClass@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x0042F4F0
// ?Resize@?$DynamicVectorClass@VBaseNodeClass@@@@UAE_NHPBVBaseNodeClass@@@Z

// TEMPLATE: GAMEMD 0x0042F5E0
// ?ID@?$DynamicVectorClass@VBaseNodeClass@@@@UAEHABVBaseNodeClass@@@Z

// TEMPLATE: GAMEMD 0x0042F620
// ??8?$VectorClass@VCell@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x0042F670
// ??0?$DynamicVectorClass@VCell@@@@QAE@IPBVCell@@@Z

// TEMPLATE: GAMEMD 0x0042F6F0
// ?Resize@?$VectorClass@VCell@@@@UAE_NHPBVCell@@@Z

// TEMPLATE: GAMEMD 0x0042F7C0
// ?Clear@?$VectorClass@VCell@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0042F7F0
// ?ID@?$VectorClass@VCell@@@@UAEHABVCell@@@Z

// TEMPLATE: GAMEMD 0x0042F840
// ?ID@?$VectorClass@VCell@@@@UAEHPBVCell@@@Z

// TEMPLATE: GAMEMD 0x0042F860
// ?Resize@?$DynamicVectorClass@VCell@@@@UAE_NHPBVCell@@@Z

// TEMPLATE: GAMEMD 0x0042F930
// ?ID@?$DynamicVectorClass@VCell@@@@UAEHABVCell@@@Z

// SYNTHETIC: GAMEMD 0x0042F970
// ??_G?$DynamicVectorClass@VBaseNodeClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0042F9C0
// ?Resize@?$VectorClass@VBaseNodeClass@@@@UAE_NHPBVBaseNodeClass@@@Z

// TEMPLATE: GAMEMD 0x0042FAB0
// ?Clear@?$VectorClass@VBaseNodeClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0042FAE0
// ?ID@?$VectorClass@VBaseNodeClass@@@@UAEHABVBaseNodeClass@@@Z

// TEMPLATE: GAMEMD 0x0042FB30
// ?ID@?$VectorClass@VBaseNodeClass@@@@UAEHPBVBaseNodeClass@@@Z

// SYNTHETIC: GAMEMD 0x0042FB50
// ??_G?$VectorClass@VBaseNodeClass@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0042FBA0
// ??_G?$VectorClass@VCell@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0042FBF0
// ??_G?$DynamicVectorClass@VCell@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0042FC40
// ??0?$VectorClass@VBaseNodeClass@@@@QAE@HPBVBaseNodeClass@@@Z

// TEMPLATE: GAMEMD 0x0042FCB0
// ??0?$VectorClass@VCell@@@@QAE@HPBVCell@@@Z
