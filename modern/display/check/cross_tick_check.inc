// SPDX-License-Identifier: GPL-3.0-or-later
// Included by present_queue_check.cpp. No game, timing benchmark or user input.
// Run a real sidebar button through the normal producer without asking
// the presenter for a context. The button outlives its predecessor's return.
template<class Finish>
bool CheckInputSidebar(bool warp, const Finish& finish)
{
    constexpr int w = 16, h = 12;
    const Rect bounds(0, 0, w, h);
    DSurface side(w, h);
    PaletteClass colors(RGBClass(0, 0, 0));
    colors[1] = RGBClass(248, 32, 120);
    ConvertClass ui(colors, colors, side, 1, false);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    struct Restore {
        DSurface* side;
        ZBuffer* depth;
        ABuffer* alpha;
        ~Restore() {
            SidebarSurface = side;
            DepthBuffer = depth;
            AlphaBuffer = alpha;
        }
    } restore{SidebarSurface, DepthBuffer, AlphaBuffer};
    SidebarSurface = &side;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(side.Fill(0x07e0));
    struct {
        SHPFile file{};
        unsigned char data[4]{1, 0, 0, 1};
    } art;
    art.file.Count = 1;
    art.file.Width = art.file.Height = 2;
    auto& f = art.file.Frames[0];
    f.Width = f.Height = 2;
    f.Flags = 1;
    f.Offset = int(art.data - reinterpret_cast<unsigned char*>(&art));
    const auto* shape = reinterpret_cast<const ShapeSet*>(&art.file);
    const auto ink = static_cast<const unsigned short*>(ui.Get_Translate_Table())[1];
    CHECK(ink != 0x07e0);
    {
        const auto generation = RenderDevicePublication::Read().generation;
        const auto active = Pending_Battle_Work();
        CHECK(generation && active && !Game_Sprite_Capture_Device(false));
        const auto input = SpriteDetail::ProducerCapture::Read(true);
        CHECK(input.device == (warp ? 0 : generation) && input.Current(true) == !warp && !input.Current());
        CHECK(active == Pending_Battle_Work() && published.publication.Detached());
        SidebarInputScope buttons(true);
        CHECK((sidebarInput == &buttons) == !warp);
        CHECK(Try_Queue_Input_Button(side, ui, shape, 0, {2, 3}, bounds) == !warp);
        CHECK(bool(sidebarPips) == !warp && RasterStart::pending && Sprite_Raster_In_Flight());
        CHECK(finish());
        CHECK(!published.publication.Detached() && !Sprite_Raster_In_Flight());
        CHECK(Game_Sprite_Capture_Device(false) == input.device && input.Current() == !warp);
        CHECK((sidebarInput == &buttons) == !warp && bool(sidebarPips) == !warp);
    }
    CHECK(!sidebarInput && !sidebarPips && !side.Is_Locked());
    const auto* raw = static_cast<const unsigned short*>(side.Lock());
    CHECK(raw);
    const auto stride = side.Stride() / 2;
    const bool correct = raw[3 * stride + 2] == (warp ? 0x07e0 : ink) && raw[3 * stride + 3] == 0x07e0;
    CHECK(side.Unlock() && correct);
    return true;
}

YR::ECS::SpriteView HeldShape()
{
    YR::ECS::SpriteView draw{};
    draw.width = 1;
    draw.height = 4;
    draw.mode = SceneRasterMode::LitSprite;
    draw.depth = {0,0,1,1,-1};
    draw.depthWrite = true;
    return draw;
}

