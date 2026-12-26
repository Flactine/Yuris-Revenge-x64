// SPDX-License-Identifier: GPL-3.0-or-later
// Native motion/coverage facts; no expansion, support or budget ownership.
namespace GameExtensions::AIField {
namespace {
struct DefenseCoverage {
    int owner=-1;bool dirty=true;std::vector<Coord> anchors;std::vector<int> bins;
};
DefenseCoverage defenseCoverage[32];
std::map<int,std::set<int>> defenseRegions;
constexpr int DefenseBin=16,DefensePitch=(MAP_CELL_W+DefenseBin-1)/DefenseBin;
int DefenseRegion(Cell cell) {return int(cell.Y)/DefenseBin*DefensePitch+int(cell.X)/DefenseBin;}
void ClearDefensePrediction() {
    defenseRegions.clear();for (auto& value:defenseCoverage) value={};
}
void PrepareDefenseIdentities() {
    if (defenseIdentitiesReady) return;
    defenseIdentitiesReady=true;const auto authored=spacing;
    // Configuration-derived closure, once after all placement forms bind.
    // Only positive spacing roots require a type-directory pass.
    for (const auto& [root,gap]:authored) {
        if (unsigned(root)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[root]) continue;
        std::vector<int> family;
        const auto* main=BuildingTypes[root];
        for (int i=0;i<BuildingTypes.Count();++i) if (const auto* actual=BuildingTypes[i]; actual &&
            (i==root || RuleViews::CountsAs(main,actual) || RuleViews::CountsAs(actual,main))) family.push_back(i);
        for (const int actual:family) {
            spacing[actual]=(std::max)(spacing[actual],gap);
            auto& joined=defenseFamilies[actual];joined.insert(joined.end(),family.begin(),family.end());
        }
    }
    for (auto& [id,family]:defenseFamilies) {
        std::sort(family.begin(),family.end());family.erase(std::unique(family.begin(),family.end()),family.end());
    }
}
void DefenseCoverageChanged(const YR::Common::ObjectNotice& notice) {
    if (notice.subject.kind!=RTTI_BUILDING) return;
    // At most 32 player slots; invalidation only marks copied metadata.
    for (auto& coverage:defenseCoverage)
        if (coverage.owner==notice.ownerId || coverage.owner==notice.previousOwnerId) coverage.dirty=true;
}
void RefreshDefenseCoverage(HouseClass& house) {
    if (unsigned(house.HeapID)>=32) return;
    auto& coverage=defenseCoverage[house.HeapID];
    if (!coverage.dirty && coverage.owner==house.Fetch_ID()) return;
    for (const int bin:coverage.bins) {
        const auto it=defenseRegions.find(bin);
        if (it!=defenseRegions.end()) {it->second.erase(house.HeapID);if (it->second.empty()) defenseRegions.erase(it);}
    }
    coverage={house.Fetch_ID(),false,{},{}};
    if (!config.reactive || !Active(&house)) return;
    std::set<int> bins;
    const int radius=(std::clamp)(int(std::ceil(config.defense_lookahead))*2+2,4,130);
    // Rebuild only after this owner's building lifecycle changes. Native
    // base buildings are the required source; no per-frame roster walk.
    for (int i=0;i<house.Buildings.Count();++i) {
        const auto* b=house.Buildings[i];
        if (!Live(b) || b->IsInLimbo || b->House!=&house || b->Class->IsWall || b->Class->ToOverlay) continue;
        coverage.anchors.push_back(b->Center_Coord());const auto at=b->Get_Cell();
        const int left=(std::max)(0,int(at.X)-radius)/DefenseBin;
        const int top=(std::max)(0,int(at.Y)-radius)/DefenseBin;
        const int right=(std::min)(MAP_CELL_W-1,int(at.X)+radius)/DefenseBin;
        const int bottom=(std::min)(MAP_CELL_H-1,int(at.Y)+radius)/DefenseBin;
        for (int y=top;y<=bottom;++y) for (int x=left;x<=right;++x) bins.insert(y*DefensePitch+x);
    }
    coverage.bins.assign(bins.begin(),bins.end());
    for (const int bin:coverage.bins) defenseRegions[bin].insert(house.HeapID);
}
bool VisibleThreat(const HouseClass& house,const TechnoClass& source) {
    if (!Live(&source) || source.IsInLimbo || house.Is_Ally(source.House) || !source.IsDiscoveredByComputer ||
        (!source.Get_Primary_Weapon() && !source.Get_Secondary_Weapon())) return false;
    const Cell at=source.Get_Cell();return Map.Is_Valid(at) && (source.Cloak!=CLOAKED || Map[at].Is_Sensed(house.HeapID));
}
bool PredictedNearBase(const HouseClass& house,const TechnoClass& source,Coord* anchor) {
    if (unsigned(house.HeapID)>=32) return false;
    const auto& coverage=defenseCoverage[house.HeapID];if (coverage.owner!=house.Fetch_ID()) return false;
    const Coord position=source.Get_Coord();double vx=0,vy=0;
    if (source.Is_Foot()) {
        const auto& motion=static_cast<const FootClass&>(source).AIDefenseMotion;
        if (motion.valid && motion.elapsed>0 && Frame>=motion.frame && Frame-motion.frame<=30) {
            vx=double(motion.dx)/motion.elapsed;vy=double(motion.dy)/motion.elapsed;
        }
    }
    const double horizon=(std::clamp)(config.defense_predict,0,600);
    const double cap=(std::clamp)(config.defense_lookahead,1.,64.)*CELL_LEPTON_W;
    const double speed=std::sqrt(vx*vx+vy*vy);
    const double time=speed>0 ? (std::min)(horizon,cap/speed):0.;
    const double reach=cap*cap;double best=reach;bool found=false;
    for (const auto& base:coverage.anchors) {
        const double x=double(position.X)-base.X,y=double(position.Y)-base.Y;
        const double moving=vx*vx+vy*vy;
        const double t=moving>0 ? (std::clamp)(-(x*vx+y*vy)/moving,0.,time):0.;
        const double dx=x+vx*t,dy=y+vy*t,distance=dx*dx+dy*dy;
        if (distance<=best) {best=distance;found=true;if (anchor) *anchor=base;}
    }
    return found;
}
TechnoClass* ReactiveThreat(HouseClass& house,bool& underAttack) {
    RefreshDefenseCoverage(house);underAttack=Frame<=house.AIReactive.under_attack_until && house.AIReactive.under_attack_until>0;
    auto* actual=house.AIAttacker;
    if (actual && Frame>=house.AIJobs.incident_frame && Frame-house.AIJobs.incident_frame<=config.defense_quiet &&
        VisibleThreat(house,*actual) && PredictedNearBase(house,*actual)) return actual;
    auto* predicted=house.AIPredictedThreat;
    if (predicted && Frame>=house.AIReactive.frame && Frame-house.AIReactive.frame<=90 &&
        VisibleThreat(house,*predicted) && PredictedNearBase(house,*predicted)) return predicted;
    return nullptr;
}
}
void ObserveDefenseMotion(FootClass& unit) {
    if (config.mode!=2 || !config.reactive || !Service() || ((unsigned(Frame)+unsigned(unit.Fetch_ID()))&7u)) return;
    auto& motion=unit.AIDefenseMotion;const auto position=unit.Get_Coord();
    if (unit.IsInLimbo || !Live(&unit)) {motion={position.X,position.Y,Frame,0,0,0,0};return;}
    const int elapsed=Frame-motion.frame;
    if (elapsed>0) {
        const int64_t x=int64_t(position.X)-motion.x,y=int64_t(position.Y)-motion.y;
        const bool plausible=elapsed<=90 && x*x+y*y<=int64_t(8*CELL_LEPTON_W)*(8*CELL_LEPTON_W);
        motion={position.X,position.Y,Frame,plausible ? int(x):0,plausible ? int(y):0,elapsed,int(plausible)};
    }
    const Cell cell=position.As_Cell();if (!Map.Is_Valid(cell)) return;
    const auto region=defenseRegions.find(DefenseRegion(cell));if (region==defenseRegions.end()) return;
    // Movement observes only coverage owners in this local coarse bin.
    for (const int slot:region->second) {
        auto* house=unsigned(slot)<unsigned(Houses.Count()) ? Houses[slot]:nullptr;
        if (!house || !Active(house) || !VisibleThreat(*house,unit)) continue;
        Coord anchor;if (!PredictedNearBase(*house,unit,&anchor)) continue;
        const int64_t dx=int64_t(position.X)-anchor.X,dy=int64_t(position.Y)-anchor.Y;
        const int distance=int((std::min)(int64_t(INT_MAX),dx*dx+dy*dy));
        auto& state=house->AIReactive;
        if (house->AIPredictedThreat!=&unit && house->AIPredictedThreat && Frame-state.frame<=30 && distance>=state.distance) continue;
        house->AIPredictedThreat=&unit;state.frame=state.last_threat=Frame;state.distance=distance;
        state.anchor_x=anchor.X;state.anchor_y=anchor.Y;
    }
}
void DefenseDamaged(TechnoClass& victim,TechnoClass* source) {
    if (config.mode!=2 || !config.reactive || !source || victim.Fetch_RTTI()!=RTTI_BUILDING || !Active(victim.House) ||
        !VisibleThreat(*victim.House,*source)) return;
    auto& house=*victim.House;RefreshDefenseCoverage(house);
    auto& state=house.AIReactive;state.under_attack_until=Frame>INT_MAX-120 ? INT_MAX:Frame+120;
    state.frame=state.last_threat=Frame;state.anchor_x=victim.Get_Coord().X;state.anchor_y=victim.Get_Coord().Y;
    house.AIPredictedThreat=source;
}
bool DefensePlacement(HouseClass& house,const BuildingTypeClass& type,Cell& out) {
    bool attacked=false;auto* target=ReactiveThreat(house,attacked);
    if (!target || !VisibleThreat(house,*target)) return false;
    Coord anchor;if (!PredictedNearBase(house,*target,&anchor)) return false;
    const auto actual=target->Center_Coord();const Cell center=anchor.As_Cell();
    int range=0;
    for (int i=0;i<2;++i) {
        const auto* data=type.GetWeapon(i);const auto* weapon=data ? data->Weapon:nullptr;
        if (weapon && weapon->Bullet && weapon->WarheadPtr && weapon->WarheadPtr->Versus(target->TClass->Armor)>0 &&
            (target->In_Air() ? weapon->Bullet->IsAntiAircraft:weapon->Bullet->IsAntiGround)) range=(std::max)(range,weapon->Range);
    }
    if (range<=0) return false;
    for (int n=0;n<24;++n) {
        const int ordinal=house.AIReactive.site_cursor++%2401;
        if (house.AIReactive.site_cursor>=2401) house.AIReactive.site_cursor%=2401;
        // Center-first square rings let the first bounded review find a
        // nearby legal site; later reviews continue outward deterministically.
        int ring=0;while ((2*ring+1)*(2*ring+1)<=ordinal) ++ring;
        int x=0,y=0;
        if (ring) {
            const int edge=2*ring,offset=ordinal-(edge-1)*(edge-1);
            const int side=offset/edge,step=offset%edge;
            if (side==0) {x=-ring+step;y=-ring;}
            else if (side==1) {x=ring;y=-ring+step;}
            else if (side==2) {x=ring-step;y=ring;}
            else {x=-ring;y=ring-step;}
        }
        const Cell cell=center+Cell(x,y);
        if (!Map.Is_Valid(cell) || !Map.In_Radar(cell) || !type.Legal_Placement(cell,&house) ||
            !house.FUN_0050B760(&type,cell) || !AllowedSite(house,type,cell)) continue;
        const Coord position=Map[cell].Center_Coord();
        const int64_t dx=int64_t(position.X)+(type.Width()-1)*CELL_LEPTON_W/2-actual.X;
        const int64_t dy=int64_t(position.Y)+(type.Height(false)-1)*CELL_LEPTON_W/2-actual.Y;
        if (dx*dx+dy*dy>int64_t(range)*range) continue;
        out=cell;return true;
    }
    return false;
}
}
