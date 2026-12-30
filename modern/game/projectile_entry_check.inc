// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_entry.h"
#include "game/ecs/projectile_path.h"
#include "trajhelp.h"
#include "overtype.h"

static void CheckProjectileEntry()
{
    using namespace YR::ECS;
    int placements = 0;
    bool allowed = false;
    const auto place = [&] { ++placements; return allowed; };
    auto motion = EntryMotion::Resolve(YR_B_NATIVE,place);
    Check(!motion.managed && !motion.useVelocity && !placements,
        "E8 native projectile entry does not touch provider origin or velocity");
    motion = EntryMotion::Resolve(YR_B_VELOCITY,place);
    Check(!motion.managed && motion.useVelocity && !placements,
        "E8 velocity-only response retains native projectile processing");
    motion = EntryMotion::Resolve(YR_B_MANAGED,place);
    Check(motion.managed && motion.useVelocity && !placements,
        "E8 managed flight retains its original muzzle");
    motion = EntryMotion::Resolve(YR_B_MANAGED_ORIGIN,place);
    Check(!motion.managed && !motion.useVelocity && placements == 1,
        "E8 invalid launch origin discards the paired velocity");
    allowed = true;
    motion = EntryMotion::Resolve(YR_B_MANAGED_ORIGIN,place);
    Check(motion.managed && motion.useVelocity && placements == 2,
        "E8 valid launch origin places once before taking velocity");

    const Coord from(500,700,10), aim(503,704,22);
    Check(EntryGeometry::Distance(from,aim) == 13.f,
        "E8 invisible flak scatter uses all three axes");
    int draws = 0, ceiling = -1;
    const auto draw = [&](int low, int high) { ++draws; ceiling = high; return low ? -1 : high; };
    Check(EntryGeometry::Scatter(12,13.9f,10,draw) == 31 && ceiling == 24 && draws == 1,
        "E8 invisible flak doubles the radius and truncates distance before scaling");
    Check(!EntryGeometry::Scatter(5,13.f,0,draw) && draws == 2 && ceiling == 10,
        "E8 absent weapon range preserves the fallback scatter draw");
    Check(!EntryGeometry::Scatter(-2,13.f,10,draw) && draws == 3 && !ceiling &&
        EntryGeometry::Scatter(INT_MAX,13.f,1,draw) == INT_MAX && ceiling == INT_MAX-1 && draws == 4,
        "E8 invalid scatter radius cannot overflow the inclusive random bound");

    int reads = 0;
    const auto valid = [&](Cell) { ++reads; return allowed; };
    Coord end(491,709,-1);
    Check(!EntryGeometry::Clip(from,end,-1,valid) && !EntryGeometry::Clip(from,end,1000001,valid) &&
        !reads && end == Coord(491,709,-1), "E8 invalid ray fraction leaves the aim untouched");
    allowed = false;
    Check(!EntryGeometry::Clip(from,end,500000,valid) && reads == 1 && end == Coord(491,709,-1),
        "E8 off-map clip does not publish a provisional target");
    allowed = true;
    Check(EntryGeometry::Clip(from,end,500000,valid) && end == Coord(496,704,5),
        "E8 negative ray deltas divide toward zero before adding the muzzle");
    end = Coord(-1,12,7);
    Check(!EntryGeometry::Clip(from,end,1000000,valid) && reads == 2 && end.X == -1,
        "E8 negative lepton coordinates cannot alias cell zero");
    Check(EntryGeometry::Clip(from,end,0,valid) && end == from,
        "E8 zero fraction intercepts at the source");

    int tiles[6]{}, lookups = 0, visits = 0;
    const auto lookup = [&](Cell cell) { ++lookups; return &tiles[cell.X]; };
    const Coord origin(Cell(5,6),100), destination(Cell(1,3),81);
    bool consistent = true;
    const auto block = [&](int* start, int* finish, int* prev, int* tile, int z) {
        consistent &= start == tiles+5 && finish == tiles+1 && tile == tiles+5-visits &&
            prev == (visits ? tile+1 : start) && z == 100-4*visits;
        return ++visits == 3;
    };
    Check(ProjectilePath::First(origin,destination,lookup,block) == tiles+3 &&
        consistent && visits == 3 && lookups == 5,
        "E8 first obstacle stops the descending ray with one lookup per sample plus endpoints");
    visits = lookups = 0;
    Check(!ProjectilePath::First(origin,origin,lookup,block) && !visits && lookups == 2,
        "E8 same-cell ray retains endpoint lookups but performs no collision sample");
    visits = lookups = 0;
    const auto pass = [&](int*, int* finish, int*, int* tile, int) {
        ++visits;
        return tile == finish;
    };
    Check(!ProjectilePath::First(destination,origin,lookup,pass) && visits == 4 && lookups == 6,
        "E8 ascending ray excludes the target step");

    BulletTypeClass type("E8_ENTRY");
    BulletClass unassigned;
    const TVelocity3D<double> speed(4.,0.,0.);
    Check(!unassigned.Unlimbo(origin,speed), "E8 missing projectile type cannot enter the map");
    unassigned.Class = &type;
    Check(!unassigned.Unlimbo(origin,speed) && unassigned.IsInLimbo,
        "E8 missing target is rejected before travel registration");
}

