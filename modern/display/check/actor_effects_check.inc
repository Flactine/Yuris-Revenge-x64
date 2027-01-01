// SPDX-License-Identifier: GPL-3.0-or-later
// Included by battlefield_anim_check.cpp. Exercise native ground animations
// and airborne smoke with fresh art, depth, frame selection and visibility.
bool Check_Actor_Effects(ID3D11Device& device, ID3D11DeviceContext& context, Scene& scene)
{
    RunningEffects running;
    auto previous = std::move(actorCommands);
    actorCommands = std::make_unique<ActorCommands>();
    ActorMarkerShapes ground(true), plume(true);
    Animation flare("ECSFLASH", 1, 0, true);
    flare.type.ImageData = &ground.file;
    flare.type.Flat = true;
    ParticleTypeClass type("ECSPLUME");
    type.BehavesLike = BEHAVIOR_SMOKE;
    type.ImageData = &plume.file;
    ParticleClass smoke;
    smoke.Class = &type;
    smoke.PositionCoord = Coord(640, 640, 0);
    smoke.IsInLimbo = false;
    smoke.Height = 0;
    smoke.HeightAGL = 0;
    const auto fps = FPSCounter::CurrentFrameRate;
    const auto detail = Options.DetailLevel;
    FPSCounter::CurrentFrameRate = 60;
    Options.DetailLevel = 2;
    auto& air = DisplayClass::Layer[LAYER_AIR];
    scene.prepareEffects = true;
    ScenePixels native{}, gpu{}, replay{}, empty{};
    const auto draw = [&](std::initializer_list<AnimClass*> groundLayer, bool capture,
        std::initializer_list<ExpectedSprite> expected, ScenePixels& frame, bool fallback = false) {
        return scene.Draw(device, context, groundLayer, capture, expected, frame, fallback);
    };
    const auto run = [&] {
        if (!draw({}, false, {}, empty) || smoke.In_Which_Layer() != LAYER_AIR || !air.Submit(&smoke, false)) return false;
        const auto check = [&](int transparency, SceneRasterMode mode) {
            smoke.Translucency = static_cast<signed char>(transparency);
            const auto order = {&flare.anim};
            const std::initializer_list<ExpectedSprite> expected{{true}, {false, mode}};
            scene.effectReplay = {&flare.anim, &smoke};
            // The first call can only request this layout. Change both
            // palette indices after it and compare to a new reference.
            scene.uniformAlpha = 127;
            if (!draw(order, true, expected, gpu)) return false;
            const auto before = actorCommandTotals;
            ground.data[0][0][2] ^= 3;
            plume.data[0][1][2] ^= 1;
            ++scene.tactical.TacPixelX;
            scene.uniformAlpha = 255;
            if (!draw(order, false, {}, native) || !Require(native != empty, "effects did not draw") ||
                !draw(order, true, expected, gpu) || !Compare(native, gpu) ||
                !draw(order, true, expected, replay, true) || !Compare(native, replay)) return false;
            if (actorCommandTotals.boundRows != before.boundRows + 16 ||
                actorCommandTotals.blends != before.blends + (transparency ? 2 : 0)) {
                std::fprintf(stderr, "Effects alpha=%d bound=%llu blend=%llu prepared=%llu\n", transparency,
                    actorCommandTotals.boundRows - before.boundRows, actorCommandTotals.blends - before.blends,
                    actorCommandTotals.rows - before.rows);
                return false;
            }
            scene.effectReplay = {};
            return true;
        };
        if (!check(0, SceneRasterMode::LitSprite) || !check(25, SceneRasterMode::Blend25) ||
            !check(50, SceneRasterMode::Blend50) || !check(75, SceneRasterMode::Blend75)) return false;
        const auto bound = actorCommandTotals.boundRows;
        // Neither a ready ground program nor a ready smoke program grants
        // permission to draw once the engine rejects that candidate.
        Options.DetailLevel = 0;
        flare.anim.IsFogged = true;
        flare.type.ShouldFogRemove = true;
        if (!draw({&flare.anim}, true, {}, gpu) || !Compare(empty, gpu)) return false;
        Options.DetailLevel = 2;
        smoke.PositionCoord = Coord(30000, 30000, 0);
        if (!draw({}, true, {}, gpu) || !Compare(empty, gpu) || actorCommandTotals.boundRows != bound) return false;
        air.Clear();
        flare.anim.IsFogged = false;
        flare.type.Flat = false;
        flare.type.Shadow = true;
        ground.file.Count = 2;
        const std::initializer_list<ExpectedSprite> pair{{true}, {true, SceneRasterMode::ShadowSprite}};
        const auto order = {&flare.anim};
        if (!draw(order, true, pair, gpu)) return false;
        const auto casts = actorCommandTotals.shadows;
        return draw(order, false, {}, native) && draw(order, true, pair, gpu) && Compare(native, gpu) &&
            draw(order, true, pair, replay, true) && Compare(native, replay) &&
            Require(actorCommandTotals.shadows == casts + 2, "warm ground animation shadow was not accepted");
    };
    const bool result = run();
    DisplayClass::Layer[LAYER_GROUND].Clear();
    air.Clear();
    type.ImageData = flare.type.ImageData = nullptr;
    scene.effectReplay = {};
    scene.prepareEffects = false;
    actorCommands = std::move(previous);
    FPSCounter::CurrentFrameRate = fps;
    Options.DetailLevel = detail;
    if (result) std::puts("PASS live animation and smoke, 0/25/50/75, updated pixels, ground cast, fog, detail, offscreen, GPU and replay");
    return result;
}
