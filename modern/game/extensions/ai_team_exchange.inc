// SPDX-License-Identifier: GPL-3.0-or-later
// Synchronous, read-only combat forecast. Only a complete local observation
// can produce an exchange decision; exhausted query budgets retain native AI.
namespace ExchangeForecast {
struct WeaponEstimate {double damage=0,rof=1,delay=0,range=0,ammunition=-1;const WeaponTypeClass* weapon=nullptr;};
bool Live(const TechnoClass& t) {
    return t.House && t.TClass && t.IsActive && t.IsDown && !t.IsInLimbo && t.Strength>0 &&
        !t.DestructionSettled && !t.IsSinking && !t.IsInTransport && !t.Transporter && !t.Absorbed &&
        !t.Deactivated && !t.OperatorDeactivated && !t.PowerDeactivated && !t.IsUnderEMP() && !t.IsBeingWarpedOut();
}
double Health(const TechnoClass& t) {
    Shield::Sample shield{};return (std::max)(1,t.Strength)+(Shield::Read(t,shield) ? (std::max)(0,shield.points):0);
}
double Speed(TechnoClass& t) {
    if (!t.Is_Foot() || !t.TClass || !t.House) return 0.;
    const auto& foot=static_cast<const FootClass&>(t);
    double value=double(t.TClass->MaxSpeed)*t.House->Speed_Multiplier(t.TClass)*foot.SpeedBias*t.Effects.Speed;
    if (t.Has_Ability(ABILITY_FASTER)) value*=Rule->VeteranSpeed;
    return std::isfinite(value) ? (std::max)(0.,value):0.;
}
bool Visible(const HouseClass& h,const TechnoClass& t) {
    if (h.Is_Ally(t.House)) return true;
    const Cell cell=t.Get_Cell();return t.IsDiscoveredByComputer && Map.Is_Valid(cell) &&
        (t.Cloak!=CLOAKED || Map[cell].Is_Sensed(h.HeapID));
}
WeaponEstimate Weapon(TechnoClass& source,TechnoClass& victim,bool passenger=false) {
    WeaponEstimate out;
    const bool ready=passenger ? source.House && source.TClass && source.IsActive && source.Strength>0 &&
        !source.DestructionSettled && !source.IsSinking && !source.Absorbed && !source.Deactivated &&
        !source.OperatorDeactivated && !source.PowerDeactivated && !source.IsUnderEMP() && !source.IsBeingWarpedOut():Live(source);
    if (!ready || !victim.TClass || victim.IsIronCurtained() || victim.TClass->IsImmune) return out;
    const int index=source.What_Weapon_Should_I_Use(&victim);
    if (unsigned(index)>=TechnoTypeClass::MAX_WEAPONS || !source.Is_Valid_Weapon_Index(index)) return out;
    const auto* data=source.Get_Class_Weapon_Data(index);
    const auto* w=data ? data->Weapon:nullptr;
    if (!w || !w->Bullet || !w->WarheadPtr || w->NeverUse || (passenger && !w->FireInTransport) ||
        (victim.In_Air() ? !w->Bullet->IsAntiAircraft:!w->Bullet->IsAntiGround) ||
        (source.TClass->MaxAmmo>0 && source.Ammo<=0)) return out;
    const auto* wh=w->WarheadPtr;
    double armor=victim.House ? victim.House->GetArmorMultiplier(victim.TClass)*victim.ArmorBias*victim.Effects.Armor:1.;
    if (victim.Has_Ability(ABILITY_STRONGER)) armor*=Rule->VeteranArmor;
    const double firepower=Battle::PayloadFactor(source)*(source.Has_Ability(ABILITY_FIREPOWER) ? Rule->VeteranCombat:1.);
    double damage=double(w->Attack)*firepower*wh->Versus(victim.TClass->Armor);
    Shield::Sample shield{};int shieldArmor=-1;
    if (Shield::Read(victim,shield) && shield.points>0 && Shield::TargetArmor(victim,*wh,shieldArmor)) {
        const double hull=(std::max)(1,victim.Strength),total=hull+shield.points;
        const double versus=(hull*wh->Versus(victim.TClass->Armor)+shield.points*wh->Versus(ArmorType(shieldArmor)))/total;
        damage=double(w->Attack)*firepower*versus;
    }
    if (!(armor>0.) || !std::isfinite(armor) || !(damage>0.) || !std::isfinite(damage)) return out;
    out.damage=damage/armor*(std::max)(1,w->Burst);
    double rof=double(w->ROF)*(source.House ? source.House->ROFBias:1.)*source.Effects.ROF;
    if (source.Has_Ability(ABILITY_ROF)) rof*=Rule->VeteranROF;
    out.rof=std::isfinite(rof) ? (std::max)(1.,rof):1.;
    out.delay=(std::max)(0,source.Arm.Value());
    out.range=w->Range+(victim.In_Air() ? source.TClass->AirRangeBonus:0);
    out.ammunition=source.TClass->MaxAmmo>0 ? double(source.Ammo)/(std::max)(1,w->AmmoCost):-1.;
    out.weapon=w;return out;
}
double Damage(const WeaponEstimate& w,double duration) {
    if (!w.weapon || duration<=w.delay) return 0.;
    double bursts=(duration-w.delay)/w.rof;
    if (w.ammunition>=0) bursts=(std::min)(bursts,w.ammunition);
    return (std::max)(0.,bursts)*w.damage;
}
double Distance(Coord a,Coord b) {
    const double x=double(a.X)-b.X,y=double(a.Y)-b.Y;return std::sqrt(x*x+y*y);
}
struct Member {FootClass* unit;Coord projected;double health,cost;};
struct Neighborhood {
    const HouseClass& owner;int& budget;
    std::map<int,TechnoClass*> actors;
    bool add(TechnoClass* object) {
        if (!object || !Live(*object) || !Visible(owner,*object) || actors.contains(object->Fetch_ID())) return true;
        if (budget<=0) return false;--budget;actors.emplace(object->Fetch_ID(),object);return true;
    }
    bool collect(Cell center,int radius) {
        // Bounded native spatial sources are necessary to include footprint,
        // bridge-deck and airborne combatants without a world-object scan.
        AreaDamage::Cells cells(center,radius);Cell at;
        while (cells.Next(at)) {
            if (!Map.Is_Valid(at)) continue;
            const auto& tile=Map[at];
            for (int layer=0;layer<(tile.IsUnderBridge ? 2:1);++layer)
                for (auto* object=tile.Cell_Occupier(layer!=0);object;object=object->Next)
                    if (object->Is_Techno() && !add(static_cast<TechnoClass*>(object))) return false;
            if (!add(Hull::At(at,tile.IsUnderBridge,true))) return false;
        }
        const Cell low((std::max)(0,int(center.X)-radius-1),(std::max)(0,int(center.Y)-radius-1));
        const Cell high((std::min)(MAP_CELL_W-1,int(center.X)+radius+1),(std::min)(MAP_CELL_H-1,int(center.Y)+radius+1));
        const int first=AircraftTracker.GetVectorIndex(low),last=AircraftTracker.GetVectorIndex(high);
        if (first<0 || last<0 || first>=400 || last>=400) return false;
        for (int y=first/20;y<=last/20;++y) for (int x=first%20;x<=last%20;++x) {
            const auto& bin=AircraftTracker.TrackerVectors[y*20+x];
            for (int i=0;i<bin.Count();++i) if (!add(bin[i])) return false;
        }
        return true;
    }
};
}
static PH_ExchangeV1 Exchange(TeamClass& team,FootClass& leader,TechnoClass& target,int& scanBudget) {
    using namespace ExchangeForecast;
    PH_ExchangeV1 out{};out.health=Health(target);
    out.eligible=Live(target) && Visible(*team.House,target) && TeamCombatOrders::CanAttack(leader,target) && !target.IsIronCurtained();
    std::vector<Member> members;
    double totalCost=0,totalHealth=0,teamDamage=0,travelCost=0;bool leaderRange=false;
    const Coord goal=target.Center_Coord();
    for (auto* member=team.Get_Member();member;member=member->Member) {
        if (!Live(*member) || member->House!=team.House) continue;
        const double cost=(std::max)(0,member->TClass->Cost_Of(member->House)),health=Health(*member);
        totalCost+=cost;totalHealth+=health;
        const auto shot=Weapon(*member,target);const double distance=member->Distance(&target),speed=Speed(*member);
        const double travel=distance>shot.range ? (speed>0 ? (distance-shot.range)/speed:double(settings.horizon)+1.):0.;
        if (member==&leader) leaderRange=shot.weapon && distance<=shot.range;
        if (shot.weapon && TeamCombatOrders::CanAttack(*member,target)) teamDamage+=Damage(shot,settings.horizon-travel);
        if (member->TClass->OpenTopped) for (auto* p=member->Cargo.Attached_Object();p;p=static_cast<FootClass*>(p->Next)) {
            const auto passenger=Weapon(*p,target,true);
            if (passenger.weapon) teamDamage+=Damage(passenger,settings.horizon-travel);
        }
        const auto from=member->Center_Coord();const double length=Distance(from,goal);
        const double advance=length>0 ? (std::clamp)((std::min)(speed*settings.horizon,(std::max)(0.,length-shot.range))/length,0.,1.):0.;
        const Coord projected(int(from.X+(goal.X-from.X)*advance),int(from.Y+(goal.Y-from.Y)*advance),from.Z);
        members.push_back({member,projected,health,cost});travelCost+=cost*(std::min)(double(settings.horizon),travel);
    }
    if (members.empty()) return out;
    Neighborhood neighborhood{*team.House,scanBudget,{}};
    const int radius=(std::clamp)(settings.threat_radius,2,32);
    if (!neighborhood.collect(leader.Get_Cell(),radius) || !neighborhood.collect(target.Get_Cell(),radius)) return out;
    const Coord origin=leader.Center_Coord();
    if (Distance(origin,goal)>radius*CELL_LEPTON_W*2.) {
        const Cell middle=Coord((origin.X+goal.X)/2,(origin.Y+goal.Y)/2,origin.Z).As_Cell();
        if (!neighborhood.collect(middle,radius)) return out;
    }
    double assisted=0,loss=0;
    for (const auto& [id,actor]:neighborhood.actors) {
        bool ours=false;for (const auto& member:members) if (member.unit==actor) {ours=true;break;}
        if (ours) continue;
        const bool allied=team.House->Is_Ally(actor->House);
        if (allied && actor->TarCom==&target) {
            const auto shot=Weapon(*actor,target);
            const double travel=actor->Distance(&target)>shot.range ? (Speed(*actor)>0 ? (actor->Distance(&target)-shot.range)/Speed(*actor):settings.horizon+1.):0.;
            assisted+=Damage(shot,settings.horizon-travel);
        }
        double worst=0.;
        for (const auto& member:members) {
            const auto shot=Weapon(*actor,*member.unit);if (!shot.weapon) continue;
            double duration=settings.horizon;
            if (allied) {
                const auto* fire=actor->TarCom ? dynamic_cast<const TechnoClass*>(static_cast<const AbstractClass*>(actor->TarCom)):nullptr;
                if (!fire || !shot.weapon->WarheadPtr->AffectsAllies) continue;
                const double spread=(std::max)(0.,double(shot.weapon->WarheadPtr->SpreadFactor))*CELL_LEPTON_W;
                if (Distance(fire->Center_Coord(),member.projected)>spread) continue;
            } else {
                const double now=actor->Distance(member.unit),future=Distance(actor->Center_Coord(),member.projected);
                const double distance=(std::min)(now,future),speed=Speed(*actor);
                if (distance>shot.range) {
                    if (speed<=0) continue;
                    duration-=(distance-shot.range)/speed;
                }
            }
            const double damage=Damage(shot,duration);
            worst=(std::max)(worst,member.cost*(std::min)(1.,damage/member.health));
        }
        loss+=worst;
    }
    const double totalDamage=teamDamage+assisted;
    const double targetValue=(std::max)(0,target.TClass->Cost_Of(target.House));
    out.known=1;out.in_range=leaderRange;out.dps=totalDamage/(std::max)(1,settings.horizon);
    out.reward=targetValue*(std::min)(1.,totalDamage/out.health);
    // Nearby hostile exchanges and projected allied area-fire risk share one
    // loss budget. An allied finisher reduces our expected exposure duration.
    const double killFraction=totalDamage>0 ? (std::min)(1.,out.health/totalDamage):1.;
    out.loss=(std::min)(totalCost,loss*killFraction);
    out.travel=totalCost>0 ? travelCost/totalCost/(std::max)(1,settings.horizon):0.;
    return out;
}
