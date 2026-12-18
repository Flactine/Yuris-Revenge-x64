// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
// Include at file scope, after the game headers, before the fixture's anonymous namespace.
#include "astar.h"
#include "game/approach_walk.h"
#include "mouse.h"

namespace YR::Tests {
struct AStarCapacity {
    static void WalkReuse(void (*check)(bool, const char *))
    {
        AStarClass search;
        // A one-cell graph suffices to distinguish a real search from a hit.
        UnitClass unit;
        CellClass tile;
        tile.CellID = Cell(0, 0);
        const int length = Map.Array.Length();
        if (!length) Map.Array.Resize(1);
        auto *old = length ? Map.Array[0] : nullptr;
        auto *zones = Map.CellSubzones;
        const int count = Map.CellZoneCount;
        CellSubzoneStruct subzone{};
        Map.Array[0] = &tile;
        Map.CellSubzones = &subzone;
        Map.CellZoneCount = 1;
        int saved[SUBZONE_COUNT];
        for (int i = 0; i < SUBZONE_COUNT; ++i) {
            saved[i] = Map.SubzoneTrackingEntryCount[i];
            Map.SubzoneTrackingEntryCount[i] = 2;
        }
        search.Reset();
        search.SizeRegularGrid(2);
        search.Clear();
        auto& route = search.Route;
        auto& probe = search.Walk;
        const int regularId = search.UniqueID, routeId = route.UniqueID;
        route.HierNodePool[0].Score = 7;
        route.Queue.Insert(route.HierNodePool[0]);
        route.HierBannedEdges[0].Add(3u);
        route.HierOnPath[0][0] = routeId;
        route.HierOpened[0][0] = routeId;
        route.HierCosts[0][0] = 41;
        route.HierSubzonePath[0][0] = 1;
        route.HierSubzonePathCount[0] = 1;
        route.IsHSEnabled = false;
        search.RegularNodes->ActiveCount = 1;
        ApproachWalk::Cache cache;
        const ApproachWalk::Request request{cache, ApproachWalk::Leg::Target};
        auto walk = [&](const ApproachWalk::Request* use) {
            return search.Test_Cell_Walk(tile.CellID, tile.CellID, &unit, false, false, MZONE_NORMAL, use);
        };
        const int firstId = probe.UniqueID + 1;
        const bool first = walk(&request) == 0 && probe.HierOnPath[0][0] == firstId;
        probe.IsHSEnabled = false;
        probe.HierBannedEdges[0].Add(1u);
        check(first && walk(&request) == 0 && probe.UniqueID == firstId + 1 &&
            probe.HierOnPath[0][0] == firstId && probe.IsHSEnabled && !probe.HierBannedEdges[0].Count(),
            "CPU05A cached distance advances only the walk workspace and clears its bans");
        check(walk(nullptr) == 0 && probe.HierOnPath[0][0] == firstId + 2,
            "CPU05A subsequent ordinary walk computes its own path");
        check(search.UniqueID == regularId && search.RegularNodes->ActiveCount == 1 &&
            route.UniqueID == routeId && route.HierOnPath[0][0] == routeId &&
            route.HierOpened[0][0] == routeId && route.HierCosts[0][0] == 41 &&
            route.HierSubzonePathCount[0] == 1 && route.HierSubzonePath[0][0] == 1 &&
            route.Queue.Count() == 1 && route.Queue.Extract_Min() == &route.HierNodePool[0] &&
            route.HierNodePool[0].Score == 7 && !route.IsHSEnabled && route.HierBannedEdges[0].Count() == 1,
            "CPU05B walks preserve the active movement frontier, stamps, costs, route and bans");
        probe.Active = true;
        probe.HierBannedEdges[0].Add(5u);
        check(walk(nullptr) == 0 && probe.Active && probe.UniqueID == firstId + 2 &&
            probe.HierBannedEdges[0].Count() == 1, "CPU05B reentrant walk uses separate scratch");
        probe.Active = false;
        search.Clear();
        check(!route.IsHSEnabled && route.HierBannedEdges[0].Count() == 1 &&
            !route.HierSubzonePathCount[0] && probe.HierBannedEdges[0].Count() == 1 &&
            probe.UniqueID == firstId + 2, "CPU05B retry retains bans without clearing the walk");
        auto *marks = probe.HierOnPath[0].get();
        Map.SubzoneTrackingEntryCount[0] = 1;
        probe.HierOpened[0][1] = probe.HierOnPath[0][1] = 1;
        probe.UniqueID = INT_MAX;
        search.Reset();
        check(probe.UniqueID == 1 && !marks[1] && !probe.HierOpened[0][1] && route.IsHSEnabled &&
            !route.HierBannedEdges[0].Count() && !probe.HierBannedEdges[0].Count() &&
            marks == probe.HierOnPath[0].get(), "CPU05B rollover clears even the unused tail on map shrink");
        Map.SubzoneTrackingEntryCount[0] = 9;
        search.Reset();
        check(probe.Capacity[0] >= 9 && route.Capacity[0] >= 9 &&
            !probe.HierOpened[0][8] && !route.HierOnPath[0][8] && walk(nullptr) == 0,
            "CPU05B graph growth initializes both stamp arrays");
        search.UniqueID = INT_MAX;
        search.RegularVisited[3] = search.RegularBridgeVisited[3] = 1;
        search.Clear();
        check(search.UniqueID == 1 && !search.RegularVisited[3] && !search.RegularBridgeVisited[3],
            "CPU05B regular and bridge visitation stamps expire together");
        // Keep both higher levels in zone zero. Append a tiny fine graph
        // outside the original storage so no live connections are replaced.
        auto &graph = Map.SubzoneTracking[SUBZONE_FINE];
        const int base = graph.Length(), active = graph.Count();
        if (base <= SHRT_MAX - 4 && graph.Resize(base + 5)) {
            graph.Set_Active(base + 5);
            Map.SubzoneTrackingEntryCount[SUBZONE_FINE] = base + 5;
            CellSubzoneStruct endpoints[2]{};
            endpoints[0].SubzoneID[SUBZONE_FINE] = short(base);
            endpoints[1].SubzoneID[SUBZONE_FINE] = short(base + 2);
            Map.CellSubzones = endpoints;
            Map.CellZoneCount = 2;
            graph[base].Connections.Add(SubzoneConnectionStruct(base + 3));
            graph[base].Connections.Add(SubzoneConnectionStruct(base + 4));
            graph[base].Connections.Add(SubzoneConnectionStruct(base + 1));
            graph[base + 1].Connections.Add(SubzoneConnectionStruct(base + 2));
            graph[base + 3].Passability = PASSABLE_OUTSIDE;
            graph[base + 4].ParentSubzoneID = 1;
            probe.Reset();
            auto find = [&] {
                return probe.Find_Path_Hierarchical(Cell(0, 0), Cell(1, 0), MZONE_NORMAL, nullptr);
            };
            const auto *path = probe.HierSubzonePath[SUBZONE_FINE];
            check(find() && probe.HierSubzonePathCount[0] == 3 &&
                path[0] == base && path[1] == base + 1 && path[2] == base + 2 &&
                probe.HierOnPath[0][base + 1] == probe.UniqueID &&
                probe.HierOpened[0][base + 3] != probe.UniqueID &&
                probe.HierOpened[0][base + 4] != probe.UniqueID,
                "CPU09 path and stamps agree after rejecting terrain and off-route parent edges");
            probe.Advance();
            probe.Ban_Subzone_Edge(base + 1, base + 2, SUBZONE_FINE);
            check(!find() && !probe.HierSubzonePathCount[0] &&
                probe.HierOnPath[0][base + 1] != probe.UniqueID,
                "CPU09 a banned edge invalidates the previous path without stale intermediate stamps");
            // Equal scores retain connection order. Reverse the ban on the
            // winning branch, then release it at the next request boundary.
            graph[base + 3].Passability = PASSABLE_LAND;
            graph[base + 3].Connections.Add(SubzoneConnectionStruct(base + 2));
            probe.ClearBans();
            probe.Advance();
            check(find() && probe.HierSubzonePathCount[0] == 3 && path[1] == base + 3,
                "CPU15 the first equal-cost connection wins even with a larger subzone ID");
            probe.Advance();
            probe.Ban_Subzone_Edge(base + 2, base + 3, SUBZONE_FINE);
            check(find() && path[1] == base + 1,
                "CPU15 reverse bans select the other equal-cost route on retry");
            probe.Advance();
            probe.ClearBans();
            check(find() && path[1] == base + 3,
                "CPU15 a new request restores the original winning connection");
            graph.Set_Active(active);
            graph.Resize(base);
        } else {
            check(false, "CPU09 cannot allocate the test graph");
        }
        for (int i = 0; i < SUBZONE_COUNT; ++i) Map.SubzoneTrackingEntryCount[i] = saved[i];
        Map.Array[0] = old;
        if (!length) Map.Array.Clear();
        Map.CellSubzones = zones;
        Map.CellZoneCount = count;
    }

