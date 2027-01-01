// SPDX-License-Identifier: GPL-3.0-or-later
// Included by the targeted presenter fixture only. Readbacks never occur in
// the sampling implementation. A normal independent render is the oracle.
#include "motion_coverage_check.inc"

bool CheckMotionBounds()
{
    MotionBins layout;
    const MotionPublication source{9,10,600,600,0,0,1920,1080};
    std::vector<SceneMove> actors;
    const auto test = [&] { return layout.Build(1920,1080,{source,7,actors}); };
    const auto add = [&](unsigned count, int width, int height, unsigned length) {
        for (unsigned i = 0; i < count; ++i) {
            const auto first = unsigned(actors.size()) * length;
            actors.push_back({{first,first+length},{},16,8,15+width,8+height,1,0});
        }
    };
    add(MotionBins::MaxDrawsPerTile / 16,16,8,16);
    CHECK(test() && layout.tiles == 1 && layout.entries.size() == 33);
    CHECK(!layout.Move(.49f) && layout.Move(.5f) && layout.actors == 32 && !layout.Move(.55f));
    add(1,16,8,16);
    CHECK(!test());
    actors.clear();
    add(MotionBins::MaxDrawVisits / (16*512),512,128,16);
    CHECK(test() && layout.tiles == 512);
    add(1,512,128,16);
    CHECK(!test());
    actors.clear();
    add(MotionBins::MaxReferences / 4096,1024,512,1);
    CHECK(test() && layout.tiles == MotionBins::MaxTiles &&
        layout.entries.size() == MotionBins::MaxTiles + MotionBins::MaxReferences);
    add(1,1024,512,1);
    CHECK(!test());
    actors.resize(2);
    actors.back() = {{2,3},{},1100,10,1102,11,1,0};
    CHECK(!test()); // A 4097th page fails after populating the index.
    actors.front() = actors.back();
    CHECK(!test()); // Overlapping command runs.
    actors.resize(1);
    actors.front().x = 65;
    CHECK(!test());
    actors.front().x = 1;
    CHECK(test() && layout.tiles == 1 && layout.entries.size() == 2);
    actors.clear();
    layout.barriers.Reset(1920,1080);
    CHECK(layout.barriers.Add({16,8,1,1,0,0,0,0,0,SceneRasterMode::Chrono}));
    add(MotionBins::MaxReferences / 128,16,1024,1);
    CHECK(test() && layout.held == actors.size() && !layout.tiles && layout.offsets.empty());
    add(1,16,1024,1);
    CHECK(!test());
    actors.resize(1);
    layout.barriers.Reset(32,16);
    const MotionPublication reducedView{9,11,3,4,3,4,32,16};
    actors[0] = {{1,2},{3,4},4,5,30,15,-2,0};
    CHECK(!layout.Build(32,16,{reducedView,8,actors}));
    actors[0].x = -1;
    CHECK(layout.Build(32,16,{reducedView,8,actors}) && layout.tiles == 4 &&
        layout.entries.size() == 12 && layout.Move(.5f) && layout.offsets[0].x == -1);
    std::puts("PASS motion bounds: tile pressure, expanded draw budget, pages and ranges at limit, clipping, overlap, resize and recovery.");
    return true;
}

