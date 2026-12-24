// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_sync_api.h"
#include "yrpp_a_claims.h"
#include "yrpp_a_actions_api.h"
#include "../yrpp_module_protocol.h"
#include "yrpp_a_guard.h"
#include <array>
#include <cstring>
#include <map>
#include <vector>
#include <utility>
#include <set>

namespace GameExtensions::Modules {
using Bytes=std::vector<uint8_t>;
struct Event {
    uint32_t type,size;
    uint8_t data[YR_MODULE_BYTES];
    int32_t source=-1,owner{},accepted=-1;
    uint32_t sequence{};
    YR_SavedActorV1 selected{};
};
struct Values {
    std::map<int32_t,int32_t> variables;
    std::vector<Event> queue;
    uint32_t wireCount{};
};
struct Slot {
    YR_SimModuleV1 api;
    Values live;
    std::vector<Event> pending;
    YR_SyncOptionsV1 sync{};
    uint32_t parameters{};
    YR_ParameterQueryV1 query{};
    uint32_t rates{};
    YR_RateQueryV1 rate{};
    YR_AfterLogicV1 after{};
    YR_RetiredV1 retired{};
    YR_WarpQueryV1 warp{};
    YR_CrewQueryV1 crew{};
    YR_ScatterParentV1 scatter{};
    YR_AnimationPlanV1 plan{};
    YR_AnimationResultV1 receipt{};
    bool Allows(uint32_t type) const noexcept {
        return type && type<=YR_MODULE_EVENTS && (api.event_mask & (1u<<(type-1)));
    }
};
struct Reader {
    const uint8_t* data;
    size_t left;
    bool Read(void* dst,size_t n) {
        if (n>left) return false;
        if (n) std::memcpy(dst,data,n);
        data+=n;
        left-=n;
        return true;
    }
    template<class T> bool Get(T& v) { return Read(&v,sizeof(v)); }
};
struct Record {
    uint64_t key,config;
    uint32_t schema,size,variables,events;
};
static_assert(sizeof(Record)==32);
inline constexpr uint32_t Magic=0x344d5259, Limit=32;
// One full native DoList across all recipients. Keep a single ordered queue
// per recipient but account for the provider's private messages separately.
inline constexpr uint32_t WireLimit=16384;
// Worst case includes both dictionaries, every reservation and docking
// record, all private queues and a full shared native input queue.
inline constexpr size_t MaxMetadata=172+2*YR_MODULE_VARIABLES*8+
    YR_SPACE_RESERVATIONS*(28+4*YR_SPACE_CELLS+36)+
    Limit*(sizeof(Record)+8*YR_MODULE_VARIABLES+YR_MODULE_QUEUE*(32+YR_MODULE_BYTES))+
    WireLimit*(32+YR_MODULE_BYTES);
static_assert(YR_MODULE_STATE>0 && YR_MODULE_STATE<=YR_MODULE_STATE_TOTAL);
static_assert(YR_MODULE_STATE_TOTAL+MaxMetadata<=(36u<<20));
struct Hub {
    uint32_t wires{};
    std::map<uint64_t,Slot> slots;
    std::array<std::map<int32_t,int32_t>,2> shared;
    Slot* current{};
    Claims claims;
    uint64_t connectingKey{},manifest{},history{};
    // Fold successful mutations at their source. The periodic CRC never
    // serializes private blocks or scans dictionaries, queues or the map.
    void Word(uint64_t n) noexcept { history=(history^n)*1099511628211ull; }
    void Mutation(uint32_t scope,int32_t key,int32_t value) noexcept {
        Word(current->api.key); Word(scope); Word(uint32_t(key)); Word(uint32_t(value));
    }
    void Submitted(uint64_t key,const Event& ev) noexcept {
        Word(key); Word(ev.type); Word(ev.sequence); Word(uint32_t(ev.source));
        Word(uint32_t(ev.owner)); Word(uint32_t(ev.accepted)); Word(ev.size);
        Word(uint32_t(ev.selected.id)); Word(uint32_t(ev.selected.kind));
        for (unsigned i=0;i<ev.size;++i) Word(ev.data[i]);
    }
    uint32_t SyncWord() const noexcept {
        if (!manifest || !enabled) return 0;
        ReadOnlyScope guard;
        uint64_t code=(manifest^history^claims.digest)*1099511628211ull ^ uint32_t(lastFrame);
        for (const auto& [key,s]:slots) if (s.sync.state_word)
            code=((code^key)*1099511628211ull ^ s.sync.state_word(s.api.user))*1099511628211ull;
        return uint32_t(code)^uint32_t(code>>32);
    }
    std::array<uint32_t,32> received{};
    bool connecting{},subscribed{},enabled{},busy{};
    int32_t lastFrame=-1;

