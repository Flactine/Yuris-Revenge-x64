// SPDX-License-Identifier: GPL-3.0-or-later
// Included in UpgradeWork after Spec and the native upgrade helpers.
namespace {
using Batches=std::unordered_map<int,Batch>;
Batches activeBatches,loadingBatches;
const YR_UpgradeBatchV1* BatchService() {
    const auto* api=Policies::Tail<YR_UpgradeBatchV1>(YR_UPGRADE_POLICY_SERVICE);
    return api && api->bind && api->select_v3 ? api : nullptr;
}
void BindBatch(Type host,Spec& spec) {
    const auto* api=BatchService();
    const auto& list=spec.explicitAI ? spec.autoList : spec.buttons;
    if (!api || list.empty() || list.size()>YR_UPGRADE_BATCH_LIMIT) return;
    // Only at configuration, in resolved catalog order. Validate all returned
    // weights once and bind the save key here, never per building or frame.
    try {
        std::vector<YR_UpgradeCandidateV1> items;
        items.reserve(list.size());
        for (const auto& c:list) items.push_back({c.type->Name(),c.chance});
        std::vector<int32_t> weights(items.size(),-1);
        if (api->bind(host->Name(),spec.explicitAI,spec.chances.c_str(),items.data(),
            uint32_t(items.size()),weights.data())!=1) return;
        uint64_t hash=14695981039346656037ull;
        auto add=[&](uint32_t v){hash=(hash^v)*1099511628211ull;};
        auto name=[&](const char* s){while (*s) add(static_cast<unsigned char>(*s++)); add(0);};
        name(host->Name());
        add(spec.explicitAI);
        add(spec.delay);
        for (size_t i=0;i<items.size();++i) {
            if (unsigned(weights[i])>10000) return;
            name(items[i].type);
            add(weights[i]);
        }
        spec.binding=hash;
        spec.weights=std::move(weights);
    } catch (...) { /* An unbound plan remains on the old prefix. */ }
}
bool MatchesBatch(const BuildingClass& host,const Batch& state) {
    const auto* spec=Source(host);
    const auto& w=host.PluginOrder;
    return spec && BatchService() && w.Valid() && state.Valid(w.batch) &&
        state.owner==host.House->Fetch_ID() && state.binding==spec->binding &&
        size_t(w.batch)==spec->weights.size() && (!spec->explicitAI || !w.cursor);
}
}
void Forget(const BuildingClass& host) {
    if (!activeBatches.empty()) activeBatches.erase(host.Fetch_ID());
    if (!loadingBatches.empty()) loadingBatches.erase(host.Fetch_ID());
}
void DiscardBatches() {
    activeBatches.clear();
    loadingBatches.clear();
}
long SaveBatch(const BuildingClass& host,IStream* stream) {
    if (host.PluginOrder.batch<=0) return S_OK;
    const auto it=activeBatches.find(host.Fetch_ID());
    if (!stream || it==activeBatches.end() || !MatchesBatch(host,it->second)) return STG_E_INVALIDHEADER;
    const auto& state=it->second;
    auto write=[&](const void* p,ULONG bytes){
        ULONG done{};
        return stream->Write(p,bytes,&done)==S_OK && done==bytes;
    };
    return write(&state.binding,sizeof state.binding) && write(&state.owner,sizeof state.owner) &&
        write(state.pending.data(),ULONG(state.pending.size()*sizeof(uint64_t))) ? S_OK : STG_E_WRITEFAULT;
}
long LoadBatch(const BuildingClass& host,IStream* stream) {
    const auto& w=host.PluginOrder;
    if (!w.Valid()) return STG_E_INVALIDHEADER;
    if (w.batch<=0) return S_OK;
    if (!stream) return STG_E_INVALIDHEADER;
    Batch state;
    auto read=[&](void* p,ULONG bytes){
        ULONG done{};
        return stream->Read(p,bytes,&done)==S_OK && done==bytes;
    };
    try {
        state.pending.resize((w.batch+63)/64);
        if (!read(&state.binding,sizeof state.binding) || !read(&state.owner,sizeof state.owner) ||
            state.owner<0 || !read(state.pending.data(),ULONG(state.pending.size()*sizeof(uint64_t))) ||
            !state.Valid(w.batch) || !loadingBatches.emplace(host.Fetch_ID(),std::move(state)).second)
            return STG_E_INVALIDHEADER;
    } catch (...) { return E_OUTOFMEMORY; }
    return S_OK;
}
bool RestoreBatches() {
    // Post_Load_Game has rebuilt catalogs and resolved owners. Only the
    // saved batches need validation, once, before publishing any of them.
    for (const auto& [id,state]:loadingBatches) {
        const auto* entry=TargetTracker.Find_Index(id);
        const auto* host=entry ? dynamic_cast<const BuildingClass*>(entry->Data) : nullptr;
        if (!host || host->Fetch_ID()!=id || !MatchesBatch(*host,state)) {
            DiscardBatches();
            return false;
        }
    }
    activeBatches.swap(loadingBatches);
    loadingBatches.clear();
    return true;
}
