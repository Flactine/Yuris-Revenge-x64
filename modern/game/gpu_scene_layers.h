// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/gpu_terrain_version.h"
#include "display/dx11_radar.h"
#include <optional>

namespace YR::Display::SpriteDetail {

// Terrain ends at TerrainStreamPrefix. Native foreground, effects and
// markers end here, independently of the extension hook's render.worldEnd.
// A single SHP may reuse rows or append several tables. Never infer these
// boundaries from the number of draw commands.
struct ForegroundEnd {
    std::size_t commands{}, rows{}, words{}, tables{};
    bool rgb{};

    static ForegroundEnd Capture(const SceneStreams& s, std::size_t commands) noexcept
    {
        return {commands, s.rows.size(), s.bytes.size(), s.tables.size(), s.indexed.Matches(s.tables)};
    }

    bool Inside(const SceneStreams& s) const noexcept
    {
        return commands <= s.commands.size() && rows <= s.rows.size() &&
            words <= s.bytes.size() && tables <= s.tables.size();
    }

    bool Covers(const TerrainStreamPrefix& terrain) const noexcept
    {
        return terrain.commands <= commands && terrain.rows <= rows && terrain.words <= words &&
            terrain.tables <= tables && terrain.snapshotRows <= rows && terrain.snapshotTables <= tables;
    }

    // Trivial records only. Shrink all streams together, including any
    // partially appended HUD, without releasing the reusable allocations.
    void Trim(SceneStreams& s) const noexcept
    {
        if (!Inside(s)) return;
        s.commands.resize(commands);
        s.rows.resize(rows);
        s.bytes.resize(words);
        s.tables.resize(tables);
        if (!rgb) s.indexed.Reset();
        else if (!tables) s.indexed.BindBase(s.tables);
        else s.indexed.Trim(s.tables);
    }
};

struct SidebarTicket {
    std::uint64_t revision{};
    ForegroundEnd foreground;
};

// Each publication has its own revision namespace. The world ticket
// distinguishes publishers, attempts, lost devices and replaced worlds.
// This smaller ticket distinguishes a sidebar-only change within one world.
class SceneLayers {
    std::optional<ForegroundEnd> boundary;
    std::optional<RadarMap> map;
    std::uint64_t revision = 1;
public:
    void Reset() noexcept
    {
        boundary.reset();
        Invalidate();
    }

    void Invalidate() noexcept
    {
        ++revision;
        map.reset();
    }

    void CloseForeground(const SceneStreams& streams, std::size_t commands) noexcept
    {
        boundary = ForegroundEnd::Capture(streams, commands);
    }

    void Bind(const RadarMap* radar) noexcept
    {
        Invalidate();
        if (radar) map.emplace(*radar);
    }

    const RadarMap* Radar() const noexcept { return map ? &*map : nullptr; }
    std::uint64_t Revision() const noexcept { return revision; }
    bool EndsAt(const SceneStreams& s, std::size_t start) const noexcept
    {
        return boundary && start == boundary->commands && start == s.commands.size() &&
            boundary->rows == s.rows.size() && boundary->words == s.bytes.size() &&
            boundary->tables == s.tables.size();
    }

    // Synthetic scenes and a standalone recovered command bar can consist
    // solely of a foreground. Without a published cut, keep all materials.
    SidebarTicket Capture(const SceneStreams& streams, std::size_t start) const noexcept
    {
        return {revision, boundary && boundary->commands == start && boundary->Inside(streams)
            ? *boundary : ForegroundEnd::Capture(streams, start)};
    }
};

} // namespace YR::Display::SpriteDetail
