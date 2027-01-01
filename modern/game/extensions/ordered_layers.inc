// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions after Obs::PAE is defined.
namespace LayerOrder {
namespace {
struct Entry {
    uint64_t serial;
    int owner;
    unsigned slot;
    RTTIType kind;
    char name[64];
};
Ranks<Entry> ranks;
uint64_t highWater{},revision{},weaponLease{};
bool valid=true,restoring=false;
TechnoClass* recipient(int id) noexcept {
    auto* node=TargetTracker.Find_Index(id);
    auto* u=node ? node->Data : nullptr;
    return u && u->Fetch_ID()==id && u->Is_Techno() ? static_cast<TechnoClass*>(u) : nullptr;
}
bool fill(const Entry& row,TechnoClass& u,YR_BLayerRecordV1& out) {
    auto* p=Obs::PAE::Find(u);
    if (!p || row.slot>=p->effects.size()) return false;
    const auto& item=p->effects[row.slot];
    if (item.serial!=row.serial) return false;
    YR_BLayerInfoV1 layer{};
    layer.base=Obs::PAE::Snapshot(item,unsigned(p->effects.size()));
    Obs::PAE::Inspect(u,item,layer);
    out.state=layer.state;
    return true;
}
void announce(int kind,const Entry& row,TechnoClass& u,TechnoClass* prior=nullptr) noexcept {
    ++revision;
    if (!Battle::Enabled(YR_B_LAYER_INDEX) || !RulesActive()) return;
    // TechnoClass destruction runs after the derived vtable is gone.
    // Never call pure virtual Fetch_RTTI or consult the former House here.
    auto event=kind==YR_B_INDEX_REMOVE ? Battle::Native(YR_B_LAYER_INDEX,0,nullptr,nullptr)
        : Battle::Native(YR_B_LAYER_INDEX,0,u.House,&u,prior);
    if (kind==YR_B_INDEX_REMOVE) {
        const auto* node=TargetTracker.Find_Index(row.owner);
        event.actor=TechnoRefs::Make(YR::Common::TechnoRef{YR::Common::Scenario().generation,
            row.owner,row.kind,node && node->Data==&u ? node->Registration : 0});
    }
    YR_BLayerRecordV1 out{sizeof(out),ranks.size(),row.serial,revision,event.actor,YR_B_ENDED_LAYER};
    memcpy(out.name,row.name,sizeof(row.name));
    if (kind!=YR_B_INDEX_REMOVE) {
        try { if (!fill(row,u,out)) return; } catch (...) { return; }
    }
    event.kind=kind;
    event.data.ordered_layer=&out;
    Battle::Reduce(event,0,0);
}
void drop(TechnoClass& u,uint64_t serial) noexcept {
    const auto* old=ranks.find(serial);
    if (!old || old->owner!=u.Fetch_ID()) return;
    const Entry copy=*old;
    ranks.erase(serial);
    announce(YR_B_INDEX_REMOVE,copy,u);
}
Entry entry(const ObservationBook::Attached& item,const TechnoClass& u,unsigned slot) noexcept {
    Entry row{item.serial,u.Fetch_ID(),slot,u.Fetch_RTTI()};
    memcpy(row.name,item.id,sizeof(row.name));
    return row;
}
}
uint64_t Watermark() noexcept { return highWater; }
// SharedDamage::g_weaponLease is scenario-wide, independent of P layer serials.
uint64_t WeaponWatermark() noexcept { return weaponLease; }
uint64_t NextWeaponLease() noexcept { return ++weaponLease; }
bool AcceptWeaponLease(uint64_t id) noexcept { return !restoring || id<=weaponLease; }
void FinishDeaths() noexcept {
    using namespace Obs::PAE;
    if (deaths.empty()) return;
    // A previous removal can invalidate a later actor, transfer an effect
    // or add a new one. Keep this frame's order, defer new work one tick.
    static std::map<int,uint64_t> ready;
    if (!ready.empty()) return;
    ready.swap(deaths);
    for (const auto& [id,registration]:ready) {
        const auto* node=TargetTracker.Find_Index(id);
        if (!node || node->Registration!=registration) continue;
        auto* u=recipient(id);
        auto* p=u ? Find(*u) : nullptr;
        if (!p || !u->IsActive || u->Strength<=0 || u->DestructionSettled) continue;
        if (u->IsInLimbo || u->IsInTransport) { p->dirty=true; continue; }
        const auto* api=Api();
        if (!api) break;
        // Only triggered recipients. Earlier operations may have changed
        // the slot, source, power or eligibility since the original fold.
        for (const auto& item:p->effects) {
            if (!item.applied || item.start>Frame || Expired(item)) continue;
            const auto* rule=Definition(*api,item.id);
            const auto* death=rule ? DeathRule(*rule) : nullptr;
            if (!death) continue;
            auto snapshot=item;
            if (Offline(*u,*rule) || Discard(*u,snapshot,*rule,0) ||
                ((rule->discard&YR_B_WATCH_LAYER) && LayerDiscard(*u,item,0))) {
                p->dirty=true;
                continue;
            }
            Units::EffectDeath(*u,death->behavior,death->animations,death->animation_count);
            // Sale and damage can fail. Retry via the recipient's own
            // update, without arming the unrelated type-level death rule.
            node=TargetTracker.Find_Index(id);
            if (node && node->Registration==registration && node->Data==u && u->Strength>0 &&
                u->IsActive && !u->DestructionSettled && u->AutoDeathSince!=-3)
                if (auto* live=Find(*u)) live->dirty=true;
            break;
        }
    }
    ready.clear();
}
void Clear() noexcept {
    Obs::PAE::deaths.clear();
    ranks={};
    highWater=revision=weaponLease=0;
    valid=true;
    restoring=false;
}
// Nested combat may remove an earlier lease and compact its recipient's
// rows. Only consult the existing rank index when the cached slot moved.
unsigned CurrentSlot(const TechnoClass& u,uint64_t serial) noexcept {
    if (!serial || !valid || restoring) return UINT_MAX;
    const auto* row=ranks.find(serial);
    return row && row->owner==u.Fetch_ID() && row->kind==u.Fetch_RTTI() ? row->slot : UINT_MAX;
}
void BeginRestore(uint64_t high,uint64_t weapons) noexcept {
    Clear();
    restoring=true;
    highWater=high;
    weaponLease=weapons;
}
bool AcceptSerial(uint64_t serial) noexcept { return !restoring || serial<=highWater; }
void Forget(TechnoClass& u) noexcept {
    if (!Obs::PAE::deaths.empty()) Obs::PAE::deaths.erase(u.Fetch_ID());
    if (const auto* p=Obs::PAE::Find(u); p && ranks.size())
        for (auto id:p->published) drop(u,id);
}
// Only after a structural commit. Stable local compaction and append mean
// surviving serials are a subsequence followed by new or transferred rows.
// Reconcile just this recipient, never scan the world on a query or tick.
void Commit(TechnoClass& u,ObservationBook::Phobos& p,TechnoClass* from) noexcept try {
    auto& ids=p.published;
    auto& rows=p.effects;
    if (!valid || restoring || (ids.size()==rows.size() && (ids.empty() || ids.back()==rows.back().serial))) return;
    // A detached load has no committed identity in this world.
    if (!from && ids.empty() && !rows.empty() && rows.front().serial) return;
    ids.reserve(rows.size());
    size_t next=0;
    for (auto key:ids) {
        if (next<rows.size() && rows[next].serial==key) {
            if (auto* old=ranks.find(key)) old->slot=unsigned(next);
            ids[next++]=key; // Keep the survivor, not the erased prefix.
        } else drop(u,key);
    }
    ids.resize(next);
    for (;next<rows.size();++next) {
        auto& item=rows[next];
        if (from) {
            auto* row=ranks.find(item.serial);
            if (!row || row->owner!=from->Fetch_ID()) {valid=false;return;}
            row->owner=u.Fetch_ID();
            row->kind=u.Fetch_RTTI();
            row->slot=unsigned(next);
            ids.push_back(item.serial);
            announce(YR_B_INDEX_MOVE,*row,u,from);
        } else {
            if (item.serial || highWater==UINT64_MAX) {valid=false;return;}
            item.serial=++highWater;
            const auto row=entry(item,u,unsigned(next));
            if (!ranks.insert(row.serial,row)) {valid=false;return;}
            ids.push_back(item.serial);
            announce(YR_B_INDEX_ADD,row,u);
        }
    }
} catch (...) { valid=false; }
int32_t __cdecl Read(int32_t ordinal,YR_BLayerRecordV1* out) noexcept try {
    if (!out || out->struct_size<sizeof(*out) || ordinal< -1 || !valid || restoring ||
        !YR::Common::OnSimulationThread() || !RulesActive()) return 0;
    YR_BLayerRecordV1 r{sizeof(r),ranks.size(),0,revision};
    if (ordinal>=0) {
        const auto* row=ranks.at(unsigned(ordinal));
        if (!row) return 0;
        auto* u=recipient(row->owner);
        if (!u || !(r.recipient=Battle::Ref(u)).registration || !fill(*row,*u,r)) return 0;
        r.serial=row->serial;
        memcpy(r.name,row->name,sizeof(r.name));
    }
    *out=r;
    return 1;
} catch (...) { return 0; }
bool Restore(uint64_t high) noexcept try {
    const bool empty=restoring && !highWater && !high; // AcceptSerial rejected every nonzero row.
    const auto weapons=weaponLease;
    Clear();
    weaponLease=weapons;
    if (empty) return true;
    highWater=high;
    // The disk format groups leases by recipient. Only once, after pointer
    // fixups, validate uniqueness and recover rank without replaying events.
    for (int i=0;i<Technos.Count();++i) {
        auto* u=Technos[i];
        auto* p=u ? Obs::PAE::Find(*u) : nullptr;
        if (!p) continue;
        p->published.clear();
        p->published.reserve(p->effects.size());
        for (const auto& item:p->effects) {
            if (!item.serial || item.serial>high ||
                !ranks.insert(item.serial,entry(item,*u,unsigned(p->published.size())))) {
                Clear();
                return false;
            }
            p->published.push_back(item.serial);
        }
    }
    revision=ranks.size();
    return true;
} catch (...) { Clear(); return false; }
}