// Take an actual prepared strip after the device handoff. Deliberately
// invalidate the fourth alpha span so the producer can only accept three.
bool CheckHeldHealth(DSurface& composite, ZBuffer& depth, ABuffer& alpha)
{
    CHECK(collectingActorCommands && batch.pending.empty() && !Shroud_Deferred());
    CHECK(depth.Fill(0xffff) && alpha.Fill(7));
    alpha.Set(alpha.Get_Buffer_Offset({16, 5}), 1, 256);
    constexpr unsigned char source[]{1,1};
    unsigned short table[256]{}, palette[256]{};
    palette[1] = 0x07e0;
    const auto before = markerCommandTotals;
    {
        const YR::ECS::ActorFrame frame{{YR::ECS::WorldLifetime()}, 15, 1, 0, 0, Width, Height};
        YR::ECS::ActorPassScope stage(&frame, YR::ECS::ActorPass::Status);
        SpriteBatchScope scene(&composite);
        SpriteCaptureGuard capture(composite, true);
        CHECK(capture);
        SpriteDraw first{};
        auto& view = first.view;
        view.x = 10; view.y = 5; view.width = view.indexStride = 2; view.height = 1;
        view.mode = SceneRasterMode::IndexedSprite;
        view.pitch = composite.Stride();
        view.paletteSize = 256;
        view.depth.z = -1; view.depth.numerator = 1;
        view.alphaStride = alpha.Get_Buffer_Width();
        view.depthStride = depth.Get_Buffer_Width();
        first.input = {source, nullptr, table, palette};
        first.target = {&composite, static_cast<unsigned short*>(composite.Lock({10,5})),
            reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({10,5})),
            reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({10,5}))};
        CHECK(first.target.destPixels);
        {
            // Both passes bind after handoff. A bad final live row must
            // leave the queue and all row/table positions unchanged.
            YR::ECS::ActorPassScope body(&frame, YR::ECS::ActorPass::Payload);
            unsigned char rle[]{3,0,1, 3,0,1, 3,0,1, 2,0,1};
            auto sprite = first;
            sprite.input.encoded = rle;
            sprite.view.width = 1;
            sprite.view.height = 4;
            sprite.view.indexStride = 0;
            sprite.view.mode = SceneRasterMode::LitSprite;
            sprite.view.depth = HeldShape().depth;
            sprite.view.depth.z = 400;
            sprite.view.depthWrite = true;
            const auto shapes = actorCommandTotals.rle;
            const auto originalBytes = batch.bytes.size(), originalTables = batch.tables.size();
            CHECK(!Try_Queue_Sprite(sprite) && batch.pending.empty() && batch.rows.empty() &&
                batch.bytes.size() == originalBytes && batch.tables.size() == originalTables &&
                actorCommandTotals.rle == shapes);
            rle[9] = 3;
            CHECK(Try_Queue_Sprite(sprite) && actorCommandTotals.rle == shapes + 1);
            CHECK(batch.pending.front().actorPass == YR::ECS::ActorPass::Payload &&
                !batch.pending.front().afterWorld && batch.rows.size() == 4 &&
                batch.rows[3].rleOffset == batch.rows[0].rleOffset + 9 && batch.rows[3].baseZ == 397);
            // A malformed RLE row after reserving a depth plane must not
            // publish the plane or corrupt the previous successful draw.
            const auto planes = actorCommandTotals.depthPlanes;
            const auto bytes = batch.bytes.size(), tables = batch.tables.size();
            signed char samples[]{3,99, 9,99, 0,99, -7,99};
            sprite.input.zShape = samples;
            sprite.view.zStride = 2;
            sprite.view.x = 11;
            ++sprite.target.destPixels;
            sprite.target.depth = reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({11,5}));
            sprite.target.alpha = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({11,5}));
            rle[9] = 2;
            CHECK(!Try_Queue_Sprite(sprite) && batch.pending.size() == 1 && batch.rows.size() == 4 &&
                batch.bytes.size() == bytes && batch.tables.size() == tables &&
                actorCommandTotals.depthPlanes == planes && actorCommandTotals.rle == shapes + 1);
            rle[9] = 3;
            CHECK(Try_Queue_Sprite(sprite) && actorCommandTotals.depthPlanes == planes + 1 &&
                actorCommandTotals.rle == shapes + 2 && batch.rows.size() == 8 &&
                batch.rows[7].baseZ == 400 && batch.rows[7].depthOffset == batch.rows[4].depthOffset + 3);
            std::memset(samples, 0, sizeof(samples));
            std::memset(rle, 0, sizeof(rle));
        }
        const int accepted = Queue_Marker_Run(first, {5,false});
        CHECK(composite.Unlock() && accepted == 3);
    }
    CHECK(batch.pending.size() == 5 && batch.rows.size() == 9 && batch.pending.back().command.x == 14 &&
        batch.pending.back().actorPass == YR::ECS::ActorPass::Status && batch.pending.back().afterWorld &&
        markerCommandTotals.horizontal == before.horizontal + 2 && markerCommandTotals.partial == before.partial + 1);
    Flush_Sprite_Batch();
    CHECK(batch.pending.empty() && composite.Get_Pixel({10,5}) == 0x07e0 &&
        composite.Get_Pixel({15,5}) == 0x07e0 && composite.Get_Pixel({16,5}) == 0xf800);
    CHECK(composite.Get_Pixel({10,8}) == 0x07e0 &&
        *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({10,8})) == 397);
    CHECK(composite.Get_Pixel({11,8}) == 0x07e0 &&
        *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({11,5})) == 397 &&
        *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({11,8})) == 407);
    std::puts("PASS held SHP payload, malformed final row rollback, live signed plane and gradient Z/pixel replay.");
    std::puts("PASS in-flight health command acceptance stops at changed alpha with one live row and exact replay.");
    return true;
}

