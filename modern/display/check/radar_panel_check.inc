// SPDX-License-Identifier: GPL-3.0-or-later
bool Check_Radar_Sequence(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, int side, PaletteClass& uiPalette, PaletteClass& radarPalette,
    const ShapeSet* top, const ShapeSet* anim, const ShapeSet* first, const ShapeSet* second)
{
    constexpr int w = 168, h = 232;
    const Rect bounds(0, 0, w, h), window(0, 48, w, 110);
    const Rect area(14, 49, 140, 108), view(71, 103, 49, 31), frame(13, 48, 142, 110);
    const Point2D header(0, 16), position(side ? 14 : 11, side ? 21 : 20);
    const auto make = [](int x, int y) { return std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(x, y)); };
    auto sidebar = make(w, h), visible = make(w, h), reference = make(w, h), image = make(area.Width, area.Height);
    if (!sidebar || !visible || !reference || !image || anim->Get_Count() < 33 ||
        first->Get_Count() < 2 || second->Get_Count() < 2 ||
        !sidebar->Fill(Sidebar) || !visible->Fill(Sidebar) || !reference->Fill(Sidebar)) return false;
    // Some mods deliberately supply 33 empty SHP records. No frame may
    // enqueue a layer or erase the live map in that case. A broken frame
    // in an otherwise populated movie still fails the normal sequence.
    const auto* frames = reinterpret_cast<const SHPFile*>(anim)->Frames;
    const bool hasAnimation = std::any_of(frames, frames + 33, [](const SHPFrame& f) {
        return f.Width || f.Height || f.Offset;
    });
    ConvertClass ui(uiPalette, uiPalette, *sidebar, 1, false);
    ConvertClass colors(radarPalette, radarPalette, *sidebar, 1, false);
    ShapeButtonClass briefing, options;
    const int origin = side ? 632 : 0;
    const auto setup = [&](ShapeButtonClass& button, const ShapeSet* shape, int x) {
        button.Set_Shape(shape);
        button.Set_Position(origin + x, position.Y);
        button.DrawOffset = Point2D(-origin, 0);
        button.DrawOnSidebar = true;
        button.ShapeDrawer = &ui;
        button.ReflectButtonState = false;
    };
    setup(briefing, first, position.X);
    setup(options, second, position.X + 72);
    BSurface ground(area.Width, area.Height, 2);
    std::vector<RGBClass> cells(area.Width * area.Height, RGBClass(128, 64, 32));
    if (!radarCapture.Sample(ground, cells.data(), area.Width, area.Height, ground.Get_Rect(), 1.f, true)) return false;
    radarCapture.Attach(image.get());
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarDrawer = &ui;
    SidebarSurface = sidebar.get();
    VisibleSurface = visible.get();
    batch.frameActive = true;
    std::vector<unsigned> base(w * h), expected(w * h);
    // LoadWholeFileEx returns lazy references in the game. A raw MIX buffer
    // skips the very first call through the pip, header, buttons and animation.
    SHPReference pip("POWERP.SHP"), topRef("TOP.SHP"), diplo("DIPLOBTN.SHP"), opt("OPTBTN.SHP"),
        movie(side == 2 ? "RADARY.SHP" : "RADAR.SHP");
    const auto shape = [](const SHPReference& ref) { return reinterpret_cast<const ShapeSet*>(&ref); };
    const auto cold = [&]() {
        const Point2D meter(side ? 0 : 5, 227);
        // Keep this a cold MIX lookup. Frame 1 is populated in both archives.
        constexpr int pipFrame = 1;
        setup(briefing, shape(diplo), position.X);
        setup(options, shape(opt), position.X + 72);
        SurfaceWork work;
        surfaceWork = &work;
        Begin_Sidebar_Pips(*sidebar);
        if (!Try_Queue_Sidebar_Pip(*sidebar, ui, shape(pip), pipFrame, meter, bounds))
            Draw_Shape(*sidebar, ui, shape(pip), pipFrame, meter, bounds, SHAPE_WIN_REL);
        if (!Queue_Radar_Header(*sidebar, ui, shape(topRef), header, briefing, options)) {
            Draw_Shape(*sidebar, ui, shape(topRef), 0, header, bounds);
            briefing.Draw_Me(true);
            options.Draw_Me(true);
        }
        if (!Queue_Radar_Animation(*sidebar, colors, shape(movie), 0, window.Top_Left()))
            Draw_Shape(*sidebar, colors, shape(movie), 0, window.Top_Left(), bounds);
        surfaceWork = nullptr;
        std::printf("Side %d first MIX references: %zu bit blits, %zu pixels.\n", side, work.blit.calls, work.blit.pixels);
        if (work.blit.calls || !pip.Loaded || !topRef.Loaded || !diplo.Loaded || !opt.Loaded || !movie.Loaded ||
            !sidebarPips || !sidebarPips->shapes || !sidebarPips->header || bool(sidebarPips->animation) != hasAnimation ||
            sidebarPips->header->commands.size() != 3 || !briefing.IsDrawn || !options.IsDrawn) {
            std::fprintf(stderr, "Side %d cold HUD: pips %d, header %d, animation %d, header commands %zu.\n",
                side, int(sidebarPips && sidebarPips->shapes), int(sidebarPips && sidebarPips->header),
                int(sidebarPips && sidebarPips->animation),
                sidebarPips && sidebarPips->header ? sidebarPips->header->commands.size() : std::size_t(0));
            return false;
        }
        Draw_Shape(*reference, ui, shape(pip), pipFrame, meter, bounds, SHAPE_WIN_REL);
        setup(briefing, first, position.X);
        setup(options, second, position.X + 72);
        // Neither the deferred upload nor replay may depend on an open MIX buffer.
        pip.Unload();
        topRef.Unload();
        diplo.Unload();
        opt.Unload();
        movie.Unload();
        return true;
    };
    std::vector<unsigned> expectedBase(w * h);
    bool baked = false, headerDeferred = true;
    const auto check = [&](int step) {
        const bool changed = step == 0 || step == 16 || step == 48 || (baked && step == 64);
        if (changed) {
            headerDeferred = true;
            briefing.IsPressed = step == 16;
            options.IsPressed = step == 48;
            SidebarSurface = reference.get();
            Draw_Shape(*reference, ui, top, 0, header, bounds);
            if (!briefing.Draw_Me(true) || !options.Draw_Me(true)) return false;
            SidebarSurface = sidebar.get();
            briefing.IsDrawn = options.IsDrawn = false;
            if (step && (!Queue_Radar_Header(*sidebar, ui, top, header, briefing, options) ||
                !briefing.IsDrawn || !options.IsDrawn)) return false;
        }
        const int index = step <= 32 ? step : 64 - step;
        // A custom sequence of transparent frames can exhaust the bounded
        // overlay stack. The following frame must preserve the accumulated
        // pixels, as must a transparent frame over a live radar map.
        const bool flatten = hasAnimation && (frames[index].Flags & 1) && sidebarPips &&
            (sidebarPips->map.Is_Valid() || (sidebarPips->animation &&
                sidebarPips->animation->layers == RadarPanel::MaxLayers));
        if (flatten && !Read(*reference, expectedBase)) return false;
        Draw_Shape(*reference, colors, anim, index, window.Top_Left(), bounds);
        if (step && Queue_Radar_Animation(*sidebar, colors, anim, index, window.Top_Left()) != hasAnimation) {
            std::fprintf(stderr, "queue failed\n");
            return false;
        }
        // A forced redraw between timer ticks repeats the same transparent
        // frame. It must neither deepen the stack nor bake it into the base.
        if (!sidebarPips || bool(sidebarPips->animation) != hasAnimation) return false;
        if (flatten) {
            if (sidebarPips->animation->layers != 1 || sidebarPips->header || sidebarPips->map.Is_Valid()) return false;
            baked = true;
            headerDeferred = false;
        }
        const auto retained = sidebarPips->animation;
        for (int tick = 1; tick < 4; ++tick) {
            if (Queue_Radar_Animation(*sidebar, colors, anim, index, window.Top_Left()) != hasAnimation ||
                !sidebarPips || sidebarPips->animation != retained) return false;
        }
        if (step == 32) {
            if (!reference->Fill_Rect(bounds, area, 0) ||
                !Try_Queue_Radar_Map(*sidebar, *image, area, area, view, 0xdefa)) return false;
            reference->Draw_Rect(view, 0xdefa);
            reference->Draw_Rect(frame, 0xdefa);
        }
        const Rect dirty = changed || flatten ? bounds : window;
        if (!Read(*reference, expected) || !Blit_Sidebar_Hud(*visible, dirty, *sidebar, dirty) || !sidebarPips ||
            !sidebarCopy.pending || !sidebarCopy.pass || bool(sidebarCopy.pass->animation) != hasAnimation ||
            sidebarCopy.pass->header != sidebarPips->header ||
            bool(sidebarCopy.pass->header) != headerDeferred ||
            (sidebarCopy.pass->header && sidebarCopy.pass->header->commands.size() != 3) ||
            bool(sidebarCopy.Radar()) != (hasAnimation ? step == 32 : step >= 32)) {
            const auto& f = reinterpret_cast<const SHPFile*>(anim)->Frames[index];
            std::fprintf(stderr, "%d,%d %dx%d flags%d pending%d source%d header%d\n", f.Left, f.Top,
                f.Width, f.Height, f.Flags, int(sidebarCopy.pending), int(bool(sidebarPips)),
                int(sidebarPips && sidebarPips->header));
            return false;
        }
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish(sidebarCopy.shift, commands, rows, bytes, tables);
        SpriteLockScope lock(visible.get(), sidebar.get());
        if (!Read(*visible, base)) return false;
        if (base != expectedBase) {
            std::fprintf(stderr, "unexpected pixels in the retained radar base\n");
            return false;
        }
        return Compare(device, context, raster,
            {w, h, base, {}, commands, rows, bytes, tables, {}, {}, sidebarCopy.Radar()}, expected);
    };
    bool ok = Read(*reference, expectedBase) && cold();
    for (int step = 0; ok && step <= 64; ++step) {
        ok = check(step);
        if (!ok) std::fprintf(stderr, "Radar side %d, activation cycle step %d failed.\n", side, step);
    }
    if (ok && !hasAnimation) {
        Resolve_Sidebar_Area(window);
        ok = sidebarPips && sidebarPips->header && !sidebarPips->animation &&
            sidebarCopy.pass && sidebarCopy.pass->header && !sidebarCopy.pass->animation && sidebarCopy.Radar();
    } else if (ok && sidebarPips && sidebarPips->animation) {
        // A partial source write must preserve the separate button strip
        // and the visible copy of the animation.
        const auto dirty = sidebarPips->animation->bounds;
        Resolve_Sidebar_Area(dirty);
        ok = sidebarPips && sidebarPips->header && !sidebarPips->animation &&
            sidebarCopy.pass && sidebarCopy.pass->header && sidebarCopy.pass->animation;
    } else ok = false;
    Hide_Sidebar_Hud();
    ok = ok && !sidebarPips && !sidebarCopy.pass &&
        Read(*sidebar, base) && base == expected && Read(*visible, base) && base == expected;
    radarCapture.Reset();
    batch.frameActive = false;
    SidebarSurface = nullptr;
    SidebarDrawer = nullptr;
    Forget_Sprite_Surface(visible.get());
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return ok;
}