bool CheckMotionTiles(bool worldOnly = false)
{
    if (!worldOnly) CHECK(CheckMotionCoverage());
    using Microsoft::WRL::ComPtr;
    using Mode = SceneRasterMode;
    using YR::ECS::BlitGradient;
    ID3D11Device* dev{};
    ID3D11DeviceContext* gpu{};
    CHECK(display.presenter.Get_Device(dev, gpu));
    constexpr int w = 79, h = 55;
    constexpr unsigned flat = SpriteRasterRow::FlatDepth;
    constexpr RECT area{6,4,w-1,h-1};
    constexpr auto ground = BlitGradient{1,1,1,-1,true};
    constexpr auto slope = BlitGradient{3,2,3,-1,true};
    constexpr auto upright = BlitGradient{3,1,3,1,false};
    const auto read = [&](ID3D11ShaderResourceView* view, std::vector<unsigned>& values) {
        CHECK(view);
        ComPtr<ID3D11Resource> resource;
        ComPtr<ID3D11Buffer> raw, stage;
        view->GetResource(&resource);
        CHECK(SUCCEEDED(resource.As(&raw)));
        D3D11_BUFFER_DESC desc{};
        raw->GetDesc(&desc);
        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        CHECK(SUCCEEDED(dev->CreateBuffer(&desc, nullptr, &stage)));
        gpu->CopyResource(stage.Get(), raw.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        CHECK(SUCCEEDED(gpu->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &map)));
        const auto* p = static_cast<const unsigned*>(map.pData);
        values.assign(p, p + desc.ByteWidth / 4);
        gpu->Unmap(stage.Get(), 0);
        return true;
    };

    Dx11FrameRenderer renderer;
    CHECK(SUCCEEDED(renderer.Initialize(*dev)) && renderer.Prepare_Motion(*dev));
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> output, staging;
    ComPtr<ID3D11RenderTargetView> target;
    CHECK(SUCCEEDED(dev->CreateTexture2D(&desc, nullptr, &output)));
    CHECK(SUCCEEDED(dev->CreateRenderTargetView(output.Get(), nullptr, &target)));
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    CHECK(SUCCEEDED(dev->CreateTexture2D(&desc, nullptr, &staging)));

    // The two actors cross the same bin from opposite sides. The first
    // carries two overlapping directional shadows and a three-row Z phase.
    // Its status comes AFTER the other status. Both cross a static foreground.
    std::vector<std::uint16_t> colors(w*h, 0x1234), depths(w*h, 0xffff), alpha(w*h,127);
    constexpr int fogPixel = 23*w+17;
    depths[25*w+23] = 5;
    depths[25*w+22] = 179;
    alpha[fogPixel] = 0;
    std::vector<unsigned> tables(512);
    tables[257] = 0x5ac7;
    tables[258] = 0x019f;
    tables[259] = 0xdec0;
    tables[260] = 0x123a;
    std::array<BGRA8, 256> palette{};
    palette[1] = {0xff5b5b3b}; palette[2] = {0xff0233ff};
    palette[3] = {0xffd9d903}; palette[4] = {0xff1247d5};
    SceneColors888 high;
    high.Capture(std::span(tables).first(256), 0, SceneColors888::Role::Shades);
    high.Capture(tables, 256, SceneColors888::Role::Palette, palette);
    CHECK(high.Matches(tables));
    std::vector<unsigned> bytes(4 + (w + 3) / 4, 0x04040404u);
    bytes[0] = 0x00ffffff;
    bytes[1] = 0x00020301;
    bytes[2] = 0x00010203;
    bytes[3] = 0x0001fd03;
    constexpr int scroll = 203;
    std::vector<SpriteRasterRow> rows{
        {0,0,flat}, {0,3,flat,0,0,0,3}, {4,3,flat}, {8,3,12}};
    rows.resize(4+h, {16,w,flat,0,0,0,w});
    std::vector<SpriteRasterCommand> commands{
        // Exercise the dedicated TMP prefix in the full render. Sparse
        // pages replay that prefix through the ordinary span commands.
        {0,0,w,12,4,0,256,0,SpriteRasterCommand::Tile_Material(9),Mode::Terrain,0},
        {0,12,w,15,16,0,256,0,SpriteRasterCommand::Tile_Material(9),Mode::Terrain,0},
        {0,27,w,11,31,0,256,0,SpriteRasterCommand::Tile_Material(9),Mode::Terrain,0},
        {0,38,w,h-38,42,0,256,0,SpriteRasterCommand::Tile_Material(9),Mode::Terrain,0},
        {13,23,3,1,1,0,0,0,96u << 16,Mode::ShadowSprite,0},
        {13,23,3,1,1,0,0,0,160u << 16,Mode::ShadowSprite,0},
        {13,21,3,1,2,0,256,0,0,Mode::IndexedSprite,1},
        {29,29,3,1,3,0,256,0,0,Mode::LitSprite,1},
        {26,15,1,21,0,0,0,0,0x001f,Mode::Solid,0},
        // A third actor moves inside the final, partial page. Its world
        // stops one pixel short of both viewport edges.
        {69,49,1,3,0,0,0,0,0x07ff,Mode::Solid,0},
        {29,26,3,1,0,0,0,0,0x07e0,Mode::Solid,0},
        {13,18,3,1,0,0,0,0,0xf800,Mode::Solid,0}};
    commands[6].Set_Water_Line(3);
    commands[7].Set_Water_Line(1);
    const auto depth = [&](auto& draws, auto& scan) {
        const auto a = ground.Begin(scroll,draws[4].y,draws[4].y+1,2,false);
        const auto b = slope.Begin(scroll,draws[6].y,draws[6].y+1,1,false);
        const auto c = upright.Begin(scroll,draws[7].y,draws[7].y+1,-2,true);
        draws[4].baseZ = draws[5].baseZ = scan[1].baseZ = a.z;
        draws[6].baseZ = scan[2].baseZ = b.z;
        draws[7].baseZ = scan[3].baseZ = c.z;
        return (b.motionPhase - 1u) << 4;
    };
    const auto phase = depth(commands, rows);
    const MotionPublication source{31,67,10,12,area.left,area.top,area.right,area.bottom};
    const std::array moves{
        SceneMove{{7,8},{10,11},29,26,32,30,-16,-8,0},
        SceneMove{{9,10},{},69,49,70,52,8,0,0},
        SceneMove{{4,7},{11,12},13,18,16,24,16,8,phase}};
    const SceneMotion segment{source, 40, moves};
    SpriteRasterInput native{w,h,{},{},commands,rows,bytes,tables};
    native.planes.color = colors.data();
    native.planes.pitch = 2*w;
    native.planes.depth = depths;
    native.planes.alpha = alpha;
    native.planes.world = {area.left,area.top,area.right,area.bottom};
    native.motion = source;
    native.water = {0,0,0,0,.85f,true,1};
    const auto picture = [&](Dx11SpriteRaster& raster, ID3D11ShaderResourceView* image, bool rgb,
        MotionTiles tiles, std::vector<unsigned>& out) {
        auto camera = native.water;
        camera.enabled = raster.Has_Waves();
        CHECK(image && raster.Water_View() && raster.Reflection_View() && camera.enabled);
        CHECK(renderer.Draw_Sprite_Scene(*gpu, *target.Get(), w,h,*image,w,h,{}, nullptr, area,
            0,nullptr,1,0,nullptr,raster.Water_View(),camera,raster.Reflection_View(),{},
            rgb ? FrameSceneColor::BGRA8 : FrameSceneColor::RGB565, tiles));
        gpu->OMSetRenderTargets(0,nullptr,nullptr);
        gpu->CopyResource(staging.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        CHECK(SUCCEEDED(gpu->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map)));
        out.resize(w*h);
        for (int y = 0; y < h; ++y)
            std::memcpy(out.data() + y*w, static_cast<char*>(map.pData) + map.RowPitch*y, w*4);
        gpu->Unmap(staging.Get(), 0);
        return true;
    };
    Dx11SpriteRaster live, complete;
    RasterFailure failure{};
    if (!worldOnly) for (bool rgb : {false, true}) {
        ColorOutput888 rgbBase{high, ColorOutput888::DefaultBudget};
        auto* image = live.Render_Checked(*dev,*gpu,native,failure,rgb ? &rgbBase : nullptr);
        if (!image || (rgb && !rgbBase.view)) std::fprintf(stderr, "base raster failure=%u status=%d rejected=%u\n",
            unsigned(failure), int(rgbBase.status), rgbBase.rejectedMode);
        CHECK(image && (!rgb || rgbBase.view));
        std::vector<unsigned> base, after, displayBase, expected, actual;
        CHECK(read(image, base));
        CHECK(picture(live, rgb ? rgbBase.view : image, rgb, {}, displayBase));
        MotionResult stats{};
        auto late = segment;
        ++late.source.version;
        CHECK(!live.Sample_Motion(*gpu,late,.5f,stats) && stats.refused);
        CHECK(!live.Sample_Motion(*gpu,segment,0.f,stats) && stats.refused);
        CHECK(!live.Sample_Motion(*gpu,segment,.001f,stats) && !stats.refused && !stats.changed);
        auto old = segment;
        --old.ticket;
        CHECK(!live.Sample_Motion(*gpu,old,.25f,stats) && stats.refused);
        auto partial = segment;
        partial.moves = segment.moves.first(1);
        CHECK(!live.Sample_Motion(*gpu,partial,.25f,stats) && stats.refused);
        unsigned total{};
        for (const float fraction : {.5f, .25f, .625f, .875f, .125f}) {
            const auto pages = live.Sample_Motion(*gpu,segment,fraction,stats);
            CHECK(pages && stats.actors == 3 && stats.changed && !stats.reused && stats.tiles == 5 &&
                stats.refs == 17 && (!rgb || pages.high) && pages.water && pages.mirrors);
            CHECK(stats.bytes == (total ? 24 : 376));
            total += stats.bytes;
            if (fraction == .5f) {
                CHECK(!live.Sample_Motion(*gpu,old,.25f,stats) && stats.refused);
                const auto kept = live.Sample_Motion(*gpu,segment,fraction,stats);
                CHECK(kept.normal == pages.normal && stats.reused && !stats.changed && !stats.bytes);
            }
            auto moved = commands;
            auto movedRows = rows;
            for (const auto& location : moves) {
                for (const auto range : {location.world, location.foreground}) {
                    for (unsigned i = range.first; i < range.end; ++i) {
                        moved[i].x += int(location.x * fraction);
                        moved[i].y += int(location.y * fraction);
                    }
                }
            }
            depth(moved, movedRows);
            auto reference = native;
            reference.commands = moved;
            reference.rows = movedRows;
            reference.motion = {};
            ColorOutput888 rgbOther{high, ColorOutput888::DefaultBudget};
            auto* other = complete.Render_Checked(*dev,*gpu,reference,failure,rgb ? &rgbOther : nullptr);
            CHECK(other && (!rgb || rgbOther.view));
            std::vector<unsigned> index, packed, wanted;
            CHECK(read(pages.map,index) && read(pages.normal,packed) && read(other,wanted));
            for (unsigned i = 0; i < w*h; ++i) {
                const unsigned x = i % w, y = i / w;
                const unsigned page = index[(y >> 3)*((w + 15)/16)+(x >> 4)];
                CHECK(page <= stats.tiles);
                const auto got = page ? packed[(page-1)*128+(y%8)*16+x%16] : base[i];
                if (got != wanted[i]) {
                    std::fprintf(stderr, "depth %d at (%u,%u) t=%.3f got=%08x expected=%08x page=%u\n",
                        rgb,x,y,fraction,got,wanted[i],page);
                    return false;
                }
            }
            CHECK(picture(complete,rgb ? rgbOther.view : other,rgb,{},expected));
            CHECK(picture(live,rgb ? rgbBase.view : image,rgb,pages,actual));
            // The isolated reference has no previous visible frame. The
            // sampler preserves that frame where the captured shroud is zero.
            if (fraction == .25f) CHECK(expected[fogPixel] != displayBase[fogPixel]);
            expected[fogPixel] = displayBase[fogPixel];
            for (unsigned i = 0; i < w*h; ++i) {
                if (actual[i] != expected[i]) {
                    std::fprintf(stderr,"composite %d at (%u,%u) t=%.3f got=%08x expected=%08x base=%08x\n",
                        rgb,i%w,i/w,fraction,actual[i],expected[i],displayBase[i]);
                    return false;
                }
            }
        }
        CHECK(read(image, after) && after == base);
        CHECK(picture(live,rgb ? rgbBase.view : image,rgb,{},actual) && actual == displayBase);
        CHECK(live.Render(*dev,*gpu,SpriteRasterInput{w,h,{},{},commands,rows,bytes,tables,{},native.planes}));
        CHECK(!live.Sample_Motion(*gpu,segment,.7f,stats) && stats.refused);
        std::printf("PASS motion tiles %s: 5 poses x %dx%d, crossing, partial edge, TMP prefix, full color/Z, shroud, water and reflections, paired shadows, ordered status, 5 bins, %u bytes total. Source unchanged, stale scene refused.\n",
            rgb ? "888" : "565", w, h, total);
    }

#include "motion_world_check.inc"
    if (worldOnly) return true;

    // Three atlas switches: 0 -> 128 -> 0 -> 128. Deliberately overwrite
    // slot zero with a different index. The first cast samples its neighbour,
    // and its source lies outside the single-pixel visible body crop.
    const std::array<std::uint8_t,13> red{0,0,0,0,4,0,0,0,0,1,255,0,1};
    auto blue = red;
    blue[10] = 2;
    VoxelProjectionInput dot{};
    dot.bytes = red;
    dot.endTable = 4;
    dot.columnData = 8;
    dot.xCount = dot.yCount = dot.zCount = 1;
    dot.strideX = dot.strideY = 1;
    dot.origin = (128u << 24) | (128u << 8);
    constexpr unsigned last = Dx11VoxelRaster::MaxSlots;
    std::vector<VoxelProjectionInput> atlas(last+1, dot);
    atlas.back().bytes = blue;
    tables[511] = 0xf800;
    palette[255] = {0xffed0402};
    SceneColors888 colorsVxl;
    colorsVxl.Capture(std::span(tables).first(256), 0, SceneColors888::Role::Shades);
    colorsVxl.Capture(tables,256,SceneColors888::Role::Palette,palette);
    // Keep independent frozen 565 and 888 sources alive throughout the
    // reference draws. The rotation angle is zero and the cut is uniform.
    const std::array<SpriteRasterCommand,1> cut{{{0,0,4,4,0,0,0,0,0x001f,Mode::Solid,0}}};
    std::array<unsigned,16> seed{};
    Dx11SpriteRaster frozen;
    ColorOutput888 cutHigh{colorsVxl,ColorOutput888::DefaultBudget};
    auto* cutScene = frozen.Render_Checked(*dev,*gpu,
        {4,4,seed,{},cut,rows,bytes,tables},failure,&cutHigh);
    CHECK(cutScene && cutHigh.view);
    static constexpr std::array<float,10240> sine{};
    auto effectBytes = bytes;
    const unsigned waveData = unsigned(effectBytes.size()*4);
    const WaveParameters wave{0,0,1,0,{255,255,255},{},255};
    effectBytes.resize(effectBytes.size()+sizeof(wave)/4);
    std::memcpy(effectBytes.data()+waveData/4,&wave,sizeof(wave));
    auto complexRows = rows;
    const unsigned first = unsigned(complexRows.size());
    complexRows.push_back({0,0,flat,70});
    complexRows.push_back({0,0,flat,0,2,0,2});
    complexRows.push_back({4,1,flat,60,0,3});
    complexRows.push_back({0,0,0,0,3,1,3});
    complexRows.push_back({4,1,flat,10});
    complexRows.back().Bind_Live_Bytes(256);
    complexRows.resize(complexRows.size()+4, {0,0,flat,0,0,0,7});
    auto sceneDraws = std::vector<SpriteRasterCommand>(commands.begin(), commands.begin()+4);
    sceneDraws.insert(sceneDraws.end(), {
        {12,27,1,1,first,0,0,70,(256u<<16)|(2u<<25),Mode::ShadowSprite,0},
        {12,25,1,1,first,0,256,70,0,Mode::Voxel,0},
        {28,25,1,1,first,0,256,70,0,Mode::Voxel,0},
        {49,9,1,1,0,0,0,0,0xff1f,Mode::Solid,0},
        {16,42,1,1,0,0,0,0,0xf81f,Mode::Solid,0},
        // Standalone passes between two atlas swaps. All three lie outside
        // the two mobile ranges and must retain their native output.
        {50,34,4,4,0,0,0,0,0,Mode::Chrono,0},
        {70,31,1,1,first+4,0,256,10,0,Mode::LitSprite,0},
        {52,49,7,4,first+5,waveData,0,60,1,Mode::Wave,0},
        {18,29,1,1,first,0,256,70,0,Mode::Voxel,0},
        {26,29,1,1,first,0,256,70,0,Mode::Voxel,0},
        {65,9,2,4,first+1,16,2u | (2u<<16),60,256u | (128u<<16),Mode::Ripple,0},
        {13,42,1,1,first+2,0,256,60,0x7bef,Mode::Warp50,0},
        {42,43,3,4,first+3,0x3f400000u,14,45,0xf2ff20,Mode::DepthAntialiasLine,0},
        {12,21,1,1,0,0,0,0,0xffe0,Mode::Solid,0},
        {49,6,1,1,0,0,0,0,0x07ff,Mode::Solid,0}});
    sceneDraws[4].Bind_Voxel(0,127,128);
    sceneDraws[5].Bind_Voxel(0,128,128);
    sceneDraws[5].Set_Water_Line(4);
    sceneDraws[6].Bind_Voxel(last,128,128);
    sceneDraws[10].Bind_Ordered_RLE(2,0);
    sceneDraws[12].Bind_Voxel(0,128,128);
    sceneDraws[13].Bind_Voxel(last,128,128);
    const MotionPublication complexSource{73,21,17,19,area.left,area.top,area.right,area.bottom};
    const std::array all{
        SceneMove{{7,8},{18,19},49,6,50,10,16,0,0}, // Ripple only at the END.
        SceneMove{{4,6},{17,18},12,21,13,28,16,0,0},
        SceneMove{{8,9},{},16,42,17,43,10,0,0}, // Warp reads us from another bin.
        SceneMove{{6,7},{},28,25,29,26,-16,0,0}};
    const SceneMotion combined{complexSource,73,all};
    auto scene = native;
    scene.commands = sceneDraws;
    scene.voxels = atlas;
    scene.rows = complexRows;
    scene.bytes = effectBytes;
    scene.chrono = {cutScene,sine,4,4,cutHigh.view};
    scene.motion = complexSource;
    for (const bool rgb : {false,true}) {
        ColorOutput888 highBase{colorsVxl, ColorOutput888::DefaultBudget};
        auto* image = live.Render_Checked(*dev,*gpu,scene,failure,rgb ? &highBase : nullptr);
        if (!image || (rgb && !highBase.view)) std::fprintf(stderr,"split native failure=%u status=%u mode=%u\n",
            unsigned(failure), unsigned(highBase.status), highBase.rejectedMode);
        CHECK(image && (!rgb || highBase.view));
        std::vector<unsigned> original, baseScreen, repeated;
        CHECK(read(image, original));
        CHECK((original[25*w+12]&65535u)==0xf800 && (original[25*w+28]&65535u)==tables[258]);
        CHECK((original[34*w+50]&65535u)==0x001f && (original[31*w+70]&65535u)==tables[257] &&
            (original[49*w+52]&65535u)==0xffff);
        CHECK(original[27*w+12]!=original[27*w+11] && original[29*w+18]!=original[29*w+26]);
        CHECK(picture(live, rgb ? highBase.view : image, rgb, {}, baseScreen));
        MotionResult stats{};
        for (const float fraction : {.25f,.5f,.75f}) {
            const auto pages = live.Sample_Motion(*gpu,combined,fraction,stats);
            CHECK(pages && stats.actors==2 && stats.tiles==4 && stats.changed && !stats.refused);
            CHECK(stats.held==(fraction==.25f ? 2u : 0u) && stats.projectionBytes==(fraction==.25f ? 40u : 0u));
            const auto again = live.Sample_Motion(*gpu,combined,fraction,stats);
            CHECK(again.normal==pages.normal && stats.reused && !stats.held && !stats.projectionBytes);
            auto adjusted = sceneDraws;
            for (const unsigned i : {4u,5u,17u}) adjusted[i].x += int(16*fraction);
            adjusted[6].x -= int(16*fraction);
            auto ref = scene;
            ref.commands = adjusted;
            ref.motion = {};
            ColorOutput888 full{colorsVxl, ColorOutput888::DefaultBudget};
            auto* other = complete.Render_Checked(*dev,*gpu,ref,failure,rgb ? &full : nullptr);
            CHECK(other && (!rgb || full.view));
            std::vector<unsigned> index, packed, wanted, actual, expected;
            CHECK(read(pages.map,index) && read(pages.normal,packed) && read(other,wanted));
            CHECK(picture(complete,rgb ? full.view : other,rgb,{},expected));
            CHECK(picture(live,rgb ? highBase.view : image,rgb,pages,actual));
            CHECK(expected!=baseScreen && actual[6*w+49]==baseScreen[6*w+49]);
            for (unsigned i=0; i<w*h; ++i) {
                const unsigned x=i%w, y=i/w;
                const unsigned page=index[(y>>3)*((w+15)/16)+(x>>4)];
                CHECK(page<=stats.tiles);
                const auto pixel=page ? packed[(page-1)*128+(y%8)*16+x%16] : original[i];
                if (pixel!=wanted[i] || actual[i]!=expected[i]) {
                    std::fprintf(stderr,"split %d at (%u,%u) t=%.2f depth=%08x/%08x color=%08x/%08x page=%u\n",
                        rgb,x,y,fraction,pixel,wanted[i],actual[i],expected[i],page);
                    return false;
                }
            }
        }
        CHECK(read(image,repeated) && repeated==original);
        // Entire motion set covered by a protected effect. No dispatch.
        CHECK(live.Render(*dev,*gpu,scene));
        CHECK(!live.Sample_Motion(*gpu,{complexSource,74,std::span(all).first(1)},.5f,stats));
        CHECK(stats.refused && stats.held==1 && !stats.tiles && !stats.bytes);
        // Same dimensions, fresh publication without any split effect.
        auto plain = scene;
        auto plainDraws = sceneDraws;
        for (unsigned i : {9u,10u,11u,14u,15u,16u})
            plainDraws[i]={44,48,1,1,0,0,0,0,42,Mode::Solid,0};
        // The first required crop now belongs to the second window. The
        // fourth swap returns to a 128-slot resident range.
        for (const unsigned i : {4u,5u,6u,12u,13u}) plainDraws[i].voxelSlot = last - plainDraws[i].voxelSlot;
        plain.commands = plainDraws;
        plain.chrono = {};
        ++plain.motion.version;
        CHECK(live.Render(*dev,*gpu,plain));
        auto recovered = live.Sample_Motion(*gpu,{plain.motion,75,all},.25f,stats);
        CHECK(recovered && stats.actors==4 && !stats.held && stats.projectionBytes==40);
        std::vector<unsigned> map, packed;
        CHECK(read(recovered.map,map) && read(recovered.normal,packed));
        const auto color = [&](unsigned x) {
            const unsigned page = map[(25/8)*((w+15)/16)+x/16];
            return page && page <= stats.tiles ? packed[(page-1)*128+(25%8)*16+x%16] & 65535u : 0u;
        };
        CHECK(color(16)==tables[258] && color(24)==0xf800);
        std::printf("PASS motion split %s: 129 VXL slots, 3+4 swaps, 40 retained bytes, filtered shadow, 2 moving / 2 held, Warp source, Ripple sweep, AA line, Chrono, ordered RLE, Wave, complete Z/color and barrier retirement.\n",rgb?"888":"565");
    }
    return true;
}
