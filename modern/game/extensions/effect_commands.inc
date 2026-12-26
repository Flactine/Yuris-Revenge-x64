// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions after Obs::PAE. External commands run only
// from an authorized simulation observer. Edits invalidate derived state;
// an inspection must never invoke Rebuild (which can change reload timers).
static int EditLayers(TechnoClass& receiver,TechnoClass& source,const WeaponTypeClass* gun,
                      const YR_BLayerEditV1& edit,int& applied,int& removed)
{
    using namespace Obs::PAE;
    const auto* api=Api();
    if (!api) return YR_SIM_REJECTED;
    const auto adds=edit.add_count, drops=edit.remove_count;
    if (edit.flags>31 || (!adds && !drops) || adds>YR_EFFECT_MAX_ITEMS ||
        drops>YR_EFFECT_MAX_ITEMS-adds || (adds && !edit.add) || (drops && !edit.remove))
        return YR_SIM_BAD_ARGUMENT;
    struct Limit { unsigned minimum,maximum,total=0,used=0; };
    std::map<std::string,Limit,std::less<>> limits;
    // Resolve borrowed names to canonical IDs before publishing any edit.
    // Work is bounded by the submitted list and this one recipient.
    for (unsigned i=0;i<drops;++i) {
        const auto& d=edit.remove[i];
        if (!d.name || !*d.name || strnlen(d.name,64)>=64) return YR_SIM_BAD_ARGUMENT;
        const auto* r=Definition(*api,d.name);
        if (!r) {
            if (edit.flags&YR_B_SKIP_UNKNOWN) continue;
            return YR_SIM_REJECTED;
        }
        if (!limits.try_emplace(r->name,Limit{r->cumulative ? d.minimum : 0,d.maximum}).second)
            return YR_SIM_BAD_ARGUMENT;
    }
    auto* prior=Find(receiver);
    State staged;
    if (prior) staged.effects=prior->effects;
    const int origin=gun ? (gun->WarheadPtr ? gun->WarheadPtr->Fetch_ID() : 0) : receiver.Fetch_ID();
    const unsigned kind=gun ? YR_B_ORIGIN_WARHEAD : YR_B_ORIGIN_TECHNO;
    Binding options{};
    options.refresh_all=(edit.flags&YR_B_REFRESH_ALL)!=0;
    options.refresh_on_attach=(edit.flags&YR_B_REFRESH_ATTACH)!=0;
    options.same_source=(edit.flags&YR_B_SAME_SOURCE)!=0;
    int accepted=0,erased=0;
    for (unsigned i=0;i<adds;++i) {
        const auto& a=edit.add[i];
        if (!a.id || !*a.id || strnlen(a.id,64)>=64 || a.duration< -1 || a.initial<0 || a.delay< -1 ||
            a.recreate< -1 || a.self_owned) return YR_SIM_BAD_ARGUMENT;
        const auto* r=Definition(*api,a.id);
        if (!r) {
            if (edit.flags&YR_B_SKIP_UNKNOWN) continue;
            return YR_SIM_REJECTED;
        }
        YR_AttachItemV1 row{a.id,a.duration,edit.flags&YR_B_DELAY ? a.initial : 0,a.delay,a.recreate};
        if (Insert(receiver,staged,*r,a.duration,source.Fetch_ID(),0,origin,&row,&options,
                   source.House ? source.House->Fetch_ID() : 0,kind)) ++accepted;
    }
    if (staged.effects.size()>1048576) return YR_SIM_REJECTED;
    Changes changes;
    if (!limits.empty()) {
        // Count once to apply minimums before compaction. Stack limits are
        // per type, not per source. Passenger grants cannot be removed here.
        for (const auto& e:staged.effects) {
            auto it=limits.find(e.id);
            if (it!=limits.end() && e.start<=Frame && !Expired(e)) ++it->second.total;
        }
        std::erase_if(staged.effects,[&](Instance& e) {
            if (e.channel==Passenger) return false;
            const auto it=limits.find(e.id);
            if (it==limits.end()) return false;
            auto& rule=it->second;
            if (rule.total<rule.minimum || (rule.maximum && rule.used>=rule.maximum)) return false;
            ++rule.used;
            ++erased;
            changes.Add(e,YR_B_REMOVE_LAYER);
            if (e.recreate<0) return true;
            Schedule(e,e.recreate);
            return false;
        });
    }
    if (accepted || erased) {
        // Preview only if needed for final stack counts. Running trigger
        // actions inside Fire_At could invalidate the firing object.
        if (!changes.rows.empty()) Rebuild(receiver,staged,*api,0,false,true);
        // Event-only reconciliation: all allocations precede the commit.
        // Staging may remove a lease, but previews never retire live art.
        std::set<int> retainedArt;
        for (const auto& item:staged.effects) if (item.animation) retainedArt.insert(item.animation);
        auto& live=prior ? *prior : Need(receiver);
        live.effects.swap(staged.effects);
        live.publishLayers=live.dirty=true;
        for (auto& item:staged.effects)
            if (item.animation && !retainedArt.contains(item.animation)) Obs::EndAttached(item);
        if (!changes.rows.empty()) {
            live.active.swap(staged.active);
            changes.Publish(receiver,live,*api);
        }
        PublishLayers(receiver,live);
    }
    applied=accepted;
    removed=erased;
    return YR_SIM_SAMPLED;
}
void Battle::LayerInput(TechnoClass& source,AbstractClass* recipient,const WeaponTypeClass* gun,
                        HouseClass* infiltrator) noexcept
{
    if (!Enabled(YR_B_LAYER_INPUT) || !recipient || !recipient->Is_Techno() || !source.TClass ||
        (!gun && (recipient!=&source || !infiltrator || source.Fetch_RTTI()!=RTTI_BUILDING))) return;
    auto& receiver=*static_cast<TechnoClass*>(recipient);
    if (!receiver.IsActive || receiver.IsInLimbo || receiver.Strength<=0) return;
    auto e=Native(YR_B_LAYER_INPUT,0,source.House,&source,recipient);
    e.kind=gun ? 1 : 2;
    e.instance=gun ? gun->Fetch_ID() : source.Fetch_ID();
    e.type_index=gun ? (gun->WarheadPtr ? gun->WarheadPtr->Fetch_ID() : -1) : source.TClass->Fetch_Heap_ID();
    auto& d=e.data.edit;
    d.name=gun ? gun->Name() : source.TClass->Name();
    d.other=HouseKey(infiltrator);
    const auto reply=Decide(e);
    if (!reply.edits) return;
    try { d.status=EditLayers(receiver,source,gun,*reply.edits,d.applied,d.removed); }
    catch (...) { d.status=YR_SIM_REJECTED; }
    if (Enabled(YR_B_LAYER_COMMIT)) {
        e.stage=YR_B_LAYER_COMMIT;
        Reduce(e,0,0);
    }
}
void Battle::EndingLayers(const TechnoClass& unit) noexcept
{
    using namespace Obs::PAE;
    auto* p=Find(unit);
    if (!p || p->effects.empty()) return;
    const auto* api=Api();
    if (!api) return;
    Changes changes;
    // Only the dying recipient, once at the native settlement boundary.
    for (const auto& item:p->effects)
        if (item.applied && !Expired(item)) changes.Add(item,YR_B_DEATH_LAYER);
    changes.Publish(const_cast<TechnoClass&>(unit),*p,*api);
    FireExpireShots(const_cast<TechnoClass&>(unit),p,changes,true);
}
int ActivePhobosTypes(const TechnoClass& unit) noexcept
{
    using namespace Obs::PAE;
    const auto* api=Api();
    if (!api) return -1;
    const auto* p=Find(unit);
    if (!p || unit.DestructionSettled) return 0;
    if (!p->dirty && p->inputs.rules==rulesEpoch && p->due>Frame && !(p->watch&(Power|Dynamic))) return p->activeTypes;
    try {
        // Only a dirty/timed/dynamic recipient needs a current answer before
        // its next native tick. Deduplicate active stacks in this call only.
        std::set<std::string_view> types;
        for (const auto& layer:p->effects) {
            if (layer.start>Frame || Expired(layer)) continue;
            const auto* r=Definition(*api,layer.id);
            if (!r) continue;
            auto scratch=layer;
            if (Discard(const_cast<TechnoClass&>(unit),scratch,*r,0)) continue;
            if (r->powered && YR::ECS::EffectInputs::Offline(unit)) continue;
            types.emplace(layer.id);
        }
        return int(types.size());
    } catch (...) { return -1; }
}

