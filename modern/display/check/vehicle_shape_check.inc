// SPDX-License-Identifier: GPL-3.0-or-later
// Include inside unit_hud_check.cpp's namespace, after Require. The parent
// translation unit includes drive.h and shapeset.h outside the namespace.
int CheckVehicleShape()
{
    Require(!GameActive && Rule && Scen && PlayerPtr,
        "vehicle shape check uses the initialized offline HUD environment");
    struct Image final : ShapeSet {
        explicit Image(short frames) { Flags = 0; Width = Height = 1; Count = frames; }
    } full(128), shortImage(8), empty(0);
    struct Art final : UnitTypeClass {
        explicit Art(const char* name) : UnitTypeClass(name) {}
        const ShapeSet* image{};
        const void* Get_Image_Data() const override { return image; }
    } native("SHAPE_NATIVE"), alternate("SHAPE_ALTERNATE");
    struct Motion final : DriveLocomotionClass {
        bool moving{};
        int queries{};
        boolean STDMETHODCALLTYPE Is_Moving() override { ++queries; return moving; }
    };
    struct Vehicle final : UnitClass {
        Vehicle() : UnitClass(nullptr, nullptr) {}
        const ShapeSet* image{};
        mutable const ShapeSet* drawn{};
        mutable int frame{-1}, calls{};
        int height{};
        bool disguised{};
        mutable int heights{};
        int Get_Height_AGL() const override { ++heights; return height; }
        bool IsDisguised() const override { return disguised; }
        const void* Get_Image_Data() const override { return image; }
        bool IsClearlyVisibleTo(HouseClass*) const override { return true; }
        ZGradientType Get_Z_Gradient() const override { return ZGRAD_GROUND; }
        void Draw_Object(const ShapeSet* shape, int number, const Point2D&, const Rect&,
            Dir256, int, int, ZGradientType, bool, int, unsigned short,
            const ShapeSet*, int, Point2D, ShapeFlags_Type) const override
        {
            drawn = shape;
            frame = number;
            ++calls;
        }
    } vehicle;
    // Take the same COM ownership path as the existing voxel fixtures.
    // No locomotor activation, movement simulation or theater asset is needed.
    auto* motion = new Motion;
    vehicle.Locomotion = static_cast<ILocomotion*>(motion);
    vehicle.Class = &native;
    vehicle.image = &full;
    vehicle.IsInLimbo = false;
    vehicle.IsOccupyingCell = true;
    vehicle.DeathCounter = -1;
    const auto configure = [](Art& art) {
        art.Facings = 1;
        art.IsTurretEquipped = false;
        art.TooBigToFitUnderBridge = false;
        art.AirRate = art.IdleRate = 0;
        art.StartWalkFrame = 10; art.WalkFrames = 5;
        art.StartStandFrame = 30; art.StandingFrames = 3;
        art.StartFiringFrame = 20; art.FiringFrames = 4;
        art.StartDeathFrame = 40; art.DeathFrames = 3; art.DeathFrameRate = 2;
    };
    configure(native);
    configure(alternate);
    alternate.image = &full;
    const auto draw = [&](Art& art, const ShapeSet* image, int frame, const char* message) {
        const int before = vehicle.calls;
        vehicle.UnitClass::Unit_Draw_Shape({32, 28}, Window, 1000, 0, &art);
        Require(vehicle.calls == before + 1 && vehicle.drawn == image && vehicle.frame == frame, message);
    };
    vehicle.FiringSyncDelay = 6;
    draw(native, &full, 23, "native SHP firing frame reaches the real Draw_Object dispatch");
    vehicle.FiringSyncDelay = 20;
    draw(native, &full, 23, "a long firing delay cannot cross into the next direction");
    Require(motion->queries == 0, "firing never queries the locomotor");
    vehicle.FiringSyncDelay = -1;
    vehicle.TotalFramesWalked = 7;
    motion->moving = true;
    draw(native, &full, 12, "native SHP walking frame wraps by WalkFrames");
    Require(motion->queries == 1, "walking samples the locomotor once");
    const int replayFrame = vehicle.frame;
    motion->moving = false;
    draw(native, &full, 30, "native SHP standing frame while occupying a cell");
    vehicle.IsOccupyingCell = false;
    draw(native, &full, 30, "stationary off-cell vehicle keeps the x64 standing frame");
    native.FiringFrames = 0;
    vehicle.FiringSyncDelay = 5;
    draw(native, &full, 30, "missing firing banks retain the current standing sequence");
    native.FiringFrames = 4;
    vehicle.FiringSyncDelay = -1;
    vehicle.IsOccupyingCell = true;
    native.StandingFrames = 0;
    draw(native, &full, 10, "native SHP standing without stand frames uses the walk start");
    native.StandingFrames = 3;
    vehicle.PrimaryFacing.Set(DirType(0));
    native.Facings = FACING_COUNT;
    draw(native, &full, 33, "eight-facing native body adds the forty-five degree offset");
    vehicle.disguised = true;
    draw(native, &full, 33, "a clearly visible unit keeps its own facing despite disguise");
    vehicle.disguised = false;
    native.Facings = 16;
    draw(native, &full, 36, "sixteen-facing body selects the second bank for north");
    native.Facings = 32;
    draw(native, &full, 42, "thirty-two-facing body selects the fourth bank for north");
    native.Facings = 1;
    native.AirRate = 1;
    vehicle.height = 120;
    vehicle.heights = 0;
    draw(native, &full, 12, "air rate animates a hovering vehicle");
    vehicle.height = 0;
    draw(native, &full, 30, "landing ends the air cycle");
    native.IdleRate = 1;
    draw(native, &full, 12, "native SHP idle animation uses the walking frame sequence");
    native.IdleRate = 0;
    vehicle.DeathCounter = 20;
    draw(native, &full, 42, "native SHP death animation clamps to its last frame");
    Require(vehicle.heights == 2, "idle and death do not sample height");
    native.AirRate = 0;
    vehicle.DeathCounter = -1;
    motion->moving = true;
    native.WalkFrames = 0;
    draw(native, &full, 30, "native SHP zero walk frames falls back to the stand start");
    native.WalkFrames = 5;

    vehicle.FiringSyncDelay = 6;
    draw(alternate, &full, 23, "alternate art selects its own material through Unit_Draw_Shape");
    alternate.image = &shortImage;
    draw(alternate, &shortImage, 0, "alternate material replacement clamps an out-of-range firing frame");
    vehicle.image = &shortImage;
    // A native override still passes its original index to Draw_Object and extension hooks.
    draw(native, &shortImage, 23, "same-type image keeps the native dispatch frame");
    vehicle.image = &full;
    draw(native, &full, 23, "restored native material does not retain the previous fallback frame");
    vehicle.image = &empty;
    const int beforeEmpty = vehicle.calls;
    vehicle.UnitClass::Unit_Draw_Shape({32, 28}, Window, 1000, 0, &native);
    Require(vehicle.calls == beforeEmpty, "empty SHP material makes no Draw_Object call");
    vehicle.Class = nullptr;
    vehicle.Locomotion = nullptr;
    std::puts("PASS real non-turret vehicle SHP firing, walking, standing, idle, death and material replacement frame selection.");
    return replayFrame;
}

