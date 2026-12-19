// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions after Obs::PAE. External commands run only
// from an authorized simulation observer. Edits invalidate derived state;
// an inspection must never invoke Rebuild (which can change reload timers).
int ActivePhobosTypes(const TechnoClass& unit) noexcept
{
    using namespace Obs::PAE;
    const auto* api=Api();
    if (!api) return -1;
    const auto* p=Find(unit);
    if (!p) return 0;
    if (!p->dirty && p->due>Frame && !(p->watch&(Power|Dynamic))) return p->activeTypes;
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
            if (r->powered && (unit.Deactivated || unit.IsUnderEMP() ||
                (unit.House && unit.House->Power<unit.House->Drain) ||
                (unit.Fetch_RTTI()==RTTI_BUILDING && !unit.IsPowerOnline()))) continue;
            types.emplace(layer.id);
        }
        return int(types.size());
    } catch (...) { return -1; }
}

int CommandAttach(TechnoClass& unit,TechnoClass* source,const YR_EffectItemV1* items,uint32_t count) noexcept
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
        for (uint32_t i=0;i<count;++i) {
            const auto& row=items[i];
            const auto* rule=Definition(*api,row.id);
            if (!rule) return -1;
            const YR_AttachItemV1 item{row.id,row.duration,row.initial,row.delay,row.recreate};
            if (Insert(staged,*rule,row.duration,source ? source->Fetch_ID() : 0,
                       row.self_owned ? Innate : 0,0,&item)) ++applied;
        }
        if (staged.effects.size()>1048576) return -1;
        if (applied) {
            auto& live=prior ? *prior : Need(unit);
            live.effects.swap(staged.effects);
            live.dirty=true;
            if (unit.Tag) Rebuild(unit,live,*api,0,true);
        }
        return applied;
    } catch (...) { return -1; }
}

int CommandDetach(TechnoClass& unit,bool groups,const char* const* ids,uint32_t count) noexcept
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
        auto& rows=p->effects;
        // Stable compaction. The predicate examines the original position
        // before the corresponding row can be moved into an earlier gap.
        std::erase_if(rows,[&](Instance& layer) {
            if (next==selected.size() || &layer!=&rows[selected[next]]) return false;
            ++next;
            if (layer.recreate<0) return true;
            Schedule(layer,layer.recreate);
            return false;
        });
        p->dirty=true;
        return int(selected.size());
    } catch (...) { return -1; }
}

static bool CanTransferEffect(const YR_AttachRuleV1& rule,const Obs::PAE::Instance& layer,
                              const char* target) noexcept
{
    using namespace Obs::PAE;
    if (layer.channel==Passenger || (layer.channel>=Low && layer.channel!=Innate)) return false;
    if (rule.struct_size<sizeof(YR_AttachTransferRuleV1)) return layer.channel<Low;
    const auto& ext=*reinterpret_cast<const YR_AttachTransferRuleV1*>(&rule);
    if (!ext.transfer || (ext.transfer<0 && layer.channel==Innate)) return false;
    if ((ext.allow_count && !ext.allow) || (ext.deny_count && !ext.deny)) return false;
    // Only on transfer. These are the effect's explicit type filters.
    for (uint32_t i=0;i<ext.deny_count;++i)
        if (!ext.deny[i] || !_stricmp(target,ext.deny[i])) return false;
    for (uint32_t i=0;i<ext.allow_count;++i)
        if (ext.allow[i] && !_stricmp(target,ext.allow[i])) return true;
    return !ext.allow_count;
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
            if (!CanTransferEffect(*rule,row,type->Name())) continue;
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
        std::erase_if(source->effects,[&](const Instance& row) {
            if (next==selected.size() || &row!=&source->effects[selected[next]]) return false;
            ++next;
            destination.effects.push_back(row);
            return true;
        });
        source->dirty=destination.dirty=true;
        return int(amount);
    } catch (...) { return -1; }
}
