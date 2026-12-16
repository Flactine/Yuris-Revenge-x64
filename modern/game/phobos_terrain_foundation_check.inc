// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

static void PhobosTerrainFoundationChecks()
{
    CCINIClass rules;
    TerrainTypeClass terrain("D71TREE");
    const char *name = terrain.Name();
    rules.Put_Int(name, "Strength", 50);

    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_11 &&
        terrain.Occupy_List()[0] == Cell(0, 0) && terrain.Occupy_List()[1] == REFRESH_EOL,
        "D71 ordinary terrain retains its one-cell default");

    ArtINI.Put_String(name, "Foundation", "0x0");
    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_00 &&
        *terrain.Occupy_List(false) == REFRESH_EOL && *terrain.Occupy_List(true) == REFRESH_EOL,
        "D71 decorative terrain has an empty terminated footprint for placement and removal");

    ArtINI.Put_String(name, "Foundation", "3x3");
    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_33 &&
        terrain.Occupy_List()[8] == Cell(2, 2) && terrain.Occupy_List()[9] == REFRESH_EOL,
        "D71 reloading a full terrain footprint replaces the empty list");

    ArtINI.Put_String(name, "Foundation", "6x4");
    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_64 &&
        terrain.Occupy_List()[0] == Cell(0, 0) && terrain.Occupy_List()[1] == REFRESH_EOL,
        "D71 building shapes absent from the terrain table retain a single safe anchor");
    ArtINI.Clear(name);
}
