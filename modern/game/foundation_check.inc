// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "_map.h"
#include "cell.h"
#include "crc.h"

static void FoundationChecks(RulesClass &)
{
    BuildingTypeClass type("FOUNDATION_A"), other("FOUNDATION_B");
    CCINIClass art;
    char const *image = "F_IMAGE";
    art.Put_String(image, "Foundation", "Custom");
    art.Put_Int(image, "Foundation.X", 3);
    art.Put_Int(image, "Foundation.Y", 2);
    art.Put_String(image, "Foundation.0", "1,1");
    art.Put_String(image, "Foundation.1", "2,0");
    art.Put_String(image, "Foundation.2", "1,0");
    art.Put_String(image, "Foundation.3", "1,1");
    art.Put_Int(image, "FoundationOutline.Length", 11);
    art.Put_String(image, "FoundationOutline.0", "-1,0");
    art.Put_String(image, "FoundationOutline.10", "3,2");
    type.IsBibbed = true;
    type.CanHideThings = true;
    type.OccupyHeight = 3;
    type.Read_Foundation(art, image, type.Name());
    Check(type.CustomFoundation && type.Width() == 3 && type.Height() == 2 && type.Height(true) == 3 &&
        type.Lepton_Dimensions().X == 768 && type.Lepton_Dimensions().Y == 512,
        "custom art dimensions include optional bib only on request");
    if (!type.CustomFoundation) return;
    auto list = type.Occupy_List(true);
    Check(list[0] == Cell(1, 0) && list[1] == Cell(2, 0) && list[2] == Cell(1, 1) &&
        list[3] == REFRESH_EOL && type.Exit_List()[0] == Cell(-1, 0) &&
        type.Exit_List()[1] == REFRESH_EOL && type.ExitList[10] == Cell(3, 2) &&
        type.Exit_List()[11] == REFRESH_EOL,
        "sparse occupancy keeps holes, removes duplicates and preserves the vehicle exit slot");
    Check(type.Foundation_Radar(1).Count() == 8 && type.Foundation_Radar(2).Count() == 39 &&
        type.Foundation_Radar(1).Count() == 8, "radar footprint is rebuilt for a changed zoom");
    art.Put_String(image, "Foundation.1", "1,0");
    art.Put_String(image, "Foundation.2", "2,0");
    art.Put_String(image, "FoundationOutline.0", "-1,-1");
    other.Read_Foundation(art, image, other.Name());
    Check(other.Same_Foundation(type), "equivalent shapes ignore entry order and exit order");
    art.Put_String(image, "Foundation.1", "-1,0");
    other.Read_Foundation(art, image, other.Name());
    Check(!other.Same_Foundation(type) && *other.Occupy_List() == Cell(-1, 0),
        "negative offsets remain distinct from a same-size foundation");

    IStream *stream = nullptr;
    Check(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)), "open foundation save stream");
    if (stream) {
        Check(SUCCEEDED(type.Save_Foundation(stream)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(other.Load_Foundation(stream)) && other.Same_Foundation(type) &&
            other.ExitList[10] == Cell(3, 2) && other.OccupyList != type.OccupyList,
            "load rebinds owned foundation and exit lists without stale pointers");
        CRCEngine crcA, crcB;
        type.Foundation_CRC(crcA);
        other.Foundation_CRC(crcB);
        Check(crcA() == crcB(), "custom foundation checksum survives a round trip");
        ULARGE_INTEGER length{};
        length.QuadPart = 19;
        Check(SUCCEEDED(stream->SetSize(length)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            FAILED(other.Load_Foundation(stream)) && !other.CustomFoundation &&
            other.Occupy_List()[0] == Cell(0, 0) && other.Occupy_List()[1] == REFRESH_EOL,
            "truncated foundation data cannot expose a freed buffer");
        stream->Release();
    }

    // Force a >120-cell footprint through both the cursor and pending order.
    art.Put_Int(image, "Foundation.X", 17);
    art.Put_Int(image, "Foundation.Y", 8);
    art.Put_Int(image, "FoundationOutline.Length", 0);
    for (int i = 0; i < 136; ++i) {
        char key[32], offset[32];
        std::snprintf(key, sizeof(key), "Foundation.%d", i);
        std::snprintf(offset, sizeof(offset), "%d,%d", i % 17, i / 17);
        art.Put_String(image, key, offset);
    }
    type.Read_Foundation(art, image, type.Name());
    if (!type.CustomFoundation) {
        Check(false, "large footprint is not rejected");
        return;
    }
    const int oldSize = Map.Array.Length();
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
    for (int i = oldSize; i < MAP_CELL_TOTAL; ++i) Map.Array[i] = nullptr;
    CellClass tile, last;
    const int edge = 16 + 7 * MAP_CELL_W;
    auto *oldFirst = Map.Array[0], *oldLast = Map.Array[edge];
    Map.Array[0] = &tile;
    Map.Array[edge] = &last;
    tile.CellID = Cell(0, 0);
    last.CellID = Cell(16, 7);
    tile.OccupyHeightsCoveringMe = 2;
    last.OccupyHeightsCoveringMe = 0;
    {
        // A single zone suffices for the two allocated cells on this sparse map.
        CellZoneStruct zone;
        CellSubzoneStruct subzone{};
        auto *zones = Map.CellZones;
        auto *subzones = Map.CellSubzones;
        int zoneCount = Map.CellZoneCount;
        Map.CellZones = &zone;
        Map.CellSubzones = &subzone;
        Map.CellZoneCount = 1;
        HouseTypeClass country("F_COUNTRY");
        HouseClass owner(&country);
        type.IsFootprint = true;
        // A single Next cannot be present on two floors. Simulate a
        // locomotor that has already changed position when it lifts.
        {
            InfantryTypeClass recruit("F_MOVING");
            RegisteredMobile<InfantryClass> first(recruit, owner);
            first.IsDiscoveredByPlayer = true;
            first.Position = Coord(128,128,0);
            tile.Occupy_Down(&first, false);
            tile.Occupy_Down(&first, false);
            Check(tile.OccupierPtr == &first && !first.Next, "duplicate occupancy cannot form a self-link");
            {
                RegisteredMobile<InfantryClass> second(recruit, owner);
                second.IsDiscoveredByPlayer = true;
                second.Position = first.Position;
                tile.Occupy_Down(&second, false);
                first.Position = last.Center_Coord();
                first.IsOnBridge = true;
                first.IsDown = true;
                first.Mark(MARK_UP);
                Check(tile.OccupierPtr == &second && !second.Next && !first.unknown_7C,
                    "lift splices the original chain after a cell and deck change");
                last.Occupy_Down(&second, true);
                Check(!tile.OccupierPtr && last.BridgeOccupierPtr == &second,
                    "new deck cannot keep an alias in the old cell");
            }
            Check(!last.BridgeOccupierPtr && !tile.OccupierPtr, "retirement without Limbo leaves no pathfinding target");
        }
        BuildingClass building(&type, &owner);
        building.IsDiscoveredByPlayer = true;
        Cell origin(0, 0);
        Map.AddContentAt(&origin, &building);
        Check(tile.OccupierPtr == &building && last.OccupierPtr == &building &&
            tile.OccupyHeightsCoveringMe == 3 && last.OccupyHeightsCoveringMe == 1,
            "map occupancy reaches cell 136 and overlapping diagonals count once");
        Map.RemoveContentAt(&origin, &building);
        Check(!tile.OccupierPtr && !last.OccupierPtr &&
            tile.OccupyHeightsCoveringMe == 2 && last.OccupyHeightsCoveringMe == 0,
            "map removal frees the tail and preserves cover from other buildings");

        auto retiring = std::make_unique<BuildingTypeClass>("F_RETIRING");
        retiring->IsFootprint = retiring->CanHideThings = true;
        retiring->OccupyHeight = 3;
        retiring->Read_Foundation(art, image, retiring->Name());
        const int drawn = Map.Layer[LAYER_GROUND].Count();
        const int active = Logic.Count();
        auto placed = [&] {
            auto site = std::make_unique<BuildingClass>(retiring.get(), &owner);
            site->IsDiscoveredByPlayer = site->IsDown = true;
            site->IsInLimbo = false;
            site->Position = Coord(128, 128, 0);
            Map.AddContentAt(&origin, site.get());
            Map.Submit(site.get());
            Logic.Submit(site.get());
            Check(last.OccupierPtr == site.get() && Map.Layer[LAYER_GROUND].Count() == drawn + 1 &&
                Logic.Count() == active + 1, "building registered on custom cells, ground and logic layers");
            if (!GameActive && site->CountedAsOwned) owner.Tracking_Remove(site.get());
            return site;
        };
        auto released = [&] {
            return !tile.OccupierPtr && !last.OccupierPtr && tile.OccupyHeightsCoveringMe == 2 &&
                last.OccupyHeightsCoveringMe == 0 && Map.Layer[LAYER_GROUND].Count() == drawn &&
                Logic.Count() == active;
        };
        {
            auto site = placed();
            StreamFixture empty;
            SwizzleLoadScope scope;
            Check(FAILED(site->Load(&empty)), "reject an empty image over a placed building");
        }
        Check(released(), "failed in-place restore frees old map and logic registrations exactly once");
        {
            auto site = placed();
            retiring.reset();
        }
        Check(released(), "type-first destruction clears the original footprint and layers exactly once");
        Map.CellZones = zones;
        Map.CellSubzones = subzones;
        Map.CellZoneCount = zoneCount;
    }
    auto zone = Map.ZoneCell, offset = Map.ZoneOffset;
    auto center = Map.CurrentFoundationCopy_CenterCell, topLeft = Map.CurrentFoundationCopy_TopLeftOffset;
    Map.ZoneCell = Map.CurrentFoundationCopy_CenterCell = CELL_NONE;
    Map.Set_Cursor_Shape(type.Occupy_List());
    Map.FUN_004A8D50(type.Occupy_List());
    art.Put_String(image, "Foundation", "2x3");
    type.Read_Foundation(art, image, type.Name());
    Check(!type.CustomFoundation && type.Width() == 2 && type.Height() == 3 &&
        Map.CursorSize[135] == Cell(16, 7) && Map.CursorSize[136] == REFRESH_EOL &&
        Map.CurrentFoundationCopy_Data[135] == Cell(16, 7) && Map.CurrentFoundationCopy_Data[136] == REFRESH_EOL,
        "native art reload releases custom buffers without invalidating independent placement copies");
    Map.Set_Cursor_Shape(nullptr);
    Map.FUN_004A8D50(nullptr);
    Map.ZoneCell = zone;
    Map.ZoneOffset = offset;
    Map.CurrentFoundationCopy_CenterCell = center;
    Map.CurrentFoundationCopy_TopLeftOffset = topLeft;
    Map.Array[0] = oldFirst;
    Map.Array[edge] = oldLast;
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(oldSize);
    art.Put_String(image, "Foundation", "Custom");
    art.Put_Int(image, "Foundation.X", MAP_CELL_W + 1);
    type.Read_Foundation(art, image, type.Name());
    Check(!type.CustomFoundation && type.Width() == 1 && type.Height() == 1,
        "impossible dimensions fall back to a bounded native foundation");
}
