// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "line_job.h"
#include "../engine_production.h"
#include "../production_admission.h"
#include "observation_runtime.h"
#include "core_delivery.h"
#include "site.h"
#include "production_lines.h"
#include "airport.h"
#include "rules_session.h"
#include "globals.h"
#include "building.h"
#include "builtype.h"
#include "factory.h"
#include "foot.h"
#include "house.h"
#include "ilocos.h"
#include "unittype.h"
#include "cell.h"
#include "mouse.h"
#include "voc.h"
#include <cmath>
#include <cassert>
#include <memory>

namespace GameExtensions::LineJob {
namespace {
int LaneCount(const TechnoClass& site)
{
    // Cancellation also runs inside FootClass destruction, when a virtual
    // RTTI query on the derived producer is no longer valid.
    return site.Is_Foot() ? 1 : 3;
}

bool Ground(const TechnoTypeClass& type)
{
    return type.Fetch_RTTI()!=RTTI_AIRCRAFTTYPE && type.Speed!=SPEED_WINGED &&
        !IsEqualCLSID(type.Locomotor,CLSID_FlyerLocomotion) && !IsEqualCLSID(type.Locomotor,CLSID_JumpjetLocomotion);
}
}

FactoryClass*& Slot(TechnoClass& site, int lane)
{
    assert(lane >= 0 && lane < LaneCount(site));
    if (site.Is_Foot()) return static_cast<FootClass&>(site).MobileFactory;
    auto& b = static_cast<BuildingClass&>(site);
    return lane == 1 ? b.IndependentInfantry : lane == 2 ? b.IndependentAircraft : b.IndependentFactory;
}

FactoryClass* Slot(const TechnoClass& site, int lane)
{
    return Slot(const_cast<TechnoClass&>(site), lane);
}

bool Powered(const TechnoClass& site)
{
    if (site.Deactivated || site.IsBeingWarpedOut()) return false;
    if (site.Is_Foot()) return !site.Transporter && !site.IsInTransport && !site.Is_Immobilized();
    const auto& b = static_cast<const BuildingClass&>(site);
    return b.IsPowerOnline() && b.IsPoweredOn;
}

FactoryClass* Progress(const TechnoClass& site, int index)
{
    if (!site.House || !RulesActive()) return nullptr;
    if (site.Is_Foot()) {
        if (index>1) return nullptr;
        auto* f = Slot(site,0);
        return f && f->Get_House()==site.House && f->Get_Object() ? f : nullptr;
    }
    // Zero picks the first active job. Numbered gauges stay pinned to
    // the configured category, including while a preceding lane is idle.
    for (int i=index>0 ? index-1 : 0; i<3; ++i) {
        const int lane=Lines::ProgressLane(site,i);
        if (unsigned(lane)>=3) break;
        auto* f = Slot(site,lane);
        if (f && f->Get_House()==site.House && f->Get_Object()) return f;
        if (index>0) break;
    }
    return nullptr;
}

bool Supports(const TechnoTypeClass& type)
{
    if (type.Fetch_RTTI() == RTTI_BUILDINGTYPE || type.Fetch_RTTI() == RTTI_AIRCRAFTTYPE) return true;
    if (type.Fetch_RTTI() == RTTI_INFANTRYTYPE)
        return !type.JumpJet && Ground(type);
    return type.Fetch_RTTI() == RTTI_UNITTYPE && (Ground(type) || Airport::Restricted(type));
}

namespace {
bool Accepts(const TechnoTypeClass& type, int lane)
{
    return Supports(type) && (lane == 0 || (lane == 1 && type.Fetch_RTTI() == RTTI_INFANTRYTYPE) ||
        (lane == 2 && type.Fetch_RTTI() == RTTI_AIRCRAFTTYPE));
}
}

bool NeedsNearby(const BuildingClass& site, const TechnoTypeClass& type)
{
    // Airfield radio links are reserved for docked planes, even when a
    // mobile product shares the site. Never eject a plane on the ground.
    if (type.Fetch_RTTI() == RTTI_AIRCRAFTTYPE) return false;
    if (site.Class->IsHelipad || site.Class->IsRefinery || site.Class->IsWeeder) return true;
    return type.Fetch_RTTI() == RTTI_UNITTYPE && (!site.Class->IsWeaponsFactory || site.Class->Naval != type.Naval);
}

// Refineries have a native fixed miner exit that bypasses occupation checks
// and forces Harvest on every product. Use the configured exit and rings
// around it, like IndependentProduction::ReleaseNearby, on these sites.
static bool ReleaseNearby(TechnoClass& site, TechnoClass& product, BuildingClass* building,bool core=false,const Cell* reachable=nullptr)
{
    const auto& type = *product.Techno_Type_Class();
    const auto* unit = type.Fetch_RTTI() == RTTI_UNITTYPE ? static_cast<const UnitTypeClass*>(&type) : nullptr;
    Coord anchor = site.Get_Coord();
    if (building) anchor += building->Class->ExitCoordinate;
    const bool airborne = !building && site.Get_Height_AGL() > 0;
    Cell origin = anchor.As_Cell();
    if (core && building) {
        // Only on a core launch. An authored exit in a hole of an irregular
        // foundation is valid, so test the actual footprint once before
        // probing nearby cells. Include the bib in the fallback offset.
        const auto base=building->Get_Coord().As_Cell();
        auto* yard=building->Class;
        auto* cells=yard->Occupy_List(true);
        for (int i=0;cells && i<4096 && cells[i]!=REFRESH_EOL;++i) {
            if (base.X+cells[i].X!=origin.X || base.Y+cells[i].Y!=origin.Y) continue;
            origin=base+Cell(short(yard->Width()/2),short(yard->Height(true)));
            break;
        }
    }
    // A ground core must be able to reach the deployment anchor. Check
    // indexed zones before creating it, including each fallback exit.
    const int targetZone=reachable ? Map.Get_Cell_Zone(reachable,type.MZone,false) : -1;
    if (reachable && targetZone<0) return false;
    auto place = [&](Cell dest) {
        if (unsigned(dest.X) >= MAP_CELL_W || unsigned(dest.Y) >= MAP_CELL_H ||
            !Map.Is_Valid(dest) || !Map.In_Local_Radar(dest, false)) return false;
        auto& cell = Map[dest];
        if (cell.CellID != dest) return false;
        if (reachable && Map.Get_Cell_Zone(&dest,type.MZone,cell.IsUnderBridge && cell.IsBridgeTraversable)!=targetZone)
            return false;
        const bool bridge = product.IsOnBridge;
        product.IsOnBridge = cell.IsUnderBridge && cell.IsBridgeTraversable;
        if (product.Can_Enter_Cell(&cell, FACING_NONE, -1, nullptr, false) == MOVE_OK) {
            auto coord = cell.Center_Coord();
            if (product.IsOnBridge) coord.Z += BRIDGE_LEPTON_HEIGHT;
            if (airborne && anchor.Z > coord.Z) coord.Z = anchor.Z;
            const bool falling = product.IsFalling;
            if (airborne ? product.Paradrop(coord) : product.Unlimbo(coord, DIR_N)) {
                if (unit && (unit->Harvester || unit->Weeder)) product.QueueMission(MISSION_HARVEST, true);
                else if (building && site.ArchiveTarget) {
                    product.Assign_Destination(site.ArchiveTarget);
                    product.QueueMission(MISSION_MOVE, true);
                } else product.QueueMission(MISSION_GUARD, true);
                return true;
            }
            // Paradrop marks the unit falling before checking the landing cell.
            product.IsFalling = falling;
        }
        product.IsOnBridge = bridge;
        return false;
    };
    if (building && place(origin)) return true;
    // A cell's traversability depends on this product. Only probe the 80
    // additional perimeter cells on a blocked exit, once per eight frames.
    for (int r = 1; r <= 4; ++r)
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; x += (y == -r || y == r) ? 1 : 2*r)
                if (place(Cell(origin.X + x, origin.Y + y))) return true;
    return false;
}

