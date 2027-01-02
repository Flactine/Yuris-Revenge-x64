// SPDX-License-Identifier: GPL-3.0-or-later
// Terrain is instantiated before the final display/rule binding. Resolve its
// occupancy policy before the engine initializes terrain bits, including when
// loading a scenario without any player buildings.
static void BindTerrain(const CCINIClass* map,const YR_BuildingPolicyV1& policy) {
    session.terrain.clear();
    session.passable=session.coverTerrain=false;
    const auto src=Source(map);
    for (int i=0;i<TerrainTypes.Count();++i) {
        const auto* type=TerrainTypes[i];
        if (!type) continue;
        const auto flags=policy.terrain(&src,type->Name(),type->IsTiberiumSpawn);
        const bool move=flags&1,cover=flags&2;
        if (move || cover) {
            session.terrain.emplace(type,(move ? 1u : 0u)|(cover ? 2u : 0u));
            session.passable|=move;
            session.coverTerrain|=cover;
        }
    }
    session.terrainRevision=GameModule().ServiceRevision();
}
void PrepareTerrain(const CCINIClass& map) {
    const auto* api=RuleTail<PhobosSiteRulesV1>(PH_PLACING_SERVICE,1,
        offsetof(PhobosSiteRulesV1,placement_rules)+sizeof(session.placement_rules));
    if (api && api->placement_rules && LocalRulesSession()) if (auto* p=PublishedBuildingPolicy()) BindTerrain(&map,*p);
}
static unsigned TerrainFlags(const ObjectClass* o) {
    if (!o || o->RTTI!=RTTI_TERRAIN || session.terrainRevision!=GameModule().ServiceRevision() ||
        !LocalRulesSession()) return 0;
    const auto it=session.terrain.find(static_cast<const TerrainClass*>(o)->Class);
    return it==session.terrain.end() ? 0u : it->second;
}
bool PassableTerrain(const ObjectClass* o) {
    return session.passable && (TerrainFlags(o)&1);
}
bool CanCover(const ObjectClass* o) {
    if (!o) return false;
    if (o->RTTI==RTTI_TERRAIN) return session.coverTerrain && (TerrainFlags(o)&2);
    if (!session.coverTechno || !o->Is_Techno()) return false;
    const auto* view=Type(static_cast<const TechnoClass*>(o)->Techno_Type_Class());
    return view && view->placement_rules.can_be_built_on;
}
bool CoveredTile(const CellClass& cell,const TechnoClass* ignore,unsigned& flags,const BuildingTypeClass* building) {
    const auto* view=Type(building);
    const bool under=view && view->can_build_under_units;
    if (!under && !session.coverTerrain && !session.coverTechno) return false;
    bool covered=false;
    unsigned released=0;
    // Multiple foot units may share a cell. All real blockers have to opt in.
    // Do not clear another mover's reservation or inspect the other deck.
    for (auto* o=cell.OccupierPtr;o;o=o->Next) {
        if (o!=ignore) {
            const bool mobile=under && (o->RTTI==RTTI_UNIT || o->RTTI==RTTI_INFANTRY || o->RTTI==RTTI_AIRCRAFT);
            if (!mobile && !CanCover(o)) return false;
            covered=true;
        }
        if (o->RTTI==RTTI_UNIT) released|=32;
        else if (under && o->RTTI==RTTI_AIRCRAFT) released|=32;
        else if (o->RTTI==RTTI_INFANTRY) released|=1u<<CellClass::Spot_Index(o->Get_Coord());
        else if (o->RTTI==RTTI_TERRAIN && !PassableTerrain(o)) {
            const auto* t=static_cast<const TerrainClass*>(o)->Class;
            released|=unsigned(Scen->Theater==THEATER_SNOW ? t->SnowOccupationBits : t->TemperateOccupationBits)<<2;
        }
    }
    if (covered) flags&=~released;
    return covered;
}
static const ObjectClass* pendingBuilding;
BuildingEntry::BuildingEntry(const ObjectClass* o):previous(pendingBuilding) { pendingBuilding=o; }
BuildingEntry::~BuildingEntry() { pendingBuilding=previous; }
void RemoveCovered(CellClass& cell,const ObjectClass* entering) {
    if (entering!=pendingBuilding || (!session.coverTerrain && !session.coverTechno)) return;
    // Only a successful ground insertion reaches this point. Delete_Me releases
    // cargo, cancels orders and detaches all cells of a multi-cell object.
    // Re-read the live head after removal; callbacks may also unlink neighbours.
    auto* o=cell.OccupierPtr;
    while (o) {
        if (o!=entering && o->IsActive && CanCover(o)) {
            o->Delete_Me();
            if (o->IsActive) break;
            o=cell.OccupierPtr;
        } else o=o->Next;
    }
}
