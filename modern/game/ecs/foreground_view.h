// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include <algorithm>
#include <climits>
#include <utility>
#include <new>
#include <vector>

namespace YR::ECS {
// Only registered actors without a projection need separate storage. The
// native marker walk consumes these ordered entries once, including slots
// hidden by an intervening callback. No object addresses, sorting or search.
class UnprojectedMarkers {
public:
    struct Stamp {
        std::uint64_t registration;
        int owner, slot, layer;
    };
private:
    static constexpr unsigned Local = 8;
    Stamp inlineStamps[Local];
    std::vector<Stamp> extra;
    std::size_t written{}, read{};
    bool failed{};
public:
    void Remember(int layer, int slot, std::uint64_t registration, int owner) noexcept
    {
        if (!registration || failed) return;
        const Stamp item{registration, owner, slot, layer};
        if (written < Local) inlineStamps[written] = item;
        else {
            try { extra.push_back(item); }
            catch (const std::bad_alloc&) { failed = true; return; }
        }
        ++written;
    }
    const Stamp* Take(int layer, int slot) noexcept
    {
        if (read == written) return nullptr;
        const auto& item = At(read);
        if (item.layer != layer || item.slot != slot) return nullptr;
        ++read;
        return &item;
    }
    // Never guess ownership for a marker lost to allocation failure.
    bool Missing() const noexcept { return failed && read == written; }
    std::size_t Count() const noexcept { return written; }
    const Stamp& At(std::size_t i) const noexcept
    { return i < Local ? inlineStamps[i] : extra[i - Local]; }
};

// A callback edited layer order before marker submission. Re-key only
// already-published identities. Unseen objects never join this draw and
// old screen coordinates are never replayed. No index on an ordinary tick.
class ReorderedMarkers {
    using Key = std::pair<std::uint64_t, int>;
    std::vector<Key> keys;
public:
    template<class Record>
    bool Prepare(int firstLayer, int first, int end, const UnprojectedMarkers& other,
        Record&& record) noexcept
    {
        try {
            keys.reserve(std::size_t(end - first) + other.Count());
            for (int i = first; i < end; ++i) {
                const auto* entry = record(i);
                if (entry && entry->actor.registration)
                    keys.emplace_back(entry->actor.registration, entry->actor.owner);
            }
            for (std::size_t i = 0; i < other.Count(); ++i) {
                const auto& entry = other.At(i);
                if (entry.layer >= firstLayer) keys.emplace_back(entry.registration, entry.owner);
            }
            std::sort(keys.begin(), keys.end());
            return true;
        } catch (const std::bad_alloc&) {
            return false;
        }
    }
    bool Contains(std::uint64_t registration, int owner) const noexcept
    { return registration && std::binary_search(keys.begin(), keys.end(), Key{registration, owner}); }
};

// Synchronous display callbacks may change the context in which an overlay
// was chosen. Never keep the object, its owner or its screen point here.
struct ForegroundSubject {
    BattleView viewer;
    unsigned revision;
    int id, owner;

    template<class Object>
    static ForegroundSubject Capture(BattleView view, unsigned layer, const Object& object) noexcept
    {
        const auto* house = object.House;
        return {view, layer, object.ID, house ? int(house->HeapID) : -1};
    }

    template<class Object>
    bool Current(BattleView view, unsigned layer, const Object& object) const noexcept
    {
        // Check lifetime and layer before touching the original object.
        if (view != viewer || layer != revision) return false;
        const auto* house = object.House;
        return id == object.ID && owner == (house ? int(house->HeapID) : -1) &&
            object.IsVisible && !object.IsInLimbo;
    }
};

inline bool HiddenBuilding(bool fogged, bool fogOfWar, BattleView viewer) noexcept
{
    return fogged && fogOfWar && !viewer.debug && !viewer.fullMap;
}

enum class BuildingTip : unsigned char { None, Allied, Intel };

inline BuildingTip SelectBuildingTip(bool selected, bool down, bool hidden, bool observer,
    bool spied, bool allied) noexcept
{
    if (!selected || !down || hidden) return BuildingTip::None;
    if (observer || spied) return BuildingTip::Intel;
    return allied ? BuildingTip::Allied : BuildingTip::None;
}

// Adjust a freshly projected local center once. Reject invalid mod heights
// before narrowing, preserving native truncation for negative offsets.
inline bool BuildingTipY(int& y, int tileHeight, int foundationHeight, int zHeight) noexcept
{
    const auto top = std::int64_t(y) - tileHeight * (std::int64_t(foundationHeight) + zHeight) / 4;
    if (top < INT_MIN || top > INT_MAX) return false;
    y = int(top);
    return true;
}
}