bool ExitNearby(BuildingClass& site, TechnoClass& product,bool core,const Cell* reachable) { return ReleaseNearby(site,product,&site,core,reachable); }

struct Job {
    static bool Valid(const FactoryClass& f, int lane)
    {
        const auto* type = f.Object ? f.Object->Techno_Type_Class() : nullptr;
        if (!type || !Accepts(*type,lane)) return false;
        const auto kind = type->Fetch_RTTI();
        const auto expected = kind == RTTI_UNITTYPE ? RTTI_UNIT : kind == RTTI_INFANTRYTYPE ? RTTI_INFANTRY : kind == RTTI_BUILDINGTYPE ? RTTI_BUILDING : RTTI_AIRCRAFT;
        const bool core=Core::Fabricating(f);
        const bool clock=Core::AwaitingExit(f)
            ? expected==RTTI_BUILDING && f.Object->IsInLimbo && f.Production.Fetch_Stage()==FactoryClass::STEP_COUNT
            : core
            ? expected==RTTI_BUILDING && f.Object->IsInLimbo && f.LineElapsed<=f.LineInterval &&
                (f.LineElapsed==f.LineInterval)==(f.Production.Fetch_Stage()==FactoryClass::STEP_COUNT)
            : f.LineInterval<=INT_MAX/FactoryClass::STEP_COUNT && f.LineElapsed<f.LineInterval;
        return f.LineInterval>0 && f.LineElapsed>=0 && clock &&
            unsigned(f.Production.Fetch_Stage()) <= FactoryClass::STEP_COUNT &&
            !f.QueuedObjects.Count() && f.Object && f.Object->House == f.House &&
            f.Object->Fetch_RTTI() == expected && (f.Object->IsInLimbo ||
                (expected==RTTI_BUILDING && f.Object->IsActive && f.Object->Strength>0 &&
                 !static_cast<BuildingClass*>(f.Get_Object())->ActuallyPlacedOnMap &&
                 (f.Object->Get_Mission()==MISSION_CONSTRUCTION || f.Object->MissionQueue==MISSION_CONSTRUCTION)));
    }

