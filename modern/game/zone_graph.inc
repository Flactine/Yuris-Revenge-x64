// SPDX-License-Identifier: GPL-3.0-or-later
// Included by map.cpp. Only the simulation thread accesses the live graph.
#include "ecs/parallel.h"
namespace YR::Navigation {
struct TerrainGraph {
    const CellZoneStruct* cells = nullptr;
    const ZONE_PAIR_HASH_SET* adjacency = nullptr;
    int count = 0, stride = 0, best = -1, zoneCount = 0;
    int prefix[256]{};
    int rules[MZONE_COUNT][PASSABLE_COUNT]{};
    Components components[MZONE_COUNT];
    PendingLabels pending[MZONE_COUNT];
    std::vector<Link> edges, links;
    std::vector<int> passability;
    bool batched = false;

    bool Reuse(MapClass& map) {
        if (!terrainValid || cells != map.CellZones || adjacency != map.ZoneAdjacency ||
            count != map.CellZoneCount || stride != map.PlayRect.Width + map.PlayRect.Height + 1 ||
            zoneCount != map.ZoneCount || std::memcmp(rules,MZonePassability,sizeof rules)) return false;
        // Only the suffix added by bridge/tunnel connections can change.
        for (int i=0;i<256;++i) map.ZoneAdjacency->Buckets[i].Set_Active(prefix[i]);
#ifdef YR_PATH_BENCHMARK
        ++reuses;
#endif
        return true;
    }

    void Build(MapClass& map, int largest, DynamicVectorClass<PassabilityType>& classes) {
        cells = map.CellZones;
        count = map.CellZoneCount;
        stride = map.PlayRect.Width + map.PlayRect.Height + 1;
        adjacency = map.ZoneAdjacency;
        zoneCount = map.ZoneCount;
        best = largest;
        std::memcpy(rules,MZonePassability,sizeof rules);
        edges.clear();
        for (int i=0;i<256;++i) {
            auto& bucket = map.ZoneAdjacency->Buckets[i];
            prefix[i] = bucket.Count();
            for (int j=0;j<prefix[i];++j) {
                const unsigned key = bucket[j].Value;
                edges.push_back({LOWORD(key),HIWORD(key)});
            }
        }
        batched = YR::ECS::SimulationConfigured();
        if (batched) {
            try { passability.resize(zoneCount); }
            catch (const std::bad_alloc&) { batched = false; }
        }
        if (!batched) {
            for (int m=0;m<MZONE_COUNT;++m) {
                components[m].Build(zoneCount,[&](int id) {
                    return rules[m][classes[id]] == TRAVERSAL_PASSABLE;
                },edges);
                map.Zones[m] = new unsigned short[zoneCount];
            }
#ifdef YR_PATH_BENCHMARK
            ++rebuilds;
#endif
            return;
        }
        // One value copy per terrain rebuild is required to keep WVector off
        // workers. Reuse capacity; no map/cell scan is added. Each movement
        // class already has to visit its own zone IDs and adjacency edges.
        for (int id=0;id<zoneCount;++id) passability[id] = classes[id];
        for (int m=0;m<MZONE_COUNT;++m) components[m].PrepareBuild(zoneCount);
        auto* const results = components;
        const int size = zoneCount;
        const auto* const values = passability.data();
        const auto* const traversal = rules;
        const auto& baseEdges = edges;
        YR::ECS::ParallelFor(MZONE_COUNT,1,[=,&baseEdges](unsigned begin,unsigned end) noexcept {
            for (unsigned m=begin;m<end;++m) {
                results[m].BuildPrepared(size,[=](int id) noexcept {
                    return traversal[m][values[id]] == TRAVERSAL_PASSABLE;
                },baseEdges);
            }
        }, &YR::ECS::navigationWork);
#ifdef YR_PATH_BENCHMARK
        ++rebuilds;
#endif
    }

    int Connect(MapClass& map) {
        ConnectionPass changes(links,terrainValid);
        // A failed allocation or aborted build must never reuse staged input.
        terrainValid=false;
        for (int i=map.ZoneConnections.Count()-1;i>=0;--i) {
            auto& link = map.ZoneConnections[i];
            if (!link.IsPassable) continue;
            int a = map.Get_Cell_Zone_ID(link.From), b = map.Get_Cell_Zone_ID(link.To);
            if (a == b) continue;
            if (a>b) swap(a,b);
            if (map.ZoneAdjacency->Add_Object(ZONE_PAIR_HASH_SET::ObjectType(a,b)))
                changes.Add({static_cast<unsigned short>(a),static_cast<unsigned short>(b)});
        }
        if (!changes.Changed()) {
            terrainValid=true;
            return best;
        }
        if (!batched) {
            for (int m=0;m<MZONE_COUNT;++m) {
                const bool changed = components[m].Publish(links,map.Zones[m]);
#ifdef YR_PATH_BENCHMARK
                publications += changed;
#else
                (void)changed;
#endif
            }
            terrainValid = true;
            return best;
        }
        LabelBatch<MZONE_COUNT> plan;
        plan.Prepare(components,pending,map.Zones,zoneCount,links);
        if (plan.Count()) {
            YR::ECS::ParallelFor(plan.Count(),1,[&plan](unsigned begin,unsigned end) noexcept {
                plan.Compute(begin,end);
            }, &YR::ECS::navigationWork);
#ifdef YR_PATH_BENCHMARK
            publications+=plan.Count();
#endif
            plan.Commit(components,pending,map.Zones,zoneCount);
        }
        terrainValid = true;
        return best;
    }
};
static TerrainGraph graph;
}
