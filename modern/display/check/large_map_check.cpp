// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture large_map_check with an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "astar.h"
#include "cell.h"
#include "ccini.h"
#include "globals.h"
#include "overlay.h"
#include "isotype.h"
#include "xstraw.h"
#include "xpipe.h"
#include "display.h"
#include "rules.h"
#include "scenario.h"
#include "tactical.h"
#include "persistence/path_graph.h"
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace YR::Tests {
struct AStarCapacity {
    static bool Check(int id, int peer) {
        Cell from(0,0), to(0,0);
        Map.Reset_Iterator();
        while (auto* tile = Map.Iterate()) {
            const Cell c = tile->Fetch_CellID();
            const int node = Map.CellSubzones[Map.Get_Cell_Zone_Index(c)].SubzoneID[SUBZONE_FINE];
            if (node == id) from = c;
            if (node == peer) to = c;
            if (from.X && to.X) break;
        }
        AStarClass::Hierarchy route;
        route.Reset();
        if (!from.X || !to.X || !route.Find_Path_Hierarchical(from,to,MZONE_NORMAL,nullptr) ||
            route.HierSubzonePathCount[0] != 2 || route.HierSubzonePath[0][0] != id ||
            route.HierSubzonePath[0][1] != peer) return false;
        route.Ban_Subzone_Edge(id,peer,0);
        return route.Subzone_Edge_Banned(peer,id,0) &&
            (id < 65536 || !route.Subzone_Edge_Banned(id-65536,peer-65536,0));
    }
};
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    const int w = std::atoi(argv[1]);
    const int h = w == 256 ? 256 : 800 - w;
    Map.MapClass::One_Time();
    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    Tactical tactical;
    try {
        Map.MapClass::Set_Map_Dimensions(Rect(0,0,401,400),true,0,false);
        return 2;
    } catch (const std::runtime_error&) {}
    Map.MapClass::Set_Map_Dimensions(Rect(0,0,w,h),true,0,false);
    Map.LocalRect = Rect(2,2,w-4,h-8);
    const int pitch = w+h+1;
    Map.CellZoneCount = pitch*pitch;
    Map.CellZones = new CellZoneStruct[Map.CellZoneCount];
    Map.CellSubzones = new CellSubzoneStruct[Map.CellZoneCount]{};
    Map.Reset_Iterator();
    int n=0, maxX=0, maxY=0;
    while (auto* tile = Map.Iterate()) {
        const auto cell = tile->Fetch_CellID();
        if (++n > 2*w*h || !Map.In_Radar(cell) || Map.Array[cell.X + cell.Y * MAP_CELL_W] != tile) return 3;
        if (cell.X > maxX) maxX = cell.X;
        if (cell.Y > maxY) maxY = cell.Y;
        auto& zone = Map.CellZones[Map.Get_Cell_Zone_Index(cell)];
        zone.Passability = PASSABLE_LAND;
        tile->Height = 1; // Force every cell through the format 5 compressor.
    }
    std::printf("%dx%d: %d cells, extent %d,%d\n",w,h,n,maxX,maxY);
    if (n != (2*w-1)*h || maxX != w+h-1 || maxY != w+h-1) return 4;
    // Distinct right/bottom tips catch both clipping and mismatched pack strides.
    auto& right = Map[Cell(maxX,h)];
    auto& bottom = Map[Cell(h,maxY)];
    if (right.CellID.X != maxX || bottom.CellID.Y != maxY) return 12;
    IsometricTileTypeClass clear(ISOTILE_CLEAR, 0, 0, "CLEAR");
    IsometricTileTypeClass::ClearTile = static_cast<IsometricTileType>(IsometricTileTypes.ID(&clear));
    right.Height = 3;
    bottom.Height = 7;
    std::vector<unsigned char> terrain(8*1024*1024);
    BufferPipe sink(terrain.data(), int(terrain.size()));
    const int size = Map.Write_Binary_5(sink);
    if (size <= 8192 || size >= int(terrain.size())) return 16;
    right.Height = bottom.Height = 0;
    BufferStraw source(terrain.data(), size);
    if (!Map.Read_Binary_5(source) || right.Height != 3 || bottom.Height != 7) return 17;
    right.Height = bottom.Height = 1;
    CCINIClass ini;
    NewINIFormat = 5;
    right.OverlayData = 41;
    bottom.OverlayData = 83;
    OverlayClass::Write_INI(ini);
    right.OverlayData = bottom.OverlayData = 0;
    OverlayClass::Read_INI(ini);
    if (right.OverlayData != 41 || bottom.OverlayData != 83) return 13;
    if (Map.Zone_Reset() != 1 || Map.ZoneCount != 2) return 14;
    for (int i=SUBZONE_COUNT-1; i>=0; --i) {
        int v=1<<(i+1);
        Map.SubzoneTracking[i].Set_Growth_Step(4*w*h/(v*v));
        Map.Reset_Subzone(i);
    }
    const int nodes = Map.SubzoneTrackingEntryCount[SUBZONE_FINE];
    std::printf("%d fine nodes\n", nodes);
    if (w==400 && nodes <= 65536) return 5;
    // The outer border is deliberately outside LocalSize and has no edges.
    const int id = w==400 ? 65536 : Map.CellSubzones[Map.Get_Cell_Zone_Index(Cell((w+h)/2,(w+h)/2))].SubzoneID[SUBZONE_FINE];
    if (id <= 0 || id >= nodes) return 11;
    auto& graph = Map.SubzoneTracking[SUBZONE_FINE];
    if (!graph[id].Connections.Count()) return 6;
    const int peer = graph[id].Connections[0].SubzoneID;
    if (peer <= 0 || peer >= nodes || peer == id) return 7;
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) ||
        !NativeSave::PathGraph::Save(stream,Map) || FAILED(stream->Seek({},STREAM_SEEK_SET,nullptr)) ||
        !NativeSave::PathGraph::Load(stream,Map)) return 8;
    stream->Release();
    if (Map.SubzoneTrackingEntryCount[SUBZONE_FINE] != nodes || !graph[id].Connections.Count() ||
        graph[id].Connections[0].SubzoneID != peer) return 9;
    auto& back = graph[peer].Connections;
    for (int i=0; i<back.Count(); ++i) {
        if (back[i].SubzoneID == id) {
            if (!YR::Tests::AStarCapacity::Check(id,peer)) return 15;
            std::printf("PASS: %d <-> %d after load\n",id,peer);
            return 0;
        }
    }
    return 10;
}
