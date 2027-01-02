// SPDX-License-Identifier: GPL-3.0-or-later
// Shares the device, readback functions, ground and palette of CheckMotionTiles.
bool CheckMotionCoverage()
{
    using Mode = SceneRasterMode;
    MotionBarriers fences;
    fences.Reset(1920,1080);
    CHECK(fences.Add({1021,10,5,2,0,0,0,0,0,Mode::Wave}));
    CHECK(fences.Touches({63,1,64,2}) && fences.Touches({64,1,65,2}) &&
        !fences.Touches({62,1,63,2}) && !fences.Touches({65,1,66,2}));
    CHECK(fences.Add({1917,15,3,1,0,0,0,0,0,Mode::Warp50}));
    CHECK(fences.Touches({119,1,120,2}) && fences.Touches({0,2,1,3}) &&
        !fences.Touches({0,1,1,2}) && !fences.Touches({1,2,2,3}));
    CHECK(!fences.Add({1919,15,2,1,0,0,0,0,0,Mode::Ripple}));
    fences.Reset(32,24);
    CHECK(!fences.Touches({0,2,1,3}));
    CHECK(fences.Add({31,7,1,1,0,0,0,0,0,Mode::Chrono}) &&
        fences.Touches({1,0,2,1}) && !fences.Touches({0,1,1,2}));

    // These modes have empty ordinary raster lists but still write pixels.
    SpriteRasterCommand ink{16,15,1,2,0,0,0,0,0,Mode::DepthAntialiasLine};
    CHECK(RasterBins::Footprint::Of(ink) == RasterBins::Footprint{} &&
        fences.Add(ink) && fences.Touches({1,1,2,2}) && fences.Touches({1,2,2,3}));
    ink = {0,0,1,1,0,0,0,0,0,Mode::LitSprite};
    ink.Bind_Ordered_RLE(64,0);
    CHECK(ink.Ordered_RLE() && RasterBins::Footprint::Of(ink) == RasterBins::Footprint{} &&
        fences.Add(ink) && fences.Touches({0,0,1,1}) && !fences.Touches({0,1,1,2}));
    fences.Reset(16384,16384);
    CHECK(fences.Add({0,0,16384,16384,0,0,0,0,0,Mode::Wave}) &&
        fences.Touches({1023,2047,1024,2048}) && !fences.Add(ink));
    fences.Reset(1,1);
    CHECK(fences.Empty() && fences.Add(ink) && fences.Touches({0,0,1,1}));

    MotionProjections saved;
    CHECK(!saved.Begin(MotionProjections::MaxSlots+1) && saved.Begin(2));
    SpriteRasterCommand crop{1,1,1,1,0,0,0,0,3u<<25,Mode::ShadowSprite,0};
    crop.Bind_Voxel(0,255,255);
    saved.Include(crop);
    saved.Switch(1,1);
    CHECK(saved.Finish() && saved.words == 4 && saved.packed[0].source == 252u*257u);
    CHECK(saved.Begin(2));
    crop.Bind_Voxel(0,0,0);
    saved.Include(crop);
    crop.Bind_Voxel(0,7,8);
    saved.Include(crop);
    saved.Switch(1,1);
    CHECK(saved.Finish() && saved.words == 36 && saved.packed[0].source == 0);
    CHECK(saved.Keeps(0) && !saved.Keeps(1));
    CHECK(saved.Begin(3));
    saved.Switch(2,1);
    crop.Bind_Voxel(2,0,0);
    saved.Include(crop);
    saved.Switch(0,2);
    crop.Bind_Voxel(0,1,1);
    saved.Include(crop);
    saved.Switch(2,1);
    crop.Bind_Voxel(2,7,8);
    saved.Include(crop);
    saved.Switch(0,2);
    CHECK(saved.Finish() && !saved.Keeps(0) && saved.Keeps(1) && !saved.Keeps(2) &&
        !saved.Keeps(3) && saved.words==36 && saved.packed[2].rowsWindow==65536u+12u);
    CHECK(saved.Begin(2));
    for (unsigned i=1; i<MotionProjections::MaxSwitches; ++i) saved.Switch(i&1u,1);
    crop.Bind_Voxel(1,1,1);
    saved.Include(crop);
    saved.Switch(0,1);
    CHECK(saved.Finish() && saved.Keeps(63) && !saved.Keeps(64));
    const auto fill = [&](unsigned n) {
        if (!saved.Begin(n + 1)) return false;
        crop.width = crop.height = 256;
        for (unsigned slot = 0; slot < n; ++slot) {
            crop.Bind_Voxel(slot,0,0);
            saved.Include(crop);
        }
        saved.Switch(n,1);
        return saved.Finish();
    };
    constexpr unsigned limit = MotionProjections::MaxBytes / 65536;
    CHECK(fill(limit) && saved.words * 4 == MotionProjections::MaxBytes && !fill(limit+1));
    CHECK(saved.Begin(2));
    for (unsigned i=0; i<=MotionProjections::MaxSwitches; ++i) saved.Switch(i&1u,1);
    CHECK(!saved.Finish() && saved.Begin(0) && !saved.words && saved.Finish());
    std::puts("PASS motion coverage: bit 64, Warp row carry, Chrono, AA, ordered RLE, resize, VXL edge taps, overlapping windows, stable crops, bit 63, byte/switch limits and recovery.");
    return true;
}
