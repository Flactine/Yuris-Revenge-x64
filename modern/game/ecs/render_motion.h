// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "actor_layers.h"
#include "../../display/scene_motion.h"

#include <cstdint>
#include <memory>
#include <new>

namespace YR::ECS {

// Simulation coordinates are never written back. A segment is valid for a
// single draw -> simulation step and contains no object or tile pointers.
struct MotionSegment {
    struct Point { int x, y, z; };
    struct Position { float x, y, z; };
    Point from{}, to{};

    Position At(float fraction) const noexcept
    {
        const auto lerp = [fraction](int a, int b) { return float(a) + float(b - a) * fraction; };
        return {lerp(from.x, to.x), lerp(from.y, to.y), lerp(from.z, to.z)};
    }
    bool Moved() const noexcept
    { return from.x != to.x || from.y != to.y || from.z != to.z; }
};

struct MotionCounts {
    std::uint64_t tracked{}, collisions{}, invalidated{}, discontinuous{}, changed{}, ready{}, samples{};
    std::uint64_t grouped{}, rejected{}, groupSamples{}, pixelMoves{};
    float maxOffset{};
};

// A complete actor can have two runs separated by other actors and
// lighting. Never translate a gap, an overlap or a partially replayed run.
struct MotionCommands {
    using Run = Display::MotionRun;
    Run world, foreground;
    unsigned phases{};
    bool horizontalOnly{};
    unsigned queued{}, emitted{};
    int left{}, top{}, right{}, bottom{};
    bool body{}, invalid{}, depth{};
    template<class Command>
    void Bounds(const Command& c, bool writesDepth) noexcept
    {
        if (c.x < 0 || c.y < 0 || c.width <= 0 || c.height <= 0 ||
            std::int64_t(c.x) + c.width > INT32_MAX || std::int64_t(c.y) + c.height > INT32_MAX) {
            invalid = true;
            return;
        }
        if (!emitted || c.x < left) left = c.x;
        if (!emitted || c.y < top) top = c.y;
        if (c.x + c.width > right) right = c.x + c.width;
        if (c.y + c.height > bottom) bottom = c.y + c.height;
        depth |= writesDepth;
    }
    void Append(ActorPass pass, unsigned index) noexcept
    {
        if (pass == ActorPass::Status) {
            if (!world.end || world.end > index || !foreground.Append(index)) invalid = true;
        } else if (pass == ActorPass::Underlay || pass == ActorPass::Shadow || pass == ActorPass::Body) {
            if (foreground.end || !world.Append(index)) invalid = true;
            if (pass == ActorPass::Body) body = true;
        } else invalid = true;
        ++emitted;
    }
    void Depth(ActorPass pass, unsigned ordinal, unsigned code) noexcept
    {
        if (pass == ActorPass::Status || ordinal - world.first >= 16 || !code || code > 4)
            horizontalOnly = true;
        else phases |= (code - 1u) << (2u * (ordinal - world.first));
    }
    bool Complete(unsigned worldEnd, unsigned hudBegin) const noexcept
    {
        return !invalid && body && queued == emitted && world.end <= worldEnd &&
            (!foreground.end || (foreground.first >= worldEnd && foreground.end <= hudBegin));
    }
};

using Display::MotionPublication;

// A sample describes two ranges in exactly one immutable command stream.
// It cannot replace the simulation's stored command or its hit rectangles.
// A consumer can address just these runs, retaining the native pass order.
struct MotionPatch {
    MotionCommands::Run world, foreground;
    int x{}, y{};
    explicit operator bool() const noexcept { return x || y; }
    template<class Command>
    Command Project(unsigned index, Command command) const noexcept
    {
        if (world.Contains(index) || foreground.Contains(index)) {
            command.x += x;
            command.y += y;
        }
        return command;
    }
};

// Optional, owner-thread only. Retain the already authorized subset of
// this view, not a history of entities. A collision simply keeps the second
// actor on its native pose. Tickets avoid clearing the table each tick.
class RenderMotion final {
public:
    static constexpr unsigned Capacity = 2048;
    struct Slot {
        std::uint64_t ticket{}, registration{};
        int id{}, kind{};
        MotionSegment segment{};
        bool bridge{}, dirty{}, removed{}, confirmed{}, grouped{}, discontinuity{};
        MotionCommands commands{};
        int shiftX{}, shiftY{};
        using Offset = Display::SceneMove::Offset;
        // One translation for the whole actor, including the late status
        // run. Quantize only after interpolation, equally in both directions.
        Offset Translation(float fraction) const noexcept
        {
            if (!grouped || !(fraction > 0.f && fraction < 1.f)) return {};
            return Offset::Interpolate(shiftX, shiftY, fraction);
        }
    };

private:
    Slot slots[Capacity]{};
    unsigned short changed[Capacity]{};
    Display::SceneMove moves[Capacity]{};
    unsigned count{}, ready{}, probe{}, moveCount{};
    int movingActor{};
    std::uint64_t ticket{}, generation{};
    unsigned tick{};
    BattleView viewer{};
    MotionCounts totals{};
    MotionPublication publication{}, uploaded{};
    bool mixed{}, sealed{};