static void CheckEntryInterception(CellClass& source, CellClass& barrier, CellClass& target, HouseClass& enemy)
{
    BulletTypeClass type("E8_INTERCEPT");
    type.IsInvisible = true;
    type.FlakScatter = type.IsIgnoresFirestorm = false;
    type.SubjectToBuildings = type.SubjectToWalls = type.SubjectToCliffs = false;
    const auto start = source.Center_Coord();
    BulletClass shot;
    shot.Class = &type;
    shot.Assign_Target(&target);
    shot.FiringOwnerSlot = enemy.HeapID;
    shot.FiringOwnerID = enemy.Fetch_ID();
    shot.Flow.impacts = 2;
    shot.Flow.proximityDamage = 17;
    Check(!shot.Unlimbo(start,TVelocity3D<double>(4.,0.,0.)) &&
        shot.PositionCell == barrier.CellID && shot.SourceCoords == start &&
        !shot.Flow.impacts && !shot.Flow.proximityDamage,
        "E8 Firestorm rejects entry and retires travel state before creator cleanup");
    if (!shot.IsInLimbo) shot.Limbo();
}

static void CheckEntryObstacles(CellClass& source, CellClass& barrier, CellClass& target, BulletTypeClass& type)
{
    const auto start = source.Center_Coord(), aim = target.Center_Coord();
    Check(TrajectoryHelper::FindFirstObstacle(start,aim,&type,nullptr) == &barrier &&
        TrajectoryHelper::FindFirstObstacle(start,barrier.Center_Coord(),&type,nullptr) == nullptr,
        "E8 instant projectile detects a solid building but exempts its direct target");
    BulletClass shot;
    shot.Class = &type;
    shot.Assign_Target(&target);
    shot.AntiUndergroundShot = true;
    shot.MaxSpeed = 12;
    Check(shot.Unlimbo(start,TVelocity3D<double>(4.,0.,0.)) && shot.TarCom == &target &&
        shot.SourceCoords == start && shot.TargetCoords == aim && shot.PositionCoord == aim &&
        shot.LastMapCoords == source.CellID && !shot.MaxSpeed && shot.Velocity.Speed() == 0.,
        "E8 underground instant shot bypasses surface obstruction and stops at its aim");
    if (!shot.IsInLimbo) shot.Limbo();
}

static void CheckEntryTerrain(CellClass& source, CellClass& middle, CellClass& target, HouseClass& owner)
{
    const Coord start(source.CellID), aim(target.CellID);
    Coord edge(middle.CellID);
    edge.Y += 110;
    BulletTypeClass type("E8_TERRAIN");
    type.SubjectToBuildings = type.SubjectToWalls = false;
    type.SubjectToCliffs = true;
    const auto height = middle.Height;
    middle.Height = source.Height + 4;
    Check(TrajectoryHelper::FindFirstObstacle(start,aim,&type,&owner) == &middle &&
        TrajectoryHelper::GetObstacle(&source,&target,&source,edge,&type,&owner) == &middle,
        "E8 steep cliff blocks both stepped and off-center projectile samples");
    middle.Height = source.Height + 3;
    Check(!TrajectoryHelper::FindFirstObstacle(start,aim,&type,&owner),
        "E8 slope below four levels remains passable");
    middle.Height = height;

    type.SubjectToCliffs = false;
    type.SubjectToWalls = true;
    OverlayTypeClass wall("E8_RAY_WALL");
    wall.IsWall = true;
    const auto overlay = middle.Overlay;
    const auto previousOwner = middle.Owner;
    const auto transparent = Rule->AlliedWallTransparency;
    middle.Overlay = wall.HeapID;
    middle.Owner = owner.HeapID;
    Rule->AlliedWallTransparency = false;
    Check(TrajectoryHelper::FindFirstObstacle(start,aim,&type,&owner) == &middle &&
        TrajectoryHelper::GetObstacle(&source,&target,&source,edge,&type,&owner) == &middle &&
        !TrajectoryHelper::GetObstacle(&source,&middle,&source,edge,&type,&owner),
        "E8 wall blocks crossing rays but not direct shots at the wall");
    Rule->AlliedWallTransparency = true;
    Check(!TrajectoryHelper::FindFirstObstacle(start,aim,&type,&owner) &&
        !TrajectoryHelper::GetObstacle(&source,&target,&source,edge,&type,&owner),
        "E8 allied wall transparency applies to both obstacle entry points");
    Rule->AlliedWallTransparency = transparent;
    middle.Owner = previousOwner;
    middle.Overlay = overlay;
}
