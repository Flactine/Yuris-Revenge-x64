// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_chrono.h"
#include "team_chrono_api.h"
#include "yrpp_b2_access.h"
#include "service_lookup.h"
#include "game/engine_super.h"
#include "globals.h"
#include "ccini.h"
#include "_map.h"
#include "_tactica.h"
#include "map.h"
#include "cell.h"
#include "_rules.h"
#include "rules.h"
#include "house.h"
#include "team.h"
#include "foot.h"
#include "techtype.h"
#include "super.h"
#include "suprtype.h"

namespace GameExtensions::TeamChrono {
namespace {
static_assert(sizeof(PhobosTeamChronoV1) == 16 && sizeof(PH_ChronoRequestV1) == 40);
int sourceIndex = -1, targetIndex = -1;

const PhobosTeamChronoV1* Service()
{
    const auto* api = Lookup<PhobosTeamChronoV1>(PH_TEAM_CHRONO_SERVICE,1);
    return api && api->semantics == 1 && api->plan ? api : nullptr;
}

bool Matches(int index, SuperWeaponType kind)
{
    return unsigned(index) < unsigned(SuperWeaponTypes.Count()) && SuperWeaponTypes[index] &&
        SuperWeaponTypes[index]->Type == kind;
}

SuperClass* Weapon(HouseClass& owner, int index, SuperWeaponType kind)
{
    if (unsigned(index) >= unsigned(owner.SuperWeapon.Count()) || !Matches(index,kind)) return nullptr;
    auto* sw = owner.SuperWeapon[index];
    return sw && sw->House == &owner && sw->Class == SuperWeaponTypes[index] ? sw : nullptr;
}

FootClass* Leader(TeamClass& team, bool ready)
{
    int best = -1;
    FootClass* leader = nullptr;
    for (auto* unit = team.Get_Member(); unit; unit = unit->Member) {
        if (unit->House != team.House || !unit->IsActive || !unit->IsDown || unit->Strength <= 0 ||
            unit->DestructionSettled || unit->IsInLimbo || unit->IsSinking || unit->Absorbed ||
            unit->IsInTransport || unit->Transporter || (!unit->IsInitiated && unit->Fetch_RTTI() != RTTI_AIRCRAFT)) continue;
        const auto* type = unit->Techno_Type_Class();
        if (type && type->LeadershipRating > best) {
            leader = unit;
            // While charging we only need proof the team can still launch.
            if (!ready) return unit;
            best = type->LeadershipRating;
        }
    }
    return leader;
}

bool Launch(SuperClass& sphere, SuperClass& warp, Cell from, Cell to, bool player=false)
{
    namespace SW = YR::Common::SuperWeapons;
    if (from == to || sphere.House->ChronoSourceIndex >= 0 || Detail::source) return false;
    // Match only this ordered pair, even for a map override that differs
    // from SW.PostDependent. Never mutate a weapon type or a player's UI.
    struct Pair {
        explicit Pair(SuperClass& a) { Detail::source = &a; }
        ~Pair() { Detail::source = nullptr; Detail::destination = nullptr; }
    } scope(sphere);
    if (SW::Engine::ExecuteOrder(sphere,from,player,false) != SW::Result::Selected) return false;
    Detail::destination = &warp;
    if (SW::Engine::ExecuteOrder(warp,to,player,false) == SW::Result::Activated) return true;
    SW::Engine::CancelSelection(sphere);
    return false;
}
}

bool Available() { return Service() != nullptr; }
void Clear() { sourceIndex = targetIndex = -1; }

void Configure(CCINIClass* map, int32_t& sphere, int32_t& warp, bool restoring)
{
    if (!restoring) {
        if (const auto* p=B2::Team(true); p && p->chrono) {
            ConfigView view(map,nullptr);
            int32_t first=-1,second=-1;
            const auto lookup=[](int32_t i,const char** name,int32_t* next)->int32_t {
                if (!name || !next) return 0;
                const bool source=Matches(i,SUPER_CHRONO_SPHERE);
                if (!source && !Matches(i,SUPER_CHRONO_WARP)) return 0;
                const auto* t=SuperWeaponTypes[i];
                *name=t->Name();
                *next=source && Matches(t->Powers.Warp,SUPER_CHRONO_WARP) ? int(t->Powers.Warp) : -1;
                return source ? 1 : 2;
            };
            if (p->chrono(&view,SuperWeaponTypes.Count(),lookup,&first,&second)==1 &&
                Matches(first,SUPER_CHRONO_SPHERE) && Matches(second,SUPER_CHRONO_WARP)) {
                sourceIndex=sphere=first;
                targetIndex=warp=second;
                return;
            }
        }
        const auto read = [&](const char* key) {
            const auto* ini = map && map->Is_Present("General",key) ? map : RuleINI;
            return ini ? int(ini->Get_SuperWeaponType("General",key,SUPER_NONE)) : -1;
        };
        sphere = read("AIChronoSphereSW");
        warp = read("AIChronoWarpSW");
        if (!Matches(sphere,SUPER_CHRONO_SPHERE)) sphere = -1;
        if (!Matches(warp,SUPER_CHRONO_WARP)) warp = -1;
        if (sphere >= 0 && warp < 0) {
            const int pair = SuperWeaponTypes[sphere]->Powers.Warp;
            if (Matches(pair,SUPER_CHRONO_WARP)) warp = pair;
        }
        // Mix defaults to the last type of each kind. Resolve this once
        // per ruleset instead of re-scanning every tick while charging.
        for (int i = SuperWeaponTypes.Count()-1; i >= 0 && (sphere < 0 || warp < 0); --i) {
            if (sphere < 0 && Matches(i,SUPER_CHRONO_SPHERE)) sphere = i;
            if (warp < 0 && Matches(i,SUPER_CHRONO_WARP)) warp = i;
        }
    }
    sourceIndex = sphere;
    targetIndex = warp;
}

bool ScriptPair(HouseClass& owner,SuperClass*& sphere,SuperClass*& warp)
{
    sphere=warp=nullptr;
    if (owner.IsDefeated) return false;
    auto* first=Weapon(owner,sourceIndex,SUPER_CHRONO_SPHERE);
    auto* second=Weapon(owner,targetIndex,SUPER_CHRONO_WARP);
    if (!first || !second || !first->IsPresent || first->IsSuspended) return false;
    sphere=first;
    warp=second;
    return true;
}

bool IssuePair(SuperClass& sphere,SuperClass& warp,const Cell& from,const Cell& to)
{
    if (!sphere.House || sphere.House!=warp.House || sphere.House->IsDefeated ||
        !sphere.Class || !warp.Class || sphere.Class->Type!=SUPER_CHRONO_SPHERE ||
        warp.Class->Type!=SUPER_CHRONO_WARP || !sphere.IsPresent || sphere.IsSuspended ||
        !sphere.IsReady || !TacticalMap || from==CELL_NONE || to==CELL_NONE ||
        !Map.In_Radar(from) || !Map.Is_Valid(from) || !Map.In_Radar(to) || !Map.Is_Valid(to)) return false;
    return Launch(sphere,warp,from,to,sphere.House==PlayerPtr);
}

bool Step(TeamClass& team, int argument)
{
    const auto* api = Service();
    if (!api) return false;
    auto* owner = team.House;
    if (!owner || owner->IsDefeated || unsigned(owner->Enemy) >= unsigned(Houses.Count())) return true;
    auto* enemy = Houses[owner->Enemy];
    if (!enemy || enemy->IsDefeated || owner->Is_Ally(enemy)) return true;
    const Cell base = enemy->Get_Base_Center();
    if (base == CELL_NONE || !Map.In_Radar(base)) return true;
    auto* sphere = Weapon(*owner,sourceIndex,SUPER_CHRONO_SPHERE);
    auto* warp = Weapon(*owner,targetIndex,SUPER_CHRONO_WARP);
    if (!sphere || !warp || !sphere->IsPresent || sphere->IsSuspended ||
        !sphere->Control.Is_Active() || (sphere->Is_Powered() && !owner->Is_Powered())) return true;
    auto* leader = Leader(team,sphere->IsReady);
    if (!leader) return true;
    const Cell home = owner->Get_Base_Center();
    const Coord start = home == CELL_NONE ? leader->Get_Coord() : Coord(home);
    const Coord end(base);
    const PH_ChronoRequestV1 request{sphere->IsReady,int(sphere->Control),sphere->GetRechargeTime(),
        Rule->AIMinorSuperReadyPercent,Rule->AISafeDistance,argument,start.X,start.Y,end.X,end.Y};
    int32_t x{}, y{};
    const int decision = api->plan(&request,&x,&y);
    if (decision == PH_CHRONO_WAIT) return false;
    if (decision != PH_CHRONO_LAUNCH || unsigned(x) >= MAP_CELL_W || unsigned(y) >= MAP_CELL_H) return true;
    const Cell seed(x,y);
    const Cell origin = (team.Zone ? team.Zone->Center_Coord() : leader->Get_Coord()).As_Cell();
    if (!TacticalMap || !Map.In_Radar(origin) || !Map.Is_Valid(origin) ||
        !Map.In_Radar(seed) || !Map.Is_Valid(seed)) return true;
    const auto speed = leader->Techno_Type_Class()->Speed;
    const Cell dest = Map.Nearby_Location(seed,speed,-1,MZONE_NORMAL,false,Point2D(3,3),
        false,false,false,true,seed,false,false);
    if (dest != CELL_NONE && Map.In_Radar(dest) && Map.Is_Valid(dest) && Launch(*sphere,*warp,origin,dest))
        team.Assign_Mission_Target(&Map[dest]);
    return true;
}
}
