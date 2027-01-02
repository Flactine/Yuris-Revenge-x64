// SPDX-License-Identifier: GPL-3.0-or-later
namespace {
// Match Mix's per-original-warhead InApplyCrit guard. Only a committed
// critical payload permits another critical decision through read scope.
// A linked stack avoids allocation; scanning this bounded call chain is
// necessary to stop A->B->A while allowing A->B. Native damage still occurs.
struct CriticalApplyScope {
    inline static thread_local const CriticalApplyScope* current{};
    const CriticalApplyScope* previous;
    int warhead,depth;
    explicit CriticalApplyScope(int id) : previous(current),warhead(id),depth(previous ? previous->depth+1 : 1) {current=this;}
    ~CriticalApplyScope() {current=previous;}
    static bool Contains(int id) {
        for (auto* p=current;p;p=p->previous) if (p->warhead==id) return true;
        return false;
    }
};
struct CriticalReadScope {
    inline static thread_local const CriticalReadScope* current{};
    const CriticalReadScope* previous;
    const BlastDraws* blast;
    const YR_BEventV1* event;
    CriticalReadScope(const BlastDraws* value,const YR_BEventV1* input) : previous(current),blast(value),event(input) {current=this;}
    ~CriticalReadScope() {current=previous;}
};
int32_t __cdecl CriticalContext(int32_t field,double* result) noexcept {
    const auto* current=CriticalReadScope::current;
    if (!result || !InTriggerCallback() || !current || !current->event) return 0;
    if (!field) {
        if (!current->blast) return 0;
        return CapturedCriticalChance(*current->blast,*result) ? 1 : 0;
    }
    if (field!=1 || !current->event->actor.registration) return 0;
    const TechnoClass* source=nullptr;
    const int status=TechnoRefs::ResolveRef(&current->event->actor,YR_TECHNO_ANY_TYPE,source);
    if (!source || (status!=YR_TECHNO_OK && status!=YR_TECHNO_LIMBO) || !source->House) return 0;
    const double value=PhobosFirepower(*source);
    if (!std::isfinite(value) || value<0.) return 0;
    *result=value;return 1;
}
struct NameLess {
    using is_transparent=void;
    bool operator()(std::string_view a,std::string_view b) const noexcept {
        // INI identifiers are ASCII. Locale must not affect simulation lookup.
        const auto fold=[](unsigned char c) { return c>='a' && c<='z' ? c-32 : int(c); };
        const size_t n=a.size()<b.size() ? a.size() : b.size();
        for (size_t i=0;i<n;++i) {
            const int d=fold(a[i])-fold(b[i]);
            if (d) return d<0;
        }
        return a.size()<b.size();
    }
};
struct AssetIndex {
    int count=-1,tail=-1;
    uint64_t generation{};
    std::map<std::string,int,NameLess> names;
    std::map<int,int> ids;
};
AssetIndex assets[YR_TYPE_SUPER+2];
std::set<int> fieldTiles;
uint64_t fieldGeneration{};
bool restoringLight{};
bool DrawFieldTile(int i) noexcept {
    if (!GameActive || !TacticalMap || !Scen || !Rule || unsigned(i)>=unsigned(Map.Array.Length())) return false;
    auto* tile=Map.Array[i];
    if (!tile || !tile->Drawer || tile->CellID!=Cell(i%MAP_CELL_W,i/MAP_CELL_W)) return false;
    tile->Init_Drawer();
    return true;
}
int32_t __cdecl RefreshLight(uint64_t token,uint64_t generation,int32_t x,int32_t y) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!YR::Common::Scenario().Accepts(generation)) return YR_SIM_EXPIRED;
    if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || !Map.Is_Valid(Cell(x,y)))
        return YR_SIM_BAD_ARGUMENT;
    if (DrawFieldTile(y*MAP_CELL_W+x)) Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
    return YR_SIM_SAMPLED;
}
void ClearAssets() {
    // Only tiles which accepted a local contribution in this scenario.
    // Cached tile converters may outlive a module. Rebuild without calling
    // the retiring provider, once at disconnect, never on every frame.
    if (!fieldTiles.empty()) {
        restoringLight=true;
        bool changed=false;
        if (fieldGeneration==YR::Common::Scenario().generation)
            for (int i:fieldTiles) changed|=DrawFieldTile(i);
        fieldTiles.clear();
        fieldGeneration=0;
        restoringLight=false;
        if (changed) Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
    }
    // Drop only materialized indices at the scenario/unload barrier.
    for (auto& a:assets) if (a.count>=0) a=AssetIndex{};
}
template<class Types>
int AssetOrdinal(AssetIndex& table,const Types& types,uint64_t generation,int kind,const char* name,int id) {
    // A registry removal followed by append can keep the same length. The
    // three ID-addressable combat registries append newly constructed types
    // with fresh native IDs. Checking their last identity is constant time.
    int tail=-1;
    if constexpr (requires { types[0]->Fetch_ID(); }) {
        if ((kind==YR_TYPE_WEAPON || kind==YR_TYPE_WARHEAD || kind==YR_TYPE_BULLET) &&
            types.Count() && types[types.Count()-1]) tail=types[types.Count()-1]->Fetch_ID();
    }
    if (table.generation!=generation || table.count!=types.Count() || table.tail!=tail) {
        // One lazy pass per requested rules category revision. Native
        // name resolution is linear and would rescan for every asset or
        // impact. Cache owned strings and indices only, never pointers.
        AssetIndex fresh;
        fresh.count=types.Count();
        fresh.tail=tail;
        fresh.generation=generation;
        for (int i=0;i<fresh.count;++i) if (auto* t=types[i]) {
            const char* s=t->Name();
            if (s && *s) fresh.names.try_emplace(s,i);
            if constexpr (requires { t->Fetch_ID(); })
                if (kind==YR_TYPE_WEAPON || kind==YR_TYPE_WARHEAD || kind==YR_TYPE_BULLET)
                    fresh.ids.try_emplace(t->Fetch_ID(),i);
        }
        table=std::move(fresh);
        AssetCleanup()=ClearAssets;
    }
    if (name) {
        const auto it=table.names.find(std::string_view(name));
        return it!=table.names.end() ? it->second : -1;
    }
    const auto it=table.ids.find(id);
    return id>=0 && it!=table.ids.end() ? it->second : -1;
}
}
int PrepareDefaultProjectile() noexcept try {
    constexpr auto name="<none>";
    auto& table=assets[YR_TYPE_BULLET];
    const auto generation=YR::Common::Scenario().generation;
    const int found=AssetOrdinal(table,BulletTypes,generation,YR_TYPE_BULLET,name,-1);
    if (found>=0) return found;
    // From_Name rejects this sentinel. Append only after rules and map types
    // have their final ordinals, and extend the existing index in place.
    const int slot=BulletTypes.Count();
    if (slot==INT_MAX) return -1;
    auto* type=new BulletTypeClass(name);
    if (!type || BulletTypes.Count()!=slot+1 || BulletTypes[slot]!=type) {
        delete type;
        return -1;
    }
    table.names.try_emplace(name,slot);
    table.ids.try_emplace(type->Fetch_ID(),slot);
    table.tail=type->Fetch_ID();
    table.count=slot+1;
    return slot;
} catch (...) { return -1; }
void InvalidateAnimationIndex() noexcept {
    // Mark a same-count replacement dirty, without rebuilding on every
    // element during a registry load. The index contains no native pointers.
    auto& table=assets[YR_TYPE_ANIM];
    if (table.count>=0) table=AssetIndex{};
}
int TileAnimation(int cached,const char* name) noexcept {
    // This can run during theater setup, before module activation. Do not
    // create a new type in cell processing or invoke an extension here.
    if (!name || !*name || strnlen(name,24)==24) return -1;
    const auto matches=[name](int i) {
        if (unsigned(i)>=unsigned(AnimTypes.Count()) || !AnimTypes[i]) return false;
        const NameLess less;
        const auto* current=AnimTypes[i]->Name();
        return current && !less(current,name) && !less(name,current);
    };
    if (matches(cached)) return cached;
    try {
        auto& table=assets[YR_TYPE_ANIM];
        const int i=AssetOrdinal(table,AnimTypes,YR::Common::Scenario().generation,YR_TYPE_ANIM,name,-1);
        return matches(i) ? i : -1;
    } catch (...) { return -1; }
}
namespace {
int32_t __cdecl Asset(uint64_t generation,int32_t kind,const char* name,int32_t id) noexcept {
    if (!YR::Common::OnSimulationThread() || !YR::Common::Scenario().Accepts(generation) ||
        (name && (!*name || strnlen(name,96)>=96))) return -1;
    const bool sound=kind==YR_B_VOC_TYPE;
    if (sound ? (!LocalProvider() && !InVoice()) : unsigned(kind)>YR_TYPE_SUPER) return -1;
    auto& table=assets[sound ? YR_TYPE_SUPER+1 : kind];
    const auto read=[&](const auto& types) { return AssetOrdinal(table,types,generation,kind,name,id); };
    try {
        switch (kind) {
        case YR_B_VOC_TYPE:return read(VocArray);
        case YR_TYPE_INFANTRY:return read(InfantryTypes);
        case YR_TYPE_UNIT:return read(UnitTypes);
        case YR_TYPE_AIRCRAFT:return read(AircraftTypes);
        case YR_TYPE_BUILDING:return read(BuildingTypes);
        case YR_TYPE_TERRAIN:return read(TerrainTypes);
        case YR_TYPE_ANIM:return read(AnimTypes);
        case YR_TYPE_BULLET:return read(BulletTypes);
        case YR_TYPE_PARTICLE:return read(ParticleTypes);
        case YR_TYPE_SYSTEM:return read(ParticleSystemTypes);
        case YR_TYPE_WEAPON:return read(Weapons);
        case YR_TYPE_WARHEAD:return read(Warheads);
        case YR_TYPE_SUPER:return read(SuperWeaponTypes);
        }
    } catch (...) {}
    return -1;
}
int CriticalOrdinal(const WarheadTypeClass& wh) noexcept {
    try {return AssetOrdinal(assets[YR_TYPE_WARHEAD],Warheads,YR::Common::Scenario().generation,YR_TYPE_WARHEAD,nullptr,wh.Fetch_ID());}
    catch (...) {return -1;}
}
int32_t __cdecl RegisterCriticalRule(uint64_t subscription,int32_t warhead,uint32_t modes) noexcept {
    if (warhead>=0 && (unsigned(warhead)>=unsigned(Warheads.Count()) || !Warheads[warhead])) return 0;
    if (warhead>=0 && modes && CriticalOrdinal(*Warheads[warhead])!=warhead) return 0;
    return SetCriticalRule(subscription,warhead,modes);
}
bool WorldPoint(YR_BPointV1 p) noexcept {
    return unsigned(p.x)<MAP_CELL_W*CELL_LEPTON && unsigned(p.y)<MAP_CELL_H*CELL_LEPTON &&
        p.z>=-32767 && p.z<=32767 && Map.Is_Valid(Coord(p.x,p.y,p.z).As_Cell());
}
void EmitMotion(const YR_BEventV1& origin,const YR_BReplyV1& reply) noexcept {
    // Only explicitly submitted emitters on this update. Validate/copy
    // names by stable asset index before AnimClass can call back into a DLL.
    struct Row { YR_BPointV1 at; unsigned first,count; int single; };
    Row rows[32]{};
    std::vector<int> choices;
    try {
        for (unsigned i=0;i<reply.count;++i) {
            const auto& r=reply.emissions[i];
            auto& row=rows[i];
            row.at=r.position;
            if (!r.count || r.count>256 || !r.animations || !WorldPoint(r.position)) continue;
            if (r.count==1) {
                row.single=*r.animations;
                if (unsigned(row.single)<unsigned(AnimTypes.Count()) && AnimTypes[row.single]) row.count=1;
                continue;
            }
            if (!Scen || !Scen->RandomNumber.Valid_State() || Scen->RandomNumber.unknown_00) continue;
            row.first=unsigned(choices.size());
            for (unsigned j=0;j<r.count;++j) {
                const int index=r.animations[j];
                if (unsigned(index)>=unsigned(AnimTypes.Count()) || !AnimTypes[index]) break;
                choices.push_back(index);
            }
            if (choices.size()-row.first==r.count) row.count=r.count;
        }
    } catch (...) { return; }
    for (unsigned i=0;i<reply.count;++i) {
        const auto& row=rows[i];
        auto event=origin;
        event.stage=origin.stage==YR_B_TRAIL_PLAN ? YR_B_TRAIL_RESULT : YR_B_MOTION_RESULT;
        event.position=row.at;
        auto& out=event.data.emission;
        out={int(i),-1,0,YR_SIM_BAD_ARGUMENT};
        if (row.count) {
            const auto slot=row.count==1 ? 0 : Scen->RandomNumber(0,int(row.count)-1);
            out.animation=row.count==1 ? row.single : choices[row.first+slot];
            auto* type=AnimTypes[out.animation];
            auto* owner=House(origin.owner);
            out.status=YR_SIM_REJECTED;
            if (type && (owner || !origin.owner.generation) && (type->End>=0 || type->Get_Image_Data())) {
                const Coord at(row.at.x,row.at.y,row.at.z);
                if (auto* a=new AnimClass(type,at)) {
                    if (a->IsInLimbo) a->Release();
                    else {
                        a->Owner=owner;
                        out.created=a->Fetch_ID();
                        out.status=YR_SIM_SAMPLED;
                    }
                }
            }
        }
        if (Enabled(event.stage)) Reduce(event,0,0);
    }
}
int32_t __cdecl SetFirerOwner(uint64_t token,const YR_ObjectRefV1* key,const YR_BHouseV1* owner) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!key || key->kind!=YR_REF_BULLET) return YR_SIM_BAD_ARGUMENT;
    auto* p=const_cast<BulletClass*>(static_cast<const BulletClass*>(References::Resolve(*key)));
    if (!p || !p->IsActive || p->IsInLimbo) return YR_SIM_EXPIRED;
    if (owner && !(owner->slot==-1 && owner->id==-1 &&
        YR::Common::Scenario().Accepts(owner->generation)) && !House(*owner)) return YR_SIM_EXPIRED;
    p->FiringOwnerSlot=owner ? owner->slot : -2;
    p->FiringOwnerID=owner ? owner->id : -1;
    return 1;
}
int32_t __cdecl Projectile(const YR_ObjectRefV1* key,YR_BEventV1* out) noexcept {
    if (!key || key->kind!=YR_REF_BULLET || !out || out->struct_size<sizeof(*out)) return 0;
    auto* p=static_cast<const BulletClass*>(References::Resolve(*key));
    if (!p || !p->Class || !p->IsActive || p->IsInLimbo) return 0;
    auto* actor=p->Firing_Unit();
    auto e=Native(YR_B_PATH,0,p->Firing_Owner(),actor,p->TarCom);
    e.instance=p->Fetch_ID();
    e.type_index=p->Class->Fetch_ID();
    e.kind=YR_B_PROJECTILE;
    e.position={p->PositionCoord.X,p->PositionCoord.Y,p->PositionCoord.Z};
    e.data.path={{p->SourceCoords.X,p->SourceCoords.Y,p->SourceCoords.Z},
        {p->TargetCoords.X,p->TargetCoords.Y,p->TargetCoords.Z},p->Velocity.X,p->Velocity.Y,p->Velocity.Z,
        p->Range,p->Strength,p->MaxSpeed};
    *out=e;
    return 1;
}
#include "yrpp_b3_link.inc"
int32_t __cdecl Surface(uint64_t generation,YR_BPointV1 p,YR_BSurfaceV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !YR::Common::OnSimulationThread() ||
        !YR::Common::Scenario().Accepts(generation) || !WorldPoint(p)) return 0;
    const Coord pos(p.x,p.y,p.z);
    const auto& c=Map[pos];
    const int height=Map.Get_Height_GL(pos);
    *out={sizeof(*out),height,int(c.Land),c.Land==LAND_WATER,c.IsUnderBridge,
        height+(c.IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0),int(c.Overlay),c.OverlayData,Ref(c.Cell_Building())};
    return 1;
}
int32_t __cdecl Members(uint64_t generation,YR_BPointV1 p,int32_t deck,YR_BMemberV1* out,
    uint32_t capacity,uint32_t stride) noexcept {
    if (unsigned(deck)>1 || (capacity && (!out || stride<sizeof(*out))) || (!capacity && out))
        return YR_SIM_BAD_ARGUMENT;
    if (!YR::Common::OnSimulationThread() || !YR::Common::Scenario().Accepts(generation))
        return YR_SIM_EXPIRED;
    if (!WorldPoint(p)) return YR_SIM_BAD_ARGUMENT;
    const auto& tile=Map[Coord(p.x,p.y,p.z)];
    int count=0;
    // Enumerate only the requested native occupancy chain. A cached list
    // duplicates every move, bridge transition and foundation placement.
    for (auto* o=tile.Cell_Occupier(deck!=0);o;o=o->Next) {
        if (!o->Is_Techno() || !o->IsActive || o->IsInLimbo || o->Strength<=0) continue;
        auto* t=static_cast<TechnoClass*>(o);
        if (!t->TClass || !t->House) continue;
        const auto ref=Ref(t);
        if (!ref.registration) continue;
        if (unsigned(count)<capacity) {
            const YR_BMemberV1 row{ref,HouseKey(t->House),t->HeightAGL,t->In_Air(),
                t->Fetch_RTTI()==RTTI_BUILDING,t->TClass->ImmuneToRadiation || t->Has_Ability(ABILITY_RAD_IMMUNE)};
            std::memcpy(reinterpret_cast<unsigned char*>(out)+size_t(count)*stride,&row,sizeof(row));
        }
        ++count;
    }
    return count;
}
struct Birth;
thread_local const Birth* creating;
struct Birth {
    const Birth* previous;
    const BulletClass* child;
    YR_BParentV1 link;
    bool exact;
    Birth(const BulletClass* shot,const YR_BEventV1* event,int ordinal,const YR_BPayloadV1& command) noexcept :
        previous(creating),child(shot),link{sizeof(link),event ? event->instance : -1,
            event ? event->kind : 0,ordinal,command.destination},exact(command.action==YR_B_SPAWN_POINT)
    { creating=this; }
    ~Birth() { creating=previous; }
};
int32_t __cdecl Parent(int child,YR_BParentV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !creating || !InCallback() ||
        creating->child->Fetch_ID()!=child) return 0;
    *out=creating->link;
    return 1;
}
int DetonateResolved(const YR_BPayloadV1*,TechnoClass*,AbstractClass*,const BulletTypeClass*,
    const WarheadTypeClass*,WeaponTypeClass*) noexcept;