int CommandAttachWithOptions(TechnoClass& unit,TechnoClass* source,const YR_EffectItemV1* items,
                             uint32_t count,bool hasDelay,bool skipUnknown,int origin=0,
                             int houseId=0,uint32_t kind=0,uint32_t flags=0) noexcept
{
    using namespace Obs::PAE;
    const auto* api=Api();
    if (!api) return -1;
    try {
        // Insert can replace existing layers. Stage only this recipient's
        // lease list so a failed command cannot leave partial replacements.
        auto* prior=Find(unit);
        State staged;
        if (prior) staged.effects=prior->effects;
        int applied=0;
        Binding opts{};
        opts.refresh_all=(flags&YR_B_REFRESH_ALL)!=0;
        opts.refresh_on_attach=(flags&YR_B_REFRESH_ATTACH)!=0;
        opts.same_source=(flags&YR_B_SAME_SOURCE)!=0;
        for (uint32_t i=0;i<count;++i) {
            const auto& row=items[i];
            const auto* rule=Definition(*api,row.id);
            if (!rule) {
                if (skipUnknown) continue;
                return -1;
            }
            const YR_AttachItemV1 item{row.id,row.duration,hasDelay ? row.initial : 0,row.delay,row.recreate};
            if (Insert(unit,staged,*rule,row.duration,source ? source->Fetch_ID() : 0,
                       row.self_owned ? Innate : 0,origin,&item,flags ? &opts : nullptr,houseId,kind)) ++applied;
        }
        if (staged.effects.size()>1048576) return -1;
        if (applied) {
            auto& live=prior ? *prior : Need(unit);
            live.effects.swap(staged.effects);
            live.publishLayers=live.dirty=true;
            if (unit.Tag) Rebuild(unit,live,*api,0,true);
            else PublishLayers(unit,live);
        }
        return applied;
    } catch (...) { return -1; }
}

