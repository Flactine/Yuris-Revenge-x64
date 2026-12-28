// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "geometry.h"
#include "display/dx11_sprite_raster.h"
#include "display/scene_color.h"
#include "game/gpu_row_snapshot.h"
#include "game/gpu_table_snapshot.h"
#include "game/world_frame_lifetime.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace YR::Display::SpriteDetail {

// The shader, RLE decoder and HUD all use absolute indices. Keep the arrays
// contiguous and move their allocations together, including the RGB888
// binding to tables.data(). A reader may only recover the proven prefix.
struct SceneStreams {
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    std::vector<unsigned> tables;
    SceneColors888 indexed;

    void PublishInputs(std::span<const SpriteRasterRow> inputRows, std::span<const unsigned> words,
        std::span<const unsigned> colors, const SceneColors888& high, const TerrainStreamPrefix& prior,
        TerrainStreamPrefix& next, bool tableCache)
    {
        PublishSpriteRows(rows, inputRows, prior, next);
        bytes.resize(prior.words);
        bytes.insert(bytes.end(), words.begin() + prior.words, words.end());
        PublishSpriteTables(tables, indexed, colors, high, prior, next, tableCache);
    }

    std::size_t ReservedBytes() const noexcept
    {
        return commands.capacity() * sizeof(SpriteRasterCommand) + rows.capacity() * sizeof(SpriteRasterRow)
            + (bytes.capacity() + tables.capacity()) * sizeof(unsigned) + indexed.ReservedBytes();
    }
};

struct TerrainMapping {
    std::uint64_t owner{}, world{};
    unsigned width{}, height{};
    Rect copy{0, 0, 0, 0};

    bool Matches(const TerrainMapping& next) const noexcept
    {
        return owner == next.owner && world == next.world && width == next.width && height == next.height
            && copy == next.copy;
    }
};

// Idle storage is either the last materialized picture's terrain, or the
// previous backing after the producer actually overtook a sealed picture.
// Never retain a second set just because a frame was submitted.
class TerrainVersions {
    friend class TerrainFlight;
    struct Version {
        TerrainMapping mapping;
        TerrainStreamPrefix prefix;
        SceneStreams data;

        bool Matches(TerrainMapping next, const TerrainStreamPrefix& current) const noexcept
        {
            // Repacking changes id. A shrink without a new id cannot extend
            // any proof into what is now the mutable tail.
            return prefix.id && prefix.id == current.id && mapping.Matches(next)
                && prefix.rows <= current.rows && prefix.words <= current.words && prefix.tables <= current.tables;
        }

        void Set(TerrainMapping map, const TerrainStreamPrefix& stream, SceneStreams& source) noexcept
        {
            mapping = map;
            // Never carry foreground snapshot IDs, HUD or plane damage into
            // a future picture, even on a byte-for-byte identical layout.
            prefix = {stream.id, stream.rows, stream.words, stream.tables, stream.commands, stream.commandId};
            std::swap(data, source);
        }

        void Trim() noexcept
        {
            // All extents were checked at capture. No growth, allocation or
            // visit to discarded foreground records is needed.
            data.commands.resize(prefix.commands);
            data.rows.resize(prefix.rows);
            data.bytes.resize(prefix.words);
            const bool high = data.indexed.Matches(data.tables);
            data.tables.resize(prefix.tables);
            if (high) data.indexed.Trim(data.tables);
            else data.indexed.Reset();
        }
    };

    Version idle;
    std::uint64_t parkedVersion{};
    std::shared_ptr<const Version> loan;
    WorldTicket ticket{};

    static bool Valid(const SceneStreams& data, const TerrainStreamPrefix& stream, std::size_t hud) noexcept
    {
        return stream.id && stream.rows && stream.rows <= data.rows.size() && stream.words <= data.bytes.size()
            && stream.tables <= data.tables.size() && stream.commands <= hud && hud <= data.commands.size()
            && bool(stream.commands) == bool(stream.commandId);
    }

public:
    static constexpr std::size_t MaxIdleBytes = 64u * 1024 * 1024;
    bool HasIdle() const noexcept { return idle.prefix.id != 0; }
    bool Borrowed() const noexcept { return bool(loan); }
    // A superseded backing is only a spare for another overlapping publish.
    // Without a newer loan it must never become the authoritative version.
    bool CanResume() const noexcept { return parkedVersion || Borrowed(); }
    std::size_t IdleBytes() const noexcept { return idle.data.ReservedBytes(); }

