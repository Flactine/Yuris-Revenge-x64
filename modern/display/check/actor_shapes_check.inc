// SPDX-License-Identifier: GPL-3.0-or-later
// Included by unit_hud_check.cpp. Queue live RLE/RAW frames of a registered
// unit, poison the image before publication and compare detached GPU and CPU.
void CheckActorRowBudget()
{
    using namespace YR::ECS;
    ActorRows bank;
    SpriteView image{};
    image.height = ActorSprite::MaxHeight;
    image.mode = SceneRasterMode::LitSprite;
    image.depth = {450, 1, 2, 3, -1};
    const auto submit = [&](int w) {
        image.width = w;
        return bank.Find(image);
    };
    const auto before = actorCommandTotals.rows;
    const auto more = [] { return true; };
    for (int w = 1; w <= 256; ++w) Require(!submit(w), "cold layouts cannot alias");
    for (int turn = 0; turn < 8; ++turn) {
        bank.Prepare(more);
        Require(actorCommandTotals.rows == before + (turn + 1) * 1024, "bounded work even with 32 full slots");
        int hits = 0;
        // Colliders arrive first and last. Users of a completed range
        // must get it back next time, without paying to evict each other.
        for (int w = 256; w >= 1; --w) {
            if (const auto* plan = submit(w)) {
                Require(plan->geometry.width == w && plan->ready == image.height, "exact collision match");
                auto phase = image.depth;
                for (int i = 0; i < image.height; ++i) {
                    Require(phase.z == image.depth.z + plan->rows[i].baseZ, "negative gradient with carry");
                    phase.Advance();
                }
                ++hits;
            }
        }
        Require(hits == (turn + 1) * 4, "late demand survives early collisions");
    }
    bank.Prepare(more);
    Require(actorCommandTotals.rows == before + 8192, "hot layouts suppressed colliding rebuilds");
    Require(!submit(8192), "replacement first needs a quiet frame");
    bank.Prepare(more);
    Require(submit(8192) && actorCommandTotals.rows == before + 8448, "one dormant slot was replaced");
    bank.Reset();
    Require(!submit(8192), "reset discards all ready bits");
    image.mode = SceneRasterMode::ShadowSprite;
    image.indexStride = image.width;
    ActorSprite key;
    Require(!ActorSprite::Read(image, key), "indexed shadow may require a lift plane");
    image.indexStride = 0;
    image.mode = SceneRasterMode::Warp50;
    Require(!ActorSprite::Read(image, key), "warp aliases require native row phases");
    image.mode = SceneRasterMode::LitSprite;
    image.depth.z = INT_MIN;
    Require(!ActorSprite::Read(image, key), "unrepresentable depth was not precomputed");
    std::puts("PASS 32 colliding layout slots, bounded 1024-row handoffs, negative gradients, rotation and cold replacement");
}

void CheckActorPrograms()
{
    CheckActorRowBudget();
    using namespace YR::ECS;
    ActorCommands bank;
    const ProducerCapture key{WorldLifetime(), 33};
    const ProducerCapture other{key.world, 34};
    const auto more = [] { return true; };
    SpriteView image{};
    image.mode = SceneRasterMode::LitSprite;
    image.width = 44; image.height = 89; image.leadSkip = 7;
    image.depth = {80, 1, 1, 3, 1};
    const auto ask = [&] { return bank.Shape(key, image); };
    Require(!bank.Begin(key) && !ask(), "no preparation cannot collect");
    bank.Prepare(key, more);
    Require(bank.Begin(key) && !bank.Begin(key) && !ask(), "single acquisition and cold request");
    bank.End();
    int budget = 2;
    bank.Prepare(key, [&] { return budget-- > 0; });
    Require(bank.Begin(key) && !ask(), "partial SHP row block cannot be published");
    bank.End();
    bank.Prepare(key, more);
    Require(bank.Begin(key), "row program handoff");
    const auto* program = ask();
    Require(program && program->ready == 89, "resume 32-row chunks");
    image.depth.z = -117;
    image.x = 78; image.y = 8; image.tint = 0xff83;
    Require(ask() == program && !bank.Shape(other, image), "new live bindings and wrong device");
    auto expected = image.depth;
    for (int row = 0; row < image.height; ++row) {
        const auto& relative = program->rows[row];
        Require(relative.baseZ + image.depth.z == expected.z && relative.leadSkip == 7 &&
            relative.depthOffset == SpriteRasterRow::FlatDepth, "relative Z phase and left clip");
        expected.Advance();
    }
    ++image.depth.fraction;
    Require(!ask(), "same dimensions, different vertical clipping phase");
    --image.depth.fraction;
    ++image.leadSkip;
    Require(!ask(), "left crop changed");
    --image.leadSkip;
    image.height = 257;
    Require(!ask(), "oversize shape retains original emitter");
    image.height = 89;
    image.depthWrite = true;
    Require(!ask(), "depth write mode changed");
    image.depthWrite = false;
    image.indexStride = image.width + 1;
    image.mode = SceneRasterMode::IndexedSprite;
    Require(!ask(), "raw source with an RLE token skip excluded");
    ActorSprite cropped;
    image.leadSkip = 0;
    Require(ActorSprite::Read(image, cropped) && !ActorSprite::Read(image, cropped, true),
        "raw viewport can be gathered but cannot have a Z plane");
    image.leadSkip = 7;
    image.indexStride = 0;
    image.mode = SceneRasterMode::LitSprite;
    bank.End();
    bank.Prepare(key, more);
    Require(!bank.Begin(other) && !bank.Begin(key), "stale device consumes the handoff");
    bank.Prepare(other, more);
    Require(bank.Begin(other) && !bank.Shape(other, image), "new device discards prior programs");
    bank.End();
    bank.Prepare(other, more);
    Require(bank.Begin(other) && bank.Shape(other, image), "new owner can prepare fresh geometry");
    RetireWorldViews();
    Require(!bank.Shape(other,image), "world retired mid-frame");
    bank.End();
    std::puts("PASS partial SHP plan, clipping phase, unchanged camera-independent geometry, device and world retirement");
}

