// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_space_api.h"
#include "../../../include/yr_map_limits.h"
#include <map>
#include <vector>

namespace GameExtensions::Modules {
// Both terrain and bridge reservations use the native storage pitch.
// Keys are persisted, so the save layout changes with that pitch.
namespace ClaimCells {
inline constexpr int Pitch=MapLimits::Pitch;
inline constexpr int Plane=Pitch*Pitch;
inline constexpr uint32_t Limit=2u*Plane;
constexpr uint32_t Encode(YR_WorldCellV1 p) noexcept {
    return uint32_t(p.x+p.y*Pitch+p.layer*Plane);
}
constexpr YR_WorldCellV1 Decode(uint32_t key) noexcept {
    return {int(key%Pitch),int((key/Pitch)%Pitch),int(key/Plane)};
}
}
struct Claim {
    uint64_t provider;
    int32_t kind,owner,type;
    std::vector<uint32_t> cells;
};
struct Dock {
    uint64_t provider;
    int32_t host,slot,client,hostOwner,clientOwner,hostKind,clientKind;
};
struct Claims {
    using Key=std::pair<int32_t,int32_t>;
    std::map<Key,int32_t> docks;
    std::map<int32_t,Dock> clients;
    uint64_t digest{};
    bool Empty() const noexcept { return actors.empty() && clients.empty(); }
    // Add and remove the same contribution. Index rebuilding and ordinary
    // gameplay produce identical checksums independent of allocation order.
    void Mix(const Dock& d) noexcept {
        uint64_t v=d.provider;
        for (int x:{d.host,d.slot,d.client,d.hostOwner,d.clientOwner,d.hostKind,d.clientKind})
            v=(v^uint32_t(x))*1099511628211ull;
        digest^=v;
    }
    void Mix(int id,const Claim& c) noexcept {
        uint64_t v=(c.provider^unsigned(id))*1099511628211ull;
        for (auto k:c.cells) v=(v^k)*1099511628211ull;
        digest^=v;
    }
    bool Docking(Dock d,bool release) noexcept try {
        if (d.host<=0 || d.client<=0 || d.host==d.client || !d.provider || unsigned(d.slot)>255 ||
            d.hostOwner<=0 || d.clientOwner<=0 || unsigned(d.hostKind)>3 || unsigned(d.clientKind)>3) return false;
        const Key key{d.host,d.slot};
        auto old=clients.find(d.client);
        if (old!=clients.end() && old->second.provider!=d.provider) return false;
        if (release) {
            if (old==clients.end() || old->second.host!=d.host || old->second.slot!=d.slot) return false;
            Mix(old->second);
            docks.erase(key);
            clients.erase(old);
            return true;
        }
        if (old==clients.end() && clients.size()>=YR_SPACE_RESERVATIONS) return false;
        auto [pos,added]=docks.emplace(key,d.client);
        if (!added) return false;
        if (old==clients.end()) {
            try { clients.emplace(d.client,d); }
            catch (...) { docks.erase(pos); return false; }
        } else {
            docks.erase(Key{old->second.host,old->second.slot});
            Mix(old->second);
            old->second=d;
        }
        Mix(d);
        return true;
    } catch (...) { return false; }
    int Holder(int host,int slot) const noexcept {
        const auto it=docks.find({host,slot});
        return it==docks.end()?0:it->second;
    }
    // Indexed in both directions. No game-wide pass on lookup or removal.
    std::map<int32_t,Claim> actors;
    std::map<uint32_t,int32_t> cells;
    int32_t At(uint32_t key) const noexcept {
        const auto p=cells.find(key);
        return p==cells.end()?0:p->second;
    }
    void Forget(int32_t id) noexcept {
        if (auto c=clients.find(id);c!=clients.end()) Docking(c->second,true);
        // Only slots belonging to this host, including aircraft on approach.
        auto lane=docks.lower_bound({id,0});
        while (lane!=docks.end() && lane->first.first==id) {
            auto c=clients.find(lane->second);
            Mix(c->second);
            clients.erase(c);
            lane=docks.erase(lane);
        }
        ReleaseCells(id);
    }
    void ReleaseCells(int32_t id) noexcept {
        auto it=actors.find(id);
        if (it==actors.end()) return;
        Mix(id,it->second);
        for (auto key:it->second.cells) cells.erase(key);
        actors.erase(it);
    }
    // Construct only missing nodes before touching either live index.
    bool Replace(int32_t id,Claim next) noexcept try {
        if (id<=0 || !next.provider || next.cells.empty() || next.cells.size()>YR_SPACE_CELLS) return false;
        auto it=actors.find(id);
        if (it!=actors.end() ? it->second.provider!=next.provider : actors.size()>=YR_SPACE_RESERVATIONS) return false;
        std::map<uint32_t,int32_t> staged;
        for (auto key:next.cells) {
            const auto holder=At(key);
            if ((holder && holder!=id) || !staged.emplace(key,id).second) return false;
        }
        if (it==actors.end()) it=actors.emplace(id,std::move(next)).first;
        else {
            Mix(id,it->second);
            for (auto key:it->second.cells) cells.erase(key);
            it->second=std::move(next);
        }
        Mix(id,it->second);
        cells.merge(staged);
        return true;
    } catch (...) { return false; }
};
uint64_t CurrentProvider() noexcept;
Claims& Reservations() noexcept;
bool ValidateClaims() noexcept;
inline bool claimed{};
void ForgetClaims(int32_t id) noexcept;
}
