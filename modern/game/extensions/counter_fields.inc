// SPDX-License-Identifier: GPL-3.0-or-later
// Included in counter_runtime.cpp. Membership belongs to the firing unit.
// The policy still owns meter math and the recipient's normal tier update.
static const YR_CounterLifecycleV1* Lifecycle() {
    auto* api=Policies::Tail<YR_CounterLifecycleV1>(YR_COUNTER_SERVICE);
    return api && static_cast<const void*>(api)==Policy() ? api : nullptr;
}
static const YR_CounterLifecycleV1* FieldAPI() {
    auto* api=Lifecycle();
    return api && api->charge && api->contribute ? api : nullptr;
}
static YR_CounterEventV1 OwnerEvent(TechnoClass& u,Context& c) {
    c.unit=&u; c.house=u.House; c.kind=YR_CT_RECOVER;
    c.at[YR_CT_UNIT]=&u.CounterData;
    c.at[YR_CT_HOUSE]=u.House ? &u.House->CounterData : nullptr;
    auto* type=u.Techno_Type_Class();
    YR_CounterEventV1 e{};
    e.struct_size=sizeof(e); e.event=c.kind; e.frame=Frame;
    e.context=&c; e.get=get; e.put=put;
    e.unit=type->Name(); e.unit_type=type->Fetch_ID(); e.health=u.Strength;
    e.max_health=type->MaxStrength; e.aircraft=u.Fetch_RTTI()==RTTI_AIRCRAFT;
    return e;
}
void Converted(TechnoClass& u,const TechnoTypeClass& previous) {
    EffectSubject::Converted(u);
    const auto* api=Lifecycle();
    if (!api || !api->retype) return;
    Context c{};
    auto e=OwnerEvent(u,c);
    e.id=e.unit; e.unit=previous.Name();
    e.source_fields|=YR_CT_SOURCE_CLOCK_UPDATE;
    e.attach=attach; e.effect=effect;
    api->retype(&e);
}
static TechnoClass* FieldTarget(int id) {
    auto* entry=TargetTracker.Find_Index(id);
    return entry && entry->Data && entry->Data->Is_Techno() ? static_cast<TechnoClass*>(entry->Data) : nullptr;
}
// Borrow the existing rule pass. Save one-based table ordinals, not
// pointers or object tracker IDs (warheads are not tracked technos).
static std::map<const WarheadTypeClass*,int> fieldWarheads;
void BindWarhead(int index) {
    if (unsigned(index)<unsigned(Warheads.Count()) && Warheads[index])
        fieldWarheads.emplace(Warheads[index],index+1);
}
static int32_t __cdecl LinkField(void* raw,uint32_t meter,uint32_t impact) noexcept {
    auto& c=*static_cast<Context*>(raw);
    auto* source=c.target;
    if (!source || source==c.unit || !c.unit || !meter || !impact || !source->IsActive || source->IsInLimbo ||
        source->Strength<=0 || source->DestructionSettled || c.unit->Fetch_ID()<=0) return 0;
    const auto* wh=c.fieldWarhead;
    if (wh && !wh->AffectsAllies && source->House && c.house && source->House->Is_Ally(c.house)) return 0;
    try {
        auto*& book=source->CounterData;
        if (!book) book=new CounterLedger;
        if (!book->fields) book->fields=std::make_unique<SourceFields>();
        auto& fields=*book->fields;
        auto it=fields.find(meter);
        const int id=c.unit->Fetch_ID();
        const bool fresh=it==fields.end();
        if (fresh && fields.size()>=limit) return 0;
        FieldHit hit{};
        hit.impact=impact;
        hit.armor=c.fieldArmor;
        if (wh) {
            const auto found=fieldWarheads.find(wh);
            if (found!=fieldWarheads.end()) hit.warhead=found->second;
        }
        if (const auto* b=c.blast) {
            if (b->warhead->SpreadFactor>0) {
                hit.x=b->x; hit.y=b->y; hit.z=b->z;
                hit.radius=double(b->warhead->SpreadFactor)*CELL_LEPTON;
            }
        }
        if (fresh) {
            fields.emplace(meter,SourceField{hit,{id}});
            return 1;
        }
        auto& f=it->second;
        if (f.targets.size()>=limit && !f.targets.contains(id)) return 0;
        const bool added=f.targets.insert(id).second;
        // A single-target warhead replaces an older target set immediately.
        // A direct ReceiveDamage with positive spread has no circle to test.
        if (wh && wh->SpreadFactor<=0 && f.targets.size()>1) {
            const auto* api=FieldAPI();
            for (auto m=f.targets.begin();m!=f.targets.end();) {
                if (*m==id) { ++m; continue; }
                auto* prior=FieldTarget(*m);
                if (api && prior && prior->CounterData && prior->Techno_Type_Class()) {
                    Context old{};
                    auto e=OwnerEvent(*prior,old);
                    api->contribute(&e,meter,f.hit.impact,1);
                }
                m=f.targets.erase(m);
            }
        }
        f.hit=hit;
        return added ? 1 : 2;
    } catch (...) { return 0; }
}
static bool FieldActive(const TechnoClass& a) {
    return a.IsActive && !a.IsInLimbo && a.Strength>0 && !a.DestructionSettled && a.Techno_Type_Class();
}
static bool InField(const TechnoClass& u,const FieldHit& hit) {
    if (!hit.radius) return true; // direct hit without an explosion circle
    const auto p=u.Get_Coord();
    const double x=double(p.X)-hit.x,y=double(p.Y)-hit.y,z=double(p.Z)-hit.z;
    return x*x+y*y+z*z<=hit.radius*hit.radius;
}
static void AdvanceFields(TechnoClass& source,bool stop) noexcept {
    auto& fields=source.CounterData->fields;
    const auto* api=FieldAPI();
    if (!api) { fields.reset(); return; }
    stop=stop || !FieldActive(source) || source.Deactivated || source.IsUnderEMP() || source.IsImmobilized ||
        source.CurrentMission==MISSION_MOVE || source.CurrentMission==MISSION_QMOVE ||
        source.CurrentMission==MISSION_STOP || source.CurrentMission==MISSION_RETREAT ||
        (source.Techno_Type_Class()->MaxAmmo>0 && source.Ammo<=0);
    // Exactly the hit set, once per source AI (or final withdrawal).
    // contribute can write existing rows only. It cannot fire or grant AE.
    for (auto f=fields->begin(); f!=fields->end();) {
        const auto& hit=f->second.hit;
        auto& members=f->second.targets;
        const auto* wh=hit.warhead>0 && hit.warhead<=Warheads.Count() ? Warheads[hit.warhead-1] : nullptr;
        for (auto it=members.begin(); it!=members.end();) {
            auto* u=FieldTarget(*it);
            bool keep=false;
            if (u && u->CounterData && u->Techno_Type_Class()) {
                Context c{};
                auto e=OwnerEvent(*u,c);
                const bool remove=stop || !FieldActive(*u) || !InField(*u,hit);
                // Sample 100 points through the native integer armor and MaxDamage
                // calculation without emitting a second damage callback.
                if (!remove) e.armor=wh ? Battle::EstimateDamage(100,wh,*u,0)/100. : hit.armor;
                keep=api->contribute(&e,f->first,hit.impact,remove)>0 && !remove;
            }
            if (keep) ++it;
            else it=members.erase(it);
        }
        if (members.empty()) f=fields->erase(f);
        else ++f;
    }
    if (fields->empty()) fields.reset();
}
void EndFields(TechnoClass& u) noexcept {
    if (u.CounterData && u.CounterData->fields) AdvanceFields(u,true);
}
