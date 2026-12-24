// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <bit>
#include <cstdint>
#include <memory>

namespace YR::Orders {
// Lifetime is exactly one contiguous MirrorList group. Store indices rather
// than queue addresses, including when its head has wrapped. No frame cache.
class SpreadIndex {
    struct Slot {
        std::uint64_t target{};
        int first=-1;
        std::uint32_t origin{};
        int leader=-1;
    };
    static constexpr std::size_t Small=32;
    Slot local[Small];
    std::unique_ptr<Slot[]> heap;
    Slot* entries;
    std::size_t mask;
    static std::size_t Hash(std::uint64_t key) {
        key ^= key >> 33;
        key *= 0xff51afd7ed558ccdULL;
        return std::size_t(key ^ (key >> 33));
    }
    Slot& Target(unsigned type,int id) {
        const auto key=(std::uint64_t(type)<<32)|std::uint32_t(id);
        auto pos=Hash(key)&mask;
        while (entries[pos].first!=-1 && entries[pos].target!=key) pos=(pos+1)&mask;
        return entries[pos];
    }
public:
    explicit SpreadIndex(unsigned count) {
        const auto size=std::bit_ceil(std::size_t(count)*2);
        if (size>Small) heap=std::make_unique<Slot[]>(size);
        entries=heap ? heap.get() : local;
        mask=(heap ? size : Small)-1;
    }
    void Register(unsigned type,int id,int event) {
        auto& slot=Target(type,id);
        if (slot.first<0) {
            slot.target=(std::uint64_t(type)<<32)|std::uint32_t(id);
            slot.first=event;
        }
    }
    int First(unsigned type,int id) { return Target(type,id).first; }
    int Leader(short x,short y,int mover) {
        const auto key=(std::uint32_t(std::uint16_t(y))<<16)|std::uint16_t(x);
        auto pos=Hash(key)&mask;
        while (entries[pos].leader!=-1 && entries[pos].origin!=key) pos=(pos+1)&mask;
        auto& slot=entries[pos];
        if (slot.leader<0) {
            slot.origin=key;
            slot.leader=mover;
        }
        return slot.leader;
    }
};
}