    static unsigned Index(int id) noexcept { return unsigned(id) & (Capacity - 1); }
    Slot* Find(int id) noexcept
    {
        auto& item = slots[Index(id)];
        return item.ticket == ticket && item.id == id && !item.removed ? &item : nullptr;
    }

public:
    static inline thread_local RenderMotion* active{};

    // Only native continuous locomotors opt into interpolation. A coordinate
    // setter by itself might just as well be a short teleport or a script.
    class Movement final {
        RenderMotion* const stream = active;
        int prior{};
    public:
        template<class Actor>
        explicit Movement(const Actor* actor) noexcept
        {
            if (stream) {
                prior = stream->movingActor;
                stream->movingActor = actor ? actor->ID : 0;
            }
        }
        Movement(const Movement&) = delete;
        ~Movement() { if (stream && stream == active) stream->movingActor = prior; }
    };

    bool Begin(std::uint64_t request, std::uint64_t scenario, unsigned frame, BattleView view) noexcept
    {
        if (!request || !scenario || !view.world || view.world != WorldLifetime() || view.player < 0 || view.observer || view.fullMap ||
            view.debug || request == ticket || active) return false;
        ticket = request;
        generation = scenario;
        tick = frame;
        viewer = view;
        count = ready = probe = moveCount = 0;
        movingActor = 0;
        publication = uploaded = {};
        mixed = sealed = false;
        active = this;
        return true;
    }
    void End(std::uint64_t request) noexcept
    {
        if (ticket != request) return;
        if (active == this) active = nullptr;
        ready = moveCount = 0;
    }
    ~RenderMotion() { End(ticket); }
    RenderMotion() = default;
    RenderMotion(const RenderMotion&) = delete;