    static void Arm(FactoryClass& f, int frames, double speed)
    {
        if (!(speed > 0.) || !std::isfinite(speed)) speed = 1.;
        const auto scaled = std::ceil((frames > 0 ? frames : 1) / speed);
        const int duration = scaled >= INT_MAX ? INT_MAX : int(scaled);
        f.LineInterval = duration < FactoryClass::STEP_COUNT ? 1 : duration / FactoryClass::STEP_COUNT;
        f.Start(false); // The native timer is armed even when the first installment must wait.
    }

    static void Release(TechnoClass& site, bool refund, int lane)
    {
        auto* f = Slot(site,lane);
        if (!f) return;
        Slot(site,lane) = nullptr;
        int ignored{};
        Site::Cancelling retiring(f);
        f->Cancel_Current(ignored, !refund);
        delete f;
    }

    static bool Update(TechnoClass& site, FactoryClass& f, int lane)
    {
        if (f.LineFrame == Frame || f.Get_House() != site.House) return false;
        if (Core::AwaitingExit(f)) return !f.Get_Object();
        f.LineFrame = Frame;
        if (!f.Get_Object()) return true;
        if (Site::Waiting(&f)) return false;
        if (site.Observations && ObservationFrozen(site)) return false;
        if (!site.IsActive || site.IsInLimbo || site.Strength <= 0 || !Powered(site) ||
            site.Get_Mission() == MISSION_CONSTRUCTION || site.Get_Mission() == MISSION_DECONSTRUCTION ||
            site.MissionQueue == MISSION_DECONSTRUCTION) return false;
        const bool advancing=!f.Has_Completed();
        if (advancing) {
            if (Core::Advance(f)) return false;
            // Freeze the fractional stage during manual or power holds and
            // retry a missing installment on the next eligible simulation tick.
            if (!f.Is_Building() || ++f.LineElapsed < f.LineInterval) return false;
            f.Production.Timer = 0;
            f.Advance_Production(&site);
            if (Slot(site,lane) != &f) return false;
            f.LineElapsed = f.Is_On_Hold() ? f.LineInterval - 1 : 0;
            if (!f.Get_Object()) return true; // cashed out
            if (!f.Has_Completed()) return false;
        }
        // The construction mission releases placed sites. Native ready
        // buildings are released by their successful PLACE event.
        if (f.Get_Object()->Fetch_RTTI() == RTTI_BUILDING) {
            if ((advancing || Frame%90==0) && f.Get_House()==PlayerPtr) ProductionAdmission::AutoPlace(f,true);
            return false;
        }
        auto* b = site.Is_Foot() ? nullptr : static_cast<BuildingClass*>(&site);
        if (b && b->IndependentExitFrame == Frame) return false;
        auto* product = f.Get_Object();
        const auto& type = *product->Techno_Type_Class();
        if (b && !HasDock(*b,type)) return false;
        if (!b || NeedsNearby(*b,type)) {
            if (f.LineProbe >= 0 && Frame >= f.LineProbe && Frame - f.LineProbe < 8) return false;
            f.LineProbe = Frame;
        } else if (type.Fetch_RTTI() != RTTI_AIRCRAFTTYPE && (site.Get_Mission() == MISSION_UNLOAD ||
            site.MissionQueue == MISSION_UNLOAD || !site.HasFreeLink())) {
            return false;
        }
        if (b ? YR::Common::Production::Engine::Orders::Exit(f,*b,product)!=2 : !ReleaseNearby(site,*product,nullptr)) return false;
        if (Slot(site,lane) != &f || f.Get_Object() != product) return false;
        if (b) b->IndependentExitFrame = Frame;
        f.Completed();
        site.House->Just_Built(product);
        if (b && b->Class->CreateUnitSound >= 0)
            VocClass::PlayIndexAtPos(b->Class->CreateUnitSound, site.PositionCoord, 0);
        return true;
    }
};