int ReadBattleLayer(const TechnoClass& unit,int index,YR_BLayerV1* out) noexcept {
    const auto* p=Obs::PAE::Find(unit);
    const auto n=p ? p->effects.size() : 0;
    if (index!= -1 && size_t(index)>=n) return 0;
    YR_BLayerV1 layer{sizeof(layer),uint32_t(n)};
    if (index>=0) {
        layer=Obs::PAE::Snapshot(p->effects[index],uint32_t(n));
        if (out->struct_size>=sizeof(YR_BLayerInfoV1)) {
            YR_BLayerInfoV1 info{layer};
            info.base.struct_size=sizeof(info);
            try { Obs::PAE::Inspect(const_cast<TechnoClass&>(unit),p->effects[index],info); }
            catch (...) { return 0; }
            // Old readers advertise exactly the prefix they own. Projection
            // is read-only even when a status icon asks about a cooldown.
            if (out->struct_size>=sizeof(YR_BLayerArmorV1)) {
                const auto& item=p->effects[index];
                const int known=info.state==YR_B_LIVE_LAYER;
                const int remaining=known ? int(std::clamp<int64_t>(item.armorReady-Frame,0,INT_MAX)) : 0;
                YR_BLayerArmorV1 timing{info,known,remaining};
                if (out->struct_size>=sizeof(YR_BLayerIdentityV1)) {
                    timing.base.base.struct_size=sizeof(YR_BLayerIdentityV1);
                    *reinterpret_cast<YR_BLayerIdentityV1*>(out)={timing,item.serial};
                } else {
                    timing.base.base.struct_size=sizeof(timing);
                    *reinterpret_cast<YR_BLayerArmorV1*>(out)=timing;
                }
            } else *reinterpret_cast<YR_BLayerInfoV1*>(out)=info;
            return 1;
        }
    }
    *out=layer;
    return 1;
}
int CommandAttach(TechnoClass& unit,TechnoClass* source,const YR_EffectItemV1* items,uint32_t count) noexcept
{
    return CommandAttachWithOptions(unit,source,items,count,true,false);
}