    static void Run(void (*check)(bool, const char *))
    {
        AStarClass search;
        CellClass cell;
        cell.CellID = Cell(1, 1);
        cell.Height = 0;
        cell.IsUnderBridge = false;
        CellClass *slot = &cell;
        search.CurrentCellHeight = 0;
        // Clear only resets lazily stamped state. There is no allocated map in this fixture.
        search.UniqueID = 1;
        auto& stale = search.RegularOpenNodes->Nodes[0];
        stale.Node = nullptr;
        stale.Score = stale.MovementCost = -1.0f;
        stale.PathLength = -1;
        auto *first = search.Create_Node(nullptr, &slot, cell.CellID, 0.0f);
        check(first && first->Node == &search.RegularNodes->Nodes[0] && first->MovementCost == 0.0f &&
            first->Score == 0.0f && first->PathLength == 1,
            "Phobos F02 Create_Node overwrites every field of a reused slot");
        bool accepted = first != nullptr;
        auto *parent = first;
        for (int n = 1; accepted && n < AStarClass::RegularCapacity; ++n) {
            auto *node = search.Create_Node(parent, &slot, cell.CellID, 1.0f);
            accepted = node && node->Node->Parent == parent->Node && node->PathLength == n + 1;
            parent = node;
        }
        check(accepted && search.RegularOpenNodes->ActiveCount == 131072,
            "Phobos F02 real node allocation passes 65536 and fills 131072 stable nodes");
        check(first == &search.RegularOpenNodes->Nodes[0] && first->Node == &search.RegularNodes->Nodes[0] &&
            parent && parent->Node->Parent == &search.RegularNodes->Nodes[131070],
            "Phobos F02 issued pointers and parent links survive the expanded pool");
        check(!search.Create_Node(parent, &slot, cell.CellID, 1.0f) &&
            search.RegularNodes->ActiveCount == 131072 && search.RegularOpenNodes->ActiveCount == 131072,
            "Phobos F02 full pools reject before either counter or a parent is overwritten");
        bool queued = true;
        for (int n = 0; queued && n < AStarClass::RegularCapacity; ++n)
            queued = search.RegularQueue->Insert(search.RegularOpenNodes->Nodes[n]);
        check(queued && search.RegularQueue->Count() == 131072,
            "Phobos F02 queue accepts every slot of the expanded node pool");
        float previous = -1;
        bool ordered = true;
        while (auto *node = search.RegularQueue->Extract_Min()) {
            ordered &= node->Score >= previous;
            previous = node->Score;
        }
        check(ordered, "Phobos F02 expanded frontier preserves priority order");
        AStarPathResult result;
        unsigned int heights[AStarPathResult::MaxLength];
        result.Moves[0] = FACING_N;
        heights[0] = 7;
        check(!search.Build_Final_Path(parent, result, heights) &&
            result.Moves[0] == FACING_N && heights[0] == 7 && !result.Path.Command,
            "Phobos F02 a path longer than the output buffer fails before writing");
        constexpr int limit = AStarPathResult::MaxLength;
        auto *longPath = search.Build_Final_Path(&search.RegularOpenNodes->Nodes[limit - 1], result, heights);
        check(longPath == &result.Path && longPath->Length == limit && longPath->Command == result.Moves &&
            longPath->Height == heights && heights[limit - 1] == 0 && result.Moves[limit - 1] == FACING_NONE,
            "CPU05 maximum path includes its height and command terminators");
        check(!search.Build_Final_Path(&search.RegularOpenNodes->Nodes[limit], result, heights) &&
            result.Path.Length == limit, "CPU05 over-limit path preserves the previous output");
        search.Clear();
        check(search.RegularNodes->ActiveCount == 0 && search.RegularOpenNodes->ActiveCount == 0 &&
            search.RegularQueue->Count() == 0 && search.Create_Node(nullptr, &slot, cell.CellID, 0.0f) == first,
            "Phobos F02 another search reuses the first slot after exhaustion");
        auto *second = search.Create_Node(first, &slot, cell.CellID, 1.0f);
        AStarPathResult other;
        unsigned int otherHeights[AStarPathResult::MaxLength];
        first->Node->CellHeight = 6;
        other.Path.LastFixup = Cell(3, 5);
        auto *path = search.Build_Final_Path(second, other, otherHeights);
        check(path == &other.Path && path->Length == 2 && path->Cost == 1 && other.Moves[1] == FACING_NONE &&
            path->Height == otherHeights && otherHeights[0] == 6 && otherHeights[1] == 0 &&
            path->LastFixup == Cell(0, 0),
            "Phobos F02 a normal two-node path retains its cost, height and terminator");
        check(longPath && longPath->Length == limit && longPath->Height == heights && heights[0] == 0 &&
            longPath->Command == result.Moves, "CPU05 subsequent search leaves caller-owned path intact");
        // Each pool limit is checked independently, including inconsistent failed-search state.
        search.RegularOpenNodes->ActiveCount = 1;
        search.RegularNodes->ActiveCount = AStarClass::RegularCapacity;
        check(!search.Create_Node(first, &slot, cell.CellID, 1.0f) &&
            search.RegularOpenNodes->ActiveCount == 1,
            "Phobos F02 exhausted data pool cannot advance the open pool");
    }
};
}
