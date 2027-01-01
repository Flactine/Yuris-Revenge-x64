// SPDX-License-Identifier: GPL-3.0-or-later
// The fake clock is used for cadence only. Images use the real Release
// raster, HUD, cursor, render target and a hidden DXGI swap chain.
bool CheckRenderClock()
{
    using namespace YR::Timing;
    constexpr long long hz = 10'000'000, step = 320'000;
    for (const unsigned target : {60u, 120u, 144u, 240u}) {
        RenderClock clock;
        unsigned count{};
        long long latest{};
        for (unsigned i = 0; i != 1000; ++i) {
            auto now = step * (i + 1);
            LocalFrame frame{now + step, 13, i, 2, PacingMode::Deadline, i == 0};
            auto times = clock.Begin(frame, hz, target);
            ++count; // one external draw for this logic step
            float fraction{};
            while (times) {
                const auto p = times.Next(now);
                CHECK(p.date > now && p.date > latest && p.date < frame.due);
                CHECK(p.fraction > fraction && p.fraction < 1.f && times.Timely(p, p.date));
                CHECK(!times.Timely(p, frame.due));
                fraction = p.fraction;
                latest = now = p.date;
                ++count;
            }
        }
        CHECK(count == target * 32);
        std::printf("PASS render clock: 1000 x 32 ms, %u Hz, %u total planned slots.\n", target, count);
    }
    RenderClock clock;
    LocalFrame frame{2 * step, 9, 4, 2, PacingMode::Deadline, false};
    CHECK(!clock.Begin(frame, hz, 0) && !clock.Begin(frame, hz, 30) && !clock.Begin(frame, hz, 1001));
    auto blocked = clock.Begin(frame, hz, 120);
    CHECK(!blocked.Next(frame.due + 50).date);
    auto late = clock.Begin(frame, hz, 120);
    const auto next = late.Next(step + 170'000);
    CHECK(next.date == step + 250'000 && !late.Next(next.date).date);
    auto restart = frame;
    restart.due += step;
    ++restart.frame;
    ++restart.generation;
    auto fresh = clock.Begin(restart, hz, 120);
    CHECK(fresh.Next(frame.due).date == frame.due + 83'333);
    frame.mode = PacingMode::Fallback;
    CHECK(!clock.Begin(frame, hz, 120));
    frame.mode = PacingMode::Original;
    CHECK(!clock.Begin(frame, hz, 120));
    WaterView base{};
    base.time = 2.f;
    base.tick = 120;
    base.cloudTime = 512.f - 1.f / 64.f;
    const Dx11Presenter::SampleSource animation{1, 1, 1.f / 60.f, 1.f / 16.f};
    const auto mid = animation.At(base, .5f);
    CHECK(mid.time == 2.f + 1.f / 120.f && mid.cloudTime == 1.f / 64.f &&
        base.time == 2.f && base.cloudTime == 512.f - 1.f / 64.f && mid.tick == 120 && base.tick == 120);
    CHECK(Read_Sample_Rate() == 120);
    for (const auto* invalid : {L"60 fps", L"-1", L"1001", L"0", L"99999999", L""}) {
        SetEnvironmentVariableW(L"YR_X64_RENDER_HZ", invalid);
        CHECK(!Read_Sample_Rate());
    }
    SetEnvironmentVariableW(L"YR_X64_RENDER_HZ", L"120");
    return true;
}

// Only the fixture duplicates the tiny command list and reads a GPU
// buffer. Gameplay does neither. Verify that a sampled sprite disappears
// behind a nearer Z value without changing its native destination.
bool CheckMotionRaster(const YR::ECS::RenderMotion& motion, std::uint64_t ticket)
{
    using Microsoft::WRL::ComPtr;
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
    CHECK(display.presenter.Get_Device(device, context));
    Dx11SpriteRaster isolated;
    const auto source = published.MotionSource();
    CHECK(source && published.commands.size() == 4);
    const auto original = published.commands;
    auto stale = source;
    ++stale.version;
    CHECK(!motion.Patch(ticket, 0, stale, .5f) && !motion.Patch(ticket + 1, 0, source, .5f) &&
        !motion.Patch(ticket, 0, source, 1.f));
    std::array<unsigned, Width * Height> base{}, alpha{};
    base.fill(0xfffff800u);
    alpha.fill(17);
    base[Sample + 6] = (40u << 16) | 0xf800u;
    for (const float fraction : {.5f, .75f, .25f}) {
        const auto patch = motion.Patch(ticket, 0, source, fraction);
        CHECK(patch && patch.x == int(fraction * 8.f) && !patch.y);
        auto scratch = original;
        for (unsigned i = 0; i < scratch.size(); ++i) scratch[i] = patch.Project(i, original[i]);
        CHECK(patch.Project(4, original.front()).x == original.front().x);
        const SpriteRasterInput input{Width, Height, base, alpha, scratch,
            published.rows, published.bytes, published.tables};
        auto* view = isolated.Render(*device, *context, input);
        CHECK(view);
        ComPtr<ID3D11Resource> resource;
        ComPtr<ID3D11Buffer> output, staging;
        view->GetResource(&resource);
        CHECK(SUCCEEDED(resource.As(&output)));
        D3D11_BUFFER_DESC desc{};
        output->GetDesc(&desc);
        CHECK(desc.ByteWidth >= sizeof(base));
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
        CHECK(SUCCEEDED(device->CreateBuffer(&desc, nullptr, &staging)));
        context->CopyResource(staging.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        CHECK(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map)));
        auto expectedPixels = base;
        const auto i = Sample + patch.x;
        expectedPixels[i - Width] = expectedPixels[i + Width] = expectedPixels[i + 2 * Width] = 0xffff001fu;
        if (patch.x != 6) expectedPixels[i] = (100u << 16) | 0x07e0u;
        const auto* rendered = static_cast<const unsigned*>(map.pData);
        const bool match = std::memcmp(rendered, expectedPixels.data(), sizeof(base)) == 0;
        if (!match) std::fprintf(stderr, "motion dx=%d old=%08x body=%08x status=%08x shadow=%08x underlay=%08x\n",
            patch.x, rendered[Sample], rendered[i], rendered[i - Width], rendered[i + Width], rendered[i + 2 * Width]);
        context->Unmap(staging.Get(), 0);
        CHECK(match && source == published.MotionSource() &&
            !std::memcmp(original.data(), published.commands.data(), original.size() * sizeof(SpriteRasterCommand)));
    }
    std::puts("PASS motion raster: three isolated poses, full 128x72 color and depth, occlusion, old footprint, native commands unchanged.");
    return true;
}

// Exercise the linked producer and the actual hardware upload. Only the
// actor's material is synthetic. The native draw scopes are checked in
// render_sample_tick.cpp.
template<class Seed>
bool CheckMotionCommands(const Seed& seed)
{
    using namespace YR::ECS;
    DSurface composite(Width, Height);
    const auto bounds = VisibleSurface->Get_Rect();
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    struct Restore {
        DSurface* old;
        ZBuffer* z;
        ABuffer* a;
        const ActorDraw* actor;
        ~Restore() {
            activeActorDraw = actor;
            Clear_Batch();
            CompositeSurface = old;
            DepthBuffer = z;
            AlphaBuffer = a;
        }
    } restore{CompositeSurface, DepthBuffer, AlphaBuffer, activeActorDraw};
    CompositeSurface = &composite;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(depth.Fill(0xffff) && alpha.Fill(17));
    const ActorFrame frame{{WorldLifetime(), 1}, 3, 7, 0, 0, Width, Height};
    struct RestoreStream {
        std::unique_ptr<RenderMotion> saved = std::move(renderMotion);
        std::uint64_t scene = renderScenario.load();
        ~RestoreStream() { renderMotion = std::move(saved); poseCheck = {}; renderScenario = scene; }
    } restoreStream;
    renderMotion = std::make_unique<RenderMotion>();
    auto& motion = *renderMotion;
    VisibleDrawRecord record{};
    record.viewer = frame.view;
    record.actor = {3, 37, 7, 1};
    record.id = 6;
    record.kind = RTTI_UNIT;
    record.x = record.y = 256;
    const auto mark = [&](int x, int y, unsigned color) {
        batch.Queue({{x, y, 1, 1, 0, 0, 0, 0, color, SceneRasterMode::Solid, 0}, {&composite}});
    };
    const std::array<std::uint8_t, 13> column{0,0,0,0,4,0,0,0,0,1,255,0,1};
    VoxelProjectionInput dot{};
    dot.bytes = column;
    dot.endTable = 4;
    dot.columnData = 8;
    dot.xCount = dot.yCount = dot.zCount = 1;
    dot.strideX = dot.strideY = 1;
    dot.origin = (128u << 24) | (128u << 8);
    auto model = std::make_shared<OwnedVoxelProjection>(dot, Rect(128,128,1,1), column.size());
    const auto vehiclePart = [&](int y, bool cast, int x = X, bool unique = false) {
        auto* z = reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({x, y}));
        auto* a = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({x, y}));
        const auto first = unsigned(batch.rows.size());
        batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 100});
        PendingDraw draw{{x,y,1,1,first,0,cast ? 0u : 256u,100,cast ? 128u << 16 : 0u,
            cast ? SceneRasterMode::ShadowSprite : SceneRasterMode::Voxel,0},
            ReplayTarget::Planes(&composite, z, depth.Get_Bounds().Width, a, alpha.Get_Bounds().Width)};
        draw.selection.phase = 1;
        draw.voxel = unique ? std::make_shared<OwnedVoxelProjection>(dot, Rect(128,128,1,1), column.size()) : model;
        batch.Queue(std::move(draw));
    };
    enum class Case { Complete, Removed, Gap, Replaced, Vertical, Sprite, SideExit, DepthRow, Vehicle, Script, Crowded, Covered,
        WorldSprite, WorldVehicle };
    std::uint64_t ticket = 300;
    for (const auto path : {Case::Complete, Case::Removed, Case::Gap, Case::Replaced, Case::Vertical,
        Case::Sprite, Case::SideExit, Case::DepthRow, Case::Vehicle, Case::Script, Case::Crowded, Case::Covered,
        Case::WorldSprite, Case::WorldVehicle}) {
        const bool colored = path == Case::WorldSprite || path == Case::WorldVehicle;
        const bool sprite = path == Case::Sprite || path == Case::DepthRow || path == Case::WorldSprite;
        const bool split = path == Case::Crowded || path == Case::Covered;
        const bool vehicle = path == Case::Vehicle || path == Case::Script || split || path == Case::WorldVehicle;
        const bool coherent = path == Case::Complete || sprite || path == Case::SideExit || vehicle;
        Clear_Batch();
        BattlePresentScope scope(true);
        ticket = Arm_Battle_Samples(7);
        CHECK(ticket && !activeActorDraw && motion.Begin(ticket, 3, 7, frame.view));
        const auto key = motion.Offer(record, ActorPass::Underlay);
        CHECK(key);
        auto collision = record;
        collision.id += RenderMotion::Capacity;
        CHECK(!motion.Offer(collision, ActorPass::Underlay));
        CHECK(scope.Local() && seed());
        published.water = {};
        if (colored) CHECK(alpha.Fill(127));
        // Replace the seed command with commands from the linked queue.
        published.commands.clear();
        published.rows.clear();
        batch.rows.push_back({});
        // The preceding native object walk ended in the late marker pass.
        // A new tactical frame resets this before recording its world.
        localLights.Begin(unsigned(frame.tick));
        ActorDraw owner{&frame, ActorPass::Underlay, key};
        activeActorDraw = &owner;
        mark(X, Y + 2, 0x001f);
        {
            ActorPassScope cast(ActorPass::Shadow);
            if (vehicle) vehiclePart(Y + 1, true);
            else mark(X, Y + 1, 0x001f);
        }
        if (path == Case::Gap) {
            ActorPassScope local(nullptr, ActorPass::None);
            mark(X + 16, Y, 0x001f);
        }
        {
            ActorPassScope body(ActorPass::Body);
            if (vehicle) {
                batch.tables.assign(768, 0u);
                batch.tables[17] = 256;
                batch.tables[767] = 0x07e0;
                vehiclePart(Y, false);
            } else if (sprite) {
                batch.rows.push_back({0, 1, SpriteRasterRow::FlatDepth, 100});
                batch.bytes = {1u};
                batch.tables.assign(768, 0u);
                batch.tables[17] = 256;
                batch.tables[513] = 0x07e0;
                auto* z = reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({X, Y}));
                auto* a = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({X, Y}));
                batch.Queue({{X, Y, 1, 1, 1, 0, 256, 0, 0, SceneRasterMode::LitSprite, 1},
                    ReplayTarget::Planes(&composite, z, depth.Get_Bounds().Width, a, alpha.Get_Bounds().Width)});
            } else mark(X, Y, 0x07e0);
        }
        if (split) {
            // The moving body and its shadow share slot zero. Independent
            // snapshots keep the native publication cache from deduplicating
            // the following 128 draws into a single atlas slot.
            ActorPassScope world(nullptr, ActorPass::None);
            if (path == Case::Crowded)
                for (unsigned i=0; i<Dx11VoxelRaster::MaxSlots; ++i)
                    vehiclePart(40+int(i/16),false,80+int(i%16),true);
            const int x = path == Case::Covered ? X+16 : 103;
            const int y = path == Case::Covered ? Y+6 : 53;
            const auto first = unsigned(batch.rows.size());
            batch.rows.push_back({0,1,SpriteRasterRow::FlatDepth,100,0,3});
            batch.bytes = {1u};
            auto* z = reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({x,y}));
            auto* a = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({x,y}));
            batch.Queue({{x,y,1,1,first,0,256,0,0x7bef,SceneRasterMode::Warp50,0},
                ReplayTarget::Planes(&composite,z,depth.Get_Bounds().Width,a,alpha.Get_Bounds().Width)});
        }
        motion.Confirm(record);
        owner.pass = ActorPass::Status;
        owner.motion = motion.Offer(record, ActorPass::Status);
        CHECK(owner.motion == key);
        mark(X, Y - 1, 0x001f);
        activeActorDraw = nullptr;
        if (path == Case::Removed) batch.pending.erase(batch.pending.begin() + 1);
        CHECK(!batch.pending.front().afterWorld && batch.pending.back().afterWorld);
        Publish(VisibleSurface, bounds, &composite, bounds, false, published);
        CHECK(!published.commands.empty() && published.hudStart == published.commands.size());
        if (split) {
            CHECK(published.projections.size() == (path == Case::Crowded ? Dx11VoxelRaster::MaxSlots+1 : 1));
            CHECK(published.commands[published.commands.size()-2].mode == SceneRasterMode::Warp50);
        }
        std::shared_ptr<RenderProgram> extension;
        constexpr unsigned magenta = 0xff00ff;
        if (colored) {
            // This scene has no TMP prefix, so supply the already prepared
            // pass at the same boundary as Publish_Render_Passes. Use a real
            // device, scenario and view through the sealed handoff.
            static constexpr char shader[] = R"(
                RWStructuredBuffer<uint> ink : register(u0);
                [numthreads(8,8,1)]
                void Main(uint3 p : SV_DispatchThreadID) { ink[p.y*128u+p.x] = 0xffff00ffu; }
            )";
            Microsoft::WRL::ComPtr<ID3DBlob> code;
            CHECK(SUCCEEDED(D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"Main",
                "cs_5_0",D3DCOMPILE_ENABLE_STRICTNESS,0,&code,nullptr)));
            auto& passes = published.render;
            renderScenario = 119;
            const WorldSceneView view{published.width,published.height,published.World_Rect(),
                published.water,passes.worldEnd,published.hudStart};
            passes.frame = view.ExtensionFrame(RenderDevicePublication::Read());
            passes.frame.scenario = 119;
            passes.world = WorldLifetime();
            passes.count = 1;
            extension = std::make_shared<RenderProgram>();
            auto* bytes = static_cast<const unsigned char*>(code->GetBufferPointer());
            extension->dxbc.assign(bytes,bytes+code->GetBufferSize());
            extension->inputs = YR_RENDER_SURFACES;
            passes.passes[0].program = extension;
            expected = magenta;
        }
        if (path == Case::Replaced) published.publication.Replace();
        batch.Clear_Commands();
        scope.Present();
        if (!published.uploaded || bad || mismatches)
            std::fprintf(stderr, "queued test case=%u upload=%d bad=%d mismatch=%u commands=%zu projections=%zu scene=%u/%zu\n",
                unsigned(path), int(published.uploaded), int(bad), mismatches, published.commands.size(),
                published.projections.size(), published.render.worldEnd, published.hudStart);
        CHECK(published.uploaded && !bad && !mismatches);
        if (colored) {
            CHECK(extension->status == YR_RENDER_SUBMITTED);
            extension->status = YR_RENDER_SKIPPED;
        }
        {
            struct Subject { int ID; } actor{record.id};
            RenderMotion::Movement step(path == Case::Script ? nullptr : &actor);
            motion.Write(record.id, Coord(288, 224, path == Case::Vertical ? 50 : 0), false);
        }
        motion.Seal(ticket, 3, 8, frame.view, [&](auto& slot) {
            slot.shiftX = path == Case::SideExit ? -24 : vehicle ? 16 : sprite ? 8 : 7;
            slot.shiftY = vehicle ? 6 : (path == Case::Sprite || path == Case::WorldSprite) ? 0 : -3;
            return true;
        });
        const auto* pose = motion.At(ticket, 0);
        if (pose && pose->grouped != coherent) {
            const auto& c = pose->commands;
            std::fprintf(stderr, "motion case=%u invalid=%d q=%u e=%u body=%d world=%u..%u status=%u..%u scene=%u/%zu outside=%d version=%llu upload=%llu\n",
                unsigned(path), c.invalid, c.queued, c.emitted, c.body, c.world.first, c.world.end,
                c.foreground.first, c.foreground.end, unsigned(published.render.worldEnd), published.hudStart,
                published.outsideMapping, published.publication.Version(), published.changes.revision);
        }
        CHECK(pose && pose->grouped == coherent);
        const auto delta = pose->Translation(.5f);
        if (path == Case::Complete) {
            CHECK(delta.x == 4 && delta.y == -2 && pose->commands.world.Contains(0) &&
                pose->commands.world.Contains(2) && !pose->commands.world.Contains(3) &&
                pose->commands.foreground.Contains(3) && !pose->commands.foreground.Contains(4));
        } else if (path == Case::Sprite) {
            CHECK(CheckMotionRaster(motion, ticket));
        } else if (path == Case::WorldSprite) {
            CHECK(motion.Patch(ticket, 0, published.MotionSource(), .5f));
        } else if (coherent) {
            CHECK(!motion.Patch(ticket, 0, published.MotionSource(), .5f));
        } else CHECK(!delta.x && !delta.y);
        if (path == Case::Covered) {
            CHECK(motion.Scene(ticket) && Battle_Samples_Ready(ticket));
            auto& stats = display.samples;
            const auto held = stats.held, refused = stats.refused, moved = stats.moved;
            const auto work = stats.uploads;
            const auto calls = accepted;
            CHECK(Draw_Battle_Sample(ticket, .5f) && stats.held == held+1 && stats.refused == refused+1);
            CHECK(Draw_Battle_Sample(ticket, .75f) && stats.held == held+1 && stats.refused == refused+1);
            CHECK(stats.moved == moved && stats.uploads == work && calls == accepted && !mismatches);
        } else if (path == Case::Vehicle || path == Case::Sprite || path == Case::Crowded || colored) {
            CHECK(motion.Scene(ticket) && !motion.Scene(ticket + 1));
            auto& stats = display.samples;
            const auto archive = stats.projectionBytes, held = stats.held;
            const auto before = stats.moved, oldUnits = stats.units, work = stats.pages;
            const auto oldReads = reads;
            CHECK(Battle_Samples_Ready(ticket));
            expected = Red;
            poseCheck = {delta.x, delta.y, vehicle, colored ? magenta : Green};
            const auto programs = stats.worldReplays, pixels = stats.worldPixels, denied = stats.worldBlocked;
            const auto receipt = battleCapture.PresentedPixels();
            std::this_thread::sleep_for(std::chrono::milliseconds(34));
            CHECK(Draw_Battle_Sample(ticket, .5f));
            if (stats.moved != before + 1)
                std::fprintf(stderr, "sample rejected=%llu old=%llu moved=%llu skipped=%llu ticket=%llu\n",
                    stats.refused, before, stats.moved, stats.unchanged, ticket);
            CHECK(!mismatches && !bad && stats.moved == before + 1 && stats.units == oldUnits + 1);
            CHECK(stats.pages - work == (vehicle ? 4 : 2) && reads == oldReads && receipt == battleCapture.PresentedPixels());
            const auto served = accepted;
            const auto uploaded = stats.uploads, skipped = stats.unchanged;
            CHECK(Draw_Battle_Sample(ticket, .501f) && stats.unchanged == skipped + 1 && accepted == served);
            CHECK(stats.uploads == uploaded && stats.moved == before + 1);
            verifyPointerX = pointerX = pointerX == 57 ? 58 : 57;
            std::this_thread::sleep_for(std::chrono::milliseconds(34));
            const auto reused = stats.reuse;
            CHECK(Draw_Battle_Sample(ticket, .502f));
            CHECK(stats.moved == before + 2 && stats.reuse == reused + 1 && stats.uploads == uploaded &&
                reads == oldReads && !mismatches && !bad);
            CHECK(stats.held == held &&
                stats.projectionBytes == archive + (path == Case::Crowded ? Dx11VoxelRaster::MaxSlots*4 : 0));
            CHECK(stats.worldReplays == programs + unsigned(colored) && stats.worldBlocked == denied);
            if (colored) {
                CHECK(stats.worldPixels == pixels + Width*Height && extension->status == YR_RENDER_SKIPPED);
                extension->active = false;
                CHECK(!Draw_Battle_Sample(ticket,.75f) && !Battle_Samples_Ready(ticket));
                CHECK(stats.worldReplays == programs+1 && accepted == served+1);
            }
            poseCheck = {};
            expected = Green;
        } else if (path != Case::Complete) CHECK(!motion.Scene(ticket));
        motion.Sample(ticket, .5f);
        motion.End(ticket);
        Retire_Battle_Samples(ticket);
        CHECK(!motion.Patch(ticket, 0, published.MotionSource(), .5f));
    }
    CHECK(motion.Counts().grouped == 10 && motion.Counts().rejected == 4 &&
        motion.Counts().pixelMoves == 3 && motion.Counts().collisions == 14);
    std::puts("PASS motion world Present1: SHP and VXL, masked world ink, immutable native receipt, no duplicate program on repeated pose, live revocation.");
    std::puts("PASS motion Present1: real queued sprite and VXL/coverage shadow, underlay, status, static pointer, identical pose skip, cursor reuse, short script jump rejected.");
    std::puts("PASS motion split Present1: publication with 129 independent projections and distant Warp, 512 archived bytes counted once, endpoint overlap holds group without uploads.");
    std::puts("PASS motion command groups: native queue and hardware upload, coherent underlay, shadow, body and status. Reject missing, interleaved, replaced and altitude-changing commands.");
    return true;
}

