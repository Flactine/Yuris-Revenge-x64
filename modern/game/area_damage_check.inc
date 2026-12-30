// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/cell_spread.h"
#include "game/extensions/burst_guard.h"
#include "terrain_refresh_check.inc"
#include "combat.h"
#include "isotype.h"

// Run with an empty center cell on the sparse map below.
static void MissionFixChecks(RulesClass& rules, CellClass& center, WarheadTypeClass& wh, HouseClass& owner)
{
    Check(rules.FixDestroyableCliffs && rules.FixCratesOnLoad, "both mission fixes default to Ares behavior");
    auto cellRoundTrip = [&](int overlay, bool keep) {
        CellClass saved, restored;
        saved.CellID = Cell(1, 0);
        saved.Overlay = static_cast<OverlayType>(overlay);
        saved.OverlayData = 7;
        saved.Passability = PASSABLE_CRUSH;
        auto* previous = Map.Array[1];
        Map.Array[1] = nullptr;
        IStream* stream = nullptr;
        const bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
            SUCCEEDED(saved.Save(stream, FALSE)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(restored.Load(stream)) && SUCCEEDED(Swizzler.Reset()) && Map.Array[1] == &restored &&
            restored.Passability == saved.Passability &&
            restored.Overlay == (keep ? saved.Overlay : OVERLAY_NONE) && restored.OverlayData == (keep ? 7 : 0);
        Map.Array[1] = previous;
        if (stream) stream->Release();
        if (!ok) Swizzler.Discard();
        return ok;
    };
    CCINIClass base, mission, overrideLayer;
    base.Put_String("General", "Ares.FixDestroyableCliffs", "no");
    rules.General(base);
    Check(!rules.FixDestroyableCliffs && rules.FixCratesOnLoad && cellRoundTrip(0xb3, true) &&
        cellRoundTrip(0xf2, true), "disabling ordinary cliff hits preserves both saved crate overlays and contents");

    const auto oldTile = center.ITType;
    const auto oldChance = rules.CollapseChance;
    const auto oldRandom = Scen->RandomNumber;
    center.ITType = IsometricTileTypeClass::DestroyableCliffs;
    rules.CollapseChance = 0; // exercise the roll without loading theater artwork
    auto expected = oldRandom;
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(center.Is_Tile_Destroyable_Cliff() && Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
        "vanilla ordinary hit skips the collapse roll entirely");
    mission.Put_String("General", "Ares.FixCratesOnLoad", "no");
    rules.General(mission);
    Check(!rules.FixDestroyableCliffs && !rules.FixCratesOnLoad && cellRoundTrip(0xb3, false) &&
        cellRoundTrip(0xf2, false) && cellRoundTrip(0xb4, true), "legacy load clears only original crate IDs and retains the earlier cliff rule");
    // The shared fixture references pad aircraft and other types outside
    // this stream. Round-trip a self-contained rules image with both layers.
    RulesClass savedRules, restored;
    Check(!savedRules.UpdatePassengers && !savedRules.UpdateOccupiers && !savedRules.UpdateParasites,
        "hidden updates default off");
    Check(!savedRules.ExtendedScatterAction,"traffic yielding defaults off");
    Check(savedRules.FixTransparencyBlitters && !savedRules.ReloadInTransport && savedRules.BalloonHoverPathingFix<0,
        "Phobos defaults keep transparency corrected, passenger reload and native hover routing off");
    base.Put_String("General","FixTransparencyBlitters","no");
    base.Put_String("General","ReloadInTransport","yes");
    base.Put_String("General","BalloonHoverPathingFix","yes");
    mission.Put_String("General","BalloonHoverPathingFix","no");
    base.Put_String("General","ExtendedScatterAction","yes");
    mission.Put_String("General","ExtendedScatterAction","no");
    base.Put_String("General","UpdateInLimbo.Occupier","yes");
    base.Put_String("General","UpdateInLimbo.NormalPassenger","yes");
    mission.Put_String("General","UpdateInLimbo.Occupier","no");
    mission.Put_String("General","UpdateInLimbo.Parasite","true");
    savedRules.General(base);
    Check(savedRules.ExtendedScatterAction,"general enables traffic yielding");
    Check(savedRules.UpdatePassengers && savedRules.UpdateOccupiers && !savedRules.UpdateParasites,
        "occupier, passenger and launch scheduling are independent");
    savedRules.General(mission);
    IStream* stream = nullptr;
    const bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(savedRules.Save(stream)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(restored.Load(stream)) && SUCCEEDED(Swizzler.Reset());
    Check(loaded && !restored.ExtendedScatterAction,"map override of traffic yielding round-trips");
    Check(loaded && !restored.FixTransparencyBlitters && restored.ReloadInTransport && restored.BalloonHoverPathingFix==0,
        "map hover opt-out and inherited transparency and reload rules round-trip");
    Check(loaded && !restored.UpdateOccupiers && restored.UpdatePassengers && restored.UpdateParasites,
        "hidden update rules retain layered overrides across save and restore");
    Check(loaded && !restored.FixCratesOnLoad && !restored.FixDestroyableCliffs,
        "saved mission compatibility settings override fresh rules before map load");
    if (stream) stream->Release();
    if (!loaded) Swizzler.Discard();
    overrideLayer.Put_String("General", "Ares.FixDestroyableCliffs", "yes");
    rules.General(overrideLayer);
    expected(0, 99);
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(rules.FixDestroyableCliffs && !rules.FixCratesOnLoad &&
        Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
        "map can restore the ordinary cliff roll without enabling crate persistence");
    Scen->RandomNumber = oldRandom;
    rules.CollapseChance = oldChance;
    center.ITType = oldTile;
    rules.FixCratesOnLoad = true;
}

// Use the existing sparse map fixture. Only the first two cells of the
// diamond exist so the production iterator stops before the second row.
static void ObserverShroudChecks(HouseClass& local)
{
    const auto oldRect = Map.PlayRect;
    const auto oldX = Map.IterX, oldY = Map.IterY, oldColumn = Map.IterColumn;
    auto* oldIter = Map.IterCell;
    const auto oldObserver = Session.MultiplayerObserver;
    const int oldMode = Game::ObserverMode;
    const bool oldDefeat = local.IsDefeated;
    auto* oldPlayer = PlayerPtr;
    auto* oldTactical = TacticalMap;
    constexpr int first = 1 + 2 * MAP_CELL_W, second = 2 + MAP_CELL_W;
    auto* oldFirst = Map.Array[first];
    auto* oldSecond = Map.Array[second];
    Map.PlayRect = Rect(0, 0, 2, 2);
    PlayerPtr = &local;
    {
        Tactical view;
        SpawnCellShadowChecks(view);
        CellClass tile, neighbor;
        tile.CellID = Cell(1, 2);
        neighbor.CellID = Cell(2, 1);
        Map.Array[first] = &tile;
        Map.Array[second] = &neighbor;
        neighbor.IsMapped = neighbor.IsVisible = true;
        auto mark = [&] {
            tile.IsMapped = tile.IsVisible = tile.IsFogMapped = tile.IsFogVisible = true;
            tile.IsToShroud = true;
            tile.ShadowFrame = 99;
            tile.VisibilityChanged = false;
            ShroudChanges::state.Invalidate();
        };
        auto revealed = [&] {
            return tile.IsMapped && tile.IsVisible && tile.IsFogMapped && tile.IsFogVisible;
        };
        local.IsDefeated = true;
        Session.MultiplayerObserver = true;
        Game::ObserverMode = 0;
        mark();
        Map.FUN_00578100();
        Check(revealed() && tile.IsToShroud && tile.VisibilityChanged &&
            tile.ShadowFrame == view.Cell_Shadow(tile.CellID, false),
            "defeat observer ignores gap marks but still recomputes shadow frames");
        Session.MultiplayerObserver = false;
        Game::ObserverMode = 1;
        Map.FUN_00578100();
        Check(revealed(), "restored observer mode preserves revealed cells on the next tick");
        Game::ObserverMode = 0;
        Map.FUN_00578100();
        Check(!tile.IsToShroud && !tile.IsMapped && !tile.IsVisible && !tile.IsFogMapped && !tile.IsFogVisible,
            "leaving observation consumes pending shroud normally");
        mark();
        local.IsDefeated = false;
        Session.MultiplayerObserver = true;
        Map.FUN_00578100();
        Check(!tile.IsMapped && !tile.IsToShroud, "a live player still processes gap marks");
        // A mismatched entry makes the incremental index fall back to the original iterator.
        mark();
        local.IsDefeated = true;
        neighbor.CellID = Cell(2, 3);
        Map.FUN_00578100();
        Check(!ShroudChanges::state.ready && revealed() && tile.VisibilityChanged,
            "observer shroud protection also covers the fallback sweep");
        Map.Array[first] = oldFirst;
        Map.Array[second] = oldSecond;
    }
    ShroudChanges::state.Invalidate();
    TacticalMap = oldTactical;
    Map.PlayRect = oldRect;
    Map.IterX = oldX;
    Map.IterY = oldY;
    Map.IterColumn = oldColumn;
    Map.IterCell = oldIter;
    PlayerPtr = oldPlayer;
    local.IsDefeated = oldDefeat;
    Session.MultiplayerObserver = oldObserver;
    Game::ObserverMode = oldMode;
}

static void AreaChecks(RulesClass& rules)
{
    using namespace AreaDamage;
    auto validate = [](Cell center, int range, int first) {
        std::vector<unsigned char> seen(MAP_CELL_TOTAL);
        Cells cells(center, range, first);
        Cell point;
        int previous = first;
        while (cells.Next(point)) {
            if (unsigned(point.X) >= MAP_CELL_W || unsigned(point.Y) >= MAP_CELL_H) return false;
            if (seen[point.X + point.Y * MAP_CELL_W]++) return false;
            int x = abs(point.X - center.X), y = abs(point.Y - center.Y);
            int r = (std::max)(x, y) + (std::min)(x, y) / 2;
            if (r < previous || r > range) return false;
            previous = r;
        }
        for (int y = 0; y < MAP_CELL_H; ++y) for (int x = 0; x < MAP_CELL_W; ++x) {
            int a = abs(x - center.X), b = abs(y - center.Y);
            int r = (std::max)(a, b) + (std::min)(a, b) / 2;
            if (seen[x + y * MAP_CELL_W] != (r >= first && r <= range)) return false;
        }
        return true;
    };
    Check(validate(Cell(90, 90), 0, 0) && validate(Cell(90, 90), 10, 0) && validate(Cell(90, 90), 11, 0),
        "spread covers each native ring once including the missing ring 11 offsets");
    Check(validate(Cell(64, 64), 12, 0) && validate(Cell(64, 64), 40, 1),
        "spread extends beyond the table and shrapnel skips the origin");
    Check(validate(Cell(0, 0), 32, 0) && validate(Cell(511, 191), 101, 0) &&
        validate(Cell(MAP_CELL_W-1, MAP_CELL_H-1), 20000, 0), "map edges do not wrap and huge spread covers the map exactly once");

    HouseTypeClass country("AREA_COUNTRY");
    HouseClass owner(&country), enemy(&country), ally(&country);
    ++ScenarioInit;
    owner.Make_Ally(&ally, false);
    --ScenarioInit;
    VehicleOrder type("AREA_UNIT");
    type.MaxStrength = 200;
    Product a(type, owner, RTTI_UNIT), b(type, enemy, RTTI_UNIT);
    Hits hits;
    hits.Add(&a, 3, 2);
    hits.Add(&b, 7, 2);
    hits.Add(&a, 3, 2);
    hits.Add(&a, 1, 2);
    hits.Add(&a, 3, 2);
    Check(hits.Count() == 4 && hits[0].Target == &a && hits[1].Target == &b &&
        !hits[2].Target && hits[3].Distance == 1, "MaxAffect keeps nearest hits and resolves ties by encounter order");
    Hits single;
    single.Add(&a, 10, 1);
    single.Add(&a, 2, 1);
    single.Add(&b, 1, 0);
    Check(single.Count() == 2 && !single[0].Target && single[1].Distance == 2, "single and zero hit caps");
    {
        Product victim(type,enemy,RTTI_UNIT);
        victim.IsInLimbo=false;
        victim.IsActive=true;
        victim.Strength=100;
        using namespace GameExtensions::Obs;
        const BurstTarget burst(&victim);
        Check(burst.Live() && BurstTarget(nullptr).Live(),"mount accepts a live target and cell orders");
        victim.House=&owner;
        Check(!burst.Live(),"a synchronous capture terminates the extra weapon burst");
        victim.House=&enemy;
        victim.Strength=0;
        Check(!burst.Live(),"a lethal first barrel suppresses paired and delayed mount rounds");
        victim.Strength=1;
        victim.IsInLimbo=true;
        Check(!burst.Live(),"a hidden target cannot continue a mount burst");
        Check(!ShotReceipt(false,false,47,13) && ShotReceipt(true,false,47,13)==48 &&
            ShotReceipt(false,true,47,13)==14 && ShotReceipt(true,false,INT_MAX,0)==INT_MAX,
            "spawner cooldown requires assignment and ordinary shots use native delay without overflow");
    }
    Hits sling;
    sling.Add(&a,2,1,true,7);
    sling.Add(&b,1,1);
    sling.Add(&a,2,1,true,7);
    Check(sling.Count()==2 && sling[0].Target==&a && sling[0].carrier==7 &&
        sling[1].Target==&b && sling[1].carrier==-1 && sling.LastCurtain(&a,0),
        "sling index supplement preserves carrier hit order and curtain while deduplicating the same external payload");
    // Whole-hull expansion bypasses the weapon cap. It must not bypass
    // pulse ownership, even if the original MaxAffect was one.
    Hits expanded;
    expanded.Add(&a,32,-1,true);
    expanded.Add(&a,16,-1,true);
    Check(expanded.Count()==2 && expanded.FirstPulse(expanded[0]) &&
        !expanded.FirstPulse(expanded[1]) && !expanded.LastCurtain(&a,0) && expanded.LastCurtain(&a,1),
        "E8 full hull retains per-cell hits, one pulse and last-cell curtain");
    Hits delayed;
    delayed.Add(&a,20,1,true,7,123);
    delayed.Add(&a,8,1,true,8,456);
    Check(!delayed[0].LiveTarget() && delayed[1].LiveTarget()==&a && delayed[1].carrier==8 &&
        delayed[1].carrierRegistration==456 && delayed.LastCurtain(&a,1),
        "E8 replaced sling hit retains the winning carrier identity");
    Hits unlimited;
    for (int i = 0; i < 80; ++i) unlimited.Add(&a, i, -1);
    Check(unlimited.Count() == 80 && unlimited[79].Distance == 79, "unlimited hits preserve encounter order across inline storage");

    WarheadTypeClass wh("AREA_WH");
    CCINIClass ini;
    ini.Put_String(wh.Name(), "AffectsAllies", "no");
    ini.Put_String(wh.Name(), "PreventScatter", "yes");
    ini.Put_String(wh.Name(), "Malicious", "no");
    ini.Put_String(wh.Name(), "UnitLost.Suppress", "yes");
    ini.Put_String(wh.Name(), "AllowZeroDamage", "yes");
    ini.Put_Int(wh.Name(), "CellSpread.MaxAffect", 1);
    ini.Put_Int(wh.Name(), "CellSpread", 13);
    ini.Put_Int(wh.Name(), "DisableWeapons.Duration", 12);
    ini.Put_Int(wh.Name(), "Sonar.Duration", 5);
    ini.Put_Int(wh.Name(), "Flash.Duration", 7);
    ini.Put_String("General", "DamageAirConsiderBridges", "yes");
    const auto oldBridge = rules.DamageAirConsiderBridges;
    rules.General(ini);
    Check(wh.Read_INI(ini) && !wh.Affects_House(&owner, &owner) && !wh.Affects_House(&owner, &ally) &&
        wh.Affects_House(&owner, &enemy) && wh.Affects_House(nullptr, &owner) && wh.MaxAffect == 1 &&
        wh.SpreadFactor == 13 && !wh.Malicious && wh.PreventScatter && wh.SuppressUnitLost,
        "area rules inherit ally filtering for the owner without blocking neutral sources");
    Check(rules.DamageAirConsiderBridges && wh.Affects_Air(BRIDGE_LEPTON_HEIGHT, true, false) &&
        !wh.Affects_Air(BRIDGE_LEPTON_HEIGHT, true, true) && wh.Affects_Air(BRIDGE_LEPTON_HEIGHT + 1, true, true),
        "air threshold is strict and bridge relative only when requested");
    rules.DamageAirConsiderBridges = oldBridge;
    // Invoke the real explosion path on a sparse test map. An edge column
    // catches accidental flattening of (-1, 1) into the last cell of row 0.
    const int oldSize = Map.Array.Length();
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
    for (int i = oldSize; i < MAP_CELL_TOTAL; ++i) Map.Array[i] = nullptr;
    auto* oldCenter = Map.Array[0];
    auto* oldFar = Map.Array[12];
    CellClass center, farTile;
    center.CellID = Cell(0, 0);
    farTile.CellID = Cell(12, 0);
    Map.Array[0] = &center;
    Map.Array[12] = &farTile;
    TerrainRefreshChecks(rules, owner);
    ObserverShroudChecks(owner);
    NativeSaveStateCheck::Playfield(Check, a, b);
    MissionFixChecks(rules, center, wh, owner);
    {
        AnimTypeClass aura("AE_AURA");
        aura.End = aura.LoopEnd = 16;
        aura.Damage = 10;
        aura.DamageDelay = 1;
        aura.Layer = LAYER_GROUND;
        aura.Warhead = &wh;
        WarheadTypeClass buff("AE_APPLY");
        buff.Effect.Animation = &aura;
        buff.Effect.Duration = -1;
        Product host(type, owner, RTTI_UNIT), friendUnit(type, ally, RTTI_UNIT);
        host.IsInLimbo = friendUnit.IsInLimbo = b.IsInLimbo = false;
        host.IsActive = friendUnit.IsActive = b.IsActive = true;
        host.IsDown = friendUnit.IsDown = b.IsDown = true;
        host.Strength = friendUnit.Strength = b.Strength = 200;
        host.Position = friendUnit.Position = b.Position = Coord(center.CellID);
        center.OccupierPtr = &host;
        host.Next = &friendUnit;
        friendUnit.Next = &b;
        wh.SpreadFactor = 3;
        wh.PercentAtMax = 1;
        const int count = Anims.Count();
        const int layerCount = Map.Layer[LAYER_GROUND].Count();
        host.Effects.Apply(host, buff);
        AnimClass *anim = Anims.Count() == count + 1 ? Anims[count] : nullptr;
        Check(anim && anim->Owner == &owner && anim->OwnerObject == &host, "AE animation belongs to its host");
        Check(anim && (!anim->IsInLimbo || anim->Layer == LAYER_NONE),
            "an attached animation awaiting map entry has no layer registration");
        if (anim) {
            auto tick = [&]() {
                anim->SkipProcessOnce = false;
                anim->Animation.Set_Rate(0);
                anim->Animation.Just_Set_Rate(1);
                anim->AI();
            };
            tick();
            Check(host.Strength == 200 && friendUnit.Strength == 200 && b.Strength == 190,
                "AE animation warhead spares host and allies but damages enemies");
            host.Set_Owner(&enemy);
            Check(aura.End==16 && aura.LoopEnd==16 && anim->Type==&aura,
                "non-mobile product owner transfer preserves adjacent animation state");
            Check(anim->Owner == &enemy, "AE animation changes owner before the next tick");
            tick();
            Check(host.Strength == 200 && friendUnit.Strength == 190 && b.Strength == 190,
                "AE animation uses current alliances after ownership transfer");
            host.Set_Owner(&owner);
            anim->Owner = nullptr;
            tick();
            Check(host.Strength == 190 && friendUnit.Strength == 180 && b.Strength == 180,
                "AE animation control reproduces unfiltered damage with no source house");
        }
        center.OccupierPtr = host.Next = friendUnit.Next = nullptr;
        host.Effects.Hide(true);
        Check(anim && !anim->IsActive && !anim->OwnerObject, "AE animation is removed on transport entry");
        if (anim && ObjectsToDelete.Delete(anim)) delete anim;
        host.Set_Owner(&enemy);
        host.Effects.Tick(host);
        Check(Anims.Count() == count + 1 && Anims[count]->Owner == &enemy,
            "AE animation recreated after transport uses the new house");
        host.Set_Owner(&owner);
        anim = Anims.Count() == count + 1 ? Anims[count] : nullptr;
        host.Effects.Hide(true);
        if (anim && ObjectsToDelete.Delete(anim)) delete anim;
        host.Effects.Clear();
        Check(Anims.Count() == count && Map.Layer[LAYER_GROUND].Count() == layerCount,
            "repeated attach and transport removal restore animation and layer counts");
        host.IsDown = friendUnit.IsDown = b.IsDown = false;
        host.IsInLimbo = friendUnit.IsInLimbo = b.IsInLimbo = true;
    }
    b.IsInLimbo = false;
    b.IsDown = b.IsActive = true;
    {
        Product deck(type, enemy, RTTI_UNIT);
        deck.IsDown = deck.IsActive = true;
        deck.IsInLimbo = false;
        deck.IsOnBridge = true;
        center.IsUnderBridge = true;
        center.OccupierPtr = &b;
        center.BridgeOccupierPtr = &deck;
        deck.Strength = b.Strength = 200;
        b.Position = Coord(center.CellID);
        deck.Position = Coord(center.CellID, BRIDGE_LEPTON_HEIGHT);
        wh.PercentAtMax = 1;
        wh.MaxAffect = -1;
        wh.SpreadFactor = 4;
        Explosion_Damage(b.PositionCoord, 10, nullptr, &wh, false, &owner);
        Check(deck.Strength == 190 && b.Strength == 190, "D223 ground burst reaches the deck exactly once");
        Explosion_Damage(deck.PositionCoord, 10, nullptr, &wh, false, &owner);
        Check(deck.Strength == 180 && b.Strength == 180, "D223 deck burst reaches the ground exactly once");
        wh.SpreadFactor = 0.5;
        Explosion_Damage(b.PositionCoord, 10, nullptr, &wh, false, &owner);
        Check(deck.Strength == 180 && b.Strength == 170, "D223 a short radius still respects vertical distance");
        center.OccupierPtr = nullptr;
        wh.SpreadFactor = 4;
        Explosion_Damage(b.PositionCoord, 10, nullptr, &wh, false, &owner);
        Check(deck.Strength == 170, "D223 an empty lower chain does not hide bridge occupants");
        struct LowFlyer final : UnitClass {
            int hits = 0;
            ResultType Take_Damage(int &, int, WarheadTypeClass const *, TechnoClass *, bool, bool, HouseClass *) override {
                ++hits;
                return RESULT_NONE;
            }
            ~LowFlyer() override { Class = nullptr; House = nullptr; }
        } flyer;
        flyer.Class = &type;
        flyer.House = &enemy;
        flyer.Position = Coord(farTile.CellID, BRIDGE_LEPTON_HEIGHT);
        flyer.IsActive = flyer.IsDown = true;
        flyer.IsInLimbo = false;
        flyer.Strength = 100;
        farTile.IsUnderBridge = true;
        farTile.BridgeOccupierPtr = &flyer;
        AircraftTracker.Add(&flyer);
        Explosion_Damage(flyer.PositionCoord + Coord(0, 0, 256), 10, nullptr, &wh, false, &owner);
        Check(flyer.hits == 1, "D223 low aircraft registered on the bridge and in the tracker is hit once");
        AircraftTracker.Remove(&flyer);
        farTile.BridgeOccupierPtr = nullptr;
        farTile.IsUnderBridge = false;
        flyer.IsDown = false;
        flyer.IsInLimbo = true;
        center.IsUnderBridge = false;
        center.BridgeOccupierPtr = nullptr;
        deck.IsInLimbo = true;
        deck.IsDown = false;
        wh.MaxAffect = 1;
    }
    b.Strength = 150;
    b.Position = Coord(farTile.CellID);
    farTile.OccupierPtr = &b;
    wh.PercentAtMax = 1.0f;
    wh.SpreadFactor = 11;
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(b.Strength == 150, "real explosion excludes target beyond ring 11");
    wh.SpreadFactor = 13;
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(b.Strength == 140, "real explosion damages a target twelve cells away");
    center.OccupierPtr = &b;
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(b.Strength == 130, "two occupied cells with MaxAffect=1 deal a single hit");
    wh.MaxAffect = -1;
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(b.Strength == 110, "the same footprint with unlimited hits receives both");
    wh.CurtainDuration = 8;
    wh.CurtainCap = 0;
    Explosion_Damage(Coord(center.CellID), 10, nullptr, &wh, false, &owner);
    Check(b.Strength == 90 && (int)b.IronCurtainTimer == 8, "one curtain follows all conventional hits on a footprint");
    b.IronCurtainTimer = 0;
    wh.AllowZeroDamage = false;
    Explosion_Damage(Coord(center.CellID), 0, nullptr, &wh, false, &owner);
    Check(b.Strength == 90 && (int)b.IronCurtainTimer == 8, "curtain-only explosion works without AllowZeroDamage");
    b.IronCurtainTimer = 0;
    b.Strength = 110;
    wh.CurtainDuration = 0;
    wh.AllowZeroDamage = true;
    center.OccupierPtr = nullptr;
    farTile.OccupierPtr = nullptr;
    b.IsDown = false;
    b.IsInLimbo = true;
    Map.Array[0] = oldCenter;
    Map.Array[12] = oldFar;
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(oldSize);
    CCINIClass layer;
    layer.Put_String(wh.Name(), "AffectsOwner", "yes");
    layer.Put_String(wh.Name(), "AffectsEnemies", "no");
    layer.Put_Int(wh.Name(), "DamageAirThreshold", -1);
    wh.Read_INI(layer);
    Check(wh.Affects_House(&owner, &owner) && !wh.Affects_House(&owner, &ally) &&
        !wh.Affects_House(&owner, &enemy) && wh.Affects_Air(0, false, false), "map overrides owner and enemies independently");
    int damage = 60;
    a.Strength = 150;
    a.Take_Damage(damage, 0, &wh, nullptr, false, false, &enemy);
    Check(!damage && a.Strength == 150 && !int(a.WeaponLock), "house-only enemy source rejected before status or damage");
    int oldFrame = Frame;
    Frame = 100;
    a.Take_Damage(damage, 0, &wh);
    Check(a.Strength == 150 && int(a.WeaponLock) == 12 && int(a.SonarLock) == 5 && a.Flashing.FlashCount == 7,
        "zero damage applies hit effects without losing one hitpoint");
    Frame += 3;
    wh.DisableWeaponsDuration = 2;
    a.Apply_Hit_Effects(wh, false, false);
    Check(int(a.WeaponLock) == 9 && int(a.SonarLock) == 5, "shorter duration cannot reduce an active effect");
    Frame += 9;
    wh.EffectsRequireDamage = true;
    a.Apply_Hit_Effects(wh, false, false);
    Check(!int(a.WeaponLock) && !int(a.SonarLock), "expired effects stay off when actual damage is required");
    wh.FlashDuration = 3;
    a.Flashing.FlashCount = 0;
    damage = -5;
    a.Take_Damage(damage, 0, &wh);
    Check(a.Strength == 155 && a.Flashing.FlashCount == 3, "repair flash honors a duration below seven frames");
    wh.FlashDuration = 0;
    damage = -5;
    a.Take_Damage(damage, 0, &wh);
    Check(a.Strength == 160 && a.Flashing.FlashCount == 7, "ordinary repairs retain the default flash");
    a.WeaponLock = a.SonarLock = 0;
    wh.Modifier[type.Armor] = 0.0;
    a.Apply_Hit_Effects(wh, true, false);
    Check(!int(a.WeaponLock), "zero versus rejects effects by default");
    wh.EffectsRequireVerses = false;
    a.Apply_Hit_Effects(wh, false, true);
    Check(int(a.WeaponLock) == 2, "healing bypasses the positive damage requirement");
    Frame = oldFrame;
    WeaponTypeClass weapon("AREA_WPN");
    weapon.IsSonic = true;
    Check(!weapon.Deals_Damage(), "sonic defaults to no conventional damage");
    Check(weapon.AbductorResetDriver && !weapon.AbductorIgnoreDriver, "abduction driver defaults");
    layer.Put_String(weapon.Name(), "Abductor.ChangeOwner.ResetDriverKilled", "no");
    layer.Put_String(weapon.Name(), "Abductor.ChangeOwner.IgnoreDriverKilled", "yes");
    layer.Put_String(weapon.Name(), "ApplyDamage", "yes");
    weapon.Read_INI(layer);
    Check(weapon.Deals_Damage(), "ApplyDamage overrides sonic default");
    Check(!weapon.AbductorResetDriver && weapon.AbductorIgnoreDriver, "abduction reads both driver flags");
}