    template<class Record>
    std::uint16_t Offer(const Record& record, ActorPass pass) noexcept
    {
        if (sealed || record.id <= 0 || record.viewer != viewer || record.centerRejected ||
            !record.actor.registration || record.actor.generation != generation ||
            unsigned(record.actor.tick) != tick || record.actor.owner != viewer.player) return 0;
        const auto index = Index(record.id);
        auto& item = slots[index];
        if (item.ticket == ticket) {
            if (item.id != record.id) { ++totals.collisions; return 0; }
            if (item.registration != record.actor.registration || item.kind != record.kind ||
                pass != ActorPass::Status) Remove(record.id);
            if (item.removed || !item.confirmed) return 0;
        } else {
            if (pass != ActorPass::Underlay) return 0;
            const MotionSegment::Point point{record.x, record.y, record.z};
            item = {ticket, record.actor.registration, record.id, record.kind, {point, point}, record.onBridge};
        }
        return static_cast<std::uint16_t>(index + 1);
    }
    template<class Record>
    void Confirm(const Record& record) noexcept
    {
        if (auto* item = Find(record.id); item && !item->confirmed &&
            item->registration == record.actor.registration && item->kind == record.kind) {
            item->confirmed = true;
            ++totals.tracked;
        }
    }
    // Pending command compaction keeps the token with the draw. The
    // batch owns the full ticket, so no pointer or truncated ID is needed.
    void Queue(std::uint16_t token, std::uint64_t& batchTicket) noexcept
    {
        if (!token || token > Capacity) return;
        auto& item = slots[token - 1];
        if (item.ticket != ticket || item.removed) return;
        if (!batchTicket) batchTicket = ticket;
        if (batchTicket != ticket) { mixed = true; return; }
        ++item.commands.queued;
    }
    template<class Command>
    void Emit(std::uint64_t batchTicket, std::uint16_t token, ActorPass pass, std::size_t begin,
        std::size_t end, const Command& command, bool portable, bool depth, unsigned phase = 0) noexcept
    {
        if (!token || token > Capacity || batchTicket != ticket) return;
        auto& item = slots[token - 1];
        if (item.ticket != ticket || item.removed) return;
        if (!portable || end != begin + 1 || end > UINT32_MAX) item.commands.invalid = true;
        else {
            item.commands.Bounds(command, depth);
            item.commands.Append(pass, unsigned(begin));
            if (depth) item.commands.Depth(pass, unsigned(begin), phase);
        }
    }
    void Publish(std::uint64_t batchTicket, MotionPublication source, bool valid) noexcept
    {
        if (batchTicket != ticket) return;
        if (publication || !source || !valid) mixed = true;
        publication = source;
    }
    // Called at the publication's existing commit point, under its lease.
    // Sampling never acquires a scene mutex to inspect live command buffers.
    void Uploaded(MotionPublication source) noexcept { uploaded = source; }
    void Remove(int id) noexcept
    {
        if (auto* item = Find(id)) {
            item->removed = true;
            ++totals.invalidated;
        }
    }
    template<class Coord>
    void Write(int id, const Coord& p, bool deck) noexcept
    {
        auto* item = Find(id);
        if (!item) return;
        const auto& a = item->segment.from;
        // A teleport out and back, or a trip under a bridge and back up,
        // must not turn into a small continuous displacement at the end.
        const auto distant = [](int x, int y) {
            const auto delta = std::int64_t(x) - y;
            return delta < -256 || delta > 256;
        };
        if (deck != item->bridge || distant(a.x, p.X) || distant(a.y, p.Y) || distant(a.z, p.Z)) {
            item->removed = true;
            ++totals.discontinuous;
            return;
        }
        if (movingActor != id || a.z != p.Z) item->discontinuity = true;
        item->segment.to = {p.X, p.Y, p.Z};
        if (!item->dirty && item->segment.Moved()) {
            changed[count++] = static_cast<unsigned short>(Index(id));
            item->dirty = true;
            ++totals.changed;
        }
    }

