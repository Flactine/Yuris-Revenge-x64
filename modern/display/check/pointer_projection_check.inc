// SPDX-License-Identifier: GPL-3.0-or-later
// The pixel reference intentionally preserves the pre-jump implementation,
// including signed division, the 180..1 scan and bridge approach ordering.
Cell Pointer_Pixel_Reference(Tactical& camera, Point2D point)
{
    const auto lepton = camera.Pixel_To_Lepton(point + Point2D(camera.TacPixelX, camera.TacPixelY)
        - TacticalRect.Top_Left());
    Cell fallback(lepton.X / CELL_LEPTON_W, lepton.Y / CELL_LEPTON_H);
    Point2D unused;
    camera.Coord_To_Pixel(Coord(lepton.X & (CELL_LEPTON_W - 1),
        lepton.Y & (CELL_LEPTON_H - 1), 0), unused);
    const auto xy = point - TacticalRect.Top_Left();
    auto scan = xy;
    const int scanHeight = 12 * (ISO_TILE_PIXEL_H / 2);
    scan.Y += scanHeight;
    for (int count = 0; count < scanHeight; ++count, --scan.Y) {
        const auto scanLepton = camera.Pixel_To_Lepton(scan + Point2D(camera.TacPixelX, camera.TacPixelY));
        const Cell cell(scanLepton.X / CELL_LEPTON_W, scanLepton.Y / CELL_LEPTON_H);
        const auto* tile = &Map[cell];
        int cellY = scan.Y - tile->Height * (ISO_TILE_PIXEL_H / 2);
        if (tile->IsUnderBridge) {
            const auto& east = tile->Adjacent_Cell(FACING_E);
            const auto& south = tile->Adjacent_Cell(FACING_S);
            const bool northEnd = tile->IsBridgeEastWest && !tile->Adjacent_Cell(FACING_N).IsUnderBridge;
            const bool westEnd = !tile->IsBridgeEastWest && !tile->Adjacent_Cell(FACING_W).IsUnderBridge;
            const bool southEnd = tile->IsBridgeEastWest && !south.IsUnderBridge;
            const bool eastEnd = !tile->IsBridgeEastWest && !east.IsUnderBridge;
            const bool eastApproach = tile->IsBridgeEastWest &&
                abs(tile->Height - east.Height) <= 1 && !east.IsUnderBridge;
            const bool southApproach = !tile->IsBridgeEastWest &&
                abs(tile->Height - south.Height) <= 1 && !south.IsUnderBridge;
            const auto topCoord = Coord(tile->CellID) - Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0);
            Point2D top;
            camera.Coord_To_Pixel(topCoord, top);
            top.Y += ISO_TILE_PIXEL_H * tile->Height / -2;
            if (top.Y <= xy.Y) {
                if (southEnd || southApproach) { fallback = cell + Cell(0, 1); break; }
                if (eastEnd || eastApproach) { fallback = cell + Cell(1, 0); break; }
            }
            if (northEnd || westEnd) {
                const int dx = xy.X - top.X, dy = xy.Y - top.Y;
                if ((northEnd && dy - dx / 2 > ISO_TILE_PIXEL_H / 2) ||
                    (westEnd && dx / 2 + dy > ISO_TILE_PIXEL_H / 2))
                    cellY -= BRIDGE_CELL_HEIGHT * (ISO_TILE_PIXEL_H / 2);
            } else cellY -= BRIDGE_CELL_HEIGHT * (ISO_TILE_PIXEL_H / 2);
        }
        if (cellY <= xy.Y) { fallback = cell; break; }
    }
    return fallback;
}

