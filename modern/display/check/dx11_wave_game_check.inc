// SPDX-License-Identifier: GPL-3.0-or-later
// Use real polygon spans, sine tables, WaveClass::Draw_It and the wrapped Z ring.
int CheckWaveGame(Device& owner)
{
    constexpr int w = 267, h = 151;
    const Rect full(0, 0, w, h);
    SceneFormat::Set565();
    static ScenarioClass scenario;
    Scen = &scenario;
    RulesClass rules;
    Rule = &rules;
    Tactical tactical;
    TacticalRect = TacticalDimensions = full;
    ZBuffer depth(full);
    ABuffer light(full);
    std::unique_ptr<DSurface> src(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> dst(DSurface::Create_Memory_Surface(w, h));
    if (!src || !dst) return Fail("wave game", "surfaces");
    DepthBuffer = &depth;
    AlphaBuffer = &light;
    LogicalSurface = CompositeSurface = src.get();
    VisibleSurface = dst.get();
    struct Cleanup {
        ~Cleanup()
        {
            batch.frameActive = false;
            Clear_Batch();
            Forget_Sprite_Surface(VisibleSurface);
            LogicalSurface = VisibleSurface = CompositeSurface = nullptr;
            DepthBuffer = nullptr;
            AlphaBuffer = nullptr;
            Rule = nullptr;
            Scen = nullptr;
        }
    } cleanup;
    InfantryClass emitter;
    WeaponTypeClass custom("WaveFixture");
    custom.Effects.HasWaveColor = custom.Effects.HasWaveIntensity = true;
    custom.Effects.WaveColor[0] = 62;
    custom.Effects.WaveColor[1] = -27;
    custom.Effects.WaveColor[2] = 30;
    custom.Effects.WaveIntensity[0] = 602;
    custom.Effects.WaveIntensity[1] = 128;
    custom.Effects.WaveIntensity[2] = -64;
    const Coord origin(2560, 2560, 0);
    const auto middle = tactical.Coord_To_Pixel_Absolute(origin);
    tactical.TacPixelX = middle.X - w / 2;
    tactical.TacPixelY = middle.Y - h / 2;
    if (!depth.Fill(65535) || !light.Fill(127)) return Fail("wave game", "rings");
    Dx11SpriteRaster raster;
    Scene base(w, h, 0);
    base.command.mode = SceneRasterMode::Wave;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            base.color[y * base.stride + x] = static_cast<unsigned short>((y * w + x) * 19937u);
            base.depth[y * w + x] = x % 7 == 0 ? depth.Get_Scroll_Delta(y) - 2 : 65535;
        }
    }
    auto reference = base;
    const Point2D point(w / 2, h / 2);
    const auto compare = [&](WaveClass& wave, const Rect& clip, bool fromLayer = false) -> int {
        for (const bool capture : {false, true}) {
            Clear_Batch();
            batch.frameActive = false;
            auto* pixels = static_cast<unsigned short*>(src->Lock());
            if (!pixels) return Fail("wave game", "source lock");
            for (int y = 0; y < h; ++y)
                std::copy_n(base.color.data() + y * base.stride, w, pixels + y * w);
            src->Unlock();
            batch.frameActive = capture;
            if (fromLayer && capture) {
                auto& layer = DisplayClass::Layer[wave.In_Which_Layer()];
                // Compare the actual culled draw with the native draw above,
                // using the same projected origin and full tactical clip.
                wave.Position = origin;
                wave.IsInLimbo = false;
                if (!layer.Submit(&wave, false)) return Fail("wave game", "submit");
                const auto previous = YR::Common::Detail::current;
                YR::Common::Detail::current = {53, YR::Common::Phase::Running, 0};
                const auto foreground = localLights.foreground;
                localLights.Begin(unsigned(Frame));
                tactical.Draw_Objects(true);
                localLights.foreground = foreground;
                YR::Common::Detail::current = previous;
                layer.Clear();
                wave.IsInLimbo = true;
                if (YR::ECS::activeActorDraw || batch.pending.size() != 1 || batch.pending.front().afterWorld ||
                    batch.pending.front().actorPass != YR::ECS::ActorPass::Wave || batch.actorSources.mixed)
                    return Fail("wave game", "lost wave layer");
            } else wave.Draw_It(point, clip);
            if (!capture) {
                pixels = static_cast<unsigned short*>(src->Lock());
                if (!pixels) return Fail("wave game", "reference lock");
                for (int y = 0; y < h; ++y)
                    std::copy_n(pixels + y * w, w, reference.color.data() + y * base.stride);
                src->Unlock();
                if (base.color == reference.color) return Fail("wave game", "empty CPU reference");
                continue;
            }
            {
                SpriteCopyScope copy(dst.get(), full, src.get(), full);
                if (!copy.Copy_Visible_Base()) return Fail("wave game", "copy");
                copy.Commit();
            }
            if (published.commands.size() != 1 || published.commands.front().mode != SceneRasterMode::Wave ||
                published.depth != base.depth) return Fail("wave game", "lost command or Z");
            if (!published.alpha.empty() || published.shroud.Source())
                return Fail("wave game", "neutral alpha unexpectedly materialized");
            auto input = base.Native({});
            input.commands = published.commands;
            input.rows = published.rows;
            input.bytes = published.bytes;
            input.tables = {};
            input.planes.depth = published.depth;
            input.planes.alpha = published.alpha;
            const auto bytes = base.PlaneBytes();
            if (fromLayer) {
                if (!published.actors.Has(YR::ECS::ActorPass::Wave)) return Fail("wave game", "missing wave frame");
                SpriteLockScope inspect(dst.get());
                const auto* color = dst->Lock();
                if (!color) return Fail("wave game", "lock for seal");
                input.planes = {color, std::size_t(dst->Stride()), published.depth, published.alpha};
                ID3D11ShaderResourceView* view{};
                const auto old = custom.Effects.WaveColor[0];
                const bool ok = ReplayActorFrame(*dst, input, [&] {
                    wave.Position = Coord();
                    custom.Effects.WaveColor[0] = 240;
                }, [&](const SpriteRasterInput& owned) {
                    view = raster.Render(*owner.device.Get(), *owner.context.Get(), owned);
                    return view;
                });
                custom.Effects.WaveColor[0] = old;
                if (!ok || !view || CheckPixels(owner, *view, reference, "sealed wave")) return 1;
            } else if (CheckRender(raster, owner, reference, input, {bytes, bytes}, "WaveClass vs CPU")) return 1;
            auto replay = base.color;
            if (!Replay_Published(replay.data(), int(base.stride)) || replay != reference.color)
                return Fail("wave game", "copy/replay differs");
            if (fromLayer) std::puts("PASS sealed wave layer, detached weapon color, depth seam and CPU replay.");
        }
        return 0;
    };
    const auto fillPreserved = [] {
        return batch.pending.size() == 1 && batch.pending.front().command.mode == SceneRasterMode::Solid &&
            batch.rows.size() == 1 && batch.bytes.empty() && batch.tables.empty();
    };
    const Coord forward(512, -374, 0), backward(-617, 199, 0);
    for (int test = 0; test < 8; ++test) {
        if (test == 4) depth.Pan(0, -76, 65535);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                depth.Set(depth.Get_Buffer_Offset({x, y}), 1, base.depth[y * w + x]);
        const auto type = WaveType(test % 4);
        const Coord end = origin + (test < 4 ? forward : backward);
        WaveClass wave(end, origin, &emitter, type, nullptr, 0, test < 4 ? nullptr : &custom);
        if (compare(wave, {49, 33, 149, 66})) return 1;
        if (test == 4 && compare(wave, full, true)) return 1;
        if (type != WAVE_SONIC) continue;

        // Cut across the interior of a real wave in both scan directions,
        // before and after the Z ring seam moves through the polygon.
        for (const bool reverse : {false, true}) {
            WaveClass sonic(origin + (reverse ? backward : forward), origin, &emitter, WAVE_SONIC,
                nullptr, 0, test < 4 ? nullptr : &custom);
            const int x = reverse ? 123 : 149, y = 74;
            if (compare(sonic, {x - 3, y - 3, 7, 7})) return 1;
            const auto center = y * base.stride + x;
            if (reference.color[center] == base.color[center])
                return Fail("wave game", "missing central sonic pixel");
            if (!std::equal(base.color.begin(), base.color.begin() + center, reference.color.begin()) ||
                !std::equal(base.color.begin() + center + 1, base.color.end(), reference.color.begin() + center + 1))
                return Fail("wave game", "sonic margin overwritten");

            // Six pixels leave only the sampling margin. Neither an empty
            // clip nor a collapsed polygon may flush a pending draw.
            Clear_Batch();
            if (!Try_Queue_Fill(*src, full, 0x07e0)) return Fail("wave game", "prior fill");
            sonic.Draw_It(point, {x - 3, y - 3, 6, 7});
            sonic.Draw_It(point, {x - 3, y - 3, 7, 6});
            if (!fillPreserved()) return Fail("wave game", "empty sonic clip disturbed prior draw");
        }
    }
    // Draw_NonMagnetic retains the backing vertices when the endpoints
    // coincide. Exercise that state with the previous draw still queued.
    Clear_Batch();
    if (!Try_Queue_Fill(*src, full, 0x07e0)) return Fail("wave game", "prior fill");
    Point2D vertices[] = {{10, 10}, {20, 10}, {20, 20}, {10, 20}};
    PolygonShapeStruct shape;
    shape.Vertices = vertices;
    const WaveParameters params{point.X, point.Y, 1, 0, {}, {0, 256, 256}, -1};
    const auto skipped = [&] {
        return Try_Queue_Wave(*src, full, full, shape, point, 0, WAVE_SONIC, params, {}) && fillPreserved();
    };
    if (!skipped()) return Fail("wave game", "empty polygon disturbed prior draw");
    shape.Count = 4;
    vertices[2] = {30, 10};
    vertices[3] = {40, 10};
    if (!skipped()) return Fail("wave game", "flat polygon disturbed prior draw");
    shape.Count = 3;
    vertices[1] = {20, 11};
    vertices[2] = {5, 11};
    if (!skipped()) return Fail("wave game", "zero scanlines disturbed prior draw");
    Point2D folded[] = {{0, 0}, {90, 70}, {0, 0}, {0, 0}, {110, 86}, {0, 0}};
    shape.Vertices = folded;
    shape.Count = 6;
    if (!skipped()) return Fail("wave game", "folded sonic polygon disturbed prior draw");
    return 0;
}