bool Check_Radar_Panels(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, const std::string& dir)
{
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    MixFileClass md((dir + "/RA2MD.MIX").c_str(), &key), base((dir + "/RA2.MIX").c_str(), &key);
    const auto load = [](const char* name) {
        CCFileClass file(name);
        std::vector<unsigned char> data;
        if (file.Is_Available() && file.Size() > 0) {
            const int size = file.Size();
            data.resize(size);
            if (file.Read(data.data(), size) != size) data.clear();
        }
        if (data.empty()) std::fprintf(stderr, "Unable to load %s.\n", name);
        return data;
    };
    for (int side = 0; side < 3; ++side) {
        MixFileClass sideMD(side ? "SIDEC02MD.MIX" : "SIDEC01MD.MIX", &key);
        MixFileClass sideBase(side ? "SIDEC02.MIX" : "SIDEC01.MIX", &key);
        const auto ui = load("SIDEBAR.PAL"), pal = load(side == 2 ? "RADARYURI.PAL" : "SIDEBAR.PAL");
        const auto top = load("TOP.SHP"), anim = load(side == 2 ? "RADARY.SHP" : "RADAR.SHP");
        const auto first = load("DIPLOBTN.SHP"), second = load("OPTBTN.SHP");
        if (ui.size() != 768 || pal.size() != 768 || top.empty() ||
            anim.size() < sizeof(SHPFile) + 32 * sizeof(SHPFrame) ||
            first.empty() || second.empty()) return false;
        PaletteClass header, animation;
        for (int i = 0; i < 256; ++i) {
            header[i] = RGBClass(ui[3*i] << 2, ui[3*i+1] << 2, ui[3*i+2] << 2);
            animation[i] = RGBClass(pal[3*i] << 2, pal[3*i+1] << 2, pal[3*i+2] << 2);
        }
        const auto shape = [](const auto& data) { return reinterpret_cast<const ShapeSet*>(data.data()); };
        if (!Check_Radar_Sequence(device, context, raster, side, header, animation,
                shape(top), shape(anim), shape(first), shape(second))) return false;
        std::printf("PASS side %d original TOP, DIPLOBTN, OPTBTN and %s.SHP 0-32-0, partial copies, map and replay.\n",
            side, side == 2 ? "RADARY" : "RADAR");
    }
    return true;
}