    int32_t Subscribe(const YR_SimModuleV1* api) noexcept {
        if (!connecting || subscribed || busy || enabled || slots.size()>=Limit || !api ||
            api->struct_size<sizeof(*api) || !api->key || !api->config || !api->schema || !api->dispatch ||
            api->state_size>YR_MODULE_STATE || (api->state_size &&
            (!api->save || !api->validate || !api->restore || !api->clear))) return 0;
        // Only a stateful registration with 16..31 existing providers can
        // overflow. No per-frame work or counter to unwind on disconnect.
        if (api->state_size && slots.size()>=YR_MODULE_STATE_TOTAL/YR_MODULE_STATE) {
            uint32_t left=YR_MODULE_STATE_TOTAL-api->state_size;
            for (const auto& item:slots) {
                if (item.second.api.state_size>left) return 0;
                left-=item.second.api.state_size;
            }
        }
        try { subscribed=slots.try_emplace(api->key,Slot{*api}).second; }
        catch (...) { return 0; }
        if (subscribed) connectingKey=api->key;
        return subscribed;
    }
    int32_t Enable(const YR_SyncOptionsV1* o) noexcept {
        if (!connecting || !subscribed || busy || enabled || !o || o->struct_size<sizeof(*o) ||
            !o->configuration || o->provider!=connectingKey) return 0;
        auto it=slots.find(o->provider);
        if (it==slots.end() || it->second.sync.provider || (o->wire_mask & ~it->second.api.event_mask) ||
            (it->second.api.state_size && !o->state_word) || (o->input && !o->wire_mask)) return 0;
        it->second.sync=*o;
        return 1;
    }
    bool WatchRetirement(uint64_t key,YR_RetiredV1 fn) noexcept {
        if (!connecting || !subscribed || enabled || busy || !fn || !key || key!=connectingKey) return false;
        auto it=slots.find(key);
        if (it==slots.end() || it->second.retired) return false;
        it->second.retired=fn;
        return true;
    }
    // Permanent loss only. Every subscribed module may hold this ID, so
    // notify in stable key order (<=32 modules). No per-object registry or
    // per-tick maintenance. Lifecycle shutdown is barred by the read guard.
    void Retire(int32_t id) const noexcept {
        if (!enabled || id<=0) return;
        ReadOnlyScope guard;
        for (const auto& [key,s]:slots) if (s.retired) {
            try { s.retired(s.api.user,id); } catch (...) {}
        }
    }
    uint64_t Fingerprint(uint64_t observers) const noexcept {
        if (slots.empty()) return 0;
        uint64_t digest=14695981039346656037ull;
        auto mix=[&](uint64_t n){ digest=(digest^n)*1099511628211ull; };
        mix(observers);
        mix(slots.size());
        // Connection only. Sorted keys make DLL discovery order irrelevant.
        for (auto& [key,s]:slots) {
            if (!s.sync.provider) return 0;
            mix(key); mix(s.api.config); mix(s.api.schema); mix(s.api.state_size);
            mix(s.api.event_mask); mix(s.api.configure!=nullptr); mix(s.api.mission!=nullptr);
            if (s.retired) mix(0x52455449524544ull); // presence, never callback address
            mix(s.sync.state_word!=nullptr); mix(s.after!=nullptr); mix(s.warp!=nullptr); mix(s.crew!=nullptr); mix(s.scatter!=nullptr); mix(s.plan!=nullptr); mix(s.rates); mix(s.parameters); mix(s.sync.configuration); mix(s.sync.wire_mask); mix(s.sync.input!=nullptr);
        }
        return digest;
    }
    static bool ValidActor(int32_t id,int32_t kind) noexcept {
        return id ? id>0 && unsigned(kind)<=3 : !kind;
    }
    bool Accept(const ModuleProtocol::Wire& w,int source,int32_t frame,bool commit,uint32_t pending=0) noexcept {
        if (!enabled || busy || !manifest || w.manifest!=manifest || unsigned(source)>=received.size() ||
            !ValidActor(w.actor,w.kind) || !w.sequence || w.sequence<=received[source] || frame<0 || w.sender<=0 || w.size>sizeof(w.bytes)) return false;
        const auto it=slots.find(w.provider);
        if (it==slots.end() || !it->second.Allows(w.event) ||
            !(it->second.sync.wire_mask & (1u<<(w.event-1)))) return false;
        // Canonical wire encoding. Validate only the unused tail of this command.
        for (size_t i=w.size;i<sizeof(w.bytes);++i) if (w.bytes[i]) return false;
        // Replay preflight includes earlier commands in the same uncommitted frame.
        if (pending>=WireLimit || wires>=WireLimit-pending) return false;
        if (!commit) return true;
        auto& q=it->second.live.queue;
        Event ev{w.event,w.size,{},source,w.sender,frame,w.sequence,{w.actor,w.kind}};
        std::memcpy(ev.data,w.bytes,w.size);
        try { q.push_back(ev); } catch (...) { return false; }
        ++it->second.live.wireCount;
        ++wires;
        Submitted(w.provider,ev);
        received[source]=w.sequence;
        return true;
    }
    int32_t Queue(uint32_t type,const uint8_t* data,uint32_t n) noexcept {
        if (!current || !current->Allows(type) || n>YR_MODULE_BYTES || (n && !data)) return YR_SIM_BAD_ARGUMENT;
        auto& q=current->live.queue;
        if (q.size()-current->live.wireCount>=YR_MODULE_QUEUE) return YR_SIM_QUEUE_FULL;
        try {
            auto& event=q.emplace_back();
            event.type=type;
            event.size=n;
            if (n) std::memcpy(event.data,data,n);
            Submitted(current->api.key,event);
            return YR_SIM_QUEUED;
        } catch (...) { return YR_SIM_REJECTED; }
    }
    int32_t Variable(uint32_t op,int32_t key,int32_t* value) noexcept {
        if (!current || !value || op<YR_DYNAMIC_DEFINE || op>YR_DYNAMIC_WRITE) return YR_SIM_BAD_ARGUMENT;
        auto& vars=current->live.variables;
        if (op==YR_DYNAMIC_DEFINE) {
            if (vars.size()>=YR_MODULE_VARIABLES) return YR_SIM_QUEUE_FULL;
            try {
                if (!vars.try_emplace(key,*value).second) return YR_SIM_REJECTED;
                Mutation(2,key,*value);
                return 1;
            }
            catch (...) { return YR_SIM_REJECTED; }
        }
        auto it=vars.find(key);
        if (it==vars.end()) return YR_SIM_REJECTED;
        if (op==YR_DYNAMIC_READ) *value=it->second;
        else { it->second=*value; Mutation(2,key,*value); }
        return 1;
    }
    int32_t Access(uint32_t scope,uint32_t op,int32_t key,int32_t* value) noexcept {
        if (!current || scope>1 || !value || !op || op>YR_DYNAMIC_GET_OR_ZERO) return YR_SIM_BAD_ARGUMENT;
        auto& dict=shared[scope];
        const auto it=dict.lower_bound(key);
        if (it!=dict.end() && it->first==key) {
            if (op==YR_DYNAMIC_DEFINE) return YR_SIM_REJECTED;
            if (op==YR_DYNAMIC_READ || op==YR_DYNAMIC_GET_OR_ZERO) *value=it->second;
            else { it->second=*value; Mutation(scope,key,*value); }
            return 1;
        }
        if (op==YR_DYNAMIC_GET_OR_ZERO) *value=0;
        if (op!=YR_DYNAMIC_DEFINE && op!=YR_DYNAMIC_PUT) return YR_SIM_REJECTED;
        if (dict.size()>=YR_MODULE_VARIABLES) return YR_SIM_QUEUE_FULL;
        try { dict.emplace_hint(it,key,*value); Mutation(scope,key,*value); return 1; }
        catch (...) { return YR_SIM_REJECTED; }
    }
    // Walk only explicitly registered consumers, once per simulation frame.
    // Each queued event belongs to exactly one recipient. Remove it before
    // dispatch so a callback may enqueue for the following tick even at capacity.
    using ResolveSelection=bool (*)(const Event&,YR_TechnoRefV1&) noexcept;
    template<class Send> void Tick(int32_t frame,Send send,ResolveSelection resolve=nullptr) noexcept {
        if (!enabled || busy || frame==lastFrame || slots.empty()) return;
        busy=true;
        lastFrame=frame;
        for (auto& [key,slot]:slots) {
            current=&slot;
            auto& queue=slot.live.queue;
            if (!queue.empty()) {
                auto& pending=slot.pending;
                pending.swap(queue);
                wires-=slot.live.wireCount;
                slot.live.wireCount=0;
                for (const auto& event:pending) {
                    YR_SyncNoticeV1 n{{sizeof(n),event.type,frame,event.size,event.data},
                        event.source,event.owner,event.sequence,event.accepted};
                    if (event.selected.id && (!resolve || !resolve(event,n.selected))) continue;
                    send(slot.api,n.base);
                }
                pending.clear();
                if (!queue.capacity()) pending.swap(queue);
            }
            const YR_SyncNoticeV1 tick{{sizeof(tick),0,frame},-1,0,0,-1};
            send(slot.api,tick.base);
            current=nullptr;
        }
        busy=false;
    }
    void Clear() noexcept {
        ReadOnlyScope guard;
        enabled=false;
        lastFrame=-1;
        claims={};
        shared={};
        received={};
        wires=0;
        history=0;
        for (auto& [key,s]:slots) {
            s.live={};
            std::vector<Event>().swap(s.pending);
            if (s.api.clear) s.api.clear(s.api.user);
        }
    }
    // Serialize only registered owners, their defined values and pending
    // events. No DLL pointers, process-local tokens, capacities or padding.
    bool Capture(Bytes& out) const noexcept try {
        if (busy) return false;
        ReadOnlyScope guard;
        Bytes bytes;
        auto put=[&](const auto& v) {
            auto p=reinterpret_cast<const uint8_t*>(&v);
            bytes.insert(bytes.end(),p,p+sizeof(v));
        };
        put(Magic);
        put(enabled ? uint32_t(slots.size()) : 0u);
        put(enabled ? lastFrame : -1);
        // Exactly two counts, then defined keys in deterministic signed order.
        for (const auto& dict:shared) {
            put(enabled ? uint32_t(dict.size()) : 0u);
            if (enabled) for (auto [k,v]:dict) { put(k); put(v); }
        }
        put(enabled ? manifest : uint64_t{});
        put(enabled ? received : decltype(received){});
        put(enabled ? history : uint64_t{});
        put(enabled ? uint32_t(claims.actors.size()) : 0u);
        if (enabled) for (const auto& [id,c]:claims.actors) {
            put(id); put(c.provider); put(c.kind); put(c.owner); put(c.type);
            put(uint32_t(c.cells.size()));
            for (auto key:c.cells) put(key);
        }
        put(enabled ? uint32_t(claims.clients.size()) : 0u);
        if (enabled) for (const auto& [id,d]:claims.clients) {
            put(d.provider); put(d.host); put(d.slot); put(d.client);
            put(d.hostOwner); put(d.clientOwner); put(d.hostKind); put(d.clientKind);
        }
        if (enabled) for (const auto& [key,s]:slots) {
            const auto& a=s.api;
            const auto& v=s.live;
            put(Record{key,a.config,a.schema,a.state_size,uint32_t(v.variables.size()),uint32_t(v.queue.size())});
            for (auto [k,value]:v.variables) { put(k); put(value); }
            for (const auto& event:v.queue) {
                put(event.type);
                put(event.size);
                put(event.source); put(event.owner); put(event.accepted); put(event.sequence);
                put(event.selected.id); put(event.selected.kind);
                bytes.insert(bytes.end(),event.data,event.data+event.size);
            }
            if (a.state_size) {
                const size_t pos=bytes.size();
                bytes.resize(pos+a.state_size);
                if (a.save(a.user,bytes.data()+pos,a.state_size)!=1) return false;
            }
        }
        out.swap(bytes);
        return true;
    } catch (...) { return false; }