// Exercise the same deferred fill, native blit and preflight/commit boundary
// used by the tactical view. The old and new publications share both surfaces.
bool CheckProducerCommit(DSurface& visible)
{
    const auto generation = Game_Sprite_Capture_Device(false);
    CHECK(generation && generation == RenderDevicePublication::Read().generation);
    CHECK(&visible == VisibleSurface && !batch.frameActive && !published.publication.Detached());
    const Rect bounds = visible.Get_Rect(), mark(3, 2, 2, 1);
    DSurface composite(bounds.Width, bounds.Height);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    struct Restore {
        DSurface* old;
        ZBuffer* depth;
        ABuffer* alpha;
        ~Restore() {
            Clear_Batch();
            CompositeSurface = old;
            DepthBuffer = depth;
            AlphaBuffer = alpha;
        }
    } restore{CompositeSurface, DepthBuffer, AlphaBuffer};
    CompositeSurface = &composite;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(composite.Fill(0xf800));
    {
        SpriteFrameScope owner(true);
        CHECK(owner && batch.frameActive && batch.capture.device == generation && batch.capture.Current());
        {
            SpriteFrameScope nested(true);
            CHECK(!nested && batch.capture.device == generation);
        }
        CHECK(CheckHeldHealth(composite, depth, alpha));
        CHECK(Try_Queue_Fill(composite, mark, 0x07e0) && batch.pending.size() == 1);
        {
            SpriteCopyScope obsolete(&visible, bounds, &composite, bounds);
            CHECK(obsolete.Copy_Visible_Base());
            const auto base = published.publication.Version();
            {
                SpriteCopyScope replacement(&visible, bounds, &composite, bounds);
                CHECK(replacement.Copy_Visible_Base());
                replacement.Commit();
            }
            const auto newer = published.publication.Version();
            CHECK(newer != base && published.commands.size() == 1);
            obsolete.Commit();
            CHECK(published.publication.Version() == newer && published.commands.size() == 1);
        }
        // Lose the GPU between preparing a new base and publishing its
        // deferred fill. Repair the CPU image without relabelling the draw.
        CHECK(Try_Queue_Fill(composite, mark, 0x001f));
        SpriteCopyScope deviceLoss(&visible, bounds, &composite, bounds);
        CHECK(deviceLoss.Copy_Visible_Base());
        Release_Sprite_Device();
        CHECK(!batch.capture.device && !batch.CanPublish());
        deviceLoss.Commit();
        CHECK(batch.pending.empty() && published.commands.empty() && !published.incomplete.Is_Valid());
    }
    CHECK(!batch.frameActive && !batch.capture.world && !visible.Is_Locked());
    const auto* raw = static_cast<const unsigned short*>(Lock_Frame_Copy(visible, {0,0}));
    CHECK(raw);
    const auto row = mark.Y * (visible.Stride() / 2);
    const bool repaired = raw[row + mark.X] == 0x001f && raw[row + mark.X + 1] == 0x001f &&
        raw[row + mark.X + 2] == 0xf800;
    CHECK(visible.Unlock() && repaired);
    std::puts("PASS CPU producer scope, same-address nested publication and mid-blit device loss pixel repair.");
    return true;
}

struct CameraRestore {
    Tactical* map = TacticalMap;
    Surface* logical = LogicalSurface;
    Rect view = TacticalRect, canvas = TacticalDimensions;
    decltype(terrainPlan<Rect>) plan = std::move(terrainPlan<Rect>);
    TerrainHandoff transaction = std::exchange(terrainHandoff, {});
    decltype(YR::ECS::groundAudience) audience = YR::ECS::groundAudience;
    ~CameraRestore() {
        TacticalMap=map;
        TacticalRect=view;
        TacticalDimensions=canvas;
        terrainPlan<Rect> = std::move(plan);
        LogicalSurface=logical;
        terrainHandoff=transaction;
        YR::ECS::groundAudience=audience;
    }
};