template<class Seed>
bool CheckRenderSamples(const Seed& seed)
{
    auto& p = display.presenter;
    auto& stats = display.samples;
    injectMouse = true;
    pointerPalette[1] = 0x001f;
    std::uint64_t id{};
    const auto issue = [&](bool handoff, float clouds = 0.f) -> bool {
        verifyPointerX = pointerX = 42;
        BattlePresentTail tail;
        {
            BattlePresentScope scope(true);
            CHECK(scope.Local() && Battle_Sample_Rate() == 120);
            id = Arm_Battle_Samples(0);
            CHECK(id && seed());
            published.water = {};
            published.water.surface.clouds = clouds;
            published.water.surface.cloudSpeed = 1.113f;
            scope.Present(handoff ? &tail : nullptr);
        }
        tail.Finish();
        CHECK(!borrowed && !bad && !mismatches && !p.Presenting() && !p.Has_Queued_Present());
        CHECK(!p.World_Raster_Active() && !display.overlayFrame.Active());
        return true;
    };
    CHECK(issue(false));
    if (p.Uses_Warp()) {
        CHECK(!Battle_Samples_Ready(id) && !Draw_Battle_Sample(id, .5f) && !stats.attempted);
        CHECK(CheckMotionTiles(true));
        std::puts("PASS render samples: WARP retains ordinary drawing only.");
        return true;
    }
    CHECK(Battle_Samples_Ready(id));
    const auto old = id;
    const auto receipt = battleCapture.PresentedPixels();
    const unsigned before = accepted, priorReads = reads, priorSync = syncs;
    CHECK(!Draw_Battle_Sample(id, 0.f) && !Draw_Battle_Sample(id, 1.f));
    CHECK(Draw_Battle_Sample(id, .1f) && !stats.attempted && stats.unchanged == 1);
    // Replacement HUD contents must not be drawn by a sample of the old
    // scene. A pointer may change coordinates, never artwork or palette.
    PublishHud(0x001f);
    pointerPalette[1] = 0x07e0;
    for (int i = 1; i <= 2; ++i) {
        // Separate two *acceptance* checks by a display interval. A burst
        // of back-to-back real Present1 calls is allowed to reject the
        // second one. The explicit busy case below exercises that contract.
        std::this_thread::sleep_for(std::chrono::milliseconds(34));
        verifyPointerX = pointerX = 42 + 5 * i;
        const bool drew = Draw_Battle_Sample(id, .3f * i);
        if (!drew) std::fprintf(stderr, "sample %d: attempted=%llu shown=%llu busy=%llu interrupted=%llu mismatch=%u actual busy=%u\n",
            i, stats.attempted, stats.shown, stats.busy, stats.interrupted, mismatches, busy);
        CHECK(drew);
        CHECK(accepted == before + i && reads == priorReads && syncs == priorSync && !bad && !mismatches);
        CHECK(receipt == battleCapture.PresentedPixels() && !display.overlayFrame.Active());
    }
    pointerPalette[1] = 0x001f;
    CHECK(issue(true) && id != old && !Draw_Battle_Sample(old, .7f) && Battle_Samples_Ready(id));
    const auto after = accepted, calls = probes, locks = reads, syncBefore = syncs;
    verifyPointerX = pointerX = 60;
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    CHECK(!Draw_Battle_Sample(id, .5f) && !Battle_Samples_Ready(id));
    CHECK(!p.Has_Queued_Present() && !p.Presenting() && stats.busy == 1 && probes == calls + 1);
    CHECK(reads == locks && accepted == after && syncs == syncBefore && !mismatches && !bad);
    CHECK(issue(false) && Battle_Samples_Ready(id));
    verifyPointerX = pointerX = 61;
    coverDuringProbe = true;
    CHECK(!Draw_Battle_Sample(id, .5f) && !Battle_Samples_Ready(id) && !p.Has_Queued_Present());
    CHECK(!bad && !mismatches && !display.overlayFrame.Active());
    CHECK(issue(false) && Battle_Samples_Ready(id));
    battleCapture.ChangeViewport();
    CHECK(!Battle_Samples_Ready(id) && !Draw_Battle_Sample(id, .5f));
    CHECK(seed());
    verifyPointerX = pointerX = 42;
    Battle(nullptr);
    CHECK(battleCapture.FitReady() && !bad && !mismatches);
    const auto prior = stats.shown;
    std::this_thread::sleep_for(std::chrono::milliseconds(34));
    CHECK(Check_Local_Sample_Wait(seed, [&] { verifyPointerX = pointerX = 58; }));
    CHECK(stats.shown == prior + 1 && !bad && !mismatches && !stats.ticket);
    // An unmoving cursor can still accompany an animated scene. The
    // actual raster and timing parameters come from the captured image.
    CHECK(issue(false, .001f) && Battle_Samples_Ready(id) && stats.scene.clouds == 22.f / 1200.f);
    const auto beforeCloud = stats.shown;
    std::this_thread::sleep_for(std::chrono::milliseconds(34));
    CHECK(Draw_Battle_Sample(id, .5f) && stats.shown == beforeCloud + 1 && !bad && !mismatches);
    Retire_Battle_Samples(old);
    CHECK(Battle_Samples_Ready(id));
    Retire_Battle_Samples(id);
    CHECK(!Battle_Samples_Ready(id) && !Draw_Battle_Sample(id, .75f));
    std::puts("PASS render sample phases: wave midpoint, cloud wrap, static cursor, stable tick and scoped retirement.");
    CHECK(CheckMotionCommands(seed));
    CHECK(CheckMotionBounds());
    CHECK(CheckMotionTiles());
    CHECK(issue(false));
    const auto blocking = syncs;
    verifyPointerX = pointerX = 55;
    probeStatus = DXGI_ERROR_INVALID_CALL;
    CHECK(!Draw_Battle_Sample(id, .5f) && syncs == blocking && !p.Has_Queued_Present());
    CHECK(!bad && !mismatches && !display.overlayFrame.Active());
    std::puts("PASS render samples: moving pointer, sealed HUD, no page borrow, ordinary and overlapped draw, skip, busy, cover, viewport, stale ticket and unsupported flip.");
    return true;
}
