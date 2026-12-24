// Keep the synchronized target in TarCom, the guard cell in NavCom and
// only the geometric state in the aircraft image. No borrowed target survives.
namespace AirGuard {
using namespace GameExtensions::Intercept;
using P=GameExtensions::Intercept::Point;
P Location(const Coord& p) { return {p.X,p.Y,p.Z}; }
bool Allowed(P p)
{
	return unsigned(p.X)<MAP_CELL_W*CELL_LEPTON && unsigned(p.Y)<MAP_CELL_H*CELL_LEPTON &&
		Map.In_Radar(Coord(p.X,p.Y,0).As_Cell());
}
void Steer(AircraftClass& plane,P p)
{
	if (Allowed(p)) plane.Locomotion->Move_To(Coord(p.X,p.Y,p.Z));
}
int Weapon(AircraftClass& plane,TechnoClass* target)
{
	if (!target || target==&plane || !target->Is_Foot() || !target->IsActive || target->Strength<=0 ||
		target->IsInLimbo || !target->In_Air() || !plane.House || !target->House ||
		plane.House->Is_Ally(target->House) || target->Visual_Character(true,plane.House)==VISUAL_HIDDEN) return -1;
	const int slot=plane.What_Weapon_Should_I_Use(target);
	if (slot<0 || !plane.Is_Valid_Weapon_Index(slot)) return -1;
	const auto* data=plane.Get_Class_Weapon_Data(slot);
	if (!data || !data->Weapon) return -1;
	const int e=plane.TechnoClass::Can_Fire(target,slot,true);
	return e==FIRE_CANT || e==FIRE_ILLEGAL ? -1 : slot;
}
TechnoClass* Acquire(AircraftClass& plane,const Coord& center,double radius)
{
	// Only scan local air bins on an idle fighter's staggered 15-frame tick.
	// Count locks once, then rank by allied pressure, distance and stable ID.
	// Direct bins leave the native threat query's mutable cursor untouched.
	const int reach=int(std::ceil(radius/256.));
	const Cell cell=center.As_Cell();
	const int first=AircraftTracker.GetVectorIndex(cell-Cell(reach,reach));
	const int last=AircraftTracker.GetVectorIndex(cell+Cell(reach,reach));
	const auto visit=[&](auto accept) {
		for (int y=first/20;y<=last/20;++y) for (int x=first%20;x<=last%20;++x) {
			auto& bin=AircraftTracker.TrackerVectors[y*20+x];
			for (int i=0;i<bin.Count();++i) if (auto* u=bin[i]) accept(u);
		}
	};
	std::unordered_map<const AbstractClass*,int> locks;
	visit([&](TechnoClass* u) {
		if (u!=&plane && u->House==plane.House && u->TarCom && u->Fetch_RTTI()==RTTI_AIRCRAFT &&
			u->IsActive && !u->IsInLimbo && u->Strength>0) {
			const auto* cfg=GameExtensions::Units::Traits(u->TClass->Name());
			if (cfg && (cfg->flags&YR_ORBIT_INTERCEPT)) ++locks[u->TarCom];
		}
	});
	TechnoClass* best=nullptr;
	int load=INT_MAX;
	double distance=0;
	visit([&](TechnoClass* u) {
		if (DistanceSquared(Location(u->PositionCoord),Location(center))>radius*radius) return;
		const auto it=locks.find(u);
		const int assigned=it==locks.end() ? 0 : it->second;
		const double d=DistanceSquared(Location(plane.PositionCoord),Location(u->PositionCoord));
		if (best && (assigned>load || (assigned==load && (d>distance ||
			(d==distance && u->Fetch_ID()>=best->Fetch_ID()))))) return;
		if (Weapon(plane,u)>=0) { best=u; distance=d; load=assigned; }
	});
	return best;
}
bool Tick(AircraftClass& plane,const Coord& center,const YR_UnitFlightV1& settings)
{
	auto& motion=plane.Intercept;
	const P here=Location(plane.PositionCoord),base=Location(center);
	auto* target=plane.TarCom && plane.TarCom->Is_Techno() ? static_cast<TechnoClass*>(plane.TarCom) : nullptr;
	const double guard=settings.guard_radius*256.,limit=guard+settings.chase_extra*256.;
	if (Weapon(plane,target)<0 || (!motion.manual && (DistanceSquared(here,base)>limit*limit ||
		DistanceSquared(Location(target->PositionCoord),base)>limit*limit))) {
		if (plane.TarCom) plane.Assign_Target(nullptr);
		target=nullptr;
		motion.manual=false;
	}
	if (motion.InPass()) {
		Steer(plane,motion.AdvancePass(here));
		return true;
	}
	if (!target && (unsigned(Frame)+unsigned(plane.Fetch_ID()))%15==0 &&
		DistanceSquared(here,base)<=guard*guard) {
		target=Acquire(plane,center,guard);
		if (target) plane.Assign_Target(target);
	}
	if (!target) { motion.Sample(here); return false; }
	const P point=Location(target->PositionCoord);
	const double speed=motion.ApproachSpeed(here,point);
	motion.Sample(here);
	Steer(plane,point);
	if (speed<=0 || plane.IsToSpendAmmo || int(plane.Arm)>0 || plane.Passenger ||
		plane.Cargo.Is_Something_Attached() || !FlightRounds(plane)) return true;
	const int slot=plane.What_Weapon_Should_I_Use(target);
	if (slot<0 || !plane.Is_Valid_Weapon_Index(slot) || plane.TechnoClass::Can_Fire(target,slot,true)!=FIRE_OK) return true;
	const int id=plane.Fetch_ID();
	if (!plane.Fire_At(target,slot) || TargetTracker[id]!=&plane || !plane.IsActive || plane.Strength<=0) return true;
	if (plane.Ammo>0 && !CounterAmmo(plane)) plane.IsToSpendAmmo=true;
	const double radius=std::clamp(double(GameExtensions::FlightPath::Radius(0,plane.Class->MaxSpeed,plane.Class->ROT)),256.,4096.);
	motion.StartPass(here,point,speed,radius,settings,Allowed);
	Steer(plane,motion.Exit);
	return true;
}
}