// Feed two actual camera poses through the producer while the predecessor
// is held. This hidden window supplies the redraw request explicitly. It
// does not run the whole map UI or consult world objects for screen flags.
template<class Begin, class Released>
bool CheckInFlightTerrainPan(BattlePresentTail& tail, const Begin& begin, const Released& released)
{
    CHECK(!Sprite_Raster_In_Flight() && !batch.frameActive);
    const Rect bounds(0,0,Width,Height);
    CameraRestore cameraRestore;
    Tactical camera;
    TacticalRect=TacticalDimensions=bounds;
    camera.LastTacPixelX=camera.LastTacPixelY=camera.TacPixelY=0;
    camera.TacPixelX=8;
    auto tileStorage=std::make_unique<DSurface>(Width,Height);
    auto compositeStorage=std::make_unique<DSurface>(Width,Height);
    auto& tile=*tileStorage;
    auto& composite=*compositeStorage;
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    BattlePresentTail carry;
    struct Restore {
        Batch saved;
        Surface* tile;
        DSurface* composite;
        ZBuffer* depth;
        ABuffer* alpha;
        std::unique_ptr<DSurface>& localTile;
        std::unique_ptr<DSurface>& localComposite;
        BattlePresentTail& tail;
        BattlePresentTail& carry;
        ~Restore() {
            // Drain before freeing the fixture, including assertion failures.
            carry.Finish();
            tail.Finish();
            // Destruct while the isolated batch is still installed. Its
            // conservative target filter must not retire the restored prefix.
            localTile.reset();
            localComposite.reset();
            batch=std::move(saved);
            TileSurface=tile;
            CompositeSurface=composite;
            DepthBuffer=depth;
            AlphaBuffer=alpha;
        }
    } restore{std::move(batch),TileSurface,CompositeSurface,DepthBuffer,AlphaBuffer,tileStorage,compositeStorage,tail,carry};
    batch=Batch{};
    // Own only these CPU pages. Establish their contents before installing
    // the pair, so the previous scene's clear notifications are untouched.
    CHECK(tile.Fill(0x1234) && composite.Fill(0x1234) && depth.Fill(0xffff) && alpha.Fill(127));
    unsigned short *tilePixels{}, *compositePixels{};
    {
        SpriteLockScope raw(&tile,&composite);
        tilePixels=static_cast<unsigned short*>(tile.Lock());
        compositePixels=static_cast<unsigned short*>(composite.Lock());
        CHECK(tilePixels && compositePixels);
        CHECK(tile.Unlock() && composite.Unlock());
    }
    TileSurface=&tile;
    CompositeSurface=&composite;
    DepthBuffer=&depth;
    AlphaBuffer=&alpha;
    // As in the terrain regression producer, activate only its own capture.
    // All queueing, mapping and copies finish before the old raster starts.
    batch.frameActive=true;
    batch.capture=ProducerCapture::Read(false);
    // This is a new isolated producer, with no previous terrain to retire.
    // Avoid a full-frame reset of the outer fixture's unrelated caches.
    CHECK(batch.capture.Current());
    std::array<unsigned char,TerrainDiamondBytes> art{}, z{};
    art.fill(1);
    z.fill(7);
    unsigned short light[256]{}, colors[256]{};
    colors[1]=0x07e0;
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile,true);
        CHECK(capture);
        auto* pixels=static_cast<unsigned short*>(tile.Lock());
        CHECK(pixels);
        for (int x:{0,34,68}) {
            const auto diamond=Prepare_Terrain_Diamond(x,16,{0,0,Width,Height});
            const TerrainDraw draw{&tile,pixels+16*(tile.Stride()/2)+x,tile.Stride(),art.data(),z.data(),
                reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({x,16})),Width,
                reinterpret_cast<unsigned short*>(Shroud_Offset(alpha,{x,16},60,29,true)),Width,
                20,light,colors,256};
            CHECK(Try_Queue_Terrain(draw,diamond));
        }
        CHECK(tile.Unlock());
    }
    {
        SpriteCopyScope copy(&composite,bounds,&tile,bounds);
        CHECK(copy.Copy_Terrain_Base() || composite.Blit_From(bounds,tile,bounds));
        copy.Commit();
    }
    batch.frameActive=false;
    batch.capture={};
    CHECK(batch.pending.size()==3 && batch.terrain.forwarded==3 &&
        batch.terrain.Matches(&tile,&composite,bounds) && batch.terrain.retainedCommands==3);
    CHECK(begin() && tail.PassTo(carry));
    {
        BattlePresentScope input(true,&carry);
        CHECK(input.Local() && carry.HasPreparationTime() && RasterStart::pending &&
            display.presenter.World_Raster_Busy() && published.publication.Detached());
        CHECK(!batch.frameActive && batch.terrain.forwarded==3 && batch.pending.size()==3);
        const auto freeze=[](const auto& values) {
            const auto* first=reinterpret_cast<const unsigned char*>(values.data());
            return std::vector<unsigned char>(first,first+values.size()*sizeof(values[0]));
        };
        const auto commands=freeze(batch.pending), rows=freeze(batch.rows), bytes=freeze(batch.bytes), tables=freeze(batch.tables);
        const auto* commandAddress=batch.pending.data();
        const auto* rowAddress=batch.rows.data();
        const auto pixelBytes=std::size_t(tile.Stride())*Height;
        const auto* tileBytes=reinterpret_cast<const unsigned char*>(tilePixels);
        const auto* compositeBytes=reinterpret_cast<const unsigned char*>(compositePixels);
        const std::vector<unsigned char> originalTile(tileBytes,tileBytes+pixelBytes);
        const std::vector<unsigned char> originalComposite(compositeBytes,compositeBytes+pixelBytes);
        const auto* depthBytes=reinterpret_cast<const unsigned char*>(depth.Get_Buffer_Offset({0,0}));
        const auto* alphaBytes=reinterpret_cast<const unsigned char*>(Shroud_Offset(alpha,{0,0},Width,Height,true));
        const std::vector<unsigned char> originalDepth(depthBytes,depthBytes+Width*Height*2);
        const std::vector<unsigned char> originalAlpha(alphaBytes,alphaBytes+Width*Height*2);
        const auto job=Pending_Battle_Work();
        const auto before=accepted, beforeReads=reads;
        const auto unchanged=[&] {
            return commandAddress==batch.pending.data() && rowAddress==batch.rows.data() &&
                commands.size()==batch.pending.size()*sizeof(batch.pending[0]) &&
                rows.size()==batch.rows.size()*sizeof(batch.rows[0]) &&
                bytes.size()==batch.bytes.size()*sizeof(batch.bytes[0]) &&
                tables.size()==batch.tables.size()*sizeof(batch.tables[0]) &&
                !std::memcmp(commands.data(),batch.pending.data(),commands.size()) &&
                !std::memcmp(rows.data(),batch.rows.data(),rows.size()) &&
                !std::memcmp(bytes.data(),batch.bytes.data(),bytes.size()) &&
                !std::memcmp(tables.data(),batch.tables.data(),tables.size()) &&
                !std::memcmp(originalTile.data(),tileBytes,pixelBytes) &&
                !std::memcmp(originalComposite.data(),compositeBytes,pixelBytes) &&
                !std::memcmp(originalDepth.data(),depthBytes,originalDepth.size()) &&
                !std::memcmp(originalAlpha.data(),alphaBytes,originalAlpha.size()) &&
                !tile.Is_Locked() && !composite.Is_Locked() &&
                batch.terrain.Matches(&tile,&composite,bounds) && batch.terrain.forwarded==3;
        };
        const auto originalTotals=terrainPanTotals;
        const Rect from(8,0,Width-8,Height);
        CHECK(carry.HasPreparationTime());
        const Rect other(0,0,Width-8,Height);
        Prepare_Battlefield_View(carry,false);
        CHECK(terrainPanTotals.requested==originalTotals.requested && unchanged());
        Prepare_Battlefield_View(carry,true);
        CHECK(terrainPlan<Rect> && terrainPlan<Rect>->Preparing_Pan() &&
            terrainPlan<Rect>->Geometry().source==from && terrainPlan<Rect>->Geometry().destination==other);
        CHECK(carry.HasPreparationTime() && Pending_Battle_Work()==job && RasterStart::pending &&
            Sprite_Raster_In_Flight() && accepted==before && reads==beforeReads && unchanged());
        CHECK(batch.terrain.plannedTiles==3 && batch.panEdges.source==from &&
            batch.panEdges.count==1 && batch.panEdges.slot[0]==0);
        CHECK(batch.panRows && batch.panRows->stream==batch.terrain.id &&
            batch.panRows->count==1 && batch.panRows->used==TerrainDiamondRows &&
            !batch.panRows->next && batch.panRows->cuts[0].slot==0);
        const auto* scratch=batch.panRows.get();
        const auto& block=batch.panCommands;
        CHECK(block.commands.size()==3 && block.crossings==1 && block.edges[0]==0 &&
            block.owner.Current(true) && block.commands[1].x==26 && block.commands[2].x==60);
        const auto* storage=block.commands.data();
        // Replace the producer's private block, never the live draws.
        camera.TacPixelX=-8;
        Prepare_Battlefield_View(carry,true);
        CHECK(terrainPlan<Rect>->Preparing_Pan() && terrainPlan<Rect>->Geometry().source==other &&
            terrainPlan<Rect>->Geometry().destination==from);
        CHECK(block.commands.size()==3 && block.commands.data()==storage && block.edges[0]==2 &&
            block.commands[0].x==8 && block.commands[1].x==42 && block.owner.Current(true));
        CHECK(carry.HasPreparationTime() && Pending_Battle_Work()==job && RasterStart::pending &&
            Sprite_Raster_In_Flight() && accepted==before && reads==beforeReads && unchanged());
        CHECK(batch.terrain.plannedTiles==3 && batch.panEdges.source==other &&
            batch.panEdges.count==1 && batch.panEdges.slot[0]==2);
        CHECK(scratch==batch.panRows.get() && scratch->count==1 && scratch->used==TerrainDiamondRows &&
            scratch->cuts[0].slot==2 && scratch->spans[14].pixelCount==52);
        const auto oldImage=battleCapture.Output();
        display.overlap.doubleFrame=true;
        CHECK(carry.DeferToRecording());
        SpriteFrameScope producer(true,true);
        display.overlap.doubleFrame=false;
        CHECK(producer.Recording() && batch.independent && unchanged() &&
            batch.capture.Current(true) && !batch.CanPublish());
        const auto image=battleCapture.Begin(producer.Recording());
        CHECK(scratch==batch.panRows.get() && scratch->stream==batch.terrain.id && !scratch->next);
        CHECK(batch.terrain.plannedTiles==3 && batch.panEdges.source==other &&
            batch.panEdges.count==1 && batch.panEdges.slot[0]==2);
        // Use that very plan before the old ticket returns. Only the right
        // edge is cut. The next camera must not touch the detached planes.
        const auto originalRows=batch.rows.size();
        CHECK(terrainPanTotals.requested==originalTotals.requested+2 &&
            terrainPanTotals.prepared==originalTotals.prepared+2 &&
            terrainPanTotals.tiles==originalTotals.tiles+6 &&
            terrainPanTotals.recorded==originalTotals.recorded+6 &&
            terrainPanTotals.accepted==originalTotals.accepted &&
            terrainPanTotals.rows==originalTotals.rows+2*TerrainDiamondRows &&
            terrainPanTotals.usedRows==originalTotals.usedRows);
        const auto stamp=Terrain_Stamp(camera);
        YR::ECS::groundAudience.Begin(stamp.audience,stamp.fog);
        camera.IsFirstRender=false;
        camera.IsToRedraw=true;
        camera.Render(CompositeSurface,false,DRAW_PASS_PAN);
        CHECK(terrainHandoff.Pending() && TileSurface==&composite && CompositeSurface==&tile &&
            LogicalSurface==CompositeSurface && batch.reusingTerrain);
        CHECK(!batch.terrain.plannedTiles && scratch->next==1 && batch.pending.size()==3);
        CHECK(batch.terrain.recordedTiles==3 && !block.classified && block.commands.data()==storage &&
            block.owner==batch.capture && block.rows==originalRows+TerrainDiamondRows);
        CHECK(terrainPanTotals.selections==originalTotals.selections+1 &&
            terrainPanTotals.reused==originalTotals.reused+1 &&
            terrainPanTotals.usedTiles==originalTotals.usedTiles+3 &&
            terrainPanTotals.usedRows==originalTotals.usedRows+TerrainDiamondRows);
        for (unsigned i=0; i<3; ++i) {
            const auto& draw=batch.pending[i];
            CHECK(!std::memcmp(&draw.command,&block.commands[i],sizeof(draw.command)));
            CHECK(draw.target.surface==&composite && draw.command.x==int(8+34*i) &&
                draw.command.width==(i==2 ? 52 : 60) && draw.command.y==16);
        }
        CHECK(batch.rows.size()==originalRows+TerrainDiamondRows &&
            batch.pending.back().command.firstRow==originalRows &&
            !std::memcmp(batch.rows.data()+originalRows,scratch->spans,TerrainDiamondRows*sizeof(SpriteRasterRow)));
        // Finish the exact native background and visible copies on that same
        // command allocation. No intermediate reconstruction from PendingDraw.
        {
            SpriteCopyScope copy(CompositeSurface,bounds,TileSurface,bounds);
            CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(bounds,*TileSurface,bounds));
            copy.Commit();
        }
        CHECK(!terrainHandoff.Pending() && batch.terrain.forwarded==3 && batch.terrain.recordedTiles==3);
        CHECK(accepted==before && RasterStart::pending && Sprite_Raster_In_Flight() &&
            Pending_Battle_Work()==job && published.commands.empty() && published.depth.empty() &&
            !published.window.active && !batch.base.deferred);
        CHECK(SpriteFrameScope::BeforePrimary() && !producer.Recording() && batch.CanPublish());
        carry.Finish();
        CHECK(!carry && released() && accepted==before+1 && battleCapture.PresentedPixels()==oldImage.pixels);
        CHECK(battleCapture.Complete(image,CompositeSurface));
        {
            SpriteCopyScope copy(VisibleSurface,bounds,CompositeSurface,bounds);
            CHECK(copy.Copy_Visible_Base());
            copy.Commit();
        }
        CHECK(accepted==before+1 && published.surface==VisibleSurface && published.terrain==3 &&
            published.commands.data()==storage && published.prefix.commands==3 && published.prefix.commandId &&
            terrainPanTotals.accepted==originalTotals.accepted+3 && terrainPanTotals.moved==originalTotals.moved+3 &&
            batch.panCommands.commands.empty() && !batch.terrain.recordedTiles);
        const auto id=published.prefix.commandId;
        {
            SpriteCopyScope repeat(VisibleSurface,bounds,CompositeSurface,bounds);
            CHECK(repeat.Copy_Visible_Base());
            repeat.Commit();
        }
        CHECK(published.prefix.commandId==id && published.commands.data()==storage &&
            terrainPanTotals.accepted==originalTotals.accepted+3 && batch.pending.size()==3);
        battleCapture.Copied(CompositeSurface,VisibleSurface);
        CHECK(VisibleSurface->Get_Pixel({36,16})==0x07e0 && !Sprite_Raster_In_Flight());
    }
    std::puts("PASS double-frame: native Tactical PAN, three translated TMP commands and background copy precede raster return; reverse camera, repeated publication and pixel replay.");
    return true;
}

