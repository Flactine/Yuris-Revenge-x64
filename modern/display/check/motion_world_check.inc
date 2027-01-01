// SPDX-License-Identifier: GPL-3.0-or-later
// A real DXBC pass and an independent complete frame at each pose. The
// command, row and colour fixtures above remain unchanged after this block.
    {
        const auto device = RenderDevicePublication::Read();
        CHECK(device.generation && (device.capabilities & YR_RENDER_VISIBLE_WORLD));
        struct RestoreScenario {
            std::uint64_t prior;
            ~RestoreScenario() { renderScenario = prior; }
        } restore{renderScenario.exchange(119)};
        const auto provider = std::filesystem::path(__FILE__).parent_path() / "motion_world_check.hlsl";
        auto draws = commands;
        const unsigned here = 21u | (25u<<16);
        SpriteRasterCommand lamp{6,4,60,44,40,here,here,0,0xfa730bu,Mode::LocalLight,0};
        lamp.emission = 0.84f;
        draws.insert(draws.begin()+source.worldEnd,lamp);
        auto actors = moves;
        for (auto& actor : actors) {
            if (actor.foreground.end) {
                ++actor.foreground.first;
                ++actor.foreground.end;
            }
        }
        auto scene = source;
        ++scene.version;
        ++scene.worldEnd;
        ++scene.hudBegin;
        const SceneMotion active{scene,41,actors};
        auto test = native;
        test.commands = draws;
        test.motion = scene;
        RenderSubmission render{};
        render.world = YR::ECS::WorldLifetime();
        render.frame = {sizeof(YR_RenderFrameV1),35,119,device,w,h,area.left,area.top,area.right,area.bottom};
        render.count = 1;
        render.worldEnd = scene.worldEnd;
        auto& pass = render.passes[0];
        pass.parameters.words[0] = 35;
        test.render = &render;
        // Verify WARP's real policy first. Then exercise the same shader
        // branches on software via a synthetic frame flag, never a new device.
        const bool software = (device.capabilities & YR_RENDER_WARP) != 0;
        MotionResult stats{};
        unsigned comparisons{};
        const auto compareWorld = [&](bool rgb, bool checkNeighbour, bool peer) {
            const auto program = pass.program;
            const bool point = program->pixelLocal;
            const bool traces = (pass.Inputs() & YR_RENDER_SHADOWED_LIGHT) != 0;
            const bool sparse = point && !traces;
            ColorOutput888 mainColor{high,ColorOutput888::DefaultBudget};
            auto* original = live.Render_Checked(*dev,*gpu,test,failure,rgb ? &mainColor : nullptr);
            auto shown = live.Extension_Views();
            CHECK(original && shown.normal && (!rgb || (mainColor.view && shown.high)));
            auto* present = rgb ? shown.high : shown.normal;
            std::vector<unsigned> before, untouched, screen, saved, expected, actual, map;
            CHECK(read(present,before) && read(original,untouched));
            CHECK(picture(live,present,rgb,{},screen));
            CHECK(picture(live,rgb ? mainColor.view : original,rgb,{},saved));
            CHECK(saved != screen && saved[fogPixel] == screen[fogPixel] &&
                saved[18*w+13] == screen[18*w+13] && saved[0] == screen[0]);
            auto frozen = render;
            auto reference = test;
            reference.render = &frozen;
            reference.motion = {};
            render.Clear();
            CHECK(!live.Sample_Motion(*gpu,active,.001f,stats) && !stats.refused && !stats.worldPixels);
            bool remote{};
            for (float t : {0.f,.5f,.25f,.875f,.125f}) {
                auto shifted = draws;
                auto scan = rows;
                for (auto& location : actors)
                    for (auto run : {location.world,location.foreground})
                        for (unsigned i = run.first; i < run.end; ++i) {
                            shifted[i].x += int(location.x*t);
                            shifted[i].y += int(location.y*t);
                        }
                depth(shifted,scan);
                reference.commands = shifted;
                reference.rows = scan;
                ColorOutput888 other{high,ColorOutput888::DefaultBudget};
                CHECK(complete.Render_Checked(*dev,*gpu,reference,failure,rgb ? &other : nullptr));
                const auto ref = complete.Extension_Views();
                CHECK(picture(complete,rgb ? ref.high : ref.normal,rgb,{},expected));
                if (!t) {
                    CHECK(expected == screen);
                    continue;
                }
                if (!peer) program->status = YR_RENDER_SKIPPED;
                const auto pages = live.Sample_Motion(*gpu,active,t,stats);
                CHECK(pages && pages.world && stats.actors == 3 && stats.tiles == 5 &&
                    stats.localWorld == sparse && stats.regionalWorld == bool(program->margins) &&
                    !stats.worldBlocked && stats.changed &&
                    stats.worldPixels == (sparse ? stats.tiles*128 : w*h));
                CHECK(program->status == (peer ? YR_RENDER_SUBMITTED : YR_RENDER_SKIPPED) && !program->submittedFlash);
                CHECK(picture(live,present,rgb,pages,actual));
                expected[fogPixel] = screen[fogPixel];
                CHECK(read(pages.map,map));
                for (unsigned i = 0; i < w*h; ++i) {
                    if (expected[i] != actual[i]) {
                        std::fprintf(stderr,"world point=%d trace=%d rgb=%d t=%.3f at %u,%u got=%08x want=%08x base=%08x\n",
                            point,traces,rgb,t,i%w,i/w,actual[i],expected[i],screen[i]);
                        return false;
                    }
                    if (!map[(i/w/8)*((w+15)/16)+(i%w/16)] && actual[i] != screen[i]) remote = true;
                }
                ++comparisons;
                CHECK(live.Sample_Motion(*gpu,active,t,stats) && stats.reused &&
                    !stats.changed && !stats.worldPixels && !stats.bytes);
            }
            CHECK(!checkNeighbour || remote);
            CHECK(read(present,actual) && actual == before && read(original,actual) && actual == untouched);
            CHECK(picture(live,present,rgb,{},actual) && actual == screen);
            renderScenario = 120;
            CHECK(!live.Extension_View() && !live.Sample_Motion(*gpu,active,.125f,stats) && stats.worldBlocked);
            renderScenario = 119;
            render = frozen;
            return true;
        };
        for (unsigned route : {0u,1u,2u}) {
            const bool point = route == 1;
            const D3D_SHADER_MACRO localMacros[]{{point ? "LOCAL_PIXELS" : "REGIONAL_PIXELS", "1"},{nullptr,nullptr}};
            ComPtr<ID3DBlob> code, error;
            if (FAILED(D3DCompileFromFile(provider.c_str(),route ? localMacros : nullptr,
                    D3D_COMPILE_STANDARD_FILE_INCLUDE,"Main","cs_5_0",D3DCOMPILE_ENABLE_STRICTNESS,0,&code,&error))) {
                std::fprintf(stderr,"motion provider %ls: %s\n",provider.c_str(),
                    error ? (char*)error->GetBufferPointer() : "unavailable");
                return false;
            }
            const auto program = std::make_shared<RenderProgram>();
            const auto* shader = static_cast<const unsigned char*>(code->GetBufferPointer());
            program->dxbc.assign(shader,shader+code->GetBufferSize());
            program->inputs = RenderInputMask;
            program->pixelLocal = point;
            program->margins = route == 2 ? YR_RenderMargins(32,0,0,0) : 0u;
            pass.program = program;
            const auto blocked = [&] {
                CHECK(live.Render(*dev,*gpu,test) && live.Extension_View());
                CHECK(!live.Sample_Motion(*gpu,active,.5f,stats) && stats.refused && stats.worldBlocked);
                CHECK(live.Extension_View());
                return true;
            };
            if (software) {
                render.frame.device = device;
                CHECK(blocked());
                render.frame.device.capabilities &= ~YR_RENDER_WARP;
            }
            pass.impactCount = 1;
            CHECK(blocked());
            pass.impactCount = 0;
            pass.flash = 27;
            CHECK(blocked() && !program->submittedFlash);
            pass.flash = 0;
            render.count = 2;
            render.passes[1].program = std::make_shared<RenderProgram>();
            render.passes[1].program->dxbc = program->dxbc;
            render.passes[1].program->cacheSlot = 1;
            CHECK(blocked() && render.passes[1].program->status == YR_RENDER_SUBMITTED);
            render.passes[1] = {};
            render.count = 1;
            for (const unsigned flags : {0u, unsigned(YR_RENDER_SURFACES),
                    RenderInputMask & ~YR_RENDER_SHADOWED_LIGHT, RenderInputMask}) {
                pass.inputs = flags;
                CHECK(compareWorld(false,!point,false));
                if (flags & YR_RENDER_SURFACES) CHECK(compareWorld(true,!point,false));
            }
            program->active = false;
            CHECK(!live.Extension_View() && !live.Sample_Motion(*gpu,active,.5f,stats) && stats.worldBlocked);
        }
        std::printf("PASS motion world: %u full-frame comparisons on %s, 565/888, local + neighbour, shadow, detach, held effects, revoke and reuse.\n",
            comparisons,software ? "WARP (native hold + synthetic GPU flag)" : "hardware");

        if (!software) CHECK(CheckWorldRegions(*dev,*gpu));

        // Use the real optional service only in a test process opted into
        // the independently built provider. No peer headers or imports.
        const auto* path = _wgetenv(L"YR_TEST_RENDER_PEER");
        if (!software && path && *path) {
            const std::wstring file(path);
            auto& module = GameExtensions::GameModule();
            CHECK(!prepareWorldPasses && !GetModuleHandleW(file.c_str()));
            if (const auto* why = module.Load(file.c_str())) {
                std::fprintf(stderr,"motion peer: %s\n",why);
                return false;
            }
            struct Stop {
                decltype(YR::Common::Detail::current) old = YR::Common::Detail::current;
                ~Stop() { GameExtensions::GameModule().Stop(); YR::Common::Detail::current = old; }
            } stop;
            CHECK(prepareWorldPasses);
            YR::Common::Detail::current = {119,YR::Common::Phase::Running,0};
            render.Clear();
            render.frame = {sizeof(YR_RenderFrameV1),37,0,device,w,h,area.left,area.top,
                area.right,area.bottom,123,-67,w,h,YR_RENDER_TEMPERATE << YR_RENDER_THEATER_SHIFT,0xffffff};
            render.worldEnd = scene.worldEnd;
            prepareWorldPasses(render);
            CHECK(render.count == 1 && pass.program && !pass.impactCount && !pass.flash);
            const auto program = pass.program;
            const unsigned count = comparisons;
            CHECK(compareWorld(false,false,true));
            if (pass.Inputs() & YR_RENDER_SURFACES) CHECK(compareWorld(true,false,true));
            module.Stop();
            CHECK(!program->active && !prepareWorldPasses && !GetModuleHandleW(file.c_str()));
            CHECK(!live.Extension_View() && !live.Sample_Motion(*gpu,active,.875f,stats) && stats.worldBlocked);
            std::printf("PASS external motion peer: %u full-frame comparisons, inputs=0x%X, margins=%08X, single prepare, revoked, DLL unloaded.\n",
                comparisons-count,pass.Inputs(),program->margins);
        }
    }