    // Preflight never changes the live game. Restore runs after swizzling.
    // A committed restore failure clears every participant, including the
    // callback that returned failure. The caller discards the native graph.
    bool Decode(const Bytes& bytes,bool participating,YR_RebindActorV1 bind=nullptr) noexcept try {
        if (busy) return false;
        ReadOnlyScope guard;
        Reader r{bytes.data(),bytes.size()};
        uint32_t magic,count;
        int32_t frame;
        if (!r.Get(magic) || magic!=Magic || !r.Get(count) || count!=(participating?slots.size():0) ||
            !r.Get(frame) || frame < -1) return false;
        decltype(shared) pending;
        for (auto& dict:pending) {
            uint32_t n;
            if (!r.Get(n) || n>YR_MODULE_VARIABLES || (!count && n)) return false;
            int32_t last{};
            for (uint32_t i=0;i<n;++i) {
                int32_t k,v;
                if (!r.Get(k) || !r.Get(v) || (i && k<=last)) return false;
                if (bind) dict.emplace_hint(dict.end(),k,v);
                last=k;
            }
        }
        uint64_t saved{};
        decltype(received) watermarks{};
        if (!r.Get(saved) || saved!=(count?manifest:0) || !r.Get(watermarks) ||
            (!saved && watermarks!=decltype(received){})) return false;
        uint64_t stamp;
        if (!r.Get(stamp) || (!count && stamp)) return false;
        uint32_t claimCount;
        if (!r.Get(claimCount) || claimCount>YR_SPACE_RESERVATIONS || (!count && claimCount)) return false;
        Claims stagedClaims;
        int32_t lastActor=0;
        for (uint32_t i=0;i<claimCount;++i) {
            Claim c{};
            int32_t id;
            uint32_t n;
            if (!r.Get(id) || id<=lastActor || !r.Get(c.provider) || !slots.count(c.provider) ||
                !r.Get(c.kind) || unsigned(c.kind)>3 || !r.Get(c.owner) || c.owner<=0 ||
                !r.Get(c.type) || c.type<0 || !r.Get(n) || !n || n>YR_SPACE_CELLS) return false;
            c.cells.resize(n);
            for (auto& key:c.cells) if (!r.Get(key) || key>=ClaimCells::Limit) return false;
            if (!stagedClaims.Replace(id,std::move(c))) return false;
            lastActor=id;
        }
        uint32_t clientCount;
        if (!r.Get(clientCount) || clientCount>YR_SPACE_RESERVATIONS || (!count && clientCount)) return false;
        lastActor=0;
        for (uint32_t i=0;i<clientCount;++i) {
            Dock d{};
            if (!r.Get(d.provider) || !slots.count(d.provider) || !r.Get(d.host) || !r.Get(d.slot) ||
                !r.Get(d.client) || d.client<=lastActor || !r.Get(d.hostOwner) || !r.Get(d.clientOwner) ||
                !r.Get(d.hostKind) || !r.Get(d.clientKind) || !stagedClaims.Docking(d,false)) return false;
            lastActor=d.client;
        }
        // Sources are shared across providers. Per-provider ordering alone
        // cannot detect a duplicated sequence in another module's block.
        std::set<std::pair<int32_t,uint32_t>> seen;
        if (participating) for (auto& [key,s]:slots) {
            Record h;
            const auto& a=s.api;
            if (!r.Get(h) || h.key!=key || h.config!=a.config || h.schema!=a.schema ||
                h.size!=a.state_size || h.variables>YR_MODULE_VARIABLES || h.events>YR_MODULE_QUEUE+WireLimit) return false;
            Values staged;
            int32_t prev{};
            for (uint32_t i=0;i<h.variables;++i) {
                int32_t k,v;
                if (!r.Get(k) || !r.Get(v) || (i && k<=prev)) return false;
                if (bind) staged.variables.emplace_hint(staged.variables.end(),k,v);
                prev=k;
            }
            decltype(received) last{};
            for (uint32_t i=0;i<h.events;++i) {
                Event ev{};
                if (!r.Get(ev.type) || !s.Allows(ev.type) || !r.Get(ev.size) ||
                    ev.size>YR_MODULE_BYTES || !r.Get(ev.source) || !r.Get(ev.owner) || !r.Get(ev.accepted) ||
                    !r.Get(ev.sequence) || !r.Get(ev.selected.id) || !r.Get(ev.selected.kind) ||
                    !ValidActor(ev.selected.id,ev.selected.kind) || !r.Read(ev.data,ev.size)) return false;
                if (ev.source==-1) {
                    if (ev.selected.id || ev.owner || ev.accepted!=-1 || ev.sequence || i-staged.wireCount>=YR_MODULE_QUEUE) return false;
                } else {
                    if (!saved || unsigned(ev.source)>=watermarks.size() || ev.owner<=0 || ev.accepted<0 ||
                        !(s.sync.wire_mask & (1u<<(ev.type-1))) || ev.sequence<=last[ev.source] ||
                        ev.sequence>watermarks[ev.source]) return false;
                    if (seen.size()>=WireLimit || !seen.emplace(ev.source,ev.sequence).second) return false;
                    ++staged.wireCount;
                    last[ev.source]=ev.sequence;
                }
                if (bind) staged.queue.push_back(ev);
            }
            if (r.left<h.size) return false;
            if (h.size && (bind ? a.restore(a.user,r.data,h.size,bind) : a.validate(a.user,r.data,h.size))!=1)
                return false;
            r.data+=h.size;
            r.left-=h.size;
            if (bind) s.live=std::move(staged);
        }
        if (r.left) return false;
        if (bind) { wires=uint32_t(seen.size()); history=stamp; claims=std::move(stagedClaims); lastFrame=frame; received=watermarks; shared.swap(pending); }
        return true;
    } catch (...) { return false; }
    bool Restore(const Bytes& bytes,bool participating,YR_RebindActorV1 bind) noexcept {
        if (!bind || !Decode(bytes,participating,bind)) { Clear(); return false; }
        return true;
    }
};
}