template<class Begin, class Released>
bool CheckCrossTick(DSurface& source, BattlePresentTail& tail, const Begin& begin, const Released& released)
{
    auto& p = display.presenter;
    // The presenter intentionally hides device state while it is lent out.
    const bool warp = p.Uses_Warp();
    RasterStart::hold = true;
    const auto clean = [&] {
        return !bad && !mismatches && !RasterStart::pending && !borrowed && !source.Is_Locked() &&
            display.lastFailure == S_OK && released();
    };
    const auto updateBase = [&](unsigned short value) {
        const SpriteLockScope raw(&source);
        auto* base = static_cast<unsigned short*>(source.Lock());
        if (!base) return false;
        base[Y * (source.Stride() / 2) + X + 1] = value;
        return source.Unlock() != 0;
    };
    const auto draw = [&](unsigned color, unsigned neighbor, unsigned hud) {
        expected = color;
        expectedNeighbor = neighbor;
        expectedHud = hud;
        const auto before = accepted;
        published.uploaded = false;
        Battle(&tail);
        // Timestamp samples stay synchronous. Only an actual raster is
        // eligible, and its own job must be retired before editing a plane.
        if (tail.CanContinue()) {
            BattlePresentTail next;
            CHECK(tail.PassTo(next) && !tail);
            next.Finish();
        } else tail.Finish();
        CHECK(accepted == before + 1 && clean() && published.uploaded);
        CHECK(published.changes.previousRevision && !published.changes.revision);
        return true;
    };

    CHECK(begin() && RasterStart::pending && p.World_Raster_Busy() && tail.CanContinue());
    CHECK(published.depth.empty() && published.alpha.empty());
    BattlePresentTail next, extra;
    display.overlap.crossTick = false;
    const auto originalPaced = markerCommandTotals.paced;
    Prepare_Paced_Actor_Commands(tail);
    CHECK(!tail.CanContinue() && !tail.PassTo(next) && tail && !next && markerCommandTotals.paced == originalPaced);
    display.overlap.crossTick = true;
    const auto before = accepted, samples = reads, passed = display.overlap.passed;
    const auto job = Pending_Battle_Work();
    const auto first = published.changes.revision;
    CHECK(tail.PassTo(next) && display.overlap.passed == passed + 1);
    CHECK(!tail && next && !next.CanContinue() && !next.PassTo(extra) && !extra);
    Prepare_Paced_Actor_Commands(tail);
    Prepare_Paced_Actor_Commands(next);
    CHECK(markerCommandTotals.paced == originalPaced);
    tail.Finish();
    CHECK(p.World_Raster_Busy() && Pending_Battle_Work() == job && !source.Is_Locked());
    // The producer can reuse its raw pixels and publish new HUD input while
    // the old task is still queued. Neither edit may bleed into that image.
    CHECK(updateBase(0x001f));
    PublishHud(0x001f);
    Request_Game_Present({X + 1, Y, X + 2, Y + 1});
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == samples && accepted == before);
    CHECK(!bad && !mismatches && RasterStart::pending && framePending.load());
    next.Finish();
    CHECK(!next && clean() && accepted == before + 1 && framePending.load());
    CHECK(published.uploaded && published.changes.previousRevision == first);
    CHECK(published.depth[Sample] == 0xffff && published.alpha[Sample] == 17);
    std::puts("PASS delayed raster crossed once; output, HUD, damage and exact ticket remained independent.");

    // Successor depends on the confirmed RGB565 base. Change a single raw
    // pixel and one light sample, then Z alone, then only Z on the way back.
    auto& changes = published.changes;
    constexpr ScenePlaneRect sprite{X, Y, X + 1, Y + 1};
    constexpr ScenePlaneRect neighbor{X + 1, Y, X + 2, Y + 1};
    published.colorPatches.Add(changes.color, neighbor);
    published.alpha[Sample] = 127;
    published.alphaPatches.Add(changes.alpha, sprite);
    CHECK(draw(Blue, Blue, Blue) && changes.previousRevision != first);
    published.depth[Sample] = 99;
    published.depthPatches.Add(changes.depth, sprite);
    CHECK(draw(Red, Blue, Blue));
    published.depth[Sample] = 0xffff;
    published.depthPatches.Add(changes.depth, sprite);
    CHECK(draw(Blue, Blue, Blue));
    std::puts("PASS successive sparse base, alpha and Z edits used their last confirmed predecessor.");

    // Move a red base pixel under the blue sprite to its right. The GPU
    // consumes the scroll; its independent CPU fallback needs the moved base.
    CHECK(updateBase(0xf800));
    changes.scroll = {sprite, X + 1, Y, ScenePlaneScroll::Color};
    CHECK(draw(Blue, Red, Blue) && !changes.scroll.planes);

    // Even a new copy on the same surface and in the same world invalidates
    // the old paint. A revoked raster cannot acknowledge the scroll or base.
    for (unsigned attempt = 0; attempt != 64 && !tail.CanContinue(); ++attempt) {
        changes.scroll = {sprite, X + 1, Y, ScenePlaneScroll::Color};
        published.uploaded = false;
        Battle(&tail);
        if (!tail.CanContinue()) tail.Finish(); // synchronous timestamp sample
    }
    CHECK(changes.previousRevision && changes.scroll.planes && tail.PassTo(next));
    const auto old = accepted;
    const auto sameWorld = battleCapture.Read().world;
    const auto started = battleCapture.Begin();
    CHECK(started.world == sameWorld && battleCapture.Complete(started, &source));
    battleCapture.Copied(&source, &source);
    CHECK(!Battle_Work_Current(BattleStage::Raster));
    next.Finish();
    CHECK(clean() && accepted == old && !published.uploaded && !changes.previousRevision && !changes.scroll.planes);
    CHECK(updateBase(0x001f));
    published.alpha[Sample] = 17;
    CHECK(draw(Green, Blue, Blue)); // No damage supplied: must seed all planes.
    std::puts("PASS base scroll, same-view cancellation, cleared scroll and full successor reseed.");

    // An urgent device read discards only the old attempt. The continuation
    // must not collect a replacement posted before the next input boundary.
    CHECK(begin() && tail.PassTo(next));
    const auto beforeDevice = accepted;
    const auto& returns = display.overlap.returns;
    const auto urgent = returns.At(BattleBarrier::CpuAccess);
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
    CHECK(Get_Game_D3D11_Device(device, context) && device && context);
    CHECK(clean() && accepted == beforeDevice && !changes.previousRevision && !published.uploaded);
    CHECK(begin());
    const auto replacement = Pending_Battle_Work();
    CHECK(returns.At(BattleBarrier::CpuAccess) == urgent + 1);
    const auto beforeStale = returns.At(BattleBarrier::Scene);
    next.Finish(BattleBarrier::Scene);
    CHECK(returns.At(BattleBarrier::Scene) == beforeStale);
    CHECK(tail.CanContinue() && Pending_Battle_Work() == replacement && RasterStart::pending);
    RasterStart::Release(true);
    CHECK(!p.World_Raster_Busy() && p.World_Raster_Active());
    Prepare_Paced_Actor_Commands(tail);
    CHECK(!tail.CanContinue() && !tail.PassTo(next) && markerCommandTotals.paced == originalPaced);
    tail.Finish();
    CHECK(clean() && published.uploaded);
    std::puts("PASS device barrier, late completion, stale tail and ready raster cleanup.");

    CHECK(begin() && tail.PassTo(next));
    const auto beforeWorld = accepted;
    YR::ECS::RetireWorldViews();
    next.Finish();
    CHECK(clean() && !published.uploaded && accepted == beforeWorld);
    CHECK(begin() && tail.PassTo(next));
    const auto beforeCover = accepted;
    Cover_Battle_Presentation();
    next.Finish();
    CHECK(clean() && accepted == beforeCover && !display.overlayFrame.Active());
    CHECK(begin());
    const auto last = accepted;
    {
        BattlePresentTail abandoned;
        CHECK(tail.PassTo(abandoned));
    }
    CHECK(clean() && accepted == last + 1);
    std::puts("PASS world retirement, page takeover, abandoned continuation and final recovery.");

    // The scene producer is unavailable on WARP. Start this independent
    // frame before opening the next input scope or invalidating the device.
    if (!warp) CHECK(CheckInFlightTerrainPan(tail,begin,released));

    // Seed only the preceding registered foreground's relative dimensions.
    // No test surface, texture or previous actor is available to the recorder.
    const auto markerOwner = ProducerCapture::Read(false);
    if (!warp) {
        actorCommands = std::make_unique<ActorCommands>();
        actorCommands->Prepare(markerOwner, [] { return true; });
        CHECK(actorCommands->Begin(markerOwner));
        YR::ECS::SpriteView geometry{};
        geometry.width = 2; geometry.height = 1; geometry.mode = SceneRasterMode::IndexedSprite;
        CHECK(actorCommands->Tail(markerOwner, {5,false}, geometry).empty());
        CHECK(!actorCommands->Shape(markerOwner, HeldShape()));
        auto mapped = HeldShape();
        mapped.zStride = 1;
        CHECK(!actorCommands->Shape(markerOwner, mapped, true));
        actorCommands->End();
    }
    const auto inputs = display.overlap.inputs;
    {
        CameraRestore cameraRestore;
        Tactical camera;
        TacticalRect = TacticalDimensions = {0, 0, Width, Height};
        camera.TacPixelX = camera.TacPixelY = 0;
        CHECK(begin() && tail.PassTo(next));
        const auto beforeInput = accepted;
        BattlePresentScope unrelated(true);
        CHECK(!unrelated.Local());
        BattlePresentScope input(true, &next);
        CHECK(input.Local() && display.overlap.inputs == inputs + 1 && next);
        const auto pendingJob = Pending_Battle_Work();
        const auto pendingCommands = batch.pending.size();
        const auto healthBefore = markerCommandTotals.recorded, shapeBefore = actorCommandTotals.rows;
        CHECK(pendingJob && next.HasPreparationTime());
        // Exercise the actual non-pan preparation path, including its ECS,
        // viewport and device gates. An empty viewport must spend nothing.
        TacticalRect.Width = 0;
        Prepare_Battlefield_View(next, false);
        CHECK(actorCommandTotals.rows == shapeBefore && markerCommandTotals.recorded == healthBefore);
        TacticalRect.Width = Width;
        Prepare_Battlefield_View(next, false);
        CHECK(next.HasPreparationTime() && pendingJob == Pending_Battle_Work() &&
            RasterStart::pending && Sprite_Raster_In_Flight() && !collectingActorCommands &&
            pendingCommands == batch.pending.size() && markerCommandTotals.recorded == healthBefore + (warp ? 0 : 4) &&
            actorCommandTotals.rows == shapeBefore + (warp ? 0 : 8));
        const auto finishInput = [&]() -> bool {
            CHECK(RasterStart::pending && p.World_Raster_Busy() && Sprite_Raster_In_Flight());
            input.Present(&extra);
            CHECK(!extra && accepted == beforeInput);
            const auto beforeTimer = reads;
            Request_Cursor_Present();
            CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == beforeTimer);
            next.Finish();
            CHECK(clean() && accepted == beforeInput + 1 && framePending.load());
            return true;
        };
        CHECK(CheckInputSidebar(warp, finishInput));
    }
    std::puts("PASS independent CPU command survives old world return without borrowing a D3D context.");
    CHECK(begin() && tail.PassTo(next));
    const auto beforeDrop = accepted;
    Forget_Sprite_Surface(&source);
    CHECK(clean() && accepted == beforeDrop && !published.surface.load());
    next.Finish();
    CHECK(begin() && tail.PassTo(next));
    const auto beforeReady = accepted, readyReturns = returns.notBusy;
    const auto lateInput = returns.At(BattleBarrier::Input);
    RasterStart::Release(true);
    BattlePresentScope input(true, &next);
    CHECK(returns.notBusy == readyReturns + 1 && returns.At(BattleBarrier::Input) == lateInput);
    CHECK(input.Local() && !next && clean() && accepted == beforeReady + 1);
    CHECK(display.overlap.inputs == inputs + 1);
    std::puts("PASS next input scope, sidebar recording/fallback, unrelated surface release, primary destruction and eager return.");
    if (!warp) CHECK(CheckProducerCommit(source));
    CHECK(!collectingActorCommands);
    return true;
}