int CommandDetachFrom(TechnoClass& unit,bool groups,const char* const* ids,uint32_t count,
                      const YR_BLayerFilterV1* f) noexcept
{
    using namespace Obs::PAE;
    const auto* api=Api();
    if (!api) return -1;
    auto* p=Find(unit);
    if (!p || p->effects.empty()) return 0;
    try {
        const auto less=[](const char* a,const char* b){return _stricmp(a,b)<0;};
        std::set<const char*,decltype(less)> names(ids,ids+count,less);
        // Preflight optional group metadata before mutation. Cache one
        // decision per type to avoid a filter-list walk for every layer.
        std::map<std::string_view,bool> matches;
        std::vector<size_t> selected;
        for (size_t i=0;i<p->effects.size();++i) {
            const auto& layer=p->effects[i];
            if (layer.channel==Passenger) continue;
            if (f && ((f->source_kind!=-1 && unsigned(f->source_kind)!=layer.sourceKind) ||
                      (f->origin_id!=-1 && f->origin_id!=layer.origin) ||
                      (f->invoker_id!=-1 && f->invoker_id!=layer.invoker) ||
                      (f->house_id!=-1 && f->house_id!=layer.sourceHouseId))) continue;
            if (!groups) {
                if (names.contains(layer.id)) selected.push_back(i);
                continue;
            }
            auto [it,fresh]=matches.try_emplace(layer.id,false);
            if (fresh) {
                const auto* r=Definition(*api,layer.id);
                if (!r || r->struct_size<sizeof(YR_AttachGroupedRuleV1)) return -1;
                const auto& grouped=*reinterpret_cast<const YR_AttachGroupedRuleV1*>(r);
                if (grouped.group_count && !grouped.groups) return -1;
                for (uint32_t j=0;j<grouped.group_count;++j) {
                    if (!grouped.groups[j]) return -1;
                    if (names.contains(grouped.groups[j])) { it->second=true; break; }
                }
            }
            if (it->second) selected.push_back(i);
        }
        if (selected.empty()) return 0;
        size_t next=0;
        Changes changes;
        // A throwing rule provider during projected-count evaluation must
        // leave the live list intact. No copy without edge subscriptions.
        State staged;
        const bool publish=Battle::Enabled(YR_B_LAYER_CHANGE);
        if (publish) staged.effects=p->effects;
        auto& rows=publish ? staged.effects : p->effects;
        // Stable compaction. The predicate examines the original position
        // before the corresponding row can be moved into an earlier gap.
        std::erase_if(rows,[&](Instance& layer) {
            if (next==selected.size() || &layer!=&rows[selected[next]]) return false;
            ++next;
            changes.Add(layer,YR_B_REMOVE_LAYER);
            if (layer.recreate<0) return true;
            Schedule(layer,layer.recreate);
            return false;
        });
        if (publish) {
            Rebuild(unit,staged,*api,0,false,true);
            p->effects.swap(staged.effects);
            p->active.swap(staged.active);
        }
        p->publishLayers=p->dirty=true;
        if (publish) changes.Publish(unit,*p,*api);
        PublishLayers(unit,*p);
        return int(selected.size());
    } catch (...) { return -1; }
}

