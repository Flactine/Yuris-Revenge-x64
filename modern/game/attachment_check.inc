// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
static void AttachmentChecks(HouseClass &owner)
{
    {
        AnimTypeClass cloud("AE_CLOUD");
        auto &range = cloud.ParticleRange;
        Check(!range.Minimum && !range.Maximum, "particle spawning has no scatter by default");
        CCINIClass art;
        art.Put_String(cloud.Name(), "SpawnsParticle.RangeMinimum", "-0.5");
        art.Put_String(cloud.Name(), "SpawnsParticle.RangeMaximum", "-0.5");
        range.Read(art, cloud.Name());
        Random2Class random(17), repeat(17);
        bool sections = range.Minimum == -128 && range.Maximum == -128;
        for (int sector = 0; sector < 4; ++sector) {
            const auto point = range.Offset(random, sector, M_PI / 2);
            const auto again = range.Offset(repeat, sector, M_PI / 2);
            const int squared = point.X * point.X + point.Y * point.Y;
            sections = sections && point.X == again.X && point.Y == again.Y &&
                squared >= 126 * 126 && squared <= 129 * 129 &&
                (sector == 0 || sector == 3 ? point.X >= 0 : point.X <= 0) &&
                (sector < 2 ? point.Y <= 0 : point.Y >= 0);
        }
        Check(sections, "negative particle radii fold into reproducible individual angular sectors");
        CCINIClass layer;
        layer.Put_String(cloud.Name(), "SpawnsParticle.RangeMaximum", "1.25");
        range.Read(layer, cloud.Name());
        Check(range.Minimum == -128 && range.Maximum == 320, "particle ranges merge independent cell distances");
        layer.Put_String(cloud.Name(), "SpawnsParticle.RangeMinimum", "2");
        range.Read(layer, cloud.Name());
        Check(range.Minimum == 512 && range.Maximum == 512, "reversed particle ranges cannot undercut the minimum");

        BulletTypeClass shell("AE_SHELL");
        BulletClass shot;
        shot.Class = &shell;
        shot.Velocity.X = 1.;
        shot.Velocity.Y = 0.;
        shell.NoRotate = false;
        const auto facing = shot.Shape_Number();
        Check(shell.AnimLength == 1 && facing >= 0 && facing < 32, "stock projectiles use one frame per facing");
        CCINIClass rules;
        rules.Put_String(shell.Name(), "Inviso", "yes");
        rules.Put_Int(shell.Name(), "AnimLength", 3);
        Check(shell.Read_INI(rules) && shell.AnimLength == 3, "projectile AnimLength loads from rules");
        const auto oldFrame = Frame;
        shell.AnimRate = 2;
        Frame = 5;
        Check(shot.Shape_Number() == facing * 3 + 2, "rotating projectile uses a contiguous strip per facing");
        Frame = 6;
        Check(shot.Shape_Number() == facing * 3, "rotating animation wraps by global frame");
        shell.AnimRate = 0;
        Frame = 7;
        Check(shot.Shape_Number() == facing * 3 + 1, "zero projectile AnimRate safely advances each frame");
        shell.NoRotate = true;
        Check(!shot.Shape_Number(), "AnimLength does not animate a nonrotating sprite");
        shell.NoRotate = false;
        shell.AnimHigh = 8;
        shot.AnimFrame = 6;
        Check(shot.Shape_Number() == 6, "native AnimLow and AnimHigh sequences retain priority");
        Frame = oldFrame;
    }
    {
        // Ares 3.0p1 reads the strip length from the projectile and its
        // animation clock and rotation flag from the selected art section.
        constexpr auto art = "AE_STRIP_ART";
        BulletTypeClass shell("AE_STRIP");
        CCINIClass rules;
        rules.Put_String(shell.Name(), "Image", art);
        rules.Put_String(shell.Name(), "Inviso", "yes"); // No external art required.
        rules.Put_Int(shell.Name(), "AnimLength", 11);
        ArtINI.Put_String(art, "Rotates", "yes");
        ArtINI.Put_Int(art, "AnimRate", 2);
        Check(shell.Read_INI(rules) && !shell.NoRotate && shell.AnimLength == 11 && shell.AnimRate == 2,
            "32-way SHP reads Rotates, AnimRate and AnimLength from distinct INIs");
        BulletClass shot;
        shot.Construct(&shell, nullptr, nullptr, 0, nullptr, 1, false);
        const int oldFrame = Frame;
        bool strips = true;
        for (int i = 0; i < 32; ++i) {
            const double angle = i * (M_PI / 16.);
            shot.Velocity.X = std::cos(angle);
            shot.Velocity.Y = -std::sin(angle);
            for (Frame = 0; Frame <= 44; ++Frame) {
                const int expected = ((i + 20) % 32) * 11 + (Frame / 2) % 11;
                strips &= shot.Shape_Number() == expected && shot.Shape_Number() == expected;
            }
        }
        Check(strips, "32-way SHP covers all 352 frames, repeated draws, rate and wrap");
        // These adjacent slopes straddle a strip boundary with the legacy
        // atan table. The general-purpose DirType rounds the middle one down.
        Frame = 21;
        shot.Velocity.X = -10.;
        shot.Velocity.Y = -32.;
        Check(shot.Shape_Number() == 340, "32-way SHP before Ares facing boundary");
        shot.Velocity.Y = -33.;
        Check(shot.Shape_Number() == 340, "32-way SHP matches Ares facing at velocity -10,-33");
        shot.Velocity.Y = -34.;
        Check(shot.Shape_Number() == 329, "32-way SHP after Ares facing boundary");
        shell.TrajectoryFacing = 2;
        shot.Flow.facingX = 1.;
        Check(shot.Shape_Number() == 230, "32-way SHP keeps explicit stable trajectory facing");
        ArtINI.Put_Int(art, "AnimLow", 8);
        ArtINI.Put_Int(art, "AnimHigh", 22);
        Check(shell.Read_INI(rules) && shell.AnimLow == 8 && shell.AnimHigh == 22,
            "projectile animation bounds load from the art section");
        shot.Construct(&shell, nullptr, nullptr, 0, nullptr, 1, false);
        Check(shot.Shape_Number() == 0 && shot.AnimRate == 2,
            "projectiles with AnimLow start at frame zero before the loop");
        shot.AnimFrame = 22;
        Frame = 100;
        Check(shot.Shape_Number() == 22, "AnimHigh is inclusive and independent of global phase");
        shell.AnimHigh = 0;
        shot.AnimFrame = 8;
        Check(shot.Shape_Number() == 8, "AnimLow alone also selects the per-projectile frame");
        ArtINI.Clear(art);
        Frame = oldFrame;
    }
    VehicleOrder type("AE_HOST");
    WarheadTypeClass wh("AE_TEST");
    CCINIClass ini;
    ini.Put_Int(wh.Name(), "AttachEffect.Duration", 2);
    ini.Put_String(wh.Name(), "AttachEffect.FirepowerMultiplier", "150%");
    ini.Put_String(wh.Name(), "AttachEffect.ROFMultiplier", "50%");
    ini.Put_String(wh.Name(), "AttachEffect.Cloakable", "yes");
    ini.Put_String(wh.Name(), "AttachEffect.DiscardOnEntry", "yes");
    Check(wh.Read_INI(ini) && wh.Effect.Duration == 2, "attached effect duration read");
    Product unit(type, owner, RTTI_UNIT);
    unit.IsActive = true;
    unit.Strength = 50;
    unit.IsInLimbo = false;
    auto &fx = unit.Effects;
    fx.Apply(unit, wh);
    fx.Tick(unit);
    fx.Apply(unit, wh);
    fx.Tick(unit);
    Check(fx.Firepower == 1.5 && fx.ROF == 0.5 && fx.Cloak, "reapplication refreshes without stacking");
    fx.Tick(unit);
    Check(!fx.Head && fx.Firepower == 1 && fx.ROF == 1 && !fx.Cloak, "expiration clears derived modifiers");
    wh.Effect.Cumulative = true;
    fx.Apply(unit, wh);
    fx.Apply(unit, wh);
    Check(fx.Firepower == 2.25 && fx.ROF == 0.25, "cumulative independent multipliers");
    IStream *stream = nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) {
        LARGE_INTEGER start{};
        auto copy = fx;
        Check(SUCCEEDED(fx.Save(stream)) && SUCCEEDED(stream->Seek(start, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(copy.Load(stream)) && copy.Head && copy.Head != fx.Head &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&wh), &wh)) &&
            SUCCEEDED(Swizzler.Reset()), "restored effects own separate nodes and resolve source identities");
        Swizzler.Discard();
        copy.Expired(&wh);
        Check(!copy.Head && copy.Firepower == 1 && fx.Firepower == 2.25, "detaching a restored source only invalidates its host");
        copy.Clear();
        ULARGE_INTEGER length{};
        LARGE_INTEGER end{};
        end.QuadPart = -1;
        Check(SUCCEEDED(stream->Seek(end, STREAM_SEEK_END, &length)) &&
            SUCCEEDED(stream->SetSize(length)) && SUCCEEDED(stream->Seek(start, STREAM_SEEK_SET, nullptr)) &&
            FAILED(copy.Load(stream)) && !copy.Head && copy.Firepower == 1 && SUCCEEDED(Swizzler.Reset()),
            "truncated effect chain leaves neither partial nodes nor pending swizzles");
        stream->Release();
    } else Check(false, "allocate effect stream");
    fx.Hide(true);
    Check(!fx.Head && !fx.Cloak, "discard on entry drops all stacks");
    type.Effect.Duration = 1;
    type.Effect.InitialDelay = 1;
    type.Effect.Delay = 2;
    type.Effect.Armor = 2;
    fx.Tick(unit);
    Check(fx.Armor == 1, "intrinsic effect waits on first activation");
    fx.Tick(unit);
    Check(fx.Armor == 2, "intrinsic effect takes effect after initial delay");
    fx.Tick(unit);
    fx.Tick(unit);
    Check(fx.Armor == 1, "intrinsic effect waits between cycles");
    fx.Tick(unit);
    Check(fx.Armor == 2, "intrinsic effect restarts");
    fx.Clear();

    TEventClass event;
    CDTimerClass<FrameTimerClass> timer(0);
    bool tripped = false;
    event.Event = TEventType(62);
    unit.EMPLockRemaining = 10;
    Check(event(event.Event, &owner, &unit, timer, tripped, nullptr) &&
        !event(TEventType(64), &owner, &unit, timer, tripped, nullptr), "EMP onset ignores a different event");
    unit.EMPLockRemaining = 0;
    Check(!event(event.Event, &owner, &unit, timer, tripped, nullptr), "EMP onset cannot fire after recovery");
    event.Event = TEventType(64);
    Check(event(event.Event, &owner, &unit, timer, tripped, nullptr), "EMP recovery requires unlocked target");
    unit.IsInLimbo = true;

    ini.Put_String("MouseCursors", "TestCursor", "3,2,4,7,2,Center,Bottom");
    ini.Put_String("TEST", "Cursor.Attack", "TestCursor");
    AresCursor cursor{};
    cursor.ReadKey(ini, "TEST", "Cursor.Attack");
    Check(cursor.Fits(9, true) && !cursor.Fits(8, true) && cursor.X == 12345 &&
        cursor.Y == 54321 && !cursor.Fits(4, false), "cursor checks both sprite ranges and hotspot");
    ini.Put_String("MouseCursors", "Default", "44");
    ini.Put_String("MouseCursors", "Move", "21,3,1,100,2");
    ini.Put_String("MouseCursors", "OnlyMap", "50");
    ini.Put_String("MouseCursors", "Broken", "1,0");
    ini.Put_String(type.Name(), "Cursor.Move", "TestCursor");
    ini.Put_String(type.Name(), "Cursor.NoMove", "OnlyMap");
    ini.Put_String(type.Name(), "Cursor.Deploy", "GIDeploy");
    ini.Put_String(type.Name(), "Cursor.NoDeploy", "Broken");
    ini.Put_String(type.Name(), "Cursor.Enter", "Move");
    ini.Put_String(type.Name(), "Cursor.NoEnter", "NoEnter");
    ini.Put_String(type.Name(), "Cursor.Spy", "IvanBomb");
    AresNamedCursor::ReadAll(*Rule, ini);
    auto &actions = type.Cursors;
    actions.Read(ini, type.Name(), false);
    auto shape = [](AresCursorRef ref) -> AresCursor const & { return ref; };
    Check(AresNamedCursor::At(0).Frame == 0 && Rule->EngineerDamageCursor.Frame == 299 &&
        Rule->TakeVehicle.Frame == 89 && AresNamedCursor::At(AresNamedCursor::InfantryHeal).Frame == 355 &&
        shape(actions.Deploy).Frame == 239 && !actions.NoDeploy.Id && !actions.Spy.Id,
        "built-in cursors, protected Default, invalid count and building-only infiltration");
    Check(shape(actions.Move) == cursor && shape(actions.Enter).Frame == 21 &&
        shape(actions.NoEnter).Frame == 99 && shape(actions.NoMove).Fits(51, false) &&
        !shape(actions.NoMove).Fits(51, true) && !shape(actions.Enter).Fits(101, true),
        "cursor references resolve stock overrides and disable unavailable minimap frames");
    AresActionCursors building{};
    building.Read(ini, type.Name(), true);
    CCINIClass overlay;
    overlay.Put_String("MouseCursors", "TestCursor", "10,1,0,8");
    AresNamedCursor::ReadAll(*Rule, overlay);
    Check(shape(building.Spy).Frame == 204 && shape(actions.Move).Frame == 10 &&
        shape(actions.Move).Fits(11, true) && shape(actions.Enter).Frame == 21,
        "map cursor replacement updates existing references and preserves unrelated definitions");
    Check(AresIvan::Icon(13, true, 0, 0, 1) == 12 && AresIvan::Icon(13, false, 12, 0, 12) == 11 &&
        AresIvan::Icon(4, false, 4, 1, 3) == 3 && !AresIvan::Icon(1, false, 0, 1, 1),
        "short timers and odd frame sets never overrun the indicator");
    WeaponTypeClass tool("TEST");
    ini.Put_String("TEST", "Cursor.AttackOutOfRange", "Detonate");
    tool.AttackCursor.ReadKey(ini, "TEST", "Cursor.Attack");
    tool.DistantCursor.ReadKey(ini, "TEST", "Cursor.AttackOutOfRange");
    Check(shape(tool.AttackCursor).Frame == 10 && shape(tool.DistantCursor).Frame == 299,
        "weapon cursors use separate near and distant references");
    ini.Put_String("TEST", "IvanBomb.DeathBomb", "yes");
    ini.Put_String("TEST", "IvanBomb.Detachable", "no");
    ini.Put_String("TEST", "IvanBomb.DetonateOnSell", "no");
    ini.Put_String("TEST", "IvanBomb.CanDetonateDeathBomb", "yes");
    tool.Ivan.Read(ini, "TEST");
    BombClass indicator;
    indicator.OwnerHouse = &owner;
    indicator.SourceWeapon = &tool;
    indicator.DeathBomb = tool.Ivan.Death;
    Check(indicator.Manual() && !indicator.Detachable() && !tool.Ivan.AlliedDeath,
        "weapon options keep allied mode and manual control independent");
    indicator.Sell();
    Check(indicator.Harmless && !indicator.Manual(), "sale disarms a non-triggering indicator");
}