bool Restorable(const TechnoClass& site, int lane)
{
    const int count = LaneCount(site);
    if (lane < 0 || lane >= count) return false;
    auto* f = Slot(site,lane);
    if (!f || !site.House || f->Get_House() != site.House || !Job::Valid(*f,lane)) return false;
    if (count>1 && f==static_cast<const BuildingClass&>(site).Factory) return false;
    for (int i=0; i<count; ++i) if (i != lane && Slot(site,i) == f) return false;
    const auto& type = *f->Get_Object()->Techno_Type_Class();
    if (count==1 && (type.Fetch_RTTI()==RTTI_BUILDINGTYPE || type.Naval || !Ground(type) || (site.Fetch_RTTI()!=RTTI_UNIT && site.Fetch_RTTI()!=RTTI_AIRCRAFT))) return false;
    const int cat=type.Fetch_RTTI()==RTTI_BUILDINGTYPE ? static_cast<const BuildingTypeClass&>(type).BuildCat : 0;
    return f != site.House->Fetch_Factory(Airport::Kind(type), type.Naval, cat);
}

bool Start(TechnoClass& site, const TechnoTypeClass& type, double speed, bool bonus, int lane)
{
    if (lane < 0 || lane >= LaneCount(site) || !site.House || !Accepts(type,lane) || Slot(site,lane)) return false;
    if (!site.Is_Foot()) {
        auto& b=static_cast<BuildingClass&>(site);
        if (!b.Class) return false;
        if (type.Fetch_RTTI()!=RTTI_BUILDINGTYPE &&
            (!HasDock(b,type) || Airport::Native(type) || !Airport::Allows(*b.Class,type))) return false;
    } else if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE || type.Naval || !Ground(type) || (site.Fetch_RTTI()!=RTTI_UNIT && site.Fetch_RTTI()!=RTTI_AIRCRAFT)) return false;
    auto slot = std::make_unique<FactoryClass>();
    Core::Admission admission(&site);
    if (!slot->Set(type, *site.House, false)) return false;
    Job::Arm(*slot, type.Build_Time_For(*site.House, bonus), speed);
    Slot(site,lane) = slot.release();
    return true;
}
bool Tick(TechnoClass& site, int lane)
{
    if (lane < 0 || lane >= LaneCount(site)) return false;
    auto* f = Slot(site,lane);
    if (!f || !Job::Update(site, *f, lane) || Slot(site,lane) != f) return false;
    Job::Release(site, false, lane);
    return true;
}
void Cancel(TechnoClass& site, bool refund, int lane) { if (lane>=0 && lane<LaneCount(site)) Job::Release(site, refund, lane); }
}