int CommandDetach(TechnoClass& unit,bool groups,const char* const* ids,uint32_t count) noexcept
{
    return CommandDetachFrom(unit,groups,ids,count,nullptr);
}

static bool CanTransferEffect(const YR_AttachRuleV1& rule,const Obs::PAE::Instance& layer,
                              const char* target) noexcept
{
    using namespace Obs::PAE;
    if (layer.channel==Passenger || (layer.channel>=Low && layer.channel!=Innate)) return false;
    if (rule.struct_size<sizeof(YR_AttachTransferRuleV1)) return layer.channel<Low;
    const auto& ext=*reinterpret_cast<const YR_AttachTransferRuleV1*>(&rule);
    if (!ext.transfer || (ext.transfer<0 && layer.channel==Innate)) return false;
    return TypeEligible(rule,target);
}
int CommandTransfer(TechnoClass& from,TechnoClass& to) noexcept
{
    using namespace Obs::PAE;
    const auto* api=Api();
    const auto* type=to.Techno_Type_Class();
    if (!api || &from==&to || !type) return -1;
    auto* source=Find(from);
    if (!source || source->effects.empty()) return 0;
    try {
        // Counts borrow source IDs only during preflight. A stack conflict
        // rejects the whole transfer instead of expiring a target's layer.
        std::map<std::string_view,int> remaining;
        std::vector<size_t> selected;
        size_t amount=0;
        for (const auto& row:source->effects) {
            if (Expired(row)) continue;
            const auto* rule=Definition(*api,row.id);
            if (!rule || !rule->limit) return -1;
            if (!CanTransferEffect(*rule,row,type->Name()) || !RecipientAllowed(to,*rule)) continue;
            auto [it,fresh]=remaining.try_emplace(row.id);
            if (fresh) {
                it->second=rule->limit<0 ? 1048576 : rule->limit;
            }
            if (--it->second<0) return -1;
            selected.push_back(size_t(&row-source->effects.data()));
            ++amount;
        }
        if (!amount) return 0;
        auto* target=Find(to);
        if (target) {
            for (const auto& row:target->effects) {
                if (Expired(row)) continue;
                const auto it=remaining.find(row.id);
                if (it!=remaining.end() && --it->second<0) return -1;
            }
        }
        remaining.clear();
        const size_t total=amount+(target ? target->effects.size() : 0);
        if (total>1048576) return -1;
        auto fresh=target ? nullptr : std::make_unique<State>();
        auto& destination=target ? *target : *fresh;
        destination.effects.reserve(total);
        if (fresh) Obs::Ensure(to).ph=std::move(fresh);
        // All allocations have succeeded. Copy lease records verbatim, then
        // compact only the source. Passenger bindings never migrate.
        size_t next=0;
        std::erase_if(source->effects,[&](Instance& row) {
            if (next==selected.size() || &row!=&source->effects[selected[next]]) return false;
            ++next;
            destination.effects.push_back(row);
            // Ownership changes at this edge. Recreate under the recipient;
            // a saved native animation ID must never be borrowed by two units.
            Obs::EndAttached(row);
            destination.effects.back().animation=0;
            destination.effects.back().resetAnimation=0;
            return true;
        });
        source->publishLayers=destination.publishLayers=true;
        source->dirty=destination.dirty=true;
        LayerOrder::Commit(to,destination,&from);
        LayerOrder::Commit(from,*source);
        if (Battle::Enabled(YR_B_LAYER_MOVED)) {
            auto e=Battle::Native(YR_B_LAYER_MOVED,0,from.House,&from,&to);
            e.kind=int(amount);
            e.instance=int(total-amount);
            Battle::Reduce(e,0,0);
        }
        // Import clock state by serial before compacting the donor views.
        PublishLayers(to,destination,&from);
        PublishLayers(from,*source);
        return int(amount);
    } catch (...) { return -1; }
}