int32_t __cdecl DetonateNow(uint64_t token,const YR_BPayloadV1* in,int32_t projectile,int32_t current) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!in || in->struct_size<sizeof(*in) || in->action!=YR_B_SPLASH ||
        unsigned(current)>1 || (current && in->target.registration) || !in->source.registration ||
        unsigned(in->index)>=unsigned(Warheads.Count()) || unsigned(projectile)>=unsigned(BulletTypes.Count()) ||
        !WorldPoint(in->position) || in->damage==INT32_MIN) return YR_SIM_BAD_ARGUMENT;
    auto* actor=Live(&in->source);
    if (!actor || !actor->House || !actor->IsActive || actor->IsInLimbo || actor->Strength<=0 ||
        actor->DestructionSettled || (in->owner.generation && House(in->owner)!=actor->House))
        return YR_SIM_EXPIRED;
    AbstractClass* target=current ? actor->TarCom : Live(&in->target);
    if (in->target.registration && !target) return YR_SIM_EXPIRED;
    const auto* type=BulletTypes[projectile];
    const auto* wh=Warheads[in->index];
    return DetonateResolved(in,actor,target,type,wh,nullptr);
}
// A resolved native child can carry shield changes even when a public command
// cannot reenter the SDK. Restore the outer warhead on all exits.
struct ShieldBurst {
    inline static thread_local const ShieldBurst* current{};
    const ShieldBurst* enclosing=current;
    const WarheadTypeClass* previous=Shield::burstWarhead;
    const WeaponTypeClass* weapon;
    int firer;
    const TechnoClass* passenger=nullptr;
    explicit ShieldBurst(const WarheadTypeClass* wh,const WeaponTypeClass* w=nullptr,const TechnoClass* actor=nullptr)
        : weapon(w),firer(actor ? actor->Fetch_ID() : 0) {
        Shield::burstWarhead=wh;
        current=this;
    }
    ~ShieldBurst() {Shield::burstWarhead=previous;current=enclosing;}
    static bool CanEmit(const TechnoClass& unit,const WeaponTypeClass* w) {
        if (!ReadOnlyScope::Active()) return true;
        if (!current || InCallback()) return false;
        // Only when a nested break emits a weapon. The synchronous call
        // chain distinguishes A -> B from feedback A -> B -> A without
        // allocating a registry or blocking a different carrier's weapon.
        const int id=unit.Fetch_ID();
        for (auto* it=current;it;it=it->enclosing)
            if (it->weapon==w && it->firer==id) return false;
        return true;
    }
};
// Engine-owned, already resolved payloads use native Bullet_Explodes(true).
// Keep the capability restrictions on untrusted public SDK calls below.
int NativeBurst(const YR_BPayloadV1* in,TechnoClass* actor,AbstractClass* target,
    const BulletTypeClass* type,const WarheadTypeClass* wh,WeaponTypeClass* weapon,bool bright) noexcept {
    if (!type || !wh) return YR_SIM_REJECTED;
    const ShieldBurst burst(wh,weapon,actor);
    ReadOnlyScope guard;
    const Coord point(in->position.x,in->position.y,in->position.z);
    auto* shot=Create_Bullet(type,target,actor,in->damage,wh,100,bright);
    if (!shot) return YR_SIM_REJECTED;
    shot->FiringOwnerSlot=actor ? actor->House->HeapID : in->owner.slot;
    shot->FiringOwnerID=actor ? actor->House->Fetch_ID() : in->owner.id;
    shot->Set_Weapon_Type(weapon);
    shot->SourceCoords=point;
    shot->PositionCoord=point;
    shot->TargetCoords=target ? target->As_Coord() : point;
    // Never unlimbo or enqueue. The factory reference spans the callbacks,
    // including when the blast removes the firer or changes ownership.
    shot->Bullet_Explodes(true);
    shot->Release();
    return YR_SIM_SAMPLED;
}
int DetonateResolved(const YR_BPayloadV1* in,TechnoClass* actor,AbstractClass* target,
    const BulletTypeClass* type,const WarheadTypeClass* wh,WeaponTypeClass* weapon) noexcept {
    if (!type || !wh || type->Cluster!=1 || type->IsAirburst || type->Splits || type->ShrapnelWeapon)
        return YR_SIM_REJECTED;
    return NativeBurst(in,actor,target,type,wh,weapon,wh->IsBright);
}
int32_t __cdecl FieldHit(uint64_t token,const YR_BFieldHitV1* in,int32_t* result) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!in || in->struct_size<sizeof(*in) || !result || unsigned(in->deck)>1 ||
        !in->damage || in->damage==INT32_MIN || !WorldPoint(in->tile) ||
        unsigned(in->warhead)>=unsigned(Warheads.Count()) || !Warheads[in->warhead] ||
        (in->action==YR_B_FULL_WARHEAD ? unsigned(in->projectile)>=unsigned(BulletTypes.Count()) :
            (in->action!=YR_B_DIRECT && in->action!=YR_B_SPLASH) || in->projectile!=-1))
        return YR_SIM_BAD_ARGUMENT;
    const bool neutral=in->owner.slot==-1 && in->owner.id==-1;
    if (neutral && in->source.registration) return YR_SIM_BAD_ARGUMENT;
    auto* owner=House(in->owner);
    if ((!neutral && !owner) || !YR::Common::Scenario().Accepts(in->owner.generation) ||
        (in->source.registration && in->source.generation!=in->owner.generation)) return YR_SIM_EXPIRED;
    auto* t=Live(&in->target);
    if (!t || !t->TClass || !t->House || t->House!=House(in->expected) || !t->IsActive ||
        t->IsInLimbo || t->DestructionSettled || t->Strength<=0) return YR_SIM_EXPIRED;
    if (t->In_Air() || t->TClass->ImmuneToRadiation || t->Has_Ability(ABILITY_RAD_IMMUNE) ||
        (t->Is_Foot() && (static_cast<FootClass*>(t)->IsInTransport ||
            static_cast<FootClass*>(t)->IsSinking))) return YR_SIM_REJECTED;
    // A callback can move a target between sampling and settlement.
    // Check just this tile's chain, not the building's anchor cell.
    const auto& tile=Map[Coord(in->tile.x,in->tile.y,in->tile.z)];
    auto* member=tile.Cell_Occupier(in->deck!=0);
    while (member && member!=t) member=member->Next;
    if (!member) return YR_SIM_EXPIRED;
    auto* a=in->source.registration ? Live(&in->source) : nullptr;
    if (a && (a->House!=owner || !a->IsActive || a->IsInLimbo || a->Strength<=0 ||
        a->DestructionSettled)) a=nullptr;
    const auto* wh=Warheads[in->warhead];
    const Coord point=t->As_Coord();
    int amount=in->damage;
    if (in->action==YR_B_FULL_WARHEAD) {
        YR_BPayloadV1 blast{};
        blast.position={point.X,point.Y,point.Z};
        blast.damage=amount;
        blast.owner=in->owner;
        if (neutral) blast.owner.slot=-2;
        const auto status=DetonateResolved(&blast,a,t,BulletTypes[in->projectile],wh,nullptr);
        if (status==YR_SIM_SAMPLED) *result=0;
        return status;
    }
    ReadOnlyScope guard;
    const ShieldBurst burst(wh);
    if (in->action==YR_B_DIRECT) *result=int(t->Take_Damage(amount,0,wh,a,false,true,owner));
    else {
        Directional::Explosion intended(t);
        *result=Explosion_Damage(point,amount,a,wh,true,owner);
    }
    return YR_SIM_SAMPLED;
}
// Commit only against this hit's original recipient. An earlier action in
// the same batch may have captured, removed or replaced either participant.
int HitOrder(const YR_BPayloadV1& in,const YR_BEventV1& event,int32_t* result,
    TechnoClass* source,TechnoClass* victim,HouseClass* house) noexcept {
    *result=0;
    if ((event.kind!=YR_B_BEFORE_HIT && event.kind!=YR_B_HIT_ORDERS) || in.distance ||
        unsigned(in.index)>unsigned(in.action==YR_B_ORDER_SELL)) return YR_SIM_BAD_ARGUMENT;
    auto* owner=House(event.data.trigger_plan.victim_owner);
    if (!victim || victim!=Live(&event.target) || !owner || victim->House!=owner ||
        !YR::Common::Orders::CanOrder(*victim) || victim->DestructionSettled ||
        (source && (source!=Live(&event.actor) || !YR::Common::Orders::CanOrder(*source) ||
            source->House!=house || house!=House(event.owner)))) return YR_SIM_EXPIRED;
    if (victim->CurrentMission==MISSION_CONSTRUCTION || victim->CurrentMission==MISSION_DECONSTRUCTION ||
        victim->MissionQueue==MISSION_CONSTRUCTION || victim->MissionQueue==MISSION_DECONSTRUCTION)
        return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    if (in.action==YR_B_ORDER_ATTACK) {
        if (!source || source==victim || victim->DriverKilled ||
            !YR::Common::Orders::Accepts(*victim,MISSION_ATTACK)) return YR_SIM_REJECTED;
        if (victim->CurrentMission!=MISSION_ATTACK || victim->TarCom!=source)
            victim->Override_Mission(MISSION_ATTACK,source,nullptr);
        if (Live(&in.target)!=victim || Live(&in.source)!=source ||
            victim->House!=owner || source->House!=house) return YR_SIM_EXPIRED;
        if (victim->CurrentMission!=MISSION_ATTACK || victim->TarCom!=source) return YR_SIM_REJECTED;
    } else {
        if (victim->Fetch_RTTI()!=RTTI_BUILDING) return YR_SIM_REJECTED;
        auto& site=static_cast<BuildingClass&>(*victim);
        const auto* type=site.Class;
        if (!type || !site.HasBuildupData || site.IsGoingToBlow || site.BeforeRaid>=0 ||
            type->Fort.Intact.Enabled() || site.IsBeingDrained() || site.BState==BSTATE_CONSTRUCTION ||
            (type->IsFirestormWall && owner->FirestormDefenseActivated)) return YR_SIM_REJECTED;
        const bool pack=in.action==YR_B_ORDER_PACK;
        AbstractClass* destination=nullptr;
        if (pack) {
            if (!type->UndeploysInto || site.UpgradeLevel || (type->IsConstructionYard &&
                (!Session.Options.MCVRedeploy || (Session.Type==GAME_NORMAL && !MapRules::Active()) ||
                (site.MindControlledBy && !TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV)))))
                return YR_SIM_REJECTED;
            if (!WorldPoint(in.destination)) return YR_SIM_BAD_ARGUMENT;
            const Cell cell=Coord(in.destination.x,in.destination.y,in.destination.z).As_Cell();
            if (!Map.In_Local_Radar(cell)) return YR_SIM_REJECTED;
            destination=&Map[cell];
        } else if (!in.index && (!site.Can_Demolish() || (site.IsStrange() && !site.Class->CanSellUndeploy()) || !site.IsAllowedToSell))
            return YR_SIM_REJECTED;
        // Sell_Back with buildup data commits synchronously. Only the native
        // mission and archive cell survive this call, including through saves.
        auto* previous=site.ArchiveTarget;
        site.ArchiveTarget=destination;
        {
            struct Mute {
                bool previous=DAT_008464AC;
                Mute() { DAT_008464AC=false; }
                ~Mute() { DAT_008464AC=previous; }
            } mute;
            site.Sell_Back(1);
        }
        if (Live(&in.target)!=victim || site.House!=owner) return YR_SIM_EXPIRED;
        if (site.CurrentMission!=MISSION_DECONSTRUCTION) {
            if (site.ArchiveTarget==destination) site.ArchiveTarget=previous;
            return YR_SIM_REJECTED;
        }
        if (pack) site.Status=MapActions::PackInitial;
        else if (site.Class && site.Class->UndeploysInto && !site.UpgradeLevel)
            site.Status=MapActions::SaleInitial;
    }
    *result=1;
    return YR_SIM_SAMPLED;
}
// Use the owner's existing building order only when a provider actually
// requests a blast. A global provider cache would need to duplicate range,
// upgrade, power and capture maintenance even for games without this rule.
bool LaunchSite(const BuildingClass& site,const SuperClass& sw,Cell cell) noexcept {
    if (site.House!=sw.House || !site.Class || !site.IsActive || site.IsInLimbo || site.Strength<=0 ||
        site.DestructionSettled || site.IsBeingWarpedOut() || !site.IsPowerOnline() ||
        !AresSW::Provides(site,sw.Class->HeapID)) return false;
    const auto& cfg=sw.Class->SW;
    const auto center=site.Center_Coord().As_Cell();
    const double dx=center.X-cell.X,dy=center.Y-cell.Y,d2=dx*dx+dy*dy;
    return (cfg.MinRange<=0 || d2>=cfg.MinRange*cfg.MinRange) &&
        (cfg.MaxRange<0 || d2<=cfg.MaxRange*cfg.MaxRange);
}
YR_TechnoRefV1 LaunchSource(const SuperClass& sw,Cell cell) noexcept {
    const auto& sites=sw.House->Buildings;
    for (int i=0;i<sites.Count();++i)
        if (sites[i] && LaunchSite(*sites[i],sw,cell)) return Ref(sites[i]);
    return {};
}
void ImpactNotice(const YR_BEventV1& input,int slot,int amount,bool strike) noexcept {
    if (!amount || !Enabled(YR_B_NOTICE) || !PlayerPtr || ScenarioInit) return;
    auto* owner=House(input.owner);
    if (!owner || unsigned(slot)>=unsigned(owner->SuperWeapon.Count())) return;
    auto* sw=owner->SuperWeapon[slot];
    if (!sw || sw->House!=owner || !sw->Class || !owner->Class || sw->Class->HeapID!=slot) return;
    auto e=Native(YR_B_NOTICE,0,owner);
    e.kind=YR_B_IMPACT_NOTICE;
    e.instance=sw->Fetch_ID();
    e.type_index=slot;
    e.original=amount;
    e.position=input.position;
    const int relation=owner->Is_Player_Control() ? YR_B_SELF :
        owner->Is_Ally(PlayerPtr) ? YR_B_ALLY : YR_B_ENEMY;
    e.data.notice={HouseKey(PlayerPtr),relation,int(owner->Class->Side),int(Session.MultiplayerObserver),
        int(strike),sw->Class->Name()};
    const auto r=Decide(e);
    if (r.value!=1 || !r.notice || !r.notice->text[0] || r.count>0xffffff ||
        r.dx < -4096 || r.dx>4096 || r.dy < -4096 || r.dy>4096) return;
    wchar_t text[128];
    static_assert(sizeof(text)==sizeof(r.notice->text));
    std::memcpy(text,r.notice->text,sizeof(text));
    AresBounty::ResourceAt(Coord(e.position.x,e.position.y,e.position.z),text,r.count,r.dx,r.dy);
}
int LaunchFromImpact(const YR_BPayloadV1& row,const YR_BEventV1& event,int32_t* result) noexcept {
    *result=0;
    if (event.kind!=YR_B_AFTER_IMPACT || row.target.registration || row.source.registration ||
        row.owner.generation || unsigned(row.distance)>3 || !WorldPoint(event.position))
        return YR_SIM_BAD_ARGUMENT;
    auto* h=House(event.owner);
    if (!h || h->IsDefeated || unsigned(row.index)>=unsigned(h->SuperWeapon.Count())) return YR_SIM_EXPIRED;
    auto* sw=h->SuperWeapon[row.index];
    if (!sw || !sw->Class || sw->House!=h || sw->Class->HeapID!=row.index) return YR_B_SW_ABSENT;
    const auto cell=Coord(event.position.x,event.position.y,event.position.z).As_Cell();
    const bool strike=row.action==YR_B_IMPACT_STRIKE;
    if (strike && !AresSW::Affordable(*sw)) return YR_B_SW_COST;
    const int amount=sw->Class->SW.Amount;
    YR_BSuperV1 state{sizeof(state)};
    const int rc=RunSuper(event.owner,row.index,strike ? YR_B_SW_STRIKE : YR_B_SW_FIRE,
        row.distance,cell.X,cell.Y,&state);
    if (rc!=1) return rc;
    ImpactNotice(event,row.index,amount,strike);
    *result=1;
    return YR_SIM_SAMPLED;
}
int ApplyPayload(const YR_BPayloadV1* in,int32_t* result,const YR_BEventV1* event=nullptr,int ordinal=-1) noexcept {
    if (!in || in->struct_size<sizeof(*in) || !result || in->distance<0 || in->damage==INT32_MIN ||
        in->action<YR_B_DIRECT || in->action>YR_B_RESET_GATTLING ||
        (in->action>YR_B_SPAWN_POINT && (!event || event->stage!=YR_B_TRIGGER_PLAN)) ||
        (in->action==YR_B_SPAWN_POINT && in->target.registration)) return YR_SIM_BAD_ARGUMENT;
    auto* a=Live(&in->source);
    auto* t=Live(&in->target);
    const bool spawn=in->action==YR_B_SPAWN_SHOT || in->action==YR_B_SPAWN_POINT;
    const bool unowned=(spawn || in->action>YR_B_SPAWN_POINT) && in->owner.slot==-2 && in->owner.id==-1 &&
        YR::Common::Scenario().Accepts(in->owner.generation);
    auto* h=in->owner.generation ? House(in->owner) : a ? a->House : nullptr;
    if ((!a && in->source.registration) || (!t && in->target.registration) ||
        (!h && in->owner.generation && !unowned)) return YR_SIM_EXPIRED;
    const int index=in->index;
    if (in->action==YR_B_RESET_GATTLING) {
        *result=0;
        if (event->kind!=YR_B_AFTER_SHOT || in->target.registration || index || in->damage ||
            in->distance || !in->owner.generation) return YR_SIM_BAD_ARGUMENT;
        if (!a || a!=Live(&event->actor) || !h || a->House!=h || h!=House(event->owner) ||
            !YR::Common::Orders::CanOrder(*a)) return YR_SIM_EXPIRED;
        if (!a->TClass->IsGattling) return YR_SIM_REJECTED;
        ReadOnlyScope guard;
        a->CurrentGattlingStage=0;
        a->GattlingRateDown(0);
        *result=1;
        return YR_SIM_SAMPLED;
    }
    if (in->action>=YR_B_IMPACT_FIRE) return LaunchFromImpact(*in,*event,result);
    if (in->action>=YR_B_ORDER_ATTACK) return HitOrder(*in,*event,result,a,t,h);
    if (in->action>YR_B_SPAWN_POINT) {
        if ((!a && !h && !unowned) || (a && (!h || h!=a->House || !a->IsActive ||
            a->IsInLimbo || a->Strength<=0 || a->DestructionSettled)) ||
            (t && (!t->IsActive || t->IsInLimbo || t->Strength<=0 || t->DestructionSettled)))
            return YR_SIM_EXPIRED;
        if (!WorldPoint(in->position)) return YR_SIM_BAD_ARGUMENT;
        if (in->action==YR_B_FULL_WEAPON) {
            if (in->distance || unsigned(index)>=unsigned(Weapons.Count())) return YR_SIM_BAD_ARGUMENT;
            auto* w=Weapons[index];
            return w ? DetonateResolved(in,a,t,w->Bullet,w->WarheadPtr,w) : YR_SIM_REJECTED;
        }
        if (unsigned(index)>=unsigned(Warheads.Count()) ||
            unsigned(in->distance)>=unsigned(BulletTypes.Count())) return YR_SIM_BAD_ARGUMENT;
        return DetonateResolved(in,a,t,BulletTypes[in->distance],Warheads[index],nullptr);
    }
    ReadOnlyScope guard;
    if (spawn) {
        if (unsigned(index)>=unsigned(Weapons.Count()) || !WorldPoint(in->position) ||
            (!t && !WorldPoint(in->destination)) || !(std::abs(in->vx)<=32767) ||
            !(std::abs(in->vy)<=32767) || !(std::abs(in->vz)<=32767)) return YR_SIM_BAD_ARGUMENT;
        auto* w=Weapons[index];
        if (!w || !w->Bullet || !w->WarheadPtr) return YR_SIM_REJECTED;
        AbstractClass* target=t;
        if (!target) target=&Map[Coord(in->destination.x,in->destination.y,in->destination.z)];
        auto* shot=Create_Bullet(w->Bullet,target,a,in->damage,w->WarheadPtr,w->MaxSpeed,w->IsBright);
        if (!shot) return YR_SIM_REJECTED;
        const auto id=shot->Fetch_ID();
        if (in->owner.generation) {
            shot->FiringOwnerSlot=in->owner.slot;
            shot->FiringOwnerID=in->owner.id;
        }
        shot->Set_Weapon_Type(w);
        TVelocity3D<double> velocity;
        velocity.X=in->vx; velocity.Y=in->vy; velocity.Z=in->vz;
        const Birth birth(shot,event,ordinal,*in);
        if (!shot->Unlimbo(Coord(in->position.x,in->position.y,in->position.z),velocity)) {
            shot->Release();
            return YR_SIM_REJECTED;
        }
        if (Enabled(YR_B_SECONDARY)) SecondaryEffects(*shot,YR_B_PAYLOAD_CHILD);
        *result=id;
    } else {
        if (unsigned(index)>=unsigned(Warheads.Count()) || !Warheads[index]) return YR_SIM_BAD_ARGUMENT;
        int amount=in->damage;
        const ShieldBurst burst(Warheads[index]);
        if (in->action==YR_B_DIRECT) {
            if (!t) return YR_SIM_EXPIRED;
            *result=int(t->Take_Damage(amount,in->distance,Warheads[index],a,false,false,h));
        } else {
            if (!WorldPoint(in->position)) return YR_SIM_BAD_ARGUMENT;
            Directional::Explosion intended(t);
            *result=Explosion_Damage(Coord(in->position.x,in->position.y,in->position.z),amount,a,Warheads[index],true,h);
        }
    }
    return YR_SIM_SAMPLED;
}
}

