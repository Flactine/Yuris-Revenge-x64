// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_launch.h"

static void CheckProjectileLaunch(HouseClass& owner)
{
    using YR::ECS::LaunchPattern;
    using YR::ECS::LaunchGeometry;

    int draws = 0;
    const auto draw = [&](int low, int high) {
        ++draws;
        return low == 0 && high == 7 ? 7 : -1;
    };
    const int first = LaunchPattern::SprayIndex(0,3,0,draw);
    Check(first == 7 && draws == 1, "E8 initial spray takes one inclusive eight-way draw");
    const int next = LaunchPattern::SprayIndex(1,3,first,draw);
    Check(next == 1 && LaunchPattern::SprayIndex(2,3,next,draw) == 3 && draws == 1,
        "E8 spray steps truncate and wrap without consuming additional draws");
    Check(LaunchPattern::SprayIndex(1,9,2,draw) == 2 && LaunchPattern::SprayIndex(1,8,2,draw) == 3 &&
        draws == 1, "E8 sprays longer than eight preserve native zero step");
    const Coord origin(800,700,99);
    Check(LaunchPattern::SprayPoint(origin,first) == Coord(980,520,99) &&
        LaunchPattern::SprayPoint(origin,next) == Coord(980,880,99) &&
        LaunchPattern::SprayPoint(origin,4) == Coord(544,700,99),
        "E8 spray preserves native diagonal and axial offsets and altitude");
    Check(LaunchPattern::Count(-1) == 1 && LaunchPattern::Count(0) == 1 &&
        LaunchPattern::SyncPhase(5,0) == 0 && LaunchPattern::SprayIndex(1,0,4,draw) == 4 && draws == 1,
        "E8 malformed burst sizes avoid division by zero and do not reroll");
    Check(LaunchPattern::SyncPhase(5,4) == 1 && LaunchPattern::SyncPhase(-1,2) >= 2,
        "E8 sync phases retain wrapping and never index before the first frame");
    const DirType facing(16383);
    int ordinal = 0;
    const auto left = LaunchPattern::Radial(facing,2,ordinal);
    Check(left == DirType(facing.As_Radian()-M_PI/2) && ordinal == 1,
        "E8 radial volley starts at the negative quarter-turn boundary");
    const auto forward = LaunchPattern::Radial(facing,2,ordinal);
    Check(forward == DirType(facing.As_Radian()) && !ordinal, "E8 last radial sector resets for the next shot");

    Check(LaunchGeometry::Planar(Coord(0,0,1000),Coord(49152,65536,0)) == 81920,
        "E8 long-range muzzle distance does not overflow 32-bit squares");
    // fastmath uses a mantissa table. A mathematically exact 100000 can
    // truncate below that value, as it does in the native point API.
    const int longDistance = LaunchGeometry::Planar(Coord(0,0,1000),Coord(60000,80000,0));
    Check(longDistance == Point2D(60000,80000).Length() && longDistance > 99990 && longDistance <= 100000,
        "E8 long-range speed input agrees with engine distance rounding");
    Check(LaunchGeometry::Planar(Coord(20,0,0),Coord(10,1,200)) == 10 &&
        LaunchGeometry::Planar(Coord(INT_MIN,0,0),Coord(INT_MAX,0,0)) == INT_MAX,
        "E8 launch distance ignores altitude and truncates inside the integer domain");
    Check(LaunchGeometry::Flak(7,19,10) == 13 && LaunchGeometry::Flak(70000,80000,100000) == 56000 &&
        LaunchGeometry::Flak(INT_MAX,9,1) == INT_MAX && LaunchGeometry::Flak(9,5,0) == 0,
        "E8 flak range scaling keeps multiply before divide and caps extreme spread");
    const Coord delta(3,4,12);
    Check(LaunchGeometry::Speed(20,delta,false,0) == 6 && LaunchGeometry::Speed(4,delta,false,0) == 4,
        "E8 speed cap uses half the post-spread spatial distance");
    Check(LaunchGeometry::Speed(20,delta,true,0) == 1 && LaunchGeometry::Speed(20,delta,true,3) == 6 &&
        LaunchGeometry::Speed(20,Coord(0,0,0),true,0) == 1,
        "E8 powered projectile override applies only without radial segments");
    Check(LaunchGeometry::DirectPitch(Coord(3,4,220)) == DirType(fastmath::atan2f(200.,5.)) &&
        LaunchGeometry::DirectPitch(Coord(3,4,-220)) == DirType(-double(fastmath::atan2f(200.,5.))),
        "E8 direct pitch applies signed height allowance");
    Check(LaunchGeometry::DirectPitch(Coord(0,0,10)) == DirType(fastmath::atan2f(10.,0.05)) &&
        LaunchGeometry::DirectPitch(Coord(0,0,20)) == DirType(fastmath::atan2f(0.,0.05)),
        "E8 close turret height correction preserves vertical aim and the exact threshold");

    UnitTypeClass type("E8_LAUNCHER");
    type.FireAngle = 36;
    WeaponTypeClass weapon("E8_LAUNCH");
    weapon.IsLobber = false;
    struct Launcher final : UnitClass {
        mutable int reads = 0, centers = 0;
        WeaponDataStruct slot{};
        Coord Center_Coord() const override { ++centers; return Position; }
        Coord Turret_Coord(int) const override { return Position; }
        const WeaponDataStruct* Get_Class_Weapon_Data(int index) const override {
            ++reads;
            return index == TechnoTypeClass::MAX_WEAPONS-1 ? &slot : nullptr;
        }
        ~Launcher() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } actor, target;
    actor.Class = target.Class = &type;
    actor.House = target.House = &owner;
    actor.Position = origin;
    actor.slot.Weapon = &weapon;
    constexpr int last = TechnoTypeClass::MAX_WEAPONS - 1;
    Check(!actor.UnitClass::Fire_At(&target,last+1) && actor.Rearm_Delay(-1) == 1 &&
        actor.Should_Use_High_Arc(-1) && !actor.reads, "E8 out-of-bounds launch slots bypass weapon storage");
    Check(!actor.UnitClass::Fire_At(&target,0) && actor.Rearm_Delay(0) == 1 &&
        actor.TechnoClass::Barrel_Pitch(&target) == DirType(Dir256(type.FireAngle)),
        "E8 missing virtual slot cannot fire and retains idle barrel pitch");
    Check(actor.Muzzle_Coord(0,Coord(0,0,0),false) == origin && actor.centers == 1,
        "E8 missing muzzle slot falls back to the current center");
    actor.TarCom = &target;
    target.Position = origin + Coord(3,4,5);
    target.centers = 0;
    Check(!actor.Should_Use_High_Arc(last) && target.centers == 1,
        "E8 high arc samples target once and excludes equal height and distance");
    target.Position.Z++;
    Check(actor.Should_Use_High_Arc(last) && target.centers == 2,
        "E8 high arc reads changed height on the next query");
    weapon.IsLobber = true;
    Check(actor.Should_Use_High_Arc(last) && target.centers == 2,
        "E8 forced lobber does not sample the target");
    actor.TarCom = nullptr;
}