void CheckActorShapes(Scene& scene, HudFoot<UnitClass>& vehicle)
{
    CheckActorPrograms();
    RunningScope running;
    actorCommands = std::make_unique<ActorCommands>();
    const auto key = ActorTestCapture::Device();
    actorCommandTotals = {};
    const auto& totals = actorCommandTotals;
    const bool limbo = vehicle.IsInLimbo;
    vehicle.IsInLimbo = false;
    vehicle.IsOwnedByPlayer = vehicle.IsDown = true;
    vehicle.Strength = 70;
    Map[vehicle.Get_Cell()].IsMapped = true;
    SHPReference ref("YR_ACTOR_SHAPE.SHP");
    vehicle.body = reinterpret_cast<const ShapeSet*>(&ref);
    const auto draw = [&](const char* name, bool rle, bool changed, Point2D at, bool fog = false) {
        actorCommands->Prepare(key, [] { return true; });
        Shapes art(rle);
        auto* pixels = &art.data[vehicle.bodyFrame][0][0];
        const unsigned char ink = changed ? 86 : 8;
        if (changed && rle) {
            // Same 6x4 image, but both first and last rows and every
            // intermediate byte offset differ. Includes an odd row length.
            const unsigned char shorter[] = {7,0,ink,0,3,2,3, 4,0,0,6, 6,0,0,4,4,5, 7,0,6,0,3,7,8};
            std::memcpy(pixels, shorter, sizeof(shorter));
        } else pixels[rle ? 2 : 0] = ink;
        auto* bytes = new char[sizeof(art)];
        std::memcpy(bytes, &art, sizeof(art));
        ref.Width = art.file.Width;
        ref.Height = art.file.Height;
        ref.Count = art.file.Count;
        ref.Data = reinterpret_cast<SHPStruct*>(bytes);
        ref.Loaded = true;
        scene.Check(name, vehicle, at, -1, {.world = true, .shroud = fog, .nativeReference = true,
            .retireBody = &ref, .bodyInk = ink, .bodyFrame = vehicle.bodyFrame,
            .retireDepth = vehicle.bodyDepth, .runs = true});
        Require(!ref.Loaded && !ref.Data, "release frame between live bindings");
    };
    draw("cold registered vehicle SHP", true, false, {54,45});
    Require(totals.shapes == 0 && !totals.rle, "cold frame stayed native");
    draw("odd-length current RLE rows after move, retire before publish", true, true, {52,44}, true);
    Require(totals.rle == 1 && totals.boundRows == 4 && totals.bytes == 22, "new lengths from the live frame");
    draw("restore original row lengths without changing geometry", true, false, {63,49});
    Require(totals.rle == 2 && totals.bytes == 52, "current RLE extent and byte relocation");
    draw("raw replacement cannot inherit RLE rows", false, false, {57,44});
    Require(!totals.raw && totals.rle == 2, "raw request from live draw");
    draw("packed raw replacement with current ink", false, true, {58,46});
    Require(totals.raw == 1 && totals.bytes == 76, "raw relative row geometry");
    vehicle.bodyGradient = ZGRAD_90DEG;
    draw("changed gradient stays native until prepared", true, false, {55,49});
    Require(totals.rle == 2, "changed depth phase not reused");
    draw("new gradient binds to current base Z", true, true, {61,47});
    Require(totals.rle == 3 && totals.boundRows == 16, "native 90 degree depth profile");
    ActorDepthShape depth;
    vehicle.bodyDepth = &depth;
    depth.Fill(9, 1, 71);
    draw("cold offset Z plane excludes a warm gradient", true, false, {52,44});
    Require(!totals.depthPlanes && totals.rle == 3, "separate depth is not a gradient");
    const auto bytes = totals.bytes;
    depth.Fill(6, 0, 0);
    draw("tight current depth after signed offset samples", true, true, {55,49}, true);
    Require(totals.depthPlanes == 1 && totals.bytes == bytes + 22 + 24, "tight Z and current stream");
    vehicle.bodyGradient = ZGRAD_135DEG;
    depth.Fill(9, 2, 255);
    draw("offset signed depth replaces tight depth and ignores gradient", true, false, {63,46});
    Require(totals.depthPlanes == 2 && totals.bytes == bytes + 46 + 30 + 24, "no Z padding in ownership");
    depth.Fill(9, 1, 61);
    draw("left clip relocates both depth and RLE", true, false, {1,45});
    depth.Fill(9, 0, 133);
    draw("warm left clip reads new depth origin", true, true, {1,46});
    Require(totals.depthPlanes == 3, "clipped depth layout reused once");
    vehicle.bodyDepth = nullptr;
    draw("remove per-pixel Z without carrying the prior signed offsets", true, false, {63,46});
    const auto raw = totals.raw;
    draw("raw left clip requests a compact visible width", false, false, {1,45});
    draw("raw left clip skips all padding", false, true, {1,46});
    Require(totals.raw == raw + 1 && totals.depthPlanes == 3, "cropped raw layout is distinct");
    vehicle.body = nullptr;
    vehicle.IsInLimbo = limbo;
    actorCommands.reset();
    std::puts("PASS registered actor sprite rows and sealed frame survive SHP reload, camera and gradient changes");
}