const WarheadTypeClass* ReactionWarhead(const char* name) noexcept {
    if (!name || !*name) return Rule ? Rule->C4Warhead : nullptr;
    const int i=Asset(YR::Common::Scenario().generation,YR_TYPE_WARHEAD,name,-1);
    return unsigned(i)<unsigned(Warheads.Count()) ? Warheads[i] : nullptr;
}
WeaponTypeClass* ReactionWeapon(const char* name) noexcept {
    if (!name || !*name) return nullptr;
    const int i=Asset(YR::Common::Scenario().generation,YR_TYPE_WEAPON,name,-1);
    return unsigned(i)<unsigned(Weapons.Count()) ? Weapons[i] : nullptr;
}
bool ReactionBurst(TechnoClass& target,TechnoClass* firer,HouseClass* owner,int amount,
                   const WarheadTypeClass& wh,WeaponTypeClass* weapon,const YR_BPointV1* expiryPosition) noexcept {
    if ((firer && !firer->House) || amount==INT_MIN) return false;
    YR_BPayloadV1 row{};
    // Expiry uses the batch's original position, including for a dying holder.
    if (expiryPosition) row.position=*expiryPosition;
    else {
        if (!target.IsActive || (target.IsInLimbo && !(firer==&target && PassengerHit(target))) ||
            target.Strength<=0 || target.DestructionSettled) return false;
        const auto at=target.As_Coord();
        row.position={at.X,at.Y,at.Z};
    }
    if (owner) row.owner={owner->Fetch_Heap_ID(),owner->Fetch_ID(),YR::Common::Scenario().generation};
    else row.owner.slot=-1;
    row.damage=amount;
    if (!WorldPoint(row.position)) return false;
    auto* projectile=weapon ? weapon->Bullet : nullptr;
    if (!weapon) {
        const int i=PrepareDefaultProjectile();
        if (unsigned(i)>=unsigned(BulletTypes.Count())) return false;
        projectile=BulletTypes[i];
    }
    return NativeBurst(&row,firer,&target,projectile,&wh,weapon,
        weapon ? weapon->IsBright : wh.IsBright)==YR_SIM_SAMPLED;
}
bool RegisteredShieldWeapon(const char* name) noexcept {
    // Read<false> during map binding or load. Use the native catalog before
    // Ready, without granting extensions access to live simulation objects.
    if (!name || !*name || strnlen(name,96)>=96) return false;
    try {
        const int i=AssetOrdinal(assets[YR_TYPE_WEAPON],Weapons,YR::Common::Scenario().generation,
                                 YR_TYPE_WEAPON,name,-1);
        return unsigned(i)<unsigned(Weapons.Count()) && Weapons[i] && !_stricmp(Weapons[i]->Name(),name);
    } catch (...) { return false; }
}
bool PassengerHit(const TechnoClass& u) noexcept {
    return ShieldBurst::current && ShieldBurst::current->passenger==&u;
}
bool EmitShieldWeapon(TechnoClass& u,const char* name) noexcept {
    if ((ReadOnlyScope::Active() && !ShieldBurst::current) || !u.House || !u.IsActive || (u.IsInLimbo && !PassengerHit(u)) || u.Strength<=0 ||
        u.DestructionSettled || !name || !*name) return false;
    const int index=Asset(YR::Common::Scenario().generation,YR_TYPE_WEAPON,name,-1);
    if (unsigned(index)>=unsigned(Weapons.Count())) return false;
    auto* w=Weapons[index];
    if (!w || _stricmp(w->Name(),name) || w->Attack==INT_MIN) return false;
    if (!w->WarheadPtr || !ShieldBurst::CanEmit(u,w)) return false;
    return ReactionBurst(u,&u,*u.House,w->Attack,*w->WarheadPtr,w);
}
bool PointDestination(const BulletClass& shot,YR_BPointV1& out) noexcept {
    if (!creating || creating->child!=&shot || !creating->exact) return false;
    out=creating->link.destination;
    return true;
}
namespace {
int32_t __cdecl Payload(uint64_t token,const YR_BPayloadV1* in,int32_t* result) noexcept {
    return SimulationBridge::Authorized(token) ? ApplyPayload(in,result) : YR_SIM_DENIED;
}
int32_t __cdecl Sight(uint64_t token,YR_BHouseV1 key,uint32_t mode,int x,int y,int radius) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    auto* h=House(key);
    if (!h || h->IsDefeated) return YR_SIM_EXPIRED;
    ReadOnlyScope guard;
    if (mode==YR_B_MAP_REVEAL) Map.Reveal_The_Map(h);
    else if (mode==YR_B_MAP_RESHROUD) Map.Reshroud(h);
    else {
        if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || unsigned(radius)>40 ||
            !Map.Is_Valid(Cell(x,y))) return YR_SIM_BAD_ARGUMENT;
        if (mode==YR_B_MAP_SIGHT || mode==YR_B_MAP_REDUCE) {
            Coord center=Cell(x,y).As_Coord();
            Map.RevealArea2(&center,radius,h,false,false,false,true,mode==YR_B_MAP_SIGHT);
        }
        else if (mode==YR_B_MAP_CELL) return Map.RevealFogShroud(Cell(x,y),h,true) ? 1 : YR_SIM_REJECTED;
        else return YR_SIM_BAD_ARGUMENT;
    }
    return YR_SIM_SAMPLED;
}
}

namespace {
int32_t __cdecl AttachmentState(const YR_ObjectRefV1* ref,YR_BAttachmentStateV1* out) noexcept {
    if (!ref || !out || out->struct_size<sizeof(*out)) return 0;
    const auto* obj=References::Resolve(*ref);
    if (!obj) return 0;
    YR_BAttachmentStateV1 result{sizeof(result)};
    const auto point=obj->PositionCoord;
    result.position={point.X,point.Y,point.Z};
    const char* name=nullptr;
    const ParticleSystemClass* system=nullptr;
    if (ref->kind==YR_REF_SYSTEM) {
        system=static_cast<const ParticleSystemClass*>(obj);
        if (!system->Class) return 0;
        name=system->Class->Name();
        result.remaining=system->Lifetime;
        result.retiring=system->IsMarkedForDeletion;
    } else if (ref->kind==YR_REF_PARTICLE) {
        const auto* particle=static_cast<const ParticleClass*>(obj);
        if (!particle->Class) return 0;
        name=particle->Class->Name();
        system=particle->System;
        result.remaining=particle->RemainingEC;
        result.stage=particle->StateAI;
        result.retiring=particle->IsToDie;
        const auto p=particle->FireTarget;
        result.destination={p.X,p.Y,p.Z};
        if (system) {
            result.parent_kind=YR_REF_SYSTEM;
            result.parent_id=system->Fetch_ID();
        }
    } else if (ref->kind==YR_REF_ANIM) {
        const auto* anim=static_cast<const AnimClass*>(obj);
        if (!anim->Type) return 0;
        name=anim->Type->Name();
        result.owner=HouseKey(anim->Owner);
        result.source=Ref(anim->OwnerObject);
        result.target=Ref(anim->AnimationInvoker);
        result.stage=anim->Animation.Fetch_Stage();
        result.remaining=anim->RemainingIterations;
        result.retiring=anim->TimeToDie;
        const ObjectClass* parent=anim->OwnerObject;
        if (!parent) parent=anim->AttachedBullet;
        if (parent && !parent->Is_Techno()) {
            switch (parent->Fetch_RTTI()) {
            case RTTI_ANIM: result.parent_kind=YR_REF_ANIM; break;
            case RTTI_BULLET: result.parent_kind=YR_REF_BULLET; break;
            case RTTI_TERRAIN: result.parent_kind=YR_REF_TERRAIN; break;
            case RTTI_PARTICLE: result.parent_kind=YR_REF_PARTICLE; break;
            case RTTI_PARTICLESYSTEM: result.parent_kind=YR_REF_SYSTEM; break;
            }
            if (result.parent_kind) result.parent_id=parent->Fetch_ID();
        }
    } else return 0;
    if (system) {
        result.source=Ref(system->Source_Object());
        result.target=Ref(system->Target_Object());
        result.owner=HouseKey(system->OwnerHouse);
        if (ref->kind==YR_REF_SYSTEM) {
            const auto* source=system->Source_Object();
            if (source && (source->Fetch_RTTI()==RTTI_ANIM || source->Fetch_RTTI()==RTTI_BULLET)) {
                result.parent_kind=source->Fetch_RTTI()==RTTI_ANIM ? YR_REF_ANIM : YR_REF_BULLET;
                result.parent_id=source->Fetch_ID();
            }
        }
        if (ref->kind==YR_REF_SYSTEM && system->Target_Object()) {
            auto p=system->Target_Object()->Center_Coord();
            result.destination={p.X,p.Y,p.Z};
        }
    }
    if (!name || strnlen(name,sizeof(result.type_name))>=sizeof(result.type_name)) return 0;
    std::memcpy(result.type_name,name,std::strlen(name)+1);
    *out=result;
    return 1;
}
int32_t __cdecl Attachment(uint64_t token,const YR_BAttachmentV1* request,int32_t* id) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!request || request->struct_size<sizeof(*request) || !id) return YR_SIM_BAD_ARGUMENT;
    const auto& r=*request;
    auto* h=House(r.owner);
    auto* source=Live(&r.source);
    auto* target=Live(&r.target);
    auto* parent=r.parent ? const_cast<ObjectClass*>(References::Resolve(*r.parent)) : nullptr;
    if ((!source && r.source.registration) || (!target && r.target.registration) ||
        (r.parent && !parent) || (!h && r.owner.generation)) return YR_SIM_EXPIRED;
    if ((r.operation<=YR_B_NEW_ANIM || r.operation==YR_B_NEW_INVOKED_ANIM) && !WorldPoint(r.position)) return YR_SIM_BAD_ARGUMENT;
    ReadOnlyScope guard;
    const unsigned i=r.index;
    const Coord origin(r.position.x,r.position.y,r.position.z);
    ObjectClass* created=nullptr;
    switch (r.operation) {
    case YR_B_NEW_SYSTEM: {
        if (i>=unsigned(ParticleSystemTypes.Count()) || !ParticleSystemTypes[i] ||
            (!target && !WorldPoint(r.destination))) return YR_SIM_BAD_ARGUMENT;
        const Coord end(r.destination.x,r.destination.y,r.destination.z);
        auto* system=new ParticleSystemClass(ParticleSystemTypes[i],origin,target,source,end,h);
        if (system && system->IsInLimbo) { system->Release(); return YR_SIM_REJECTED; }
        created=system;
        break;
    }
    case YR_B_NEW_PARTICLE:
        if (!parent || parent->Fetch_RTTI()!=RTTI_PARTICLESYSTEM ||
            i>=unsigned(ParticleTypes.Count()) || !ParticleTypes[i]) return YR_SIM_BAD_ARGUMENT;
        if (static_cast<ParticleSystemClass*>(parent)->IsMarkedForDeletion) return YR_SIM_EXPIRED;
        created=static_cast<ParticleSystemClass*>(parent)->Spawn_Particle(ParticleTypes[i],origin);
        break;
    case YR_B_SET_INVOKER: {
        if (!parent || parent->Fetch_RTTI()!=RTTI_ANIM) return YR_SIM_BAD_ARGUMENT;
        auto* anim=static_cast<AnimClass*>(parent);
        if (anim->TimeToDie || anim->UnableToContinue) return YR_SIM_EXPIRED;
        BindInvoker(*anim,source);
        created=anim;
        break;
    }
    case YR_B_NEW_INVOKED_ANIM:
    case YR_B_NEW_ANIM: {
        if (i>=unsigned(AnimTypes.Count()) || !AnimTypes[i]) return YR_SIM_BAD_ARGUMENT;
        if (AnimTypes[i]->End<0 && !AnimTypes[i]->Get_Image_Data()) return YR_SIM_REJECTED;
        auto* anim=new AnimClass(AnimTypes[i],origin,0,1);
        if (!anim) return YR_SIM_REJECTED;
        if (anim->IsInLimbo) { anim->Release(); return YR_SIM_REJECTED; }
        if (r.operation==YR_B_NEW_INVOKED_ANIM && target) {
            auto* invoker=Live(&r.target);
            if (!invoker) { anim->Release(); return YR_SIM_EXPIRED; }
            BindInvoker(*anim,invoker);
        }
        if (h) anim->FUN_00424CA0(h);
        if (source) {
            auto* bound=Live(&r.source);
            if (!bound) { anim->Release(); return YR_SIM_EXPIRED; }
            anim->Attach_To(bound);
        }
        created=anim;
        break;
    }
    case YR_B_BIND_ANIM:
        if (!parent || parent->Fetch_RTTI()!=RTTI_ANIM) return YR_SIM_BAD_ARGUMENT;
        static_cast<AnimClass*>(parent)->Attach_To(source);
        created=parent;
        break;
    case YR_B_END_PARTICLE:
        if (!parent || parent->Fetch_RTTI()!=RTTI_PARTICLE) return YR_SIM_BAD_ARGUMENT;
        if (static_cast<ParticleClass*>(parent)->IsToDie) return YR_SIM_REJECTED;
        static_cast<ParticleClass*>(parent)->IsToDie=true;
        created=parent;
        break;
    case YR_B_END_SYSTEM:
        if (!parent || parent->Fetch_RTTI()!=RTTI_PARTICLESYSTEM) return YR_SIM_BAD_ARGUMENT;
        if (static_cast<ParticleSystemClass*>(parent)->IsMarkedForDeletion) return YR_SIM_REJECTED;
        static_cast<ParticleSystemClass*>(parent)->IsMarkedForDeletion=true;
        created=parent;
        break;
    default: return YR_SIM_BAD_ARGUMENT;
    }
    if (!created) return YR_SIM_REJECTED;
    *id=created->Fetch_ID();
    return YR_SIM_SAMPLED;
}
}

