// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_combat.h"
#include <algorithm>
#include <optional>
#include <unordered_map>
#include <vector>

namespace YR::ECS {
// Preserve encounter order even when a nearer footprint cell displaces a hit.
// Never iterate the hash table. Its pointer keys cannot affect simulation order.
struct AreaHit {
    ObjectClass* Target;
    int Distance;
    int carrier=-1;
    YR::Common::Combat::Engine::Identity identity;
    unsigned long long carrierRegistration=0;
    ObjectClass* LiveTarget() const { return Target && identity.Matches(Target) ? Target : nullptr; }
};
class AreaHits {
    struct Candidate {
        int distance, index;
        bool operator<(const Candidate& b) const {
            return distance < b.distance || (distance == b.distance && index < b.index);
        }
    };
    struct Bucket {
        unsigned long long registration=0;
        int first = -1;
        bool receivedPulse = false;
        int lastCurtain = -1;
        double weight = 0.;
        std::vector<Candidate> heap;
    };
    static constexpr int Inline = 12;
    AreaHit local[Inline];
    std::vector<AreaHit> extra;
    std::optional<std::unordered_map<ObjectClass*, Bucket>> limits;
    int count = 0;

    // Reentrant damage can retire a target and reuse its address before
    // collection finishes. Its replacement owns a new cap and effect slots.
    Bucket& For(const AreaHit& hit) {
        if (!limits) limits.emplace();
        auto [it,created]=limits->try_emplace(hit.Target);
        auto& slot=it->second;
        if (created || slot.registration!=hit.identity.registration) {
            if (!created) slot=Bucket{};
            slot.registration=hit.identity.registration;
        }
        return slot;
    }
public:
    int Count() const { return count; }
    AreaHit& operator[](int i) { return i < Inline ? local[i] : extra[i - Inline]; }
    // Only requested blasts. A nearer cell can evict a previous candidate,
    // so sum the retained footprint once after collection in encounter order.
    // Reuse the pulse/cap buckets, never scan the map or a building's foundation.
    void MergeBuildings(int range,double edge) {
        for (int i=0;i<count;++i) {
            auto& hit=(*this)[i];
            if (hit.Distance>range || !hit.LiveTarget() || hit.Target->Fetch_RTTI()!=RTTI_BUILDING) continue;
            auto& bucket=For(hit);
            const double part=range ? 1.-(1.-edge)*hit.Distance/range : 1.;
            if (part>0.) bucket.weight+=part;
            if (bucket.first<0) bucket.first=i;
            if (bucket.lastCurtain>=0) bucket.lastCurtain=bucket.first;
            if (bucket.first!=i) hit.Target=nullptr;
        }
    }
    int MergedDamage(ObjectClass* target,int base) const {
        if (!base || !limits) return base;
        const auto it=limits->find(target);
        if (it==limits->end()) return base;
        const double total=base*it->second.weight;
        if (total>=INT32_MAX) return INT32_MAX;
        if (total<=INT32_MIN) return INT32_MIN;
        const int rounded=int(total);
        return rounded ? rounded : base>0 ? 1 : -1;
    }
    // Mark the first eligible record, not simply the first one collected.
    // A full-hull hit may expand into many records even with MaxAffect=1.
    bool FirstPulse(const AreaHit& hit) {
        auto& flag=For(hit).receivedPulse;
        if (flag) return false;
        flag=true;
        return true;
    }
    bool LastCurtain(ObjectClass* target, int index) const {
        if (!limits) return false;
        auto it = limits->find(target);
        return it != limits->end() && it->second.lastCurtain == index;
    }
    void Add(ObjectClass* target, int distance, int limit, bool curtain=false, int carrier=-1,
             unsigned long long carrierRegistration=0) {
        if (!limit || !target) return;
        AreaHit hit{target,distance,carrier,YR::Common::Combat::Engine::Identity(target),carrierRegistration};
        auto* slot = limit>0 || curtain ? &For(hit) : nullptr;
        if (limit > 0) {
            auto& bucket = *slot;
            if (limit == 1) {
                if (bucket.first >= 0) {
                    auto& previous = (*this)[bucket.first];
                    if (previous.Distance <= distance) return;
                    previous.Target = nullptr;
                }
                bucket.first = count;
            } else {
                auto& heap = bucket.heap;
                if (heap.size() == unsigned(limit)) {
                    if (heap.front().distance <= distance) return;
                    (*this)[heap.front().index].Target = nullptr;
                    std::pop_heap(heap.begin(), heap.end());
                    heap.pop_back();
                }
                heap.push_back({distance, count});
                std::push_heap(heap.begin(), heap.end());
            }
        }
        // Evictions replace a more distant hit with a later, closer one.
        // Remember the last accepted in-range hit, so all damage precedes protection.
        if (curtain) slot->lastCurtain=count;
        if (count < Inline) local[count] = hit;
        else extra.push_back(hit);
        ++count;
    }
};
}
