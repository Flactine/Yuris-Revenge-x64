// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/actor_sprite.h"
#include "game/actor_submit.h"
#include "game/gpu_sprite_state.h"

namespace YR::Display::SpriteDetail {
// Relative sprite commands and depth rows are reusable even when the actor,
// asset, palette or camera has changed. Their per-call bindings are not.
class ActorRows {
    using Geometry = ECS::ActorSprite;
public:
    struct Program {
        Geometry geometry{};
        ECS::BlitDepth phase{};
        SpriteRasterCommand command{};
        SpriteRasterRow rows[Geometry::MaxHeight];
        int ready{};
    };
private:
    static constexpr unsigned Slots = 32, Chunk = 32;
    static unsigned Slot(const Geometry& key) noexcept
    {
        // Two fixed ways. Flat animations often share size with their
        // plume, and a body with its cast. Both can have different Z steps.
        const unsigned hash = unsigned(key.width) ^ (unsigned(key.height) << 15) ^
            unsigned(key.fraction) * 71u ^ unsigned(key.denominator) * 17u ^
            unsigned(key.numerator) * 31u ^ unsigned(key.wrap) * 43u ^
            unsigned(key.skip) * 223u ^ unsigned(key.write) * 117u ^ unsigned(key.mode) * 251u ^
            unsigned(key.depthPlane) * 101u;
        return (hash * 0x9e3779b9u) >> 27;
    }
    std::unique_ptr<Program> programs[Slots];
    Geometry needed[Slots]{};
    unsigned requested{}, valid{}, used{}, cursor{};
public:
    void Reset() noexcept { requested = valid = used = cursor = 0; }

    const Program* Find(const ECS::SpriteView& view, bool depthPlane = false) noexcept
    {
        Geometry key;
        if (!Geometry::Read(view, key, depthPlane)) return nullptr;
        const unsigned first = Slot(key), second = first ^ (Slots / 2);
        const unsigned a = 1u << first, b = 1u << second;
        const auto hit = [&](unsigned slot, unsigned bit) {
            // A real hit beats a colliding hint even when submitted last.
            used |= bit;
            requested &= ~bit;
            return programs[slot].get();
        };
        if ((valid & a) && programs[first]->geometry == key) return hit(first, a);
        if ((valid & b) && programs[second]->geometry == key) return hit(second, b);
        // Keep one request for each layout, including unfinished strips.
        const auto free = (a | b) & ~(requested | used);
        if (!free || ((requested & a) && needed[first] == key) ||
            ((requested & b) && needed[second] == key)) return nullptr;
        const auto cold = free & ~valid;
        const bool primary = ((cold ? cold : free) & a) != 0;
        const unsigned slot = primary ? first : second, bit = primary ? a : b;
        if (programs[slot] && !(valid & bit)) programs[slot]->ready = 0;
        requested |= bit;
        needed[slot] = key;
        return nullptr;
    }

    template<class More>
    void Prepare(More&& more) noexcept
    {
        // No scene walk, no pixel sampling. Keep even a long sequence of
        // small cache misses below the dedicated work limit per handoff.
        used = 0;
        int budget = 1024;
        while (requested && budget && more()) {
            // Resume at the oldest unfinished range after a short budget.
            // Fresh low-numbered collisions must not starve later buckets.
            const auto remaining = requested & (~0u << cursor);
            const unsigned slot = std::countr_zero(remaining ? remaining : requested), bit = 1u << slot;
            const auto& key = needed[slot];
            auto& storage = programs[slot];
            if (!storage) {
                storage.reset(new (std::nothrow) Program);
                if (!storage) return;
            }
            auto& p = *storage;
            if (!p.ready || p.geometry != key || p.ready == key.height) {
                valid &= ~bit;
                p.geometry = key;
                p.phase = key.Phase();
                p.command = {0, 0, key.width, key.height, 0, 0, 0, 0, 0, key.mode, unsigned(key.write)};
                p.ready = 0;
            }
            const int count = (std::min)({int(Chunk), budget, key.height - p.ready});
            const int end = p.ready + count;
            const unsigned stride = key.Raw() ? unsigned(key.width) : 0u;
            while (p.ready < end) {
                const unsigned depth = key.depthPlane ? unsigned(p.ready) * key.width : SpriteRasterRow::FlatDepth;
                p.rows[p.ready] = {unsigned(p.ready) * stride, stride, depth, p.phase.z, key.skip};
                if (!key.depthPlane) p.phase.Advance();
                ++p.ready;
            }
            budget -= count;
            actorCommandTotals.rows += count;
            if (p.ready == key.height) {
                valid |= bit;
                requested &= ~bit;
                cursor = (slot + 1u) % Slots;
                ++actorCommandTotals.shapes;
            }
        }
    }
};
} // namespace YR::Display::SpriteDetail