    void Reset() noexcept
    {
        loan.reset();
        ticket = {};
        if (HasIdle()) idle = {};
        parkedVersion = 0;
    }

    // Called only after a successful software replay. Z, alpha, fog and
    // cropped-RLE scratch have already been resolved by the private owner.
    void Park(SceneStreams& data, TerrainMapping map, const TerrainStreamPrefix& stream,
        std::size_t hud, std::uint64_t version) noexcept
    {
        Reset();
        if (!Valid(data, stream, hud) || data.ReservedBytes() > MaxIdleBytes) return;
        idle.Set(map, stream, data);
        idle.Trim();
        parkedVersion = version;
    }

    // Called before WorldPublication::Replace. The caller must separately
    // validate the destination, current world and surviving command count.
    // Returns the proofs available in *out*, never in the other reader.
    TerrainStreamPrefix Resume(SceneStreams& out, TerrainMapping map, const TerrainStreamPrefix& next,
        WorldPublication& publication, std::size_t surviving)
    {
        const bool borrowing = loan && publication.Holds(ticket);
        const auto* latest = borrowing ? loan.get() : parkedVersion == publication.Version() ? &idle : nullptr;
        const bool valid = latest && publication.Current() && latest->Matches(map, next);
        publication.Replace(); // Invalidate the old ticket before any write, even on allocation failure.
        if (!valid) {
            Reset();
            return {};
        }
        const auto count = (std::min)(surviving, std::size_t(latest->prefix.commands));
        const auto last = latest->prefix;
        TerrainStreamPrefix proof{last.id};
        if (idle.Matches(map, next)) {
            std::swap(out, idle.data);
            proof = idle.prefix;
        }
        // An older backing can share rows after panning, but its commands
        // may have different screen coordinates. Only a matching commandId
        // proves that both versions have the same leading slots.
        const auto keep = proof.commandId == last.commandId ?
            (std::min)(count, std::size_t(proof.commands)) : 0;
        out.commands.resize(keep);
        if (keep < count) {
            // Only on the first overlap or a changed prefix. The live batch
            // supplies missing row/word/table suffixes in its existing pass.
            out.commands.insert(out.commands.end(), latest->data.commands.begin() + keep,
                latest->data.commands.begin() + count);
        }
        proof.commandId = last.commandId;
        proof.commands = last.commands;
        Reset();
        return proof;
    }
};

// The only writer of a sealed allocation is the window owner, after the
// reader has finished. A replacement may read the const version meanwhile.
// Reuse one control block across submissions; low memory simply declines
// sharing and leaves the ordinary exclusive swap in place.
class TerrainFlight {
    using Version = TerrainVersions::Version;
    SceneStreams exclusive;
    std::shared_ptr<Version> page;
public:
    bool Prepare(const SceneStreams& data, const TerrainStreamPrefix& stream, std::size_t hud) noexcept
    {
        if (!TerrainVersions::Valid(data, stream, hud)) return false;
        if (!page) {
            try { page = std::make_shared<Version>(); }
            catch (const std::bad_alloc&) { return false; }
        }
        return true;
    }

    void Seal(TerrainVersions& versions, SceneStreams& data, TerrainMapping map,
        const TerrainStreamPrefix& stream, WorldTicket ticket, bool share) noexcept
    {
        if (!share) {
            std::swap(exclusive, data);
            return;
        }
        page->Set(map, stream, data);
        versions.loan = page;
        versions.ticket = ticket;
    }

    const SceneStreams& Read() const noexcept
    {
        return page && page->prefix.id ? page->data : exclusive;
    }

    void Finish(TerrainVersions& versions, SceneStreams& data, bool superseded,
        TerrainMapping current, const TerrainStreamPrefix& successor) noexcept
    {
        if (!page || !page->prefix.id) {
            if (!superseded) std::swap(data, exclusive);
            else exclusive = {};
            return;
        }
        if (versions.loan == page) {
            versions.loan.reset();
            versions.ticket = {};
        }
        if (!superseded) {
            std::swap(data, page->data);
            page->prefix = {};
            return;
        }
        if (!versions.parkedVersion && page->Matches(current, successor)
            && page->data.ReservedBytes() <= TerrainVersions::MaxIdleBytes) {
            page->Trim();
            versions.idle = std::move(*page);
        }
        *page = {};
    }
};

} // namespace YR::Display::SpriteDetail
