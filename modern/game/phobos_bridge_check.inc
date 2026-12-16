// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

static void PhobosBridgeChecks()
{
    using Tile = IsometricTileTypeClass;
    // This is the last scenario in the fixture. No terrain images are needed.
    Check(!IsometricTileTypes.Count(), "D39 theater starts with an empty tile registry");
    if (IsometricTileTypes.Count()) return;
    CCINIClass ini;
    ini.Put_Int("General", "BridgeSet", 255);
    ini.Put_Int("General", "WoodBridgeSet", 256);
    ini.Put_Int("General", "BridgeTopRight1", 7);
    ini.Put_Int("General", "BridgeBottomLeft2", 13);
    for (int set = 0; set <= 256; ++set) {
        char key[24];
        std::sprintf(key, "TileSet%04d", set);
        const int count = set < 6 ? 1 : set == 255 ? 2 : set == 256 ? 1 : 0;
        ini.Put_Int(key, "TilesInSet", count);
        if (count) ini.Put_String(key, "FileName", "D39ZZ");
        if (set < 6) ini.Put_Bool(key, "ShadowCaster", true);
    }
    ini.Put_Int("TileSet0000", "MarbleMadness", 255);
    ini.Put_Int("TileSet0001", "MarbleMadness", 257);
    ini.Put_Int("TileSet0002", "NonMarbleMadness", -1);
    ini.Put_Int("TileSet0003", "NonMarbleMadness", 254);
    ini.Put_Int("TileSet0255", "MarbleMadness", 256);
    ini.Put_Int("TileSet0256", "NonMarbleMadness", 255);
    Tile::Read_Tile_Sets(ini, THEATER_TEMPERATE, true);
    Check(Tile::BridgeSet == 6 && Tile::TrainBridgeSet == 8 &&
        Tile::BridgeTopRight1 == 7 && Tile::BridgeBottomLeft2 == 13,
        "D39 sets 255 and 256 retain NE-SW bridge ends and both bridge bases");
    Check(Tile::ShadowCasterTiles[0] == 0 && Tile::ShadowCasterTiles[4] == 4,
        "D39 a sixth shadow set does not replace supported indices");
    Check(IsometricTileTypes.Count() == 9, "D39 empty sets consume set IDs but no tile IDs");
    if (IsometricTileTypes.Count() == 9) {
        Check(IsometricTileTypes[0]->MarbleMadness == 6 && IsometricTileTypes[6]->MarbleMadness == 8 &&
            IsometricTileTypes[7]->TileSetBaseID == 6 && IsometricTileTypes[8]->NonMarbleMadness == 6,
            "D39 high set references resolve in both directions");
        Check(IsometricTileTypes[1]->MarbleMadness == ISOTILE_NONE &&
            IsometricTileTypes[2]->NonMarbleMadness == ISOTILE_NONE &&
            IsometricTileTypes[3]->NonMarbleMadness == ISOTILE_NONE &&
            IsometricTileTypes[7]->MarbleMadness == ISOTILE_NONE,
            "D39 absent, negative, empty and too-short marble references do not escape their set");
    }
    while (IsometricTileTypes.Count()) delete IsometricTileTypes[IsometricTileTypes.Count() - 1];
}
