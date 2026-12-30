// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <unordered_map>

class TechnoTypeClass;
namespace YR::ECS {
// Bind capability membership once per rules session. The native object owns
// all mutable state. Neither a slot pointer nor an iterator survives a call
// to an extension, including a rebind of the same type.
class ActorJobs final {
public:
    enum Task : unsigned char { Death=1, Parts=2, Deck=4, Gift=8, Spawn=16 };
    struct DeathClock {
        int type=-1;
        int delay{};
        bool Waiting(int current,int since,int frame) const noexcept {
            // A new type still has to set its start frame. Negative starts
            // include queued owner changes and in-progress death callbacks.
            return type>=0 && current==type && since>=0 &&
                (delay<=0 || unsigned(frame)-unsigned(since)<unsigned(delay));
        }
    };
    struct Tasks {
        unsigned mask{};
        DeathClock clock{};
        bool Has(Task task) const noexcept { return (mask&task)!=0; }
        bool SpawnWork(int parent,int inherited) const noexcept {
            return (mask&(Gift|Spawn))!=0 || parent>=0 || inherited>=0;
        }
    };
    struct Selection : Tasks {
        const TechnoTypeClass* type{};
        std::uint64_t revision{};
    };
private:
    std::unordered_map<const TechnoTypeClass*,Tasks> bindings;
    std::uint64_t revision=1;
public:
    bool Empty() const noexcept { return bindings.empty(); }
    void Clear() noexcept { bindings.clear(); ++revision; }
    void Remove(const TechnoTypeClass* type) noexcept {
        if (bindings.erase(type)) ++revision;
    }
    void Bind(const TechnoTypeClass* type,bool death,bool parts,bool deck,bool gifts,bool spawn,
        DeathClock clock={-1,0}) {
        const unsigned mask=(death ? Death : 0) | (parts ? Parts : 0) | (deck ? Deck : 0) |
            (gifts ? Gift : 0) | (spawn ? Spawn : 0);
        if (!mask) { Remove(type); return; }
        bindings.insert_or_assign(type,Tasks{mask,clock});
        ++revision;
    }
    Selection Select(const TechnoTypeClass* type) const {
        const auto it=bindings.find(type);
        return {it==bindings.end() ? Tasks{} : it->second,type,revision};
    }
    void Refresh(Selection& work,const TechnoTypeClass* type) const {
        if (type!=work.type || work.revision!=revision) work=Select(type);
    }
};
}