namespace {
int32_t __cdecl Layer(const YR_TechnoRefV1* key,int index,YR_BLayerV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !YR::Common::OnSimulationThread()) return 0;
    auto* unit=Live(key);
    return unit ? ReadBattleLayer(*unit,index,out) : 0;
}
int32_t __cdecl DetachFrom(uint64_t token,const YR_TechnoRefV1* target,const YR_BLayerFilterV1* f,
    int32_t filter,const char* const* ids,uint32_t count,int32_t* affected) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!f || f->struct_size<sizeof(*f) || !target || !ids || !count || count>YR_EFFECT_MAX_ITEMS ||
        unsigned(filter)>YR_EFFECT_GROUP || !affected || f->source_kind< -1 || f->source_kind>YR_B_ORIGIN_WARHEAD ||
        f->invoker_id< -1 || f->origin_id< -1 || f->house_id< -1) return YR_SIM_BAD_ARGUMENT;
    auto* t=Live(target);
    if (!t || !YR::Common::Scenario().Accepts(f->generation)) return YR_SIM_EXPIRED;
    // Preflight only the caller's bounded list, before any recreation or erase.
    for (unsigned i=0;i<count;++i)
        if (!ids[i] || !*ids[i] || strnlen(ids[i],64)>=64) return YR_SIM_BAD_ARGUMENT;
    ReadOnlyScope guard;
    const int n=CommandDetachFrom(*t,filter==YR_EFFECT_GROUP,ids,count,f);
    if (n<0) return YR_SIM_REJECTED;
    *affected=n;
    return 1;
}
int32_t __cdecl AttachFrom(uint64_t token,const YR_TechnoRefV1* target,YR_BHouseV1 owner,
    const YR_TechnoRefV1* invoker,const YR_BOriginV1* o,uint32_t flags,const YR_EffectItemV1* items,
    uint32_t count,int32_t* applied) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (flags>31 || (o && o->struct_size<sizeof(*o))) return YR_SIM_BAD_ARGUMENT;
    int id=0;
    const uint32_t kind=o ? o->kind : 0;
    const YR_TechnoRefV1* techno=nullptr;
    if (kind && kind<=YR_REF_TERRAIN) {
        if (!o->object || o->object->kind!=kind || !References::Resolve(*o->object)) return YR_SIM_EXPIRED;
        id=o->object->id;
    } else if (kind==YR_B_ORIGIN_TECHNO) techno=&o->techno;
    else if (kind==YR_B_ORIGIN_HOUSE) {
        if (!House(o->house)) return YR_SIM_EXPIRED;
        id=o->house.id;
    } else if (kind) {
        if (!YR::Common::Scenario().Accepts(o->generation)) return YR_SIM_EXPIRED;
        const unsigned i=o->index;
        if (kind==YR_B_ORIGIN_WEAPON && i<unsigned(Weapons.Count()) && Weapons[i]) id=Weapons[i]->Fetch_ID();
        else if (kind==YR_B_ORIGIN_WARHEAD && i<unsigned(Warheads.Count()) && Warheads[i]) id=Warheads[i]->Fetch_ID();
        else return YR_SIM_BAD_ARGUMENT;
    }
    if (id<0) return YR_SIM_EXPIRED;
    return AttachCore(token,target,owner,invoker,techno,(flags&YR_B_DELAY)!=0,(flags&YR_B_SKIP_UNKNOWN)!=0,
        items,count,applied,id,kind,flags);
}
}

// A committed super may only detonate at its cell or its original
// provider. It cannot issue secondary orders through this event.
int SuperPayload(YR_BPayloadV1 row,const YR_BEventV1& e,YR_TechnoRefV1 provider,int32_t* result,int ordinal) noexcept {
    const bool atSite=(row.action&YR_B_AT_PROVIDER)!=0;
    row.action&=~YR_B_AT_PROVIDER;
    if ((row.action!=YR_B_SPLASH && row.action!=YR_B_FULL_WARHEAD && row.action!=YR_B_FULL_WEAPON) ||
        row.source.registration || row.target.registration || row.owner.generation ||
        (row.action==YR_B_SPLASH && row.distance)) return YR_SIM_BAD_ARGUMENT;
    auto* h=House(e.owner);
    if (!h || h->IsDefeated || unsigned(e.type_index)>=unsigned(h->SuperWeapon.Count())) return YR_SIM_EXPIRED;
    auto* sw=h->SuperWeapon[e.type_index];
    if (!sw || sw->House!=h || !sw->Class || sw->Class->HeapID!=e.type_index ||
        sw->Fetch_ID()!=e.instance || !sw->Firing) return YR_SIM_EXPIRED;
    row.position=e.position;
    row.owner=e.owner;
    row.source=provider;
    if (provider.registration) {
        auto* site=Live(&provider);
        if (!site || site->Fetch_RTTI()!=RTTI_BUILDING || !LaunchSite(static_cast<BuildingClass&>(*site),
            *sw,Coord(e.position.x,e.position.y,e.position.z).As_Cell())) return YR_SIM_EXPIRED;
        if (atSite) {
            const auto point=site->Center_Coord();
            if (!Map.In_Radar(point.As_Cell())) return YR_SIM_REJECTED;
            row.position={point.X,point.Y,point.Z};
        }
    } else if (atSite) return YR_SIM_REJECTED;
    return ApplyPayload(&row,result,&e,ordinal);
}
// No general command token
// escapes to a callback. The registered decision is applied after read scope,
// independently of the module tick. Never recurse from an executing command.
static bool CommitBatch(const YR_BEventV1& event,const YR_BReplyV1& choice,BlastDraws* blast=nullptr) noexcept {
    if (!choice.count) return true;
    const bool volley=event.stage==YR_B_VOLLEY;
    const bool pulse=event.stage==YR_B_CELL_PULSE && event.kind==YR_B_ANIM_TICK &&
        choice.count>YR_B_MAX_ACTIONS; // negotiated per listener by Dispatch
    // Only the winning batch is visited, once for the immutable snapshot and
    // once for ordered execution, since an earlier hit can invalidate later refs.
    YR_BPayloadV1 local[YR_B_MAX_ACTIONS];
    std::unique_ptr<YR_BPayloadV1[]> extra;
    auto* pending=local;
    if (choice.count>YR_B_MAX_ACTIONS) {
        if (pulse ? choice.count>YR_B_MAX_PULSE : (!volley || choice.count>YR_B_MAX_VOLLEY))
            return false;
        extra.reset(new(std::nothrow) YR_BPayloadV1[choice.count]);
        if (!extra) return false;
        pending=extra.get();
    }
    for (unsigned i=0;i<choice.count;++i) {
        const auto& item=choice.actions[i];
        if (item.struct_size!=sizeof(item) || (pulse && item.action!=YR_B_DIRECT) || (volley &&
            item.action!=YR_B_SPAWN_SHOT && item.action!=YR_B_SPAWN_POINT)) return false;
        if (event.stage==YR_B_TRIGGER_PLAN && (event.data.trigger_plan.flags&YR_B_CRIT_ONLY) &&
            !(item.action&YR_B_CRITICAL) && item.action!=YR_B_CRIT_CONTEXT && item.action!=YR_B_CRIT_ANIM && item.action!=YR_B_CHANCE_ANIM)
            return false;
        if (event.stage==YR_B_TRIGGER_PLAN && (event.data.trigger_plan.flags&YR_B_CRIT_BEGIN) &&
            item.action!=YR_B_CRIT_CONTEXT && item.action!=YR_B_CHANCE_ANIM) return false;
        pending[i]=item;
    }
    const bool launch=event.stage==YR_B_TRIGGER_PLAN && event.kind==YR_B_AFTER_SUPER;
    bool accepted=false;
    YR_TechnoRefV1 provider{};
    if (launch) {
        auto* h=House(event.owner);
        if (!h || h->IsDefeated || unsigned(event.type_index)>=unsigned(h->SuperWeapon.Count())) return false;
        auto* sw=h->SuperWeapon[event.type_index];
        if (!sw || !sw->Class || sw->House!=h || sw->Fetch_ID()!=event.instance || !sw->Firing) return false;
        provider=LaunchSource(*sw,Coord(event.position.x,event.position.y,event.position.z).As_Cell());
    }
    const bool alreadyActive=blast && blast->chanceArt,alreadyCritical=blast && blast->critArt;
    for (unsigned i=0;i<choice.count;++i) {
        const auto& item=pending[i];
        if (item.action==YR_B_CRIT_CONTEXT) {
            if (!blast || !(event.data.trigger_plan.flags&YR_B_CRIT_BEGIN) || std::isnan(item.vx)) return false;
            if (i+1!=choice.count) return false;
            blast->critEnabled|=item.vx>0.;
            if (event.data.trigger_plan.flags&YR_B_PHASED_HIT) {
                blast->otherEffects|=(item.index&YR_B_CONTEXT_EFFECTS)!=0;
                blast->hitOrders|=(item.index&YR_B_CONTEXT_ORDERS)!=0;
                blast->traction|=(item.index&YR_B_CONTEXT_TRACTION)!=0;
            }
            continue;
        }
        if (item.action==YR_B_CRIT_ANIM || item.action==YR_B_CHANCE_ANIM) {
            if (!blast || event.stage!=YR_B_TRIGGER_PLAN || event.kind!=YR_B_BEFORE_HIT ||
                unsigned(item.distance)>choice.count-i || unsigned(item.damage)>2) return false;
            const bool active=item.action==YR_B_CHANCE_ANIM,perTarget=item.damage==1,band=item.damage==2;
            const unsigned size=item.distance>0 ? item.distance : 1;
            for (unsigned j=1;j<size;++j)
                if (pending[i+j].action!=item.action || pending[i+j].damage!=item.damage ||
                    pending[i+j].distance!=int(size-j)) return false;
            const unsigned first=i;
            i+=size-1;
            if (!perTarget && (active ? alreadyActive : alreadyCritical)) continue;
            if (!perTarget) (active ? blast->chanceArt : blast->critArt)=true;
            if (!active && !perTarget && blast->shot) {
                auto& shot=*blast->shot;
                if (shot.critCount+size>Directional::Shot::CritCapacity) return false;
                for (unsigned j=0;j<size;++j) {
                    shot.critAnimations[shot.critCount]=pending[first+j].index;
                    shot.critGroups[shot.critCount++]=band ? -pending[first+j].distance : pending[first+j].distance;
                }
                continue;
            }
            const auto damage=event.data.trigger_plan.damage;
            const unsigned selected=band ? (damage<0 ? size-1 : (std::min)(size-1,unsigned(damage)/25u)) :
                size>1 ? unsigned(Random_Pick(0,int(size)-1)) : 0u;
            const int slot=pending[first+selected].index;
            const auto pos=!perTarget && blast->positioned ? blast->center : event.position;
            auto* owner=House(event.owner);
            if (!WorldPoint(pos) || unsigned(slot)>=unsigned(AnimTypes.Count()) || !AnimTypes[slot]) continue;
            if (auto* anim=new AnimClass(AnimTypes[slot],Coord(pos.x,pos.y,pos.z))) {
                if (anim->IsInLimbo) anim->Release();
                else {anim->Owner=owner;BindInvoker(*anim,Live(&event.actor),owner);}
            }
            continue;
        }
        auto receipt=event;
        if (launch) receipt.actor=provider;
        const bool trigger=event.stage==YR_B_TRIGGER_PLAN;
        receipt.stage=trigger ? YR_B_TRIGGER_RESULT : YR_B_RECEIPT;
        if (trigger) {
            receipt.data.ordnance={};
            receipt.data.ordnance.weapon=event.data.trigger_plan.weapon;
            receipt.data.ordnance.warhead=event.data.trigger_plan.warhead;
            receipt.data.ordnance.damage=event.data.trigger_plan.damage;
        }
        auto& info=receipt.data.ordnance;
        info.ordinal=int(i);
        if (pending[i].action&YR_B_CRITICAL) {
            auto row=pending[i];row.action&=~YR_B_CRITICAL;
            if (!trigger || event.kind!=YR_B_BEFORE_HIT ||
                (row.action!=YR_B_DIRECT && row.action!=YR_B_SPLASH && row.action!=YR_B_FULL_WARHEAD) ||
                (CriticalApplyScope::current && CriticalApplyScope::current->depth>=32)) return false;
            CriticalApplyScope guard(event.data.trigger_plan.warhead);
            info.status=ApplyPayload(&row,&info.result,&event,int(i));
        } else info.status=launch ? SuperPayload(pending[i],event,provider,&info.result,int(i)) :
            ApplyPayload(&pending[i],&info.result,&event,int(i));
        if (launch && info.status==YR_SIM_SAMPLED) accepted=true;
        if (Enabled(receipt.stage)) Reduce(receipt);
    }
    // A standalone detonation must actually commit before a super can charge
    // the player. A stale provider or rejected payload isn't a successful shot.
    return !launch || accepted;
}

#include "yrpp_b_extra_warheads.inc"
static_assert(sizeof(YR_BEventV1{}.data.trigger_plan)<=sizeof(YR_BFlightV1));
static_assert(sizeof(YR_BCriticalPlanV1)<=sizeof(YR_BFlightV1));
using LegacyTriggerPlan=decltype(YR_BEventV1{}.data.trigger_plan);
static_assert(offsetof(YR_BCriticalPlanV1,firepower)==sizeof(LegacyTriggerPlan));
static_assert(offsetof(YR_BCriticalPlanV1,samples)==offsetof(LegacyTriggerPlan,samples) &&
    offsetof(YR_BCriticalPlanV1,victim_owner)==offsetof(LegacyTriggerPlan,victim_owner) &&
    offsetof(YR_BCriticalPlanV1,incoming)==offsetof(LegacyTriggerPlan,incoming));
