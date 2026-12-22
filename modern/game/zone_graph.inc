// SPDX-License-Identifier: GPL-3.0-or-later
// Included by map.cpp. Only the simulation thread accesses the live graph.
namespace YR::Navigation {
struct TerrainGraph {
    const CellZoneStruct* cells = nullptr;
    const ZONE_PAIR_HASH_SET* adjacency = nullptr;
    int count = 0, stride = 0, best = -1, zoneCount = 0;
    int prefix[256]{};
    int rules[MZONE_COUNT][PASSABLE_COUNT]{};
    Components components[MZONE_COUNT];
    std::vector<Link> edges, links;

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
        for (int m=0;m<MZONE_COUNT;++m) {
            components[m].Build(zoneCount,[&](int id) {
                return rules[m][classes[id]] == TRAVERSAL_PASSABLE;
            },edges);
            map.Zones[m] = new unsigned short[zoneCount];
        }
#ifdef YR_PATH_BENCHMARK
        ++rebuilds;
#endif
    }

    int Connect(MapClass& map) {
        links.clear();
        for (int i=map.ZoneConnections.Count()-1;i>=0;--i) {
            auto& link = map.ZoneConnections[i];
            if (!link.IsPassable) continue;
            int a = map.Get_Cell_Zone_ID(link.From), b = map.Get_Cell_Zone_ID(link.To);
            if (a == b) continue;
            if (a>b) swap(a,b);
            if (map.ZoneAdjacency->Add_Object(ZONE_PAIR_HASH_SET::ObjectType(a,b)))
                links.push_back({static_cast<unsigned short>(a),static_cast<unsigned short>(b)});
        }
        for (int m=0;m<MZONE_COUNT;++m) {
            const bool updated = components[m].Publish(links,map.Zones[m]);
#ifdef YR_PATH_BENCHMARK
            publications += updated;
#else
            (void)updated;
#endif
        }
        terrainValid = true;
        return best;
    }
};
static TerrainGraph graph;
}
