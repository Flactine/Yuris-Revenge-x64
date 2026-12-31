// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ecs/layer_mask.h"
#include "ecs/world_lifetime.h"
#include <memory>
#include <new>
#include <utility>

namespace YR::Display {

// Keep the native layer order without taking a copy. On a stable layer,
// the consumed prefix is just [0, next). A sparse exception is needed
// only when an edit would otherwise admit a birth or replay an old slot.
template<int Layers>
class RenderWalk final : private ECS::WorldViewIteration {
public:
    class Move;
private:
    using Mask = ECS::LayerMask;
    struct Row {
        int next{}, size{-1};
        std::unique_ptr<Mask> skip, deferred;
        bool Deferred(int i) const noexcept { return deferred && deferred->Excluded(i); }
        bool Skipped(int i) const noexcept { return i < next || (skip && skip->Excluded(i)); }
        static bool Ensure(std::unique_ptr<Mask>& mask, int count) noexcept
        {
            if (count > Mask::Capacity) return false;
            if (!mask) {
                mask.reset(new (std::nothrow) Mask);
                if (!mask) return false;
                mask->Clear(count);
            }
            return true;
        }
    };
    static inline thread_local RenderWalk* active{};
    static inline thread_local Move* moving{};
    RenderWalk* const outer = active;
    bool nativeMarkers;
    const Move* pending{};
    bool painted{};
    Row rows[Layers];
    int layer{-1}, slot{-1};

    bool Accept(int row, int count) noexcept
    {
        if (!valid || (row < layer && !nativeMarkers)) return false;
        auto& current = rows[row];
        if (current.size != -1 && current.size != count) { Abort(); return false; }
        current.size = count;
        return true;
    }

public:
    // Only the synchronous Display::Submit remove/insert pair can carry
    // an unconsumed occurrence. No saved object address outlives Submit.
    class Move final {
        friend class RenderWalk;
        Move* const before = moving;
        const void* const subject;
    public:
        explicit Move(const void* object) noexcept : subject(object) { if (active) moving = this; }
        Move(const Move&) = delete;
        ~Move()
        {
            if (moving != this) return;
            for (auto* p = active; p; p = p->outer) if (p->pending == this) p->pending = nullptr;
            moving = before;
        }
    };

    explicit RenderWalk(bool native = false) noexcept : nativeMarkers(native) { active = this; }
    RenderWalk(const RenderWalk&) = delete;
    ~RenderWalk() { active = outer; }
    // Start a second traversal over the same scene. Only native marker
    // exclusions survive; a moved body may still need its first marker.
    // Reset the fixed layer cursors, never the slot population.
    void Foreground() noexcept
    {
        Begin(-1);
        nativeMarkers = false;
        for (auto& row : rows) {
            row.next = 0;
            row.skip = std::move(row.deferred);
            if (!row.skip) row.size = -1;
        }
    }
    // A stable sparse marker stream already knows the next ordinal.
    // Keep its consumed prefix so an edit can resume from that point.
    void Visit(int index) noexcept
    {
        rows[layer].next = index + 1;
        slot = index;
        live = true;
    }
    void Begin(int i) noexcept { layer = i; slot = -1; live = false; }
    bool Live() const noexcept { return live; }
    const bool* BorrowedSlot() const noexcept { return &live; }
    bool Valid() const noexcept { return valid; }
    bool Deferred(int layer, int slot) const noexcept { return rows[layer].Deferred(slot); }

    template<class Cull>
    int Take(int count, Cull&& nextVisible) noexcept
    {
        live = false;
        if (!valid) return -1;
        auto& row = rows[layer];
        if (row.size != count && !Accept(layer, count)) return -1;
        int i = row.next;
        while (i < count) {
            if (row.skip) {
                i = row.skip->Next(i, count);
                if (i >= count) break;
            }
            const int next = nextVisible(i);
            if (next == i) break;
            i = next;
            if (!row.skip) break;
        }
        if (i >= count) { row.next = count; return -1; }
        Visit(i);
        return i;
    }
    int Take(int count) noexcept { return Take(count, [](int i) { return i; }); }

    static void Insert(int layer, int i, int count, const void* object) noexcept
    {
        for (auto* p = active; p; p = p->outer) {
            if (!p->Accept(layer, count)) continue;
            auto& row = p->rows[layer];
            const bool carried = moving && moving->subject == object && p->pending == moving;
            const bool admit = carried && !p->painted && layer >= p->layer;
            if (carried) p->pending = nullptr;
            if ((row.skip || row.deferred) && count >= Mask::Capacity) { p->Abort(); continue; }
            if (row.skip) row.skip->Insert(i, count);
            if (row.deferred) row.deferred->Insert(i, count);
            ++row.size;
            // Without a registered foreground table IsVisible may still be
            // set on a newborn unit. Never clear another camera's bit.
            if (p->nativeMarkers && !admit && !(carried && p->painted)) {
                if (!Row::Ensure(row.deferred, row.size)) { p->Abort(); continue; }
                row.deferred->Exclude(i);
            }
            if (layer < p->layer) continue;
            if (layer == p->layer && i <= p->slot) ++p->slot;
            if (i < row.next) {
                if (!admit) { ++row.next; continue; }
                // A pending member moved in front of us. Re-open just
                // this slot and mark the intervening consumed range.
                if (!Row::Ensure(row.skip, row.size)) { p->Abort(); continue; }
                row.skip->ExcludeRange(i + 1, row.next + 1);
                row.next = i;
            } else if (!admit) {
                if (i == row.next) { ++row.next; continue; }
                if (!Row::Ensure(row.skip, row.size)) { p->Abort(); continue; }
                row.skip->Exclude(i);
            }
        }
    }

    static void Erase(int layer, int i, int count, const void* object) noexcept
    {
        for (auto* p = active; p; p = p->outer) {
            if (!p->Accept(layer, count)) continue;
            auto& row = p->rows[layer];
            if (moving && moving->subject == object) {
                const bool consumed = layer < p->layer || row.Skipped(i);
                const bool current = layer == p->layer && i == p->slot && p->live;
                if (!consumed || (p->nativeMarkers && !current && !row.Deferred(i))) {
                    if (p->pending) { p->Abort(); continue; }
                    p->pending = moving;
                    p->painted = consumed;
                }
            }
            if (layer == p->layer) {
                if (i == p->slot) p->live = false;
                if (i < p->slot) --p->slot;
            }
            if (i < row.next) --row.next;
            if (row.skip) row.skip->Erase(i, count);
            if (row.deferred) row.deferred->Erase(i, count);
            --row.size;
        }
    }

    static void SwapAdjacent(int layer, int i, int count) noexcept
    {
        for (auto* p = active; p; p = p->outer) {
            if (!p->Accept(layer, count)) continue;
            if (layer == p->layer) {
                if (p->slot == i) ++p->slot;
                else if (p->slot == i + 1) --p->slot;
            }
            auto& row = p->rows[layer];
            if (row.deferred) row.deferred->SwapAdjacent(i);
            if (layer < p->layer) continue;
            if (i + 1 == row.next && !row.Skipped(i + 1)) {
                if (!Row::Ensure(row.skip, count)) { p->Abort(); continue; }
                row.skip->Exclude(i);
                row.next = i;
            }
            if (row.skip && i >= row.next) row.skip->SwapAdjacent(i);
        }
    }

    static void Invalidate() noexcept
    {
        for (auto* p = active; p; p = p->outer) p->Abort();
    }
};

} // namespace YR::Display