bool Trigger(const YR_BEventV1& batch,const char* weapon,const char* warhead,YR_BHouseV1 victim,
    unsigned flags,BlastDraws* blast,int distance,int incoming) noexcept {
    if ((!Enabled(YR_B_TRIGGER_PLAN) && !Enabled(YR_B_EXTRA_WARHEADS)) || (ReadOnlyScope::Active() && !CriticalApplyScope::current && batch.kind!=YR_B_AFTER_SUPER) ||
        !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    auto e=batch;
    e.stage=YR_B_TRIGGER_PLAN;
    if (e.kind==YR_B_IMPACT) e.kind=YR_B_AFTER_IMPACT;
    const auto& o=batch.data.ordnance;
    e.data.trigger_plan={o.weapon,o.warhead,o.damage,flags,0,nullptr,weapon,warhead,victim,distance,incoming};
    if (blast && blast->shot && blast->shot->firepower>=0. && std::isfinite(blast->shot->firepower) && !(flags&YR_B_CRIT_RECEIVE)) {
        e.data.trigger_plan.flags|=YR_B_CRIT_FIREPOWER;
        e.data.critical_plan.firepower=blast->shot->firepower;
    }
    double (*draw)()=nullptr;
    if (Scen && Scen->RandomNumber.Valid_State() && !Scen->RandomNumber.unknown_00)
        draw=[] { return Random_Double(0.,1.); };
    const CriticalReadScope context(blast,&e);
    const auto choice=Enabled(YR_B_TRIGGER_PLAN) ? ChooseTrigger(e,draw,blast) : YR_BReplyV1{};
    const bool applied=choice.count && CommitBatch(e,choice,blast);
    const bool extras=e.kind==YR_B_AFTER_IMPACT && RunExtraWarheads(e,draw);
    return applied || extras;
}
bool BeginCriticalBlast(BlastDraws& draws,YR_BPointV1 at,const TechnoClass* actor,const HouseClass* house,
    const WarheadTypeClass& wh,int damage,const Directional::Shot* shot,bool effects) noexcept {
    draws.center=at;draws.positioned=true;draws.shot=shot;
    if (!Enabled(YR_B_TRIGGER_PLAN) || (!effects && !MayDetonateCritical(wh)) || (ReadOnlyScope::Active() && !CriticalApplyScope::current)) return false;
    auto e=Native(YR_B_TRIGGER_PLAN,0,house ? house : actor ? actor->House : nullptr,actor);
    e.owner.generation=YR::Common::Scenario().generation;
    e.kind=YR_B_BEFORE_HIT;e.position=at;
    e.data.ordnance.weapon=shot && shot->weapon ? shot->weapon->Fetch_ID() : -1;
    e.data.ordnance.warhead=wh.Fetch_ID();e.data.ordnance.damage=damage;
    unsigned flags=YR_B_CRIT_BEGIN|YR_B_CRIT_PROTOCOL|YR_B_PHASED_HIT;
    if (effects) flags|=YR_B_BLAST_EFFECTS;
    if (CriticalApplyScope::current) flags|=YR_B_CRIT_ONLY;
    if (CriticalApplyScope::Contains(wh.Fetch_ID())) flags|=YR_B_CRIT_IN_APPLY;
    Trigger(e,shot && shot->weapon ? shot->weapon->Name() : nullptr,wh.Name(),{},flags,&draws);
    return draws.critEnabled;
}
bool CriticalImpactArt(const Directional::Shot& shot,YR_BPointV1 at,const TechnoClass* actor,const HouseClass* house,
    const WarheadTypeClass& wh,int damage,bool bright,int zAdjust,bool splash) noexcept {
    if (!shot.critCount || splash || !WorldPoint(at)) return false;
    for (unsigned i=0;i<shot.critCount;) {
        const bool band=shot.critGroups[i]<0;
        const unsigned count=band ? unsigned(-shot.critGroups[i]) : shot.critGroups[i]>0 ? unsigned(shot.critGroups[i]) : 1u;
        if (count>shot.critCount-i) return false;
        const unsigned selected=i+(band ? (damage<0 ? count-1 : (std::min)(count-1,unsigned(damage)/25u)) :
            count>1 ? unsigned(Random_Pick(0,int(count)-1)) : 0u);
        const int slot=shot.critAnimations[selected];i+=count;
        if (unsigned(slot)>=unsigned(AnimTypes.Count()) || !AnimTypes[slot]) continue;
        if (auto* anim=new AnimClass(AnimTypes[slot],Coord(at.x,at.y,at.z),0,1,ShapeFlags_Type(0x2600),zAdjust)) {
            if (anim->IsInLimbo) anim->Release();
            else {anim->Owner=const_cast<HouseClass*>(house);BindInvoker(*anim,const_cast<TechnoClass*>(actor),const_cast<HouseClass*>(house));Mark_Bright_Anim(anim,&wh,bright);}
        }
    }
    return true;
}
namespace {
// Only the roster-checked reader accepts limbo. Never broaden Live(),
// which protects every other payload from acting on removed objects.
TechnoClass* Seated(const YR_TechnoRefV1& key) noexcept {
    const TechnoClass* t=nullptr;
    if (TechnoRefs::ResolveRef(&key,YR_TECHNO_ANY_TYPE,t)!=YR_TECHNO_LIMBO || !t ||
        !t->IsInLimbo || !t->Is_Foot()) return nullptr;
    return const_cast<TechnoClass*>(t);
}
struct SeatSnapshot {
    YR_TechnoRefV1 ref;
    YR_BHouseV1 owner;
    bool linked;
};
bool HitSeats(YR_BEventV1 e,const WarheadTypeClass& wh,YR_BHouseV1 carrierOwner,YR_BPointV1 center,
              unsigned flags,int incoming) noexcept {
    auto* host=Live(&e.target);
    if (!host || !host->House || host->House!=House(carrierOwner) || !host->IsActive ||
        host->IsInLimbo || host->Strength<=0 || host->DestructionSettled || !host->Cargo.How_Many()) return false;
    if (host->Fetch_RTTI()==RTTI_BUILDING) {
        auto& site=static_cast<BuildingClass&>(*host);
        if (!site.Class || site.Class->Tunnel.ID || !site.IsAbsorbAllowed()) return false;
    }
    const auto count=unsigned(host->Cargo.How_Many());
    if (count>unsigned(Technos.Count())) return false;
    const auto o=e.data.ordnance;
    e.stage=YR_B_SEAT_HIT;
    e.kind=YR_B_BEFORE_HIT;
    e.instance=int(count);
    // Mix uses the full 3-D distance, not the selection radius or air
    // adjustment. ReceiveDamage supplies zero coordinates and leaves the
    // eighth argument at -1 (the seventh argument is a bool).
    const auto position=host->As_Coord();
    const Coord origin=(flags&YR_B_CRIT_RECEIVE) ? Coord(0,0,0) : Coord(center.x,center.y,center.z);
    const int distance=(position-origin).Length();
    e.data.trigger_plan={o.weapon,o.warhead,o.damage,flags&YR_B_CRIT_PREQUALIFIED,0,
        nullptr,nullptr,wh.Name(),carrierOwner,distance,incoming};
    double (*draw)()=nullptr;
    if (Scen && Scen->RandomNumber.Valid_State() && !Scen->RandomNumber.unknown_00)
        draw=[] { return Random_Double(0.,1.); };
    int (*ranged)(int,int)=nullptr;
    if (draw) ranged=[](int lo,int hi) {return lo==hi ? lo : Random_Pick(lo,hi);};
    const auto r=ChooseTrigger(e,draw,nullptr,ranged);
    if (!r.selection || r.count!=count) return false;
    SeatSnapshot local[16];
    std::unique_ptr<SeatSnapshot[]> extra;
    if (count>16) {
        extra.reset(new(std::nothrow) SeatSnapshot[count]);
        if (!extra) return false;
    }
    auto* rows=extra ? extra.get() : local;
    // Only a selected hold is visited. Its singly linked list can be
    // spliced by any damage callback. Validate the entire reply against
    // the original order once, then only resolve selected identities.
    unsigned n=0;
    auto* seat=host->Cargo.Attached_Object();
    for (unsigned i=0;i<count;++i) {
        if (!seat || (seat->Next && !seat->Next->Is_Foot())) return false;
        const auto key=r.selection[i];
        if (key.registration) {
            if ((r.dy && unsigned(r.dy)!=i+1) || Seated(key)!=seat || !seat->House || !seat->IsActive || !seat->IsInLimbo ||
                seat->Strength<=0 || seat->DestructionSettled || (seat->Transporter && seat->Transporter!=host))
                return false;
            rows[n++]={key,HouseKey(seat->House),seat->Transporter==host};
        }
        seat=static_cast<FootClass*>(seat->Next);
    }
    if (seat || !n) return false;
    const bool fatal=r.value==YR_B_SEAT_FATAL;
    Directional::Shot direction;
    direction.incoming=incoming;
    ReadOnlyScope guard;
    bool lostGunner=false;
    for (unsigned i=0;i<n;++i) {
        const auto& row=rows[i];
        auto* rider=Seated(row.ref);
        if (!rider || !rider->Is_Foot() || !rider->House || rider->House!=House(row.owner) ||
            !rider->IsInLimbo || !rider->IsActive || rider->Strength<=0 || rider->DestructionSettled ||
            !rider->TClass) continue;
        // The backlink alone is insufficient: Detach can splice a later
        // seat before its Transporter is cleared. The first seat was just
        // validated. Subsequent non-head seats need a bounded lookup in
        // this hold, which has no mutation counter or stable slot index.
        if ((rider->Transporter!=host && (row.linked || rider->Transporter)) ||
            (i && host->Cargo.Attached_Object()!=rider && !host->Cargo.IndexOf(rider))) continue;
        auto* owner=House(e.owner);
        if (e.owner.generation && !owner) break;
        auto* source=Live(&e.actor);
        if (source && (!source->IsActive || source->IsInLimbo || source->Strength<=0 ||
            source->DestructionSettled || source->House!=owner)) source=nullptr;
        const bool gunner=host->Is_Foot() && host->TClass && host->TClass->Gunner && !rider->Next;
        int amount=fatal ? rider->TClass->MaxStrength : r.dx;
        if (fatal && amount<=0) continue;
        rider->Position=position;
        // The checked roster and the carrier's coordinates are valid only
        // during this receipt. Do not make arbitrary limbo objects live.
        ShieldBurst seatHit(&wh);
        seatHit.passenger=rider;
        Directional::Hit bearing(!fatal && incoming>=0 ? &direction : nullptr,rider,amount);
        const auto result=rider->Take_Damage(amount,distance,&wh,source,fatal,true,owner);
        if (Live(&e.target)!=host || host->House!=House(carrierOwner) || !host->IsActive ||
            host->Strength<=0 || host->IsInLimbo || host->DestructionSettled) return true;
        if (gunner && result==RESULT_DESTROYED) lostGunner=true;
    }
    if (!host->Cargo.How_Many()) {
        if (Enabled(YR_B_VOICE)) {
            auto audio=Native(YR_B_VOICE,-1,host->House,host);
            audio.kind=YR_B_EMPTY_HOLD;
            audio.position=e.position;
            audio.data.combat.warhead=wh.Fetch_ID();
            const int voc=Reduce(audio,-1,VocArray.Count()-1);
            if (voc>=0 && VocArray[voc]) VocClass::PlayAt(voc,position);
        }
    } else if (lostGunner && host->Is_Foot() && host->TClass && host->TClass->Gunner) {
        // The native gunner is the tail, not the head. Find the surviving
        // tail once after all removals, never once per damaged seat.
        auto* next=host->Cargo.Attached_Object();
        for (unsigned left=host->Cargo.How_Many();left>1 && next;--left)
            next=next->Next && next->Next->Is_Foot() ? static_cast<FootClass*>(next->Next) : nullptr;
        if (next && !next->Next && next->IsActive && next->IsInLimbo && next->Strength>0 &&
            !next->DestructionSettled && (!next->Transporter || next->Transporter==host))
            static_cast<FootClass*>(host)->ReceiveGunner(next);
    }
    return true;
}
}
bool TriggerHit(BlastDraws& draws,const TechnoClass& victim,const TechnoClass* actor,const HouseClass* house,
    const WarheadTypeClass& wh,int damage,int distance,const Directional::Shot* shot,bool qualified,bool early,bool receipt) noexcept {
    if (early && CriticalApplyScope::current) return false;
    if ((ReadOnlyScope::Active() && !CriticalApplyScope::current) || !victim.IsActive || victim.IsInLimbo || victim.Strength<=0 ||
        victim.DestructionSettled || !victim.House) return false;
    // The receive hook passes no BulletExt. Only the synchronous
    // direction survives for nested passenger damage.
    const int passengerBearing=receipt && shot ? shot->incoming : -1;
    if (receipt) shot=nullptr;
    const auto* weapon=shot ? shot->weapon : nullptr;
    auto e=Native(YR_B_TRIGGER_PLAN,0,house ? house : actor ? actor->House : nullptr,actor,&victim);
    if (!e.target.registration) return false;
    const auto at=victim.As_Coord();
    e.kind=early ? YR_B_HIT_ORDERS : YR_B_BEFORE_HIT;
    e.owner.generation=YR::Common::Scenario().generation;
    e.position={at.X,at.Y,at.Z};
    e.data.ordnance.weapon=weapon ? weapon->Fetch_ID() : -1;
    e.data.ordnance.warhead=wh.Fetch_ID();
    e.data.ordnance.damage=damage;
    const auto original=HouseKey(victim.House);
    const bool seats=early==draws.hitOrders && damage && victim.Cargo.How_Many() &&
        Enabled(YR_B_SEAT_HIT) && receipt==OnReceipt(wh);
    unsigned flags=YR_B_CRIT_PROTOCOL | (shot && shot->intercepted ? YR_B_CRIT_INTERCEPTED : 0);
    if (early || draws.hitOrders) flags|=YR_B_PHASED_HIT;
    if (receipt) flags|=YR_B_CRIT_RECEIVE;
    if (CriticalApplyScope::current || (receipt && !early)) flags|=YR_B_CRIT_ONLY;
    if (qualified) flags|=YR_B_CRIT_PREQUALIFIED;
    if (receipt) {draws.center=e.position;draws.positioned=true;}
    if (CriticalApplyScope::Contains(wh.Fetch_ID())) flags|=YR_B_CRIT_IN_APPLY;
    draws.shot=shot;
    if (victim.IsStrange()) flags|=YR_B_CRIT_STRANGE;
    if (Shield::BlocksCritical(victim)) flags|=YR_B_CRIT_SHIELDED;
    if (const auto* cell=victim.Get_Cell_Ptr()) {
        flags|=YR_B_CRIT_SURFACE;
        if (cell->Land_Type()==LAND_WATER) flags|=YR_B_CRIT_WATER;
    }
    const bool applied=Trigger(e,weapon ? weapon->Name() : nullptr,wh.Name(),original,flags,
        &draws,distance,shot ? shot->incoming : -1);
    return (seats && HitSeats(e,wh,original,draws.center,flags,passengerBearing)) || applied;
}
bool MayReceiveCritical(const WarheadTypeClass& wh) noexcept {return (ActiveCriticalModes()&2) && (CriticalModes(CriticalOrdinal(wh))&2);}
bool MayDetonateCritical(const WarheadTypeClass& wh) noexcept {return (ActiveCriticalModes()&1) && (CriticalModes(CriticalOrdinal(wh))&1);}
void CombatTrigger(int kind,const TechnoClass* actor,const AbstractClass* target,
    const WeaponTypeClass* weapon,const WarheadTypeClass* wh,int damage,bool forced,const HouseClass* owner) noexcept {
    if (!Enabled(YR_B_TRIGGER_PLAN) || ReadOnlyScope::Active() || (!actor && !target)) return;
    auto* victim=target && target->Is_Techno() ? static_cast<const TechnoClass*>(target) : nullptr;
    auto e=Native(YR_B_TRIGGER_PLAN,0,actor ? actor->House : owner,actor,target);
    const auto at=actor && (kind==YR_B_AFTER_SHOT || !victim) ? actor->As_Coord() : target->As_Coord();
    e.kind=kind;
    e.position={at.X,at.Y,at.Z};
    e.data.ordnance.weapon=weapon ? weapon->Fetch_ID() : -1;
    e.data.ordnance.warhead=wh ? wh->Fetch_ID() : -1;
    e.data.ordnance.damage=damage;
    Trigger(e,weapon ? weapon->Name() : nullptr,wh ? wh->Name() : nullptr,
        victim ? HouseKey(victim->House) : YR_BHouseV1{},
        (actor && actor->InOpenToppedTransport ? YR_B_FROM_TRANSPORT : 0) | (forced ? YR_B_FORCED_HIT : 0));
}

namespace {
thread_local bool readingWorld=false,readingAir=false;
int32_t __cdecl AirSample(YR_BHouseV1 viewer,int32_t region,int32_t ordinal,YR_BAirSampleV1* out) noexcept {
    if (!readingAir || !InCallback()) return YR_SIM_DENIED;
    auto* h=House(viewer);
    if (!h) return YR_SIM_EXPIRED;
    if (region< -1 || region>=int(std::size(AircraftTracker.TrackerVectors))) return YR_SIM_BAD_ARGUMENT;
    if (region>=0 && ordinal==-1) return AircraftTracker.TrackerVectors[region].Count();
    if (!out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    TechnoClass* t=nullptr;
    if (region==-1) {
        if (ordinal!=0) return YR_SIM_BAD_ARGUMENT;
        t=Live(&out->actor);
    } else {
        const auto& bin=AircraftTracker.TrackerVectors[region];
        if (unsigned(ordinal)>=unsigned(bin.Count())) return YR_SIM_BAD_ARGUMENT;
        t=bin[ordinal];
    }
    if (!t || !t->Is_Foot() || !t->House || !t->IsActive || t->IsInLimbo || t->IsInTransport ||
        t->Strength<=0 || t->DestructionSettled || !t->In_Air()) return 0;
    const auto pos=t->Get_Cell();
    const auto ref=Ref(t);
    if (!ref.registration || !Map.In_Radar(pos)) return 0;
    *out={sizeof(*out),ref,HouseKey(t->House),pos.X,pos.Y,h->Is_Ally(t->House),t->Cloak==CLOAKED};
    return 1;
}
int32_t __cdecl WorldAt(uint32_t kind,int32_t index,YR_TechnoRefV1* out) noexcept {
    if (!readingWorld || !InCallback() || !out || index<0) return 0;
    const auto get=[&](const auto& list) {
        if (index>=list.Count()) return 0;
        auto* t=list[index];
        if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0 || t->DestructionSettled || !t->House) return 0;
        *out=Ref(t);
        return int(out->registration!=0);
    };
    switch (kind) {
    case YR_TECHNO_AIRCRAFT: return get(Aircraft);
    case YR_TECHNO_BUILDING: return get(Buildings);
    case YR_TECHNO_INFANTRY: return get(Infantry);
    case YR_TECHNO_UNIT: return get(::Units);
    default: return 0;
    }
}
}
namespace {
struct MuzzleOverride { uint64_t registration; int slot,ordinal; };
thread_local MuzzleOverride runMuzzle{};
}
int MuzzleStep(const TechnoClass& t,int slot,int native) noexcept {
    return runMuzzle.registration && slot==runMuzzle.slot && Ref(&t).registration==runMuzzle.registration ?
        runMuzzle.ordinal-1 : native;
}
int AirRun::Prepare(AircraftClass& plane,int slot,int kind) noexcept {
    if (active || !Enabled(YR_B_AIR_RUN) || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        kind<YR_B_RUN_FIRST || kind>YR_B_RUN_DIRECTIONAL || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS ||
        !plane.IsActive || !plane.House || !plane.Class || !plane.TarCom || plane.IsInLimbo ||
        plane.DestructionSettled || plane.Strength<=0 || !plane.Is_Valid_Weapon_Index(slot)) return 0;
    const auto* data=plane.Get_Class_Weapon_Data(slot);
    const auto* w=data ? data->Weapon : nullptr;
    const bool spy=kind==YR_B_RUN_SPY_ENTER || kind==YR_B_RUN_SPY_EXIT;
    if (!w || (!spy && !w->Bullet) || (spy && slot)) return 0;
    const auto p=plane.TarCom->Center_Coord();
    event=Native(YR_B_AIR_RUN,0,plane.House,&plane,plane.TarCom);
    if (!event.actor.registration) return 0;
    focusKind=plane.TarCom->Fetch_RTTI();
    focusId=plane.TarCom->Fetch_ID();
    if (plane.TarCom->Is_Techno()) {
        const auto* target=Live(&event.target);
        if (!target || !target->House || !target->IsActive || target->IsInLimbo ||
            target->DestructionSettled || target->Strength<=0) return 0;
        opponent=HouseKey(target->House);
    }
    event.kind=kind;
    event.instance=slot;
    event.position={p.X,p.Y,p.Z};
    event.type_index=w->Fetch_ID();
    auto& run=event.data.run;
    run={plane.Class->Name(),w->Name(),int(plane.CurrentMission),int(plane.Status),plane.Ammo,
        int(w->Burst),int(w->ROF),int(w->Range)};
    const auto r=Decide(event);
    run.type_name=run.weapon_name=nullptr;
    if (r.value!=1) return r.value==2 && spy ? 2 : 0;
    run.ordinal=r.dx;
    run.total=r.dy;
    run.flags=r.count;
    if (run.burst>1) run.flags&=~YR_B_RUN_ALTERNATE;
    delay=r.air_delay;
    attempts=0;
    launched=false;
    active=true;
    return 1;
}
bool AirRun::Fire(AircraftClass& plane) noexcept {
    if (!active || !Enabled(YR_B_AIR_RUN) || ReadOnlyScope::Active() ||
        attempts>=(std::max)(1,event.data.run.burst) ||
        event.kind==YR_B_RUN_SPY_ENTER || event.kind==YR_B_RUN_SPY_EXIT ||
        Live(&event.actor)!=&plane || !SameOrderActor(event,plane) || !plane.TarCom ||
        plane.CurrentMission!=event.data.run.mission || plane.Status!=event.data.run.status ||
        plane.TarCom->Fetch_RTTI()!=focusKind || plane.TarCom->Fetch_ID()!=focusId ||
        !plane.Is_Valid_Weapon_Index(event.instance)) return false;
    if (event.target.registration) {
        const auto* target=Live(&event.target);
        if (!target || target!=plane.TarCom || target->House!=House(opponent) || !target->IsActive ||
            target->IsInLimbo || target->DestructionSettled || target->Strength<=0) return false;
    }
    const auto* data=plane.Get_Class_Weapon_Data(event.instance);
    if (!data || !data->Weapon || data->Weapon->Fetch_ID()!=event.type_index) return false;
    // Apply only to FLH parity inside this call. Never alter the weapon's
    // native burst index, rearm schedule or a nested shooter's muzzle.
    const auto saved=runMuzzle;
    runMuzzle={};
    if (event.data.run.flags&YR_B_RUN_ALTERNATE)
        runMuzzle={event.actor.registration,event.instance,event.data.run.ordinal};
    ++attempts;
    const bool fired=plane.Fire_At(plane.TarCom,event.instance)!=nullptr;
    runMuzzle=saved;
    launched|=fired;
    return fired;
}
bool AirRun::Finish(bool fired) noexcept {
    if (!active) return false;
    active=false;
    if (!Enabled(YR_B_AIR_RUN) || ReadOnlyScope::Active()) return false;
    const auto& run=event.data.run;
    auto* actor=Live(&event.actor);
    const bool spy=event.kind==YR_B_RUN_SPY_ENTER || event.kind==YR_B_RUN_SPY_EXIT;
    if (!spy) fired=launched;
    if (fired && !spy && actor && actor->Fetch_RTTI()==RTTI_AIRCRAFT && SameOrderActor(event,*actor) &&
        actor->CurrentMission==run.mission && actor->Status==run.status) {
        auto& plane=*static_cast<AircraftClass*>(actor);
        if (run.flags&YR_B_RUN_SPEND) {
            plane.IsToSpendAmmo=false;
            if (plane.Ammo>0 && !Counters::ReplacesAmmo(plane)) --plane.Ammo;
        } else if (event.kind!=YR_B_RUN_DIRECTIONAL) plane.IsToSpendAmmo=true;
        if ((run.flags&YR_B_RUN_CELL) && run.ordinal==1 && event.target.registration &&
            (!plane.TarCom || plane.TarCom==Live(&event.target))) {
            const Coord p(event.position.x,event.position.y,event.position.z);
            const auto* tile=YR::Common::Space::Lookup(Map,p);
            if (tile && Map.In_Radar(tile->CellID)) plane.Assign_Target(const_cast<CellClass*>(tile));
        }
    }
    event.stage=YR_B_AIR_RUN_RESULT;
    event.original=event.current=fired;
    Reduce(event,0,1);
    actor=Live(&event.actor);
    return actor && SameOrderActor(event,*actor) && actor->CurrentMission==run.mission && actor->Status==run.status;
}
bool AirSpawn(const AircraftTypeClass& type,const HouseClass& owner,YR_BPointV1 focus,
    YR_BPointV1& entry,int& facing,int& height) noexcept {
    if (!Enabled(YR_B_AIR_SPAWN) || !YR::Common::OnSimulationThread() || ReadOnlyScope::Active() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        !WorldPoint(focus) || !WorldPoint(entry)) return false;
    auto e=Native(YR_B_AIR_SPAWN,0,&owner);
    e.position=entry;
    e.type_index=type.Fetch_Heap_ID();
    e.data.air_spawn={type.Name(),focus,type.GetFlightLevel()};
    const auto r=Decide(e);
    if (!r.value) return false;
    const Coord target(focus.x,focus.y,focus.z);
    Coord pos(entry.x,entry.y,entry.z);
    if (r.value&YR_B_SPAWN_DISTANCE) {
        const double x=double(entry.x)-focus.x,y=double(entry.y)-focus.y;
        const double len=std::sqrt(x*x+y*y);
        if (!len && r.dx) return false;
        pos.X=focus.x+(len ? int(x*r.dx/len) : 0);
        pos.Y=focus.y+(len ? int(y*r.dx/len) : 0);
        if (!WorldPoint({pos.X,pos.Y,0})) return false;
    }
    const int agl=(r.value&YR_B_SPAWN_HEIGHT) ? r.dy : 0;
    if (agl && Map.Get_Height_GL(pos)>32767-agl) return false;
    if ((r.value&YR_B_SPAWN_FACE) && (pos.X!=target.X || pos.Y!=target.Y))
        facing=int(DirType().Direction(pos,target).As_Dir256());
    height=agl;
    entry={pos.X,pos.Y,pos.Z};
    return true;
}
Cell AirEdgeCell(const AircraftTypeClass* plane,const HouseClass& owner,bool retreat,
    int edge,const AbstractClass* focus,Cell origin) noexcept {
    Cell reference=CELL_NONE;
    if (plane && Enabled(YR_B_AIR_EDGE)) {
        if (focus) origin=focus->Center_Coord().As_Cell();
        const bool known=origin!=CELL_NONE;
        AirEdge(*plane,owner,retreat,known ? origin.X : -1,known ? origin.Y : -1,edge,reference);
    }
    return Map.Calculated_Cell((SourceType)edge,reference,CELL_NONE,SPEED_WINGED,true,MZONE_NORMAL);
}
bool AirEdge(const AircraftTypeClass& plane,const HouseClass& owner,bool retreat,
    int x,int y,int& edge,Cell& reference) noexcept {
    if (!Enabled(YR_B_AIR_EDGE) || !YR::Common::OnSimulationThread() || ReadOnlyScope::Active() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    auto e=Native(YR_B_AIR_EDGE,0,&owner);
    e.kind=retreat;
    e.type_index=plane.Fetch_Heap_ID();
    e.position={x,y,0};
    e.data.edge={plane.Name(),edge};
    const auto r=Decide(e);
    if (!r.value) return false;
    if (r.value==YR_B_EDGE_CLOSEST &&
        (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || !Map.Is_Valid(Cell(x,y)))) return false;
    if ((r.value==YR_B_EDGE_RANDOM || (r.value==YR_B_EDGE_CLOSEST && r.dx)) &&
        (!Scen || !Scen->RandomNumber.Valid_State() || Scen->RandomNumber.unknown_00)) return false;
    if (r.value==YR_B_EDGE_CLOSEST) {
        if (r.dx) {
            x+=Scen->RandomNumber(-r.dx,r.dx);
            y+=Scen->RandomNumber(-r.dx,r.dx);
        }
        if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || !Map.Is_Valid(Cell(x,y))) return false;
        reference=Cell(x,y);
        edge=SOURCE_NONE;
    } else {
        reference=CELL_NONE;
        edge=r.value==YR_B_EDGE_RANDOM ? Scen->RandomNumber(0,3) : r.dx;
    }
    return true;
}
static int32_t __cdecl ShieldView(const YR_TechnoRefV1* who,int index,YR_BShieldV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !who || index< -1) return YR_SIM_BAD_ARGUMENT;
    if (!YR::Common::OnSimulationThread()) return YR_SIM_DENIED;
    auto* t=Live(who);
    if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0) return YR_SIM_EXPIRED;
    if (index>=0 && (index>=Warheads.Count() || !Warheads[index])) return YR_SIM_BAD_ARGUMENT;
    return Shield::Inspect(*t,index<0 ? nullptr : Warheads[index],*out);
}
YR_BReplyV1 ShieldBinding(const TechnoClass& unit,const char* original) noexcept {
    if (!unit.House || !unit.TClass || !unit.IsActive || unit.IsInLimbo || unit.Strength<=0 ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return {};
    auto e=Native(YR_B_SHIELD_PROFILE,0,unit.House,&unit);
    if (!e.actor.registration) return {};
    e.type_index=unit.TClass->Fetch_Heap_ID();
    e.data.shield_profile={unit.TClass->Name(),original};
    return Decide(e);
}
bool ShieldCover(const TechnoClass& t,const WarheadTypeClass& wh) noexcept {
    if (!Enabled(YR_B_SHIELD_COVER) || !t.IsActive || t.IsInLimbo || t.Strength<=0 ||
        !t.House || ReadOnlyScope::Active() || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return true;
    YR_BShieldV1 state{sizeof(state)};
    if (!Shield::Inspect(t,&wh,state) || state.offline || state.pierced) return true;
    auto e=Native(YR_B_SHIELD_COVER,1,t.House,&t);
    if (!e.actor.registration) return true;
    e.type_index=wh.Fetch_ID();
    e.data.shield_plan={&state,wh.Name(),0,0,state.points,state.due,0};
    return Reduce(e,0,1)!=0;
}
void ShieldCommitted(int kind,const TechnoClass& t,const WarheadTypeClass* wh,int raw,int distance,
    int oldPoints,int oldDue,int hull) noexcept {
    if (!Enabled(YR_B_SHIELD_COMMITTED) || !t.IsActive || t.IsInLimbo || !t.House ||
        ReadOnlyScope::Active() || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return;
    YR_BShieldV1 state{sizeof(state)};
    if (!Shield::Inspect(t,wh,state)) return;
    auto e=Native(YR_B_SHIELD_COMMITTED,0,t.House,&t);
    if (!e.actor.registration) return;
    state.points=oldPoints;
    state.due=oldDue;
    e.kind=kind;
    e.type_index=wh ? wh->Fetch_ID() : -1;
    e.data.shield_plan={&state,wh ? wh->Name() : nullptr,raw,distance,t.ShieldData.HP,t.ShieldDeadline(),hull};
    Reduce(e,0,0);
}
bool ShieldPlan(int kind,const TechnoClass& t,const WarheadTypeClass* wh,int raw,int distance,
    int& points,int& due,int& hull) noexcept {
    if (!Enabled(YR_B_SHIELD_PLAN) || (kind!=YR_B_SHIELD_HIT && kind!=YR_B_SHIELD_RECOVER) ||
        !t.IsActive || t.IsInLimbo || t.Strength<=0 || distance<0 || !t.House ||
        (kind==YR_B_SHIELD_HIT && (!wh || hull<0)) || (kind==YR_B_SHIELD_RECOVER && (wh || hull)) ||
        !YR::Common::OnSimulationThread() || ReadOnlyScope::Active() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    YR_BShieldV1 state{sizeof(state)};
    if (!Shield::Inspect(t,wh,state) || state.offline || state.pierced) return false;
    auto e=Native(YR_B_SHIELD_PLAN,0,t.House,&t);
    if (!e.actor.registration) return false;
    e.kind=kind;
    e.type_index=wh ? wh->Fetch_ID() : -1;
    e.data.shield_plan={&state,wh ? wh->Name() : nullptr,raw,distance,points,due,hull};
    const auto choice=Decide(e);
    if (!choice.value || Live(&e.actor)!=&t || House(e.owner)!=t.House ||
        t.IsInLimbo || !t.IsActive || t.Strength<=0 || t.DestructionSettled) return false;
    points=choice.dx;
    due=choice.dy;
    hull=int(choice.count);
    return true;
}
static int32_t ProbeStep(const YR_TechnoRefV1* who,YR_BHouseV1 owner,YR_BPointV1 position,
    YR_BShiftProbeV1* out,bool falling) noexcept {
    if (!who || !out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    if (!YR::Common::OnSimulationThread()) return YR_SIM_DENIED;
    auto* t=Live(who);
    if (!t || !t->House || t->House!=House(owner) || !t->IsActive || t->IsInLimbo ||
        t->Strength<=0 || t->DestructionSettled) return YR_SIM_EXPIRED;
    if (!t->Is_Foot() || !t->TClass || !WorldPoint(position)) return YR_SIM_BAD_ARGUMENT;
    auto* f=static_cast<FootClass*>(t);
    if (!f->Locomotion || f->IsInTransport || f->IsSinking || f->IsBeingWarpedOut() ||
        f->Layer==LAYER_UNDERGROUND) return 0;
    const Coord dest(position.x,position.y,position.z),from=f->As_Coord();
    const auto& tile=Map[dest];
    const int ground=Map.Get_Height_GL(dest);
    const bool deck=tile.IsUnderBridge && tile.IsBridgeTraversable;
    IPiggybackPtr piggy(f->Locomotion);
    const bool busy=f->IsAttackedByLocomotor || (piggy && piggy->Is_Piggybacking());
    const bool same=from.As_Cell()==dest.As_Cell();
    const bool valid=!busy && (falling || !f->IsFalling) && (same || f->Can_Enter_Cell(&tile)==MOVE_OK);
    *out={sizeof(*out),{from.X,from.Y,from.Z},f->PrimaryFacing.Current().As_Int()&65535,
        f->Get_Height_AGL(),f->In_Air(),deck,ground+(deck ? BRIDGE_LEPTON_HEIGHT : 0),ground,
        valid,busy,f->IsFalling};
    return 1;
}
static int32_t __cdecl StepView(const YR_TechnoRefV1* who,YR_BHouseV1 owner,YR_BPointV1 position,
    YR_BShiftProbeV1* out) noexcept {
    return ProbeStep(who,owner,position,out,false);
}
// The provider owns the path. Each accepted sample ends in a native
// movement state that needs no host-side lease or DLL cleanup.
static bool CommitShift(FootClass& f,const YR_BEventV1& e,const YR_BDisplaceV1& s,bool arc) noexcept {
    YR_BShiftProbeV1 view{sizeof(view)};
    if (Live(&e.actor)!=&f || s.tick!=Frame || House(s.owner)!=f.House ||
        ProbeStep(&e.actor,e.owner,s.to,&view,arc)!=1 || !view.can_enter ||
        f.IsWarpingIn() || f.IsImmobilized || (f.IsFalling && !arc) ||
        !f.IsDown || f.IsTethered || f.DirectRockerLinkedUnit || f.TClass->IsTrain ||
        view.from.x!=s.from.x || view.from.y!=s.from.y || view.from.z!=s.from.z) return false;
    const Coord from(s.from.x,s.from.y,s.from.z),to(s.to.x,s.to.y,s.to.z);
    const Cell a=from.As_Cell(),b=to.As_Cell();
    if (from==to || !Map.In_Radar(b) || std::abs(to.X-from.X)>CELL_LEPTON ||
        std::abs(to.Y-from.Y)>CELL_LEPTON) return false;
    const auto layer=f.In_Which_Layer();
    const bool air=layer==LAYER_AIR;
    const bool deck=view.bridge && to.Z>=view.deck;
    const int floor=deck ? view.deck : view.ground;
    const bool raised=to.Z>floor;
    const bool continuing=f.IsFalling;
    if (arc && (f.IsToExplode || f.Parachute || (!raised && !continuing))) return false;
    const bool infantry=f.Fetch_RTTI()==RTTI_INFANTRY;
    auto& tile=Map[b];
    if (air) {
        if (f.LastFlightMapCoords!=a || to.Z<view.deck+CELL_LEPTON ||
            (tile.Jumpjet && tile.Jumpjet!=&f)) return false;
    } else {
        if (layer!=LAYER_GROUND || f.LastFlightMapCoords!=CELL_NONE || to.Z<floor ||
            (raised && !arc) || (a==b && deck!=bool(f.IsOnBridge)) ||
            (tile.IsUnderBridge && !view.bridge && to.Z>=view.ground+BRIDGE_LEPTON_HEIGHT)) return false;
        if (infantry) {
            const int spot=CellClass::Spot_Index(to);
            const auto flags=deck ? tile.BridgeFlag.Composite : tile.Flag.Composite;
            if ((a!=b || spot!=CellClass::Spot_Index(from)) && (flags&(1u<<spot))) return false;
        } else if (a!=b && (deck ? tile.BridgeFlag.Occupy.Vehicle : tile.Flag.Occupy.Vehicle)) return false;
        // Release only a verified native driver's own reservation, after
        // validating the entire proposal. Leave unrelated controllers alone.
        if (f.Locomotion->Is_Moving() || f.Locomotion->Is_Moving_Now()) {
            IPersistPtr persist(f.Locomotion);
            CLSID cls{};
            if (!persist || FAILED(persist->GetClassID(&cls))) return false;
            if (!infantry && (cls==CLSID_DriveLocomotion || cls==CLSID_ShipLocomotion)) {
                f.Locomotion->Force_Track(-1,COORD_NONE);
            } else if (infantry && cls==CLSID_WalkLocomotion) {
                f.Locomotion->Stop_Moving();
                f.Locomotion->Force_Immediate_Destination(COORD_NONE);
            } else return false;
            if (Live(&e.actor)!=&f || !f.IsDown || f.IsInLimbo || f.House!=House(e.owner)) return false;
            f.Path[0]=FACING_NONE;
        }
    }
    const bool jet=air && Map[a].Jumpjet==&f;
    if (!f.Mark(MARK_UP)) return false;
    if (!air && (infantry || (continuing && !f.IsOnBridge))) {
        Coord reservation=from;
        reservation.Z=Map.Get_Height_GL(from)+(f.IsOnBridge ? BRIDGE_LEPTON_HEIGHT : 0);
        f.Clear_Occupy_Bit(reservation);
    }
    if (jet) Map[a].Jumpjet=nullptr;
    if (!air) {
        f.IsOnBridge=deck;
        if (arc) {
            // Native descent remains armed across unload, missed samples,
            // capture, rejection and restore. Landing runs the original PCP.
            f.IsFalling=true;
            f.Riser.Z=raised ? -1 : 0;
        }
    }
    f.Set_Coord(to);
    if (air && a!=b) AircraftTracker.Update(&f,a,b);
    if (jet) tile.Jumpjet=&f;
    if (!air && infantry) f.Set_Occupy_Bit(to);
    f.Mark(MARK_DOWN);
    if (arc && !air && !continuing && Live(&e.actor)==&f) Descent(f,true);
    return true;
}
bool DisplaceStep(FootClass& f,bool falling) noexcept {
    if (bool(f.IsFalling)!=falling || (falling && (f.IsToExplode || f.Parachute))) return false;
    if (!Enabled(YR_B_DISPLACE) || !f.TClass || !f.House || !f.IsActive || f.IsInLimbo ||
        !f.Locomotion || f.Strength<=0 || f.DestructionSettled || !YR::Common::OnSimulationThread() ||
        ReadOnlyScope::Active() || YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    auto e=Native(YR_B_DISPLACE,0,f.House,&f);
    if (!e.actor.registration) return false;
    e.type_index=f.TClass->Fetch_Heap_ID();
    e.kind=f.Fetch_RTTI();
    const Coord at=f.As_Coord();
    e.position={at.X,at.Y,at.Z};
    e.data.shift={f.TClass->Name(),f.PrimaryFacing.Current().As_Int()&65535,falling};
    const auto r=Decide(e);
    if (!r.value || !r.displace) return false;
    const auto sample=*r.displace;
    const bool moved=CommitShift(f,e,sample,r.value==YR_B_SHIFT_ARC);
    if (Enabled(YR_B_DISPLACE_RESULT)) {
        e.stage=YR_B_DISPLACE_RESULT;
        e.original=e.current=moved;
        if (moved) e.position=sample.to;
        Reduce(e,0,1);
    }
    return moved;
}
void Descent(const FootClass& falling,bool entering) noexcept {
    if (!Enabled(YR_B_DESCENT) || !falling.TClass || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running || ReadOnlyScope::Active()) return;
    if (entering && (!falling.IsFalling || !falling.IsActive || falling.IsInLimbo ||
        !falling.House || falling.Strength<=0 || falling.IsInTransport)) return;
    auto e=Native(YR_B_DESCENT,0,falling.House,&falling);
    if (!e.actor.registration) return;
    e.kind=entering;
    e.type_index=falling.TClass->Fetch_Heap_ID();
    const auto p=falling.As_Coord();
    e.position={p.X,p.Y,p.Z};
    e.data.descent={falling.TClass->Name(),0,0,0,falling.GetLastFlightMapCoords()!=CELL_NONE,0};
    Reduce(e,0,0);
}
void FallingTargets(TechnoClass& scanner,int mask,int range,bool onlyEnemy,bool controlled,
    const ObjectClass*& best,int& score) noexcept {
    if (!Enabled(YR_B_FALL_TARGETS) || !scanner.House || !scanner.TClass || !scanner.IsActive ||
        scanner.IsInLimbo || scanner.Strength<=0 || scanner.DestructionSettled ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        ReadOnlyScope::Active()) return;
    auto e=Native(YR_B_FALL_TARGETS,0,scanner.House,&scanner);
    if (!e.actor.registration) return;
    e.type_index=scanner.TClass->Fetch_Heap_ID();
    const auto center=scanner.As_Coord();
    e.position={center.X,center.Y,center.Z};
    e.data.descent={scanner.TClass->Name(),range,onlyEnemy,controlled,0,Technos.Count()};
    const auto r=Decide(e);
    if (!r.value || !r.count || r.count>unsigned(Technos.Count())) return;
    // Only the provider's nearby falling references, never all Technos.
    // Freeze the complete list before CanAutoTargetObject can re-enter a
    // listener. Preserve caller tie order and reject duplicate registrations
    // without comparing every pair. No persistent secondary spatial index.
    struct Row { YR_TechnoRefV1 ref; uint64_t seen[2]; };
    Row local[16]{};
    std::unique_ptr<Row[]> extra;
    if (r.count>16) {
        extra.reset(new(std::nothrow) Row[r.count]{});
        if (!extra) return;
    }
    auto* rows=extra ? extra.get() : local;
    const auto buckets=size_t(r.count)*2;
    for (unsigned n=0;n<r.count;++n) {
        const auto ref=r.selection[n];
        const auto* target=Live(&ref);
        if (!ref.registration || !target || !target->Is_Foot()) return;
        size_t index=ref.registration%buckets;
        while (const auto id=rows[index/2].seen[index%2]) {
            if (id==ref.registration) return;
            index=(index+1)%buckets;
        }
        rows[index/2].seen[index%2]=ref.registration;
        rows[n].ref=ref;
    }
    const auto flags=ThreatType(THREAT_AIR|THREAT_RANGE);
    mask|=(1<<RTTI_INFANTRY)|(1<<RTTI_UNIT)|(1<<RTTI_AIRCRAFT);
    const bool friendly=scanner.TClass->AttackFriendlies || scanner.Berzerk || controlled ||
        scanner.Combat_Damage(-1)<0;
    for (unsigned n=0;n<r.count;++n) {
        if (Live(&e.actor)!=&scanner || House(e.owner)!=scanner.House) return;
        auto* t=Live(&rows[n].ref);
        if (!t || t==&scanner || !t->TClass || !t->Is_Foot() || !t->IsActive || t->IsInLimbo ||
            t->Strength<=0 || !t->IsFalling || t->IsInTransport || t->DestructionSettled || !t->House ||
            !t->IsInPlayfield || (onlyEnemy && t->House->HeapID!=scanner.House->Enemy) ||
            (!friendly && scanner.House->Is_Ally(t))) continue;
        if (t->GetLastFlightMapCoords()!=CELL_NONE && t->IsDown && t->In_Which_Layer()!=LAYER_GROUND) continue;
        int value=0;
        if (!scanner.CanAutoTargetObject(flags,mask,range,t,value,-1,COORD_NONE)) continue;
        if (scanner.TClass->DistributedFire) {
            scanner.CurrentTargets.Add(t);
            scanner.CurrentTargetThreatValues.Add(value);
        }
        if (value>score) { best=t; score=value; }
    }
}
int LandingDamage(const TechnoClass& t,int amount,const CellClass* cell,bool parachuted) noexcept {
    const auto* type=t.TClass;
    if (parachuted || !cell || !type || unsigned(type->Speed)>=SPEED_COUNT ||
        unsigned(cell->Land_Type())>=LAND_COUNT) return amount;
    const bool bridge=cell->Is_Bridge_Here();
    if (!cell->Is_Clear_To_Move(type->Speed,true,true,-1,type->MZone,-1,bridge)) return amount;
    const auto land=cell->Land_Type();
    return FallDamage(t,amount,!bridge && (land==LAND_WATER || land==LAND_BEACH));
}
int FallDamage(const TechnoClass& t,int amount,bool water) noexcept {
    if (!Enabled(YR_B_FALL_DAMAGE) || !t.IsActive || t.IsInLimbo || t.Strength<=0 || !t.TClass ||
        !t.House || ReadOnlyScope::Active() || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return amount;
    auto e=Native(YR_B_FALL_DAMAGE,amount,t.House,&t);
    e.type_index=t.TClass->Fetch_Heap_ID();
    const Coord at=t.As_Coord();
    e.position={at.X,at.Y,at.Z};
    e.data.fall={t.TClass->Name(),t.TClass->MaxStrength,water,t.IsUnderEMP()};
    return Reduce(e,0,INT32_MAX);
}
static YR_BEventV1 DeathContext(uint32_t stage,int value,const TechnoClass& unit,
    const TechnoClass* source,const WarheadTypeClass* wh) noexcept {
    auto e=Native(stage,value,unit.House,&unit,source);
    const auto* type=unit.TClass;
    e.type_index=type->Fetch_Heap_ID();
    const Coord at=unit.As_Coord();
    e.position={at.X,at.Y,at.Z};
    e.data.death={type->Name(),wh ? wh->Name() : nullptr,int(unit.CurrentMission),int(unit.MissionQueue),
        type->MaxStrength,unit.Cargo.How_Many(),unit.Fetch_RTTI()==RTTI_BUILDING,
        type->DeathWeapon ? type->DeathWeapon->Fetch_ID() : -1,type->DeathWeaponDamageModifier};
    return e;
}
bool DeathGate(int kind,const TechnoClass& unit,const TechnoClass* source,
    const WarheadTypeClass* wh,bool original) noexcept {
    if (!Enabled(YR_B_DEATH_GATE) || kind<YR_B_DEATH_EXPLODES || kind>YR_B_DEATH_GLOBAL_DAMAGE ||
        !unit.TClass || !unit.House || !unit.IsActive || unit.IsInLimbo || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return original;
    auto e=DeathContext(YR_B_DEATH_GATE,original,unit,source,wh);
    e.kind=kind;
    return Reduce(e,0,1)!=0;
}
bool DeathChoice(const TechnoClass& unit,const TechnoClass* source,const WarheadTypeClass* wh,
    DeathLoadout& out) noexcept {
    if (!Enabled(YR_B_DEATH_LOADOUT) || !unit.TClass || !unit.House || !unit.IsActive || unit.IsInLimbo ||
        ReadOnlyScope::Active() || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    const auto e=DeathContext(YR_B_DEATH_LOADOUT,0,unit,source,wh);
    const auto r=Decide(e);
    if (!r.value || unsigned(r.dx)>=unsigned(Weapons.Count())) return false;
    auto* w=Weapons[r.dx];
    if (!w || !w->Bullet || !w->WarheadPtr || w->LimboLaunch || w->Spawner) return false;
    const double amount=w->Attack*e.data.death.modifier;
    if (!(amount>=-INT32_MAX && amount<=INT32_MAX)) return false;
    const auto key=r.owner.generation ? r.owner : e.owner;
    auto* credited=House(key);
    if (!credited || (!r.owner.generation && r.target.registration)) return false;
    auto* invoker=r.owner.generation ? Live(&r.target) : nullptr;
    out={r.dx,int(amount),key,!r.owner.generation ? e.actor :
        invoker && invoker->House==credited ? r.target : YR_TechnoRefV1{}};
    return true;
}
bool FireReplacement(TechnoClass& victim,const DeathLoadout& choice) noexcept {
    if (!victim.IsActive || victim.IsInLimbo || unsigned(choice.weapon)>=unsigned(Weapons.Count()) ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return false;
    auto* w=Weapons[choice.weapon];
    auto* owner=House(choice.owner);
    if (!w || !w->Bullet || !w->WarheadPtr || w->LimboLaunch || w->Spawner || !owner) return false;
    auto* a=choice.invoker.registration ? Live(&choice.invoker) : nullptr;
    if (a && (a->House!=owner || !a->IsActive || a->IsInLimbo ||
        (a!=&victim && (a->Strength<=0 || a->DestructionSettled)))) a=nullptr;
    const auto point=victim.Center_Coord();
    auto* shot=Create_Bullet(w->Bullet,&victim,a,choice.damage,w->WarheadPtr,0,w->IsBright);
    if (!shot) return false;
    shot->FiringOwnerSlot=choice.owner.slot;
    shot->FiringOwnerID=choice.owner.id;
    shot->Set_Weapon_Type(w);
    shot->Limbo();
    const YR::Common::Combat::Engine::Identity issued(shot);
    shot->Detonate(point);
    if (issued.Matches(shot)) shot->Release();
    return true;
}
int ShotDamage(const TechnoClass& actor,const AbstractClass* target,const WeaponTypeClass& w,
    int slot,int amount) noexcept {
    if (!Enabled(YR_B_SHOT_DAMAGE) || !actor.TClass || !actor.House || !actor.IsActive ||
        actor.IsInLimbo || actor.Strength<=0 || !w.Deals_Damage() || amount==INT32_MIN ||
        unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return amount;
    auto e=Native(YR_B_SHOT_DAMAGE,amount,actor.House,&actor,target);
    e.instance=slot;
    e.type_index=w.Fetch_ID();
    e.data.shot_damage={w.Name(),actor.GattlingValue,actor.CurrentGattlingStage,actor.TClass->IsGattling};
    return Reduce(e,-INT32_MAX,INT32_MAX);
}
namespace {
// Context stays on the engine stack. Only the callable address is public.
struct PickQuery {
    void* context;
    bool (*probe)(void*,int,int);
    bool failed=false,testing=false;
};
thread_local PickQuery* activePick=nullptr;
int32_t __cdecl PickEligible(int32_t x,int32_t y) noexcept {
    auto* q=activePick;
    if (!q || q->testing || q->failed || !readingAir || !readingWorld ||
        !InSimulationCallback()) return -1;
    if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return 0;
    q->testing=true;
    try {
        const bool ok=q->probe(q->context,x,y);
        q->testing=false;
        return ok ? 1 : 0;
    } catch (...) {
        q->testing=false;
        q->failed=true;
        return -1;
    }
}
}
int PickSuper(const SuperClass& sw,int& x,int& y,void* context,
              bool (*probe)(void*,int,int)) noexcept {
    if (!Enabled(YR_B_SW_PICK) || !sw.House || !sw.Class || readingWorld || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return 0;
    auto e=Native(YR_B_SW_PICK,0,sw.House);
    e.instance=sw.Fetch_ID();
    e.type_index=sw.Class->Fetch_Heap_ID();
    e.data.pick={sw.Class->Name(),Aircraft.Count(),Buildings.Count(),Infantry.Count(),::Units.Count(),WorldAt};
    PickQuery query{context,probe};
    if (context && probe) {
        e.kind=YR_B_PICK_ELIGIBLE;
        e.data.pick.eligible=PickEligible;
        activePick=&query;
    }
    readingWorld=readingAir=true;
    const auto r=Decide(e);
    readingWorld=readingAir=false;
    activePick=nullptr;
    if (query.failed) return 0;
    if (r.value!=1) return r.value;
    if (unsigned(r.dx)>=MAP_CELL_W || unsigned(r.dy)>=MAP_CELL_H) return -1;
    x=r.dx;
    y=r.dy;
    return 1;
}
namespace { thread_local JetBinding jetBinding; }
JetLink::JetLink(const TechnoClass& from,const FootClass& to,const WarheadTypeClass& wh)
    : previous(jetBinding) {
    jetBinding={Ref(&from),Ref(&to),HouseKey(from.House),HouseKey(to.House),wh.Fetch_ID()};
    const auto size=strnlen(wh.Name(),sizeof(jetBinding.name));
    if (size<sizeof(jetBinding.name)) std::memcpy(jetBinding.name,wh.Name(),size+1);
}
JetLink::~JetLink() { jetBinding=previous; }
bool JetProfile(const FootClass& unit,YR_BJetV1& profile) noexcept {
    const auto& b=jetBinding;
    if (!b.name[0] || !Enabled(YR_B_JET_PROFILE) ||
        profile.struct_size<sizeof(profile) || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running || ReadOnlyScope::Active() ||
        Live(&b.subject)!=&unit || !unit.House || House(b.owner)!=unit.House) return false;
    auto* actor=Live(&b.actor);
    if (!actor || !actor->House || House(b.source)!=actor->House) return false;
    auto e=Native(YR_B_JET_PROFILE,0,actor->House,actor,&unit);
    e.type_index=b.warhead;
    e.data.jet={b.name,&profile};
    const auto r=Decide(e);
    if (!r.value) return false;
    profile=*r.jet;
    return true;
}
static_assert(sizeof(YR_BInterceptV1)<=sizeof(YR_BFlightV1));
static YR_BFlightV1 InterceptFlight(const BulletClass& b) noexcept {
    return {{b.TargetCoords.X,b.TargetCoords.Y,b.TargetCoords.Z},b.Velocity.X,b.Velocity.Y,b.Velocity.Z,
        b.WeaponType ? b.WeaponType->Fetch_ID() : -1,b.Warhead ? b.Warhead->Fetch_ID() : -1,
        b.Strength,b.MaxSpeed,b.Class->Name(),b.WeaponType ? b.WeaponType->Name() : nullptr,
        b.Warhead ? b.Warhead->Name() : nullptr};
}
YR_BReplyV1 InterceptContact(const BulletClass& strike,const BulletClass& incoming,YR_BPointV1 pos) noexcept {
    if (&strike==&incoming || !strike.Class || !incoming.Class || !strike.IsActive || !incoming.IsActive ||
        incoming.IsInLimbo || !Enabled(YR_B_INTERCEPT) || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return {};
    auto e=Native(YR_B_INTERCEPT,0,strike.Firing_Owner(),strike.Firing_Unit());
    e.instance=strike.Fetch_ID();
    e.kind=incoming.Fetch_ID();
    e.type_index=strike.Class->Fetch_ID();
    e.position=pos;
    const auto a=InterceptFlight(strike),b=InterceptFlight(incoming);
    e.data.intercept={&a,&b,HouseKey(incoming.Firing_Owner()),incoming.Class->Fetch_ID(),
        YR::Common::Scenario().generation,{incoming.PositionCoord.X,incoming.PositionCoord.Y,incoming.PositionCoord.Z},
        strike.Class->IsInvisible,strike.Warhead ? strike.Warhead->SpreadFactor : 0.};
    // Keep hit points separate from payload damage. A zero verse is immune,
    // even if the interceptor carries a replacement weapon. Nonzero fractional
    // damage truncates toward zero, including a negative (repair) multiplier.
    if (incoming.Flow.interceptArmor>0 && strike.Warhead) {
        const double versus=strike.Warhead->Versus(ArmorType(incoming.Flow.interceptArmor-1));
        if (versus!=0. && std::isfinite(versus)) {
            const int damage=int(std::clamp(double(strike.Strength)*versus,double(INT_MIN),double(INT_MAX)));
            e.original=~int(std::clamp<int64_t>(int64_t(incoming.Flow.interceptHealth)-damage,0,INT_MAX));
        }
    } else if (incoming.Flow.interceptArmor<0) e.original=~0;
    auto result=Decide(e);
    if (result.value<=0) return {};
    if (e.original<0 && (result.count&YR_B_INTERCEPT_TRACK))
        result.impact_damage=~e.original;
    else result.count=0;
    return result;
}
int InterceptArea(const BulletClass& strike,YR_BPointV1 pos,
    bool (*apply)(BulletClass*,const YR_BReplyV1&)) noexcept {
    if (!strike.IsActive || !strike.Class || !strike.Warhead || !apply || ReadOnlyScope::Active() ||
        !Enabled(YR_B_INTERCEPT_AREA) || !Enabled(YR_B_INTERCEPT) || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return -1;
    const double radius=double(strike.Warhead->SpreadFactor)*CELL_LEPTON;
    if (!(radius>0.) || !std::isfinite(radius)) return -1;
    auto e=Native(YR_B_INTERCEPT_AREA,0,strike.Firing_Owner(),strike.Firing_Unit());
    e.instance=strike.Fetch_ID();
    e.type_index=strike.Class->Fetch_ID();
    e.position=pos;
    const auto flight=InterceptFlight(strike);
    e.data.intercept={&flight,nullptr,{},-1,YR::Common::Scenario().generation,{},
        strike.Class->IsInvisible,strike.Warhead->SpreadFactor};
    const auto decision=Decide(e);
    if (!decision.value || decision.count>unsigned(Bullets.Count())) return -1;
    YR_ObjectRefV1 local[16]{};
    std::unique_ptr<YR_ObjectRefV1[]> extra;
    if (decision.count>16) {
        extra.reset(new(std::nothrow) YR_ObjectRefV1[decision.count]);
        if (!extra) return -1;
    }
    auto* keys=extra ? extra.get() : local;
    // Only provider-selected keys. Snapshot before the first nested contact
    // can replace the DLL buffer. No walk over the native projectile heap.
    const auto resolve=[](const YR_ObjectRefV1& key) {
        return const_cast<BulletClass*>(static_cast<const BulletClass*>(References::Resolve(key)));
    };
    unsigned used=0;
    uint64_t last=0;
    for (unsigned n=0;n<decision.count;++n) {
        const auto key=decision.projectiles[n];
        if (key.kind!=YR_REF_BULLET || key.registration<=last) return -1;
        last=key.registration;
        const auto* p=resolve(key);
        if (!p || p==&strike || !p->Class || !p->IsActive || p->IsInLimbo) return -1;
        if (p->SpawnNextAnim) continue;
        const double x=double(p->PositionCoord.X)-pos.x,y=double(p->PositionCoord.Y)-pos.y,
            z=double(p->PositionCoord.Z)-pos.z;
        if (x*x+y*y+z*z<=radius*radius) keys[used++]=key;
    }
    for (unsigned n=0;n<used;++n) {
        if (auto* p=resolve(keys[n])) apply(p,InterceptContact(strike,*p,pos));
    }
    return decision.value==1 ? 1 : 0;
}
int FieldLevel(const TechnoClass& unit,const WeaponTypeClass& weapon,int native) noexcept {
    if (!Enabled(YR_B_FIELD_LEVEL) || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running || native< -1 ||
        !unit.IsActive || unit.IsInLimbo || !unit.House || unit.Strength<=0 || unit.DestructionSettled)
        return native;
    const Coord p=unit.As_Coord();
    auto e=Native(YR_B_FIELD_LEVEL,native,unit.House,&unit);
    e.position={p.X,p.Y,p.Z};
    if (!e.actor.registration || !WorldPoint(e.position)) return native;
    e.type_index=weapon.Fetch_ID();
    e.data.field={weapon.Name(),nullptr,weapon.RadLevel,0,YR::Common::Scenario().generation};
    return Reduce(e,-1,INT32_MAX);
}
bool FieldLight(YR_BPointV1 p,int& ambient,int& red,int& green,int& blue) noexcept {
    if (restoringLight || !Enabled(YR_B_FIELD_LIGHT) || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running || !WorldPoint(p)) return false;
    auto e=Event(YR_B_FIELD_LIGHT,0);
    e.position=p;
    e.tick=Frame;
    e.data.field.generation=YR::Common::Scenario().generation;
    const auto choice=Decide(e);
    if (!choice.value || !choice.field_light) return false;
    const auto delta=*choice.field_light;
    auto fits=[](int base,int value) {
        const auto sum=int64_t(base)+value;
        return sum>=INT32_MIN && sum<=INT32_MAX;
    };
    if (!fits(ambient,delta.ambient) || !fits(red,delta.red) ||
        !fits(green,delta.green) || !fits(blue,delta.blue)) return false;
    if (delta.ambient || delta.red || delta.green || delta.blue) {
        const auto cell=Coord(p.x,p.y,p.z).As_Cell();
        if (fieldGeneration!=e.data.field.generation) {
            fieldTiles.clear();
            fieldGeneration=e.data.field.generation;
        }
        try { fieldTiles.insert(cell.Y*MAP_CELL_W+cell.X); }
        catch (...) { return false; }
        AssetCleanup()=ClearAssets;
    }
    ambient+=delta.ambient;
    red+=delta.red;
    green+=delta.green;
    blue+=delta.blue;
    return true;
}
static_assert(sizeof(YR_BFieldV1)<=sizeof(YR_BFlightV1));
bool FieldEmit(const BulletClass& shot,YR_BPointV1 p,int radius,int level) noexcept {
    if (!Enabled(YR_B_FIELD_EMIT) || !Rule || level<=0 || radius<0 || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        !WorldPoint(p) || !shot.WeaponType) return false;
    auto e=Native(YR_B_FIELD_EMIT,0,shot.Firing_Owner(),shot.Firing_Unit());
    e.instance=shot.Fetch_ID();
    e.type_index=shot.WeaponType->Fetch_ID();
    e.position=p;
    const YR_BFieldRulesV1 defaults{sizeof(defaults),Rule->RadDurationMultiple,Rule->RadApplicationDelay,
        Rule->RadLevelMax,Rule->RadLevelDelay,Rule->RadLightDelay,Rule->RadColor.Get_Red(),
        Rule->RadColor.Get_Green(),Rule->RadColor.Get_Blue(),Rule->RadLevelFactor,Rule->RadLightFactor,
        Rule->RadTintFactor,Rule->RadSiteWarhead ? Rule->RadSiteWarhead->Name() : nullptr};
    e.data.field={shot.WeaponType->Name(),&defaults,level,radius,YR::Common::Scenario().generation};
    return Reduce(e,1,1)==1;
}
static_assert(sizeof(YR_BWorldHitV1)<=sizeof(YR_BFlightV1));
bool WorldHit(const BulletClass& origin,YR_BPointV1 point) noexcept {
    if (!origin.Class || !origin.Warhead || ReadOnlyScope::Active() || !Enabled(YR_B_WORLD_HIT) ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running)
        return false;
    auto e=Native(YR_B_WORLD_HIT,0,origin.Firing_Owner(),origin.Firing_Unit(),origin.TarCom);
    e.position=point;
    e.instance=origin.ID;
    e.type_index=origin.Class->Fetch_ID();
    const auto damage=(int64_t(origin.Strength)*origin.DamageMultiplier)>>8;
    if (damage<=INT32_MIN || damage>INT32_MAX) return false;
    e.data.world_hit={origin.Warhead->Name(),origin.Warhead->Fetch_ID(),
        origin.WeaponType ? origin.WeaponType->Fetch_ID() : -1,int(damage),Aircraft.Count(),
        Buildings.Count(),Infantry.Count(),::Units.Count(),Technos.Count(),WorldAt};
    readingWorld=true;
    const auto choice=Decide(e);
    readingWorld=false;
    if (!choice.value) return false;
    if (!choice.count) return true;
    struct Entry { YR_TechnoRefV1 ref; YR_BHouseV1 owner; };
    Entry local[16]{};
    std::unique_ptr<Entry[]> storage;
    if (choice.count>16) {
        storage.reset(new(std::nothrow) Entry[choice.count]{});
        if (!storage) return false;
    }
    auto* rows=storage ? storage.get() : local;
    // Exactly two passes over the requested targets of one opt-in detonation.
    // Native registries reorder on deletion and callbacks can reuse DLL buffers.
    // Snapshot identities before the first effect, never retain object addresses.
    for (unsigned i=0;i<choice.count;++i) {
        auto ref=choice.selection[i];
        auto* t=Live(&ref);
        if (t && t->House && t->IsActive && !t->IsInLimbo && t->Strength>0 && !t->DestructionSettled)
            rows[i]={ref,HouseKey(t->House)};
    }
    const auto* wh=origin.Warhead;
    const auto* type=origin.Class;
    auto* weapon=origin.WeaponType;
    const auto strength=origin.Strength;
    const auto scale=origin.DamageMultiplier;
    const auto reflected=origin.ReflectedShot;
    const auto start=origin.SourceCoords;
    const auto speed=origin.Velocity;
    const auto firer=Live(&e.actor);
    const auto firingHouse=HouseKey(firer ? firer->House : nullptr);
    ReadOnlyScope guard;
    for (unsigned i=0;i<choice.count;++i) {
        const auto& row=rows[i];
        if (!row.ref.registration) continue;
        auto* t=Live(&row.ref);
        if (!t || !t->House || t->House!=House(row.owner) || !t->IsActive || t->IsInLimbo ||
            t->Strength<=0 || t->DestructionSettled) continue;
        auto* h=House(e.owner);
        if (e.owner.generation && !h) break;
        auto* a=Live(&e.actor);
        if (a && (a->House!=House(firingHouse) || !a->IsActive || a->IsInLimbo || a->Strength<=0 ||
            a->DestructionSettled)) a=nullptr;
        const auto at=t->As_Coord();
        if (!WorldPoint({at.X,at.Y,at.Z})) continue;
        const ShieldBurst burst(wh);
        if (choice.value==YR_B_WORLD_AREA) {
            Directional::Explosion intended(t);
            Explosion_Damage(at,int(damage),a,wh,true,h);
            continue;
        }
        // Use Detonate directly, without re-running flight, fuse or airburst.
        // A temporary native projectile owns this target even if the original
        // target or firer is removed by an earlier recipient.
        auto* shot=Create_Bullet(type,t,a,strength,wh,100,wh->IsBright);
        if (!shot) continue;
        shot->FiringOwnerSlot=h ? h->HeapID : -2;
        shot->FiringOwnerID=h ? h->Fetch_ID() : -1;
        shot->Set_Weapon_Type(weapon);
        shot->SourceCoords=start;
        shot->PositionCoord=shot->TargetCoords=at;
        shot->Velocity=speed;
        shot->DamageMultiplier=scale;
        shot->ReflectedShot=reflected;
        shot->Detonate(at);
        shot->Release();
    }
    return true;
}
bool Volley(const YR_BEventV1& event) noexcept {
    if (event.stage!=YR_B_VOLLEY || event.kind!=YR_B_BURST || ReadOnlyScope::Active() ||
        !Enabled(YR_B_VOLLEY) || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    const auto choice=Decide(event);
    return choice.value==1 && CommitBatch(event,choice);
}

void Ordnance(const YR_BEventV1& event) noexcept {
    if (ReadOnlyScope::Active() || !Enabled(YR_B_ORDNANCE) ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running) return;
    CommitBatch(event,Decide(event));
}
namespace {
ObjectClass *pulseFirst,*pulseCurrent;
bool pulseOpen;
int32_t __cdecl NextOccupant(void* context,YR_BOccupantV1* out) noexcept {
    if (!pulseOpen || context!=&pulseCurrent || !InCallback()) return -1;
    if (!out) { pulseCurrent=pulseFirst; return 1; }
    if (!pulseCurrent) return 0;
    auto* o=pulseCurrent;
    pulseCurrent=o->Next;
    *out={Ref(o),o->HeightAGL};
    if (o->Is_Techno()) {
        auto* t=static_cast<TechnoClass*>(o);
        out->immune_to_veins=t->TClass && t->TClass->IsImmuneToVeins;
        out->vein_proof=t->Has_Ability(ABILITY_VEIN_PROOF);
    }
    return 1;
}
}
bool CellPulse(AnimClass* a) noexcept {
    if (ReadOnlyScope::Active() || !a || !a->Type || !Rule || !a->IsActive || a->IsInert ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return true;
    YR_ObjectRefV1 ref{};
    if (!References::Find(YR_REF_ANIM,a->Fetch_ID(),&ref) || References::Resolve(ref)!=a) return true;
    const Coord p=a->Center_Coord();
    if (!Map.Is_Valid(p.As_Cell())) return true;
    auto& cell=Map[p];
    auto e=Native(YR_B_CELL_PULSE,0,a->Owner,a->OwnerObject);
    e.instance=a->Fetch_ID(); e.kind=YR_B_ANIM_TICK;
    e.type_index=a->Type->Fetch_Heap_ID(); e.position={p.X,p.Y,p.Z};
    e.data.pulse={int(cell.Overlay),cell.OverlayData,int(cell.Ramp),a->Type->IsVeins,
        Rule->VeinDamage,&pulseCurrent,NextOccupant};
    // Lazy single-cell iteration. No snapshot allocation or world search.
    pulseOpen=true;
    pulseFirst=cell.Cell_Occupier();
    const auto r=Decide(e);
    pulseOpen=false;
    pulseFirst=pulseCurrent=nullptr;
    if (r.count) {
        e.data.ordnance={};
        if (!CommitBatch(e,r)) return true;
        if (References::Resolve(ref)!=a) return false;
    }
    if (r.value==1) a->UnableToContinue=true;
    return true;
}

void Kill(const TechnoClass* victim,const TechnoClass* actor,const HouseClass* owner,bool captured) noexcept {
    if (!victim || !victim->TClass) return;
    const bool report=Enabled(YR_B_KILL);
    const bool local=PlayerPtr && Enabled(YR_B_LOCAL_LOSS);
    if (!report && !local) return;
    static_assert(sizeof(YR_BEventV1{}.data.local_loss)<=sizeof(YR_BFlightV1));
    auto e=Native(YR_B_KILL,0,owner,actor,victim);
    const auto p=victim->Center_Coord();
    e.position={p.X,p.Y,p.Z};
    e.instance=victim->Fetch_ID();
    e.type_index=victim->TClass->Fetch_Heap_ID();
    e.data.kill={HouseKey(victim->House),int(victim->Fetch_RTTI()),e.type_index,
        actor ? int(actor->Fetch_RTTI()) : -1,actor && actor->TClass ? actor->TClass->Fetch_Heap_ID() : -1,
        victim->TClass->Points,captured};
    auto& k=e.data.kill;
    k.veteran_rank=victim->Veterancy.Is_Elite() ? 2 : victim->Veterancy.Is_Veteran() ? 1 : 0;
    k.mind_controlled=victim->IsMindControlled();
    k.killer_allies=owner ? owner->Allied_House_Mask() : 0;
    if (const auto* h=victim->House) {
        k.victim_allies=h->Allied_House_Mask();
        k.neutral=h->Class && !_stricmp(h->Class->Name(),"Neutral");
    }
    if (report) Reduce(e);
    if (local) {
        const auto details=k;
        e.stage=YR_B_LOCAL_LOSS;
        e.data.local_loss={&details,HouseKey(PlayerPtr),victim->TClass->Name(),int(Session.MultiplayerObserver)};
        Reduce(e);
    }
}
static void AlertAt(uint32_t stage,const TechnoClass* t,const TechnoClass* attacker,const HouseClass* source,
    const WarheadTypeClass* wh,int amount) noexcept {
    if (!Enabled(stage) || !t || !t->House || !t->TClass || !t->House->Is_Player_Control() ||
        amount<=0) return;
    const auto* type=t->TClass;
    const auto p=t->Get_Coord();
    if (!source && attacker) source=attacker->House;
    const bool visible=InViewport({p.X,p.Y,p.Z});
    auto e=Native(stage,0,t->House,t,attacker);
    const bool building=t->Fetch_RTTI()==RTTI_BUILDING;
    e.kind=building && static_cast<const BuildingTypeClass*>(type)->IsVehicle();
    e.instance=t->Fetch_ID(); e.type_index=type->Fetch_Heap_ID();
    e.position={p.X,p.Y,p.Z};
    e.data.alert={HouseKey(source),wh ? wh->Fetch_ID() : -1,wh && wh->Malicious,
        source && unsigned(source->HeapID)<32 && (t->House->Allied_House_Mask()&(1u<<source->HeapID)),
        visible,t->IsInPlayfield,type->IsInsignificant,type->Spawned,
        type->VoiceFeedback.Count() ? type->VoiceFeedback[0] : -1,
        type->VoiceAttack.Count() ? type->VoiceAttack[0] : -1,amount,building};
    const auto r=Decide(e);
    char eva[64]{};
    if (r.value&YR_B_ALERT_EVA) {
        if (!r.palette_file || !*r.palette_file || strnlen(r.palette_file,sizeof(eva))>=sizeof(eva)) return;
        strcpy_s(eva,r.palette_file);
    }
    // Use native localized radar suppression only on an accepted alert.
    if ((r.value&YR_B_ALERT_RADAR) && Map.Is_Valid(p.As_Cell()))
        RadarEventClass::Create(RADAREVENT_COMBAT,p.As_Cell());
    if (eva[0]) VoxClass::Play(eva);
    else if ((r.value&YR_B_ALERT_SOUND) && unsigned(r.dx)<unsigned(VocArray.Count()) && VocArray[r.dx])
        VocClass::PlayGlobal(r.dx,1.0f,0x2000);
}
void CombatNotice(const TechnoClass* t,const TechnoClass* attacker,const HouseClass* source,
    const WarheadTypeClass* wh,int amount) noexcept {
    AlertAt(YR_B_ALERT,t,attacker,source,wh,amount);
}
void PreviewNotice(const TechnoClass* t,const TechnoClass* attacker,const HouseClass* source,
    const WarheadTypeClass* wh,int amount) noexcept {
    AlertAt(YR_B_ALERT_PREVIEW,t,attacker,source,wh,amount);
}
bool ReadyVoice(TechnoClass* actor,const TechnoClass* builder) noexcept {
    if (!Enabled(YR_B_READY_VOICE) || !actor || !actor->House || !actor->House->Is_Player_Control()) return false;
    auto e=Native(YR_B_READY_VOICE,-2,actor->House,actor,builder);
    const auto p=actor->Center_Coord();
    e.position={p.X,p.Y,p.Z};
    e.type_index=actor->TClass ? actor->TClass->Fetch_Heap_ID() : -1;
    const int choice=Reduce(e,-2,131071);
    if (choice<0) return choice==-1;
    const auto index=choice&65535;
    if (index>=VocArray.Count()) return false;
    if (choice>=65536) { actor->QueueVoice(index); return true; }
    VocClass::PlayAt(index,p);
    return false;
}
bool Voice(unsigned kind,TechnoClass* actor,const AbstractClass* target,int amount,int wh) noexcept {
    if (!Enabled(YR_B_VOICE) || !actor || !actor->House ||
        (kind!=YR_B_FREE_VOICE && !actor->House->Is_Player_Control())) return false;
    if (kind==YR_B_GRINDER_VOICE) {
        if (!target || target->Fetch_RTTI()!=RTTI_BUILDING) return false;
        const auto* type=static_cast<const BuildingClass*>(target)->Class;
        if (!type || !type->Grinding) return false;
    }
    if (kind==YR_B_MOVE_VOICE && actor->Is_Foot()) target=static_cast<FootClass*>(actor)->NavCom;
    auto e=Native(YR_B_VOICE,-2,actor->House,actor,target);
    e.kind=kind;
    e.instance=actor->Fetch_ID();
    e.type_index=actor->TClass ? actor->TClass->Fetch_Heap_ID() : -1;
    const auto p=kind==YR_B_FREE_VOICE ? Coord(actor->Position) : actor->Center_Coord();
    e.position={p.X,p.Y,p.Z};
    e.data.combat.distance=amount;
    e.data.combat.warhead=wh;
    e.data.combat.self_owned=actor->HasAnyLink();
    if (kind==YR_B_ATTACK_VOICE) {
        e.data.combat.weapon=amount;
        e.data.combat.armor=actor->Veterancy.Is_Elite();
    } else if (kind==YR_B_MOVE_VOICE) {
        e.data.combat.weapon=actor->Fetch_RTTI()==RTTI_AIRCRAFT && actor->TClass &&
            static_cast<const AircraftTypeClass*>(actor->TClass)->IsCarryall;
        e.data.combat.armor=target && target->Is_Foot();
    }
    const int voc=Reduce(e,-2,VocArray.Count()-1);
    if (voc>=0) {
        if (kind==YR_B_HIT_VOICE || kind==YR_B_FREE_VOICE) VocClass::PlayAt(voc,p);
        else actor->QueueVoice(voc);
    } else if (kind==YR_B_GRINDER_VOICE && voc==-1) {
        // Explicit silence supersedes the pending reply only. Leave playback
        // and the native fallback (-2) alone.
        actor->QueuedVoiceIndex=UINT_MAX;
    }
    return voc!=-2;
}