// Use the same reference for both generations. Its index and advertised
// frame count stay constant while the backing image and its encoding change.
void CheckVehicleArt(Scene& scene, HudFoot<UnitClass>& vehicle)
{
    SHPReference ref("YR_VEHICLE_SHAPE_FIXTURE.SHP");
    vehicle.body = reinterpret_cast<const ShapeSet*>(&ref);
    const auto submit = [&](bool rle, unsigned char ink) {
        Shapes shape(rle);
        auto& header = shape.extra[vehicle.bodyFrame - 1];
        header.Left = rle ? 2 : 4;
        shape.data[vehicle.bodyFrame][0][rle ? 2 : 0] = ink;
        auto* bytes = new char[sizeof(shape)];
        std::memcpy(bytes, &shape, sizeof(shape));
        ref.Width = shape.file.Width;
        ref.Height = shape.file.Height;
        ref.Count = shape.file.Count;
        ref.Data = reinterpret_cast<SHPStruct*>(bytes);
        ref.Loaded = true;
        scene.Check(rle ? "vehicle body RLE retired" : "vehicle body raw replacement",
            vehicle, {58, 46}, -1, {.world = true, .retireBody = &ref, .bodyInk = ink, .bodyFrame = vehicle.bodyFrame});
    };
    submit(true, 1 + vehicle.bodyFrame);
    submit(false, 63);
    vehicle.body = nullptr;
}