void Check_Pointer_Projection(Scene& scene)
{
    auto& camera = scene.tactical;
    // One-time fixture construction needs a bounded traversal to install the
    // real terrain and restore its previous pointers. No render art is needed.
    struct Grid {
        enum { Side = 24 };
        std::vector<CellClass> tiles = std::vector<CellClass>(Side * Side);
        std::array<CellClass*, Side * Side> old{};
        Tactical& camera;
        int x, y;
        Rect area = TacticalRect, dimensions = TacticalDimensions;
        explicit Grid(Tactical& view) : camera(view), x(view.TacPixelX), y(view.TacPixelY)
        {
            Require(Map.Array.Length() > (Side - 1) * MAP_CELL_W + Side - 1,
                "projection fixture has initialized map storage");
            for (int y = 0; y < Side; ++y) for (int x = 0; x < Side; ++x) {
                const int i = x + y * Side;
                auto& tile = tiles[i];
                tile.CellID = Cell(x, y);
                tile.Height = tile.Ramp = 0;
                tile.IsUnderBridge = tile.IsBridgeEastWest = false;
                old[i] = std::exchange(Map.Array[x + y * MAP_CELL_W], &tile);
            }
        }
        ~Grid()
        {
            for (int y = 0; y < Side; ++y) for (int x = 0; x < Side; ++x)
                Map.Array[x + y * MAP_CELL_W] = old[x + y * Side];
            camera.TacPixelX = x; camera.TacPixelY = y;
            TacticalRect = area; TacticalDimensions = dimensions;
        }
    } grid(camera);
    std::uint32_t seed = 0x4d595250u;
    const auto next = [&]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
    unsigned rays = 0;
    std::uint64_t flatCells{}, flatSamples{};
    const auto check = [&](Point2D absolute, bool flat) {
        const auto expected = Pointer_Pixel_Reference(camera, absolute);
        const auto before = Read_Pointer_Totals();
        const auto actual = camera.Pixel_To_Cell(absolute);
        const auto after = Read_Pointer_Totals();
        if (actual != expected) {
            std::fprintf(stderr, "projection ray %u input=(%d,%d) origin=(%d,%d) expected=(%d,%d) actual=(%d,%d)\n",
                rays, absolute.X, absolute.Y, camera.TacPixelX, camera.TacPixelY,
                expected.X, expected.Y, actual.X, actual.Y);
            Require(false, "cell-jump inverse projection matches the native pixel reference");
        }
        Require(after.terrain == before.terrain + 1, "one projection request per ray");
        if (flat) {
            flatCells = (std::max)(flatCells, after.terrainCells - before.terrainCells);
            flatSamples = (std::max)(flatSamples, after.samples - before.samples);
            Require(flatCells <= 16 && flatSamples <= 50,
                "flat projection bounds include missing cells and the initial inverse sample");
        }
        ++rays;
    };
    for (int terrain = 0; terrain < 5; ++terrain) {
        for (int y = 0; y < Grid::Side; ++y) for (int x = 0; x < Grid::Side; ++x) {
            auto& tile = grid.tiles[x + y * Grid::Side];
            tile.Height = terrain == 0 ? 0 : terrain == 1 ? int(next() % 15) : 3;
            tile.Ramp = 0;
            tile.IsUnderBridge = false;
            tile.IsBridgeEastWest = terrain == 2 || terrain == 4;
            if (terrain >= 2) {
                // Both narrow orientations have real ends and approaches;
                // the broad deck also exercises interior deck height.
                tile.IsUnderBridge = terrain == 4 ? x >= 6 && x <= 15 && y >= 6 && y <= 15 :
                    terrain == 2 ? x >= 6 && x <= 15 && y >= 9 && y <= 10 :
                    x >= 9 && x <= 10 && y >= 6 && y <= 15;
                if ((terrain == 2 && x == 16) || (terrain == 3 && y == 16)) tile.Height = 7;
            }
        }
        for (int origin = 0; origin < 3; ++origin) {
            TacticalRect = TacticalDimensions = origin == 0 ? Rect(0, 0, 640, 480) :
                origin == 1 ? Rect(13, 29, 640, 480) : Rect(-17, -11, 640, 480);
            camera.TacPixelX = origin == 0 ? 0 : origin == 1 ? -73 : 97;
            camera.TacPixelY = origin == 0 ? 0 : origin == 1 ? 131 : -83;
            // Broad deterministic coverage of projected tile edges and deck
            // thresholds, including subpixel truncation on both axes.
            for (int i = 0; i < 800; ++i) {
                const Coord world(int(next() % (20 * CELL_LEPTON_W)),
                    int(next() % (20 * CELL_LEPTON_H)), 0);
                auto pixel = camera.Coord_To_Pixel_Absolute(world);
                pixel += TacticalRect.Top_Left() - Point2D(camera.TacPixelX, camera.TacPixelY);
                check(pixel, terrain == 0);
            }
            // Signed /256 truncation differs from floor around the origin.
            // These rays also traverse cells absent from the installed grid.
            for (int y = -34; y <= 34; y += 2) for (int x = -65; x <= 65; x += 5)
                check(Point2D(x, y) + TacticalRect.Top_Left() -
                    Point2D(camera.TacPixelX, camera.TacPixelY), terrain == 0);
            if (terrain >= 2) {
                for (int y = 5; y <= 17; ++y) for (int x = 5; x <= 17; ++x) {
                    auto pixel = camera.Coord_To_Pixel_Absolute(Coord(Cell(x, y)));
                    pixel += TacticalRect.Top_Left() - Point2D(camera.TacPixelX, camera.TacPixelY);
                    for (int d = -2; d <= 2; ++d) {
                        check(pixel + Point2D(d, ISO_TILE_PIXEL_H / 2 + d), false);
                        check(pixel + Point2D(d, -BRIDGE_CELL_HEIGHT * ISO_TILE_PIXEL_H / 2 + d), false);
                    }
                }
            }
        }
    }
    std::printf("PASS %u deterministic terrain inverse rays: flat, heights, both bridge ends, deck, origins and signed truncation. Flat maxima %u cells / %u samples.\n",
        rays, unsigned(flatCells), unsigned(flatSamples));
}