    // Recheck each distinct changed slot at most once, at the first
    // actual sample. An unnotified write or lost registration rejects it.
    // Reuse the dirty index as the compact sealed list, with no allocations.
    template<class Validate>
    void Seal(std::uint64_t request, std::uint64_t scenario, unsigned frame, BattleView view,
        Validate&& valid) noexcept
    {
        if (active != this || ticket != request) return;
        active = nullptr;
        sealed = true;
        if (generation != scenario || frame != tick + 1 || viewer != view || view.world != WorldLifetime()) return;
        for (unsigned i = 0; i < count; ++i) {
            const auto index = changed[i];
            auto& item = slots[index];
            if (!item.confirmed || item.removed || !item.segment.Moved()) continue;
            if (!valid(item)) { ++totals.invalidated; continue; }
            // Height changes can move an aircraft independently of its
            // ground shadow. Keep the segment, decline a rigid translation.
            item.grouped = !mixed && publication && publication == uploaded &&
                item.segment.from.z == item.segment.to.z &&
                item.commands.Complete(publication.worldEnd, publication.hudBegin);
            if (item.grouped) {
                ++totals.grouped;
                probe = ready;
                const auto& c = item.commands;
                if (!item.discontinuity && !item.bridge && (item.shiftX || item.shiftY) &&
                    (!item.shiftY || !c.horizontalOnly) && c.world.end - c.world.first <= 16 &&
                    c.foreground.end - c.foreground.first <= 64 &&
                    item.shiftX >= -64 && item.shiftX <= 64 && item.shiftY >= -32 && item.shiftY <= 32 &&
                    c.left > std::int64_t(publication.left) && c.top > std::int64_t(publication.top) &&
                    c.right < std::int64_t(publication.right) && c.bottom < std::int64_t(publication.bottom) &&
                    std::int64_t(c.left) + item.shiftX >= publication.left &&
                    std::int64_t(c.top) + item.shiftY >= publication.top &&
                    std::int64_t(c.right) + item.shiftX <= publication.right &&
                    std::int64_t(c.bottom) + item.shiftY <= publication.bottom) {
                    moves[moveCount++] = {c.world, c.foreground, c.left, c.top, c.right, c.bottom,
                        item.shiftX, item.shiftY, c.phases};
                }
            }
            else if (item.commands.queued) ++totals.rejected;
            changed[ready++] = index;
        }
        totals.ready += ready;
    }
    unsigned Size(std::uint64_t request) const noexcept { return request == ticket ? ready : 0; }
    const Slot* At(std::uint64_t request, unsigned index) const noexcept
    { return index < Size(request) ? &slots[changed[index]] : nullptr; }

    Display::SceneMotion Scene(std::uint64_t request) const noexcept
    {
        return sealed && request == ticket && moveCount && viewer.world == WorldLifetime()
            ? Display::SceneMotion{publication, request, {moves, moveCount}} : Display::SceneMotion{};
    }
    bool Captures(MotionPublication source) const noexcept
    { return !mixed && source && publication == source && !sealed; }

    MotionPatch Patch(std::uint64_t request, unsigned index, MotionPublication source, float fraction) const noexcept
    {
        const auto* item = At(request, index);
        if (!item || !item->grouped || source != publication || viewer.world != WorldLifetime() ||
            source.right > INT32_MAX || source.bottom > INT32_MAX) return {};
        const auto d = item->Translation(fraction);
        const auto& c = item->commands;
        // A vertical move would also have to rebase depth rows. A clipped
        // boundary can reveal missing source texels. Neither is a translation.
        if ((!d.x && !d.y) || (c.depth && d.y) ||
            c.left <= std::int64_t(source.left) || c.top <= std::int64_t(source.top) ||
            c.right >= std::int64_t(source.right) || c.bottom >= std::int64_t(source.bottom) ||
            std::int64_t(c.left) + d.x < source.left || std::int64_t(c.top) + d.y < source.top ||
            std::int64_t(c.right) + d.x > source.right || std::int64_t(c.bottom) + d.y > source.bottom) return {};
        return {c.world, c.foreground, d.x, d.y};
    }

    // Diagnostic probe only. No per-sample walk of the list. A visual
    // consumer must move all layers of an actor together in depth order.
    void Sample(std::uint64_t request, float fraction) noexcept
    {
        const auto* item = At(request, probe);
        if (!item || !(fraction > 0.f && fraction < 1.f)) return;
        const auto& motion = item->segment;
        const auto p = motion.At(fraction);
        const auto measure = [this](float d) {
            if (d < 0) d = -d;
            if (d > totals.maxOffset) totals.maxOffset = d;
        };
        measure(p.x - motion.from.x);
        measure(p.y - motion.from.y);
        measure(p.z - motion.from.z);
        ++totals.samples;
        if (item->grouped) {
            ++totals.groupSamples;
            if (Patch(request, probe, publication, fraction)) ++totals.pixelMoves;
        }
    }
    const MotionCounts& Counts() const noexcept { return totals; }
};

inline thread_local std::unique_ptr<RenderMotion> renderMotion;
} // namespace YR::ECS
