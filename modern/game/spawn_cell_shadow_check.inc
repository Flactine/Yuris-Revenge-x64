// SPDX-License-Identifier: GPL-3.0-or-later
// Called with the sparse test map allocated by the area damage fixture.
void SpawnCellShadowChecks(Tactical& view)
{
    // Original frame numbers, indexed clockwise from the north-east neighbour.
    constexpr signed char frames[256] = {
        -1, 33,  2,  2, 34, 37,  2,  2,  4, 26,  6,  6,  4, 26,  6,  6,
        35, 45, 17, 17, 38, 41, 17, 17,  4, 26,  6,  6,  4, 26,  6,  6,
         8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
         8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
        32, 36, 25, 25, 44, 40, 25, 25, 19, 30, 20, 20, 19, 30, 20, 20,
        39, 43, 29, 29, 42, 46, 29, 29, 19, 30, 20, 20, 19, 30, 20, 20,
         8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
         8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
         1,  1,  3,  3, 16, 16,  3,  3,  5,  5,  7,  7,  5,  5,  7,  7,
        24, 24, 18, 18, 28, 28, 18, 18,  5,  5,  7,  7,  5,  5,  7,  7,
         9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
         9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
         1,  1,  3,  3, 16, 16,  3,  3,  5,  5,  7,  7,  5,  5,  7,  7,
        24, 24, 18, 18, 28, 28, 18, 18,  5,  5,  7,  7,  5,  5,  7,  7,
         9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
         9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
    };
    const Cell origin(20, 20);
    constexpr int slots[] = {2, 5, 8, 7, 6, 3, 0, 1};
    constexpr int base = 19 * MAP_CELL_H + 19;
    auto slot = [](int i) { return base + (i / 3) * MAP_CELL_H + i % 3; };
    CellClass tile[9];
    CellClass *saved[9];
    for (int i = 0; i < 9; ++i) {
        saved[i] = Map.Array[slot(i)];
        tile[i].CellID = Cell(19 + i % 3, 19 + i / 3);
        Map.Array[slot(i)] = &tile[i];
    }
    const auto invalidId = InvalidCell.CellID;
    const bool mapped = InvalidCell.IsMapped, fogged = InvalidCell.IsFogMapped;
    for (bool fog : {false, true}) {
        auto set = [fog](CellClass& at, bool seen) {
            at.IsMapped = fog ? !seen : seen;
            at.IsFogMapped = fog ? seen : !seen;
        };
        set(tile[4], false);
        tile[4].IsVisible = tile[4].IsFogVisible = false;
        bool solid = view.Cell_Shadow(origin, fog) == -2;
        tile[4].IsVisible = tile[4].IsFogVisible = true;
        solid &= view.Cell_Shadow(origin, fog) == -1;
        set(tile[4], true);
        bool matching = true;
        for (unsigned mask = 0; mask < 256; ++mask) {
            for (int i = 0; i < 8; ++i) set(tile[slots[i]], !(mask & (1u << i)));
            matching &= view.Cell_Shadow(origin, fog) == frames[mask];
        }
        Check(solid && matching, fog ? "spawner shadow fog all 256 frames and solid states" :
            "spawner shadow shroud all 256 frames and solid states");
        set(InvalidCell, false);
        for (auto& t : tile) set(t, true);
        Map.Array[slot(0)] = nullptr;
        Map.Array[slot(8)] = nullptr;
        const bool holes = view.Cell_Shadow(origin, fog) == frames[0x44] &&
            InvalidCell.CellID == tile[8].CellID;
        Map.Array[slot(0)] = &tile[0];
        Map.Array[slot(8)] = &tile[8];
        set(InvalidCell, true);
        const Cell outside(-20, -20);
        InvalidCell.CellID = outside;
        Check(holes && view.Cell_Shadow(InvalidCell.CellID, fog) == frames[0] &&
            InvalidCell.CellID == outside, fog ? "spawner shadow fog sparse and aliased coordinates" :
            "spawner shadow shroud sparse and aliased coordinates");
    }
    // An overlapping sight disk may skip both neighbour masks, but must
    // still update the coverage counter and restore visibility on every call.
    auto& sight = ShroudChanges::state.open;
    sight.Reset();
    for (auto& t : tile) t.IsMapped = t.IsFogMapped = true;
    auto& center = tile[4];
    center.ShadowFrame = center.FogFrame = -1;
    center.ShroudCounter = -2;
    center.GapsCoveringThisCell = 1;
    const bool first = Map.RevealFogShroud(origin, PlayerPtr, false);
    const bool cached = sight.Known(origin, Frame);
    center.IsToFog = true;
    center.IsVisible = center.IsFogVisible = false;
    const bool second = Map.RevealFogShroud(origin, PlayerPtr, true);
    Check(!first && !second && cached && center.ShroudCounter == -2 && !center.IsToFog &&
        center.IsVisible && center.IsFogVisible && !sight.Known(origin, Frame + 1),
        "overlapping reveals retain counters and visibility, limited to one frame");
    bool matches = true;
    for (bool fog : {false, true}) {
        for (unsigned mask = 0; mask < 256; ++mask) {
            sight.ForgetAround(tile[0].CellID);
            for (int i = 0; i < 8; ++i) {
                auto& n = tile[slots[i]];
                n.IsMapped = fog || !(mask & (1u << i));
                n.IsFogMapped = !fog || !(mask & (1u << i));
            }
            matches &= sight.FullyMapped(Map, origin, &center, Frame) ==
                (view.Cell_Shadow(origin, false) == -1 && view.Cell_Shadow(origin, true) == -1);
        }
    }
    for (auto& t : tile) t.IsMapped = t.IsFogMapped = true;
    Map.Array[slot(8)] = nullptr;
    Check(matches && !sight.FullyMapped(Map, origin, &center, Frame) &&
        !sight.FullyMapped(Map, Cell(0, 20), &center, Frame),
        "open sight agrees with all shroud and fog masks, never caches missing or edge cells");
    sight.Reset();
    InvalidCell.CellID = invalidId;
    InvalidCell.IsMapped = mapped;
    InvalidCell.IsFogMapped = fogged;
    for (int i = 0; i < 9; ++i) Map.Array[slot(i)] = saved[i];
}
