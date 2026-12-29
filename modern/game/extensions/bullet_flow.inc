// SPDX-License-Identifier: GPL-3.0-or-later
// Included in bullet.cpp. Only clocks, counters and original target lane
// survive a save. No borrowed extension data or native references are kept.
#include "flight_search.h"
namespace {
TVelocity3D<double> BulletFacing(const BulletClass& b) {
    TVelocity3D<double> v=b.Velocity;
    if (b.Flow.facingX || b.Flow.facingY || b.Flow.facingZ) {
        v.X=b.Flow.facingX;v.Y=b.Flow.facingY;v.Z=b.Flow.facingZ;
    }
    if (b.Class->TrajectoryFacingOnPlane || b.Class->TrajectoryFacing==1) v.Z=0.;
    return v;
}
void UpdateBulletFacing(BulletClass& b,bool initial=false) {
    const auto* type=b.Class;
    if (!type || (!type->TrajectoryFacing && !type->TrajectoryBulletROT && !type->TrajectoryFacingOnPlane)) return;
    auto& f=b.Flow;
    double x=f.facingX,y=f.facingY,z=f.facingZ;
    double old=std::sqrt(x*x+y*y+z*z);
    if (initial || old<1.e-10) {
        x=b.Velocity.X;y=b.Velocity.Y;z=type->TrajectoryFacingOnPlane ? 0.:b.Velocity.Z;
        old=std::sqrt(x*x+y*y+z*z);
        if (old<1.e-10) {x=b.TargetCoords.X-b.SourceCoords.X;y=b.TargetCoords.Y-b.SourceCoords.Y;z=0.;old=std::hypot(x,y);}
        if (old<1.e-10) {x=1.;y=z=0.;old=1.;}
        f.facingX=x/old;f.facingY=y/old;f.facingZ=z/old;
        if (initial) return;
    }
    if (type->TrajectoryFacing==2) return; // Stable
    x=f.facingX;y=f.facingY;z=f.facingZ;
    constexpr double unit=6.2831853071795864769/256.;
    if (type->TrajectoryFacing==1) {
        const double angle=std::atan2(y,x)+type->TrajectoryBulletROT*unit;
        f.facingX=std::cos(angle);f.facingY=std::sin(angle);f.facingZ=0.;return;
    }
    double dx=b.Velocity.X,dy=b.Velocity.Y,dz=b.Velocity.Z;
    if (type->TrajectoryFacing==3 || type->TrajectoryFacing==4) {
        const auto target=type->TrajectoryFacing==3 && b.TarCom ? b.TarCom->As_Coord():b.TargetCoords;
        dx=double(target.X)-b.PositionCoord.X;dy=double(target.Y)-b.PositionCoord.Y;dz=double(target.Z)-b.PositionCoord.Z;
    } else if (type->TrajectoryFacing==5 || type->TrajectoryFacing==6) {
        const auto* firer=b.Firing_Unit();
        if (!firer || !firer->TClass) return;
        const auto direction=type->TrajectoryFacing==6 && firer->TClass->IsTurretEquipped ?
            firer->SecondaryFacing.Current():firer->PrimaryFacing.Current();
        const double angle=-direction.As_Radian();
        dx=std::cos(angle);dy=std::sin(angle);dz=0.;
    }
    if (type->TrajectoryFacingOnPlane) {z=dz=0.;}
    const double length=std::sqrt(dx*dx+dy*dy+dz*dz);
    if (length<1.e-10) return;
    dx/=length;dy/=length;dz/=length;
    if (type->TrajectoryBulletROT>0) {
        const double current=std::sqrt(x*x+y*y+z*z);
        if (current<1.e-10) {x=dx;y=dy;z=dz;}
        else {x/=current;y/=current;z/=current;}
        const double dot=std::clamp(x*dx+y*dy+z*dz,-1.,1.);
        const double angle=std::acos(dot),limit=type->TrajectoryBulletROT*unit;
        if (angle>limit) {
            double ax=y*dz-z*dy,ay=z*dx-x*dz,az=x*dy-y*dx;
            double magnitude=std::sqrt(ax*ax+ay*ay+az*az);
            if (magnitude<1.e-10) {ax=-y;ay=x;az=0.;magnitude=std::hypot(ax,ay);}
            if (magnitude<1.e-10) {ax=1.;ay=az=0.;magnitude=1.;}
            ax/=magnitude;ay/=magnitude;az/=magnitude;
            const double co=std::cos(limit),si=std::sin(limit);
            dx=x*co+(ay*z-az*y)*si;dy=y*co+(az*x-ax*z)*si;dz=z*co+(ax*y-ay*x)*si;
        }
    }
    f.facingX=dx;f.facingY=dy;f.facingZ=dz;
}
const YR_BFlightRulesV1* FlightProfile(BulletClass& b,unsigned* search=nullptr) {
    using namespace GameExtensions::Battle;
    if (!b.Class || !Enabled(YR_B_FLIGHT_RULES)) return nullptr;
    auto e=Native(YR_B_FLIGHT_RULES,0,b.Firing_Owner(),b.Firing_Unit(),b.TarCom);
    if (!e.owner.generation) ProjectileContext(e); // asset lookup even after owner removal
    e.type_index=b.Class->Fetch_ID();
    e.instance=b.Fetch_ID();
    const auto reply=Decide(e);
    const auto* v=reply.flight_rules;
    if (!v || reply.value!=1 || unsigned(v->weapons)>YR_B_FLOW_MAX || unsigned(v->groups)>YR_B_FLOW_MAX ||
        unsigned(v->turnCount)>YR_B_FLOW_MAX || (v->cycles && (!v->groups || !v->weapons)) ||
        !std::isfinite(v->edge) || !std::isfinite(v->attenuation) ||
        v->minimum<0 || v->maximum<v->minimum || v->maximum>524288 ||
        unsigned(v->segments)>65536 || v->radius>524288) return nullptr;
    if (search) {
        *search=reply.count&(YR_B_DISPERSE_HOUSES|YR_B_USE_DISPERSE_COORD);
        if (b.Class->TrajectoryFlags&YR_SHOT_MISSILE) *search|=reply.count&(YR_B_SEEK_FORWARD|YR_B_SEEK_LOCKED);
    }
    return v;
}
// Walk cell boundary crossings in parametric order. Cost is proportional
// to the crossed cells, never the size of the map. The target cell itself
// is included even when the weapon exhausts its fuel on the same tick.
bool ClipFlight(BulletClass& b,Coord& end,TechnoClass*& blocker) {
    const auto* type=b.Class;
    const auto mask=b.AntiUndergroundShot ? (b.Flow.barriers & ~4u) : b.Flow.barriers;
    const bool missile=(type->TrajectoryFlags&YR_SHOT_MISSILE) && !b.AntiUndergroundShot;
    const auto hitsFloor=[&](const CellClass* tile) {
        return !(type->TrajectoryFlags&YR_SHOT_IGNORE_WATER_FLOOR) || tile->Land_Type()!=LAND_WATER;
    };
    const auto endpoint=[&]() {
        // Mix OnDetonateUpdate tests the final position even without
        // SubjectToGround. Preserve the 16-lepton tolerance on this path.
        if (!(mask&4) && !missile) return false;
        if (!Map.Is_Valid(end.As_Cell()) || !hitsFloor(&Map[end])) return false;
        const int floor=Map.Get_Height_GL(end);
        if ((mask&4) ? end.Z>=floor : end.Z+16>floor) return false;
        end.Z=floor;
        return true;
    };
    if (!mask && !type->SubjectToWalls && !type->SubjectToCliffs) return endpoint();
    const Coord start=b.PositionCoord;
    if (!Map.Is_Valid(start.As_Cell()) || !Map.Is_Valid(end.As_Cell())) return false;
    const auto source=Map.Is_Valid(b.SourceCoords.As_Cell()) ? &Map[b.SourceCoords] : &Map[start];
    const auto target=Map.Is_Valid(b.TargetCoords.As_Cell()) ? &Map[b.TargetCoords] : &Map[end];
    auto* owner=b.Firing_Owner();
    auto* last=&Map[start];
    const Coord delta=end-start;
    const int dx=std::abs(delta.X),dy=std::abs(delta.Y);
    const int sx=delta.X<0 ? -1:1, sy=delta.Y<0 ? -1:1;
    int nx=delta.X<0 ? start.X%CELL_LEPTON+1 : CELL_LEPTON-start.X%CELL_LEPTON;
    int ny=delta.Y<0 ? start.Y%CELL_LEPTON+1 : CELL_LEPTON-start.Y%CELL_LEPTON;
    Cell cell=start.As_Cell();
    const Cell dest=end.As_Cell();
    Coord at=start;
    for (;;) {
        if (!Map.Is_Valid(cell)) return false;
        auto* tile=&Map[cell];
        if (tile!=last && ((type->SubjectToWalls && TrajectoryHelper::IsWallHit(source,tile,target,owner)) ||
            (type->SubjectToCliffs && TrajectoryHelper::IsCliffHit(source,last,tile)))) {
            end=at;return true;
        }
        // Mix Missile::CanHitGroundAt exempts only the water floor at
        // this sample. Keep walls, cliffs and occupants on the same ray.
        if ((mask&4) && (tile!=&Map[start] || delta.Z<0) && hitsFloor(tile)) {
            const int floor=Map.Get_Height_GL(at);
            if (at.Z<floor || (at.Z==floor && delta.Z<0)) {end=at;end.Z=floor;return true;}
        }
        if (mask&3) {
            for (int deck=0;deck<2;++deck) {
                for (auto* o=tile->Cell_Occupier(deck!=0);o;o=o->Next) {
                    auto* t=As_Techno(o);
                    if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0 || t==b.Firing_Unit() ||
                        (owner && owner->Is_Ally(t->House) && t!=b.TarCom)) continue;
                    if (t->Fetch_RTTI()==RTTI_BUILDING) {
                        if (static_cast<BuildingClass*>(t)->Class->IsInvisibleInGame ||
                            !(mask&(t->IsStrange() ? 2:1))) continue;
                    } else if (!(mask&2) || (t->Fetch_RTTI()!=RTTI_UNIT && t->Fetch_RTTI()!=RTTI_AIRCRAFT)) continue;
                    blocker=t;end=at;return true;
                }
            }
        }
        if (cell==dest) break;
        last=tile;
        const auto a=int64_t(nx)*dy, c=int64_t(ny)*dx;
        const bool x=cell.X!=dest.X && (cell.Y==dest.Y || a<=c);
        const bool y=cell.Y!=dest.Y && (cell.X==dest.X || c<=a);
        const int num=x ? nx:ny, den=x ? dx:dy;
        if (!den) return false;
        if (x) {cell.X+=sx;nx+=CELL_LEPTON;}
        if (y) {cell.Y+=sy;ny+=CELL_LEPTON;}
        at=start+Coord(int(int64_t(delta.X)*num/den),int(int64_t(delta.Y)*num/den),int(int64_t(delta.Z)*num/den));
    }
    return endpoint();
}
// One synchronized range draw and one angle draw per inaccurate launch.
// PATH and CREATE only read the saved vector, including after a reload.
Coord LaunchScatter(const BulletClass& b,const Coord& aim) {
    if (!Scen || !Rule) return Coord(0,0,0);
    const auto* type=b.Class;
    double factor=1.;
    if (type->FlakScatter) {
        const int range=b.WeaponType ? int(b.WeaponType->Range):10*CELL_LEPTON;
        if (range<=0) return Coord(0,0,0);
        const double x=double(aim.X)-b.SourceCoords.X,y=double(aim.Y)-b.SourceCoords.Y,z=double(aim.Z)-b.SourceCoords.Z;
        factor=std::sqrt(x*x+y*y+z*z)/range;
    }
    const auto scale=[&](int n) {return int(std::clamp(n*factor,0.,double(MAP_CELL_W*CELL_LEPTON)));};
    const int lo=scale(type->Scatter_Min(Rule->BallisticScatter));
    const int hi=(std::max)(lo,scale(type->Scatter_Max(Rule->BallisticScatter)));
    const int length=Scen->RandomNumber(lo,hi);
    const double angle=Random_Double(0.,6.283185307179586);
    return Coord(int(length*std::cos(angle)),int(length*std::sin(angle)),0);
}
// Preserve the actual burst/port offset. Later shots may have advanced
// BurstIndex or used another weapon before this virtual path finishes.
int ShotHeading(const TechnoClass& t,bool turret) {
    return int((turret ? t.Turret_Facing():t.PrimaryFacing.Current()).As_Dir32());
}
void CaptureShotMuzzle(BulletClass& b) {
    auto* shooter=b.Firing_Unit();
    auto* parent=ShotCarrier(shooter);
    if (!b.Flow.muzzle || !parent || !parent->TClass || parent->Fetch_ID()<=0) return;
    auto muzzle=b.SourceCoords;
    bool turret=parent->TClass->IsTurretEquipped;
    if (parent!=shooter) {
        int x{},y{},z{};
        if (GameExtensions::Modules::FiringPort(parent->TClass,0,x,y,z)&YR_PORT_ON_BODY) turret=false;
        if (parent->TClass->OpenTopped && shooter->Transporter!=parent) {
            // ShotCarrier already validated the depth. Resolve only this
            // rider's position in the carrier's own manifest, once at birth.
            auto* rider=shooter;
            while (rider->Transporter!=parent) rider=rider->Transporter;
            const int seat=parent->Cargo.IndexOf(rider);
            if (seat>0) muzzle=parent->TechnoClass::Fire_Coord(-seat,Coord(0,0,0));
        }
    }
    const auto delta=muzzle-parent->Render_Coord();
    b.Flow.mountID=turret ? parent->Fetch_ID():-parent->Fetch_ID();
    b.Flow.mountAngle=ShotHeading(*parent,turret);
    b.Flow.mountX=delta.X;
    b.Flow.mountY=delta.Y;
    b.Flow.mountZ=delta.Z;
}
Coord ShotMuzzle(const BulletClass& b) {
    const auto& f=b.Flow;
    if (!f.mountID) return b.SourceCoords;
    auto* parent=ShotCarrier(b.Firing_Unit());
    if (!parent || !parent->TClass || parent->Fetch_ID()!=std::abs(f.mountID)) return b.SourceCoords;
    const int turn=ShotHeading(*parent,f.mountID>0)-f.mountAngle;
    Coord offset(f.mountX,f.mountY,f.mountZ);
    if (turn) {
        const double angle=turn*(6.283185307179586/32.);
        const double c=std::cos(angle),s=std::sin(angle);
        offset.X=int(std::lround(f.mountX*c-f.mountY*s));
        offset.Y=int(std::lround(f.mountX*s+f.mountY*c));
    }
    return parent->Render_Coord()+offset;
}
void TrackMarginal(BulletClass&);
// Resolve the shot once in world coordinates. PATH and post-load updates
// then use the same native TargetCoords, never another random scatter.
Coord BombardAim(BulletClass& b,Coord aim,bool deferred=false) {
    unsigned options=0;
    const auto* profile=FlightProfile(b,&options);
    // Resolve UseDisperseCoord from the CHILD profile before any trajectory
    // callback. An opt-out breaks the port chain for all later generations.
    if (!deferred && b.Flow.dispersed && !(options&YR_B_USE_DISPERSE_COORD)) {
        auto& f=b.Flow;
        f.muzzle=f.mountID=f.mountAngle=f.mountX=f.mountY=f.mountZ=0;
    }
    if (!profile) {b.Flow.active=-1;return aim;}
    if (!deferred && profile->interceptable && profile->armor[95]==0) {
        b.Flow.interceptArmor=*profile->armor ? 1+int(Armor_From_Name(profile->armor)):-1;
        TrackMarginal(b);
    }
    if (!deferred && !b.Flow.dispersed && profile->cycles && b.Flow.muzzle) CaptureShotMuzzle(b);
    if (!profile->bombard) return aim;
    const auto p=*profile;
    if (!(p.height>0. && p.height<=32767.) || !std::isfinite(p.fan) || std::abs(p.fan)>360.) return aim;
    const auto origin=b.SourceCoords;
    // Mix draws the flight fraction before leading the target or adding
    // scatter. Both the postponed launch and the DLL must reuse this draw.
    if (!deferred && profile->struct_size>=sizeof(YR_BBombardRulesV1) && Scen) {
        const auto& settings=*reinterpret_cast<const YR_BBombardRulesV1*>(profile);
        if (settings.percent>=0. && settings.percent<=1. && settings.shift>=0. && settings.shift<=1.) {
            const int high=int(200.*settings.shift);
            const int roll=high ? Scen->RandomNumber(0,high):0;
            const double fraction=std::clamp(settings.percent-settings.shift+roll/100.,0.,1.);
            const double z=p.height+std::lerp(double(origin.Z),double(aim.Z),fraction);
            if (z>=-32767. && z<=32767.) {
                b.Flow.apexZ=int(z);
                b.Flow.apexRoll=roll+1;
            }
        }
    }
    if (p.lead && b.TarCom && b.TarCom->Is_Foot()) {
        auto* unit=As_Foot(b.TarCom);
        if (b.Class->TrajectoryFlags&YR_SHOT_DROP_LEAD) {
            if (!deferred && unit) {
                b.Flow.dropTarget=-1;
                return aim;
            }
            if (unit && unit->Fetch_ID()==b.Flow.dropTarget) {
                // The target may strafe, reverse or climb. Use its displacement
                // between updates, never its body facing or its nominal speed.
                const auto now=unit->Get_Coord();
                const double fall=b.Flow.apexRoll ? double(b.Flow.apexZ)-now.Z:p.height;
                const double duration=p.gravity>0. ? std::sqrt(std::abs(2.*fall/p.gravity)) :
                    fall/(std::max)(1.,p.fall);
                const double ticks=(std::min)(std::round(duration),p.lead_max>0 ? double(p.lead_max):32767.);
                const double x=aim.X+(double(now.X)-b.Flow.dropX)*ticks;
                const double y=aim.Y+(double(now.Y)-b.Flow.dropY)*ticks;
                const double z=aim.Z+(double(now.Z)-b.Flow.dropZ)*ticks;
                if (x>=0. && y>=0. && x<MAP_CELL_W*CELL_LEPTON && y<MAP_CELL_H*CELL_LEPTON && std::abs(z)<=32767.) {
                    const Coord future{int(x),int(y),int(z)};
                    if (Map.Is_Valid(future.As_Cell())) aim=future;
                }
            }
        } else if (unit && unit->Locomotion && unit->Locomotion->Is_Moving()) {
            const auto ticks=p.gravity>0. ? std::sqrt(2.*p.height/p.gravity):p.height/(std::max)(1.,p.fall);
            const int limit=p.lead_max>0 ? p.lead_max:32767;
            const int frames=int(std::clamp(std::round(ticks),0.,double(limit)));
            const int distance=int(std::clamp<int64_t>(int64_t(frames)*unit->Current_Speed(),0,MAP_CELL_W*CELL_LEPTON));
            const auto lead=Move_Coord(aim,unit->PrimaryFacing.Current(),distance);
            if (Map.Is_Valid(lead.As_Cell())) aim=lead;
        }
    }
    const int burst=(std::max)(1,b.Flow.shotCount);
    const int n=std::clamp(b.Flow.shotSlot,0,burst-1);
    // Mix uses a lateral axis pointing to the firer's left. The fan
    // axis uses the same bearing, before applying offset and scatter.
    if (b.Class->TrajectoryFlags&YR_SHOT_BOMBARD_FAN) {
        b.Flow.trajectoryX=aim.X-origin.X;b.Flow.trajectoryY=aim.Y-origin.Y;
    }
    const double angle=std::atan2(double(aim.Y)-origin.Y,double(aim.X)-origin.X);
    if (p.aim_offset.x || p.aim_offset.y || p.aim_offset.z) {
        const double c=std::cos(angle),s=std::sin(angle),x=p.aim_offset.x;
        const double y=p.mirror && b.Flow.mirrorSide ? -double(p.aim_offset.y):p.aim_offset.y;
        aim+=Coord(int(x*c+y*s),int(x*s-y*c),p.aim_offset.z);
    }
    if (p.inaccurate) aim+=LaunchScatter(b,aim);
    if (burst>1 && p.fan!=0. && !(b.Class->TrajectoryFlags&YR_SHOT_BOMBARD_FAN)) {
        // The configured spin axis is relative to the firing direction.
        // Mirror pairs share a spread angle and use opposite axes.
        const int slot=p.mirror ? n/2:n;
        const double r=p.fan*(slot/double(burst-1)-.5)*.017453292519943295;
        const double x=double(aim.X)-origin.X,y=double(aim.Y)-origin.Y,z=double(aim.Z)-origin.Z;
        const auto axis=p.rotation_axis;
        const double norm=std::sqrt(double(axis.x)*axis.x+double(axis.y)*axis.y+double(axis.z)*axis.z);
        if (norm>0.) {
            const double cs=std::cos(angle),sn=std::sin(angle);
            const double scale=(p.mirror && b.Flow.mirrorSide ? -1.:1.)/norm;
            const double u=(axis.x*cs+axis.y*sn)*scale,v=(axis.x*sn-axis.y*cs)*scale,w=axis.z*scale;
            const double c=std::cos(r),s=std::sin(r),dot=(u*x+v*y+w*z)*(1.-c);
            aim.X=origin.X+int(x*c+(v*z-w*y)*s+u*dot);
            aim.Y=origin.Y+int(y*c+(w*x-u*z)*s+v*dot);
            aim.Z=origin.Z+int(z*c+(u*y-v*x)*s+w*dot);
        }
    }
    return Map.Is_Valid(aim.As_Cell()) ? aim:b.TargetCoords;
}
void TurningArt(BulletClass& b) {
    if (b.Flow.turned) return;
    b.Flow.turned=true;
    const auto* plan=FlightProfile(b);
    if (!plan || !plan->turnCount) return;
    const int a=plan->turnAnim[plan->turnCount==1 ? 0 : Random_Pick(0,plan->turnCount-1)];
    if (unsigned(a)<unsigned(AnimTypes.Count()) && AnimTypes[a]) {
        if (auto* anim=new AnimClass(AnimTypes[a],b.PositionCoord,1,1))
            GameExtensions::Battle::BindInvoker(*anim,b.Firing_Unit(),b.Firing_Owner());
    }
}
int FlowDamage(int n,double mult,bool minimum=true) {
    if (!n || !mult || !std::isfinite(mult)) return 0;
    const double d=double(n)*mult;
    const int value=int(std::clamp(d,-double(INT_MAX),double(INT_MAX)));
    return value || !minimum ? value : d<0. ? -1 : 1;
}
struct FlowRef {
    AbstractClass* object;
    int id;
    uint64_t serial;
    explicit FlowRef(AbstractClass* o) : object(o),id(0),serial(0) {
        if (o && o->Fetch_RTTI()!=RTTI_CELL) {
            id=o->Fetch_ID();
            const auto* entry=TargetTracker.Find_Index(id);
            if (entry && entry->Data==o) serial=entry->Registration;
        }
    }
    AbstractClass* live() const {
        if (!id) return object;
        const auto* entry=TargetTracker.Find_Index(id);
        return serial && entry && entry->Registration==serial && entry->Data==object ? object : nullptr;
    }
};
// Built lazily once after scenario activation or restore. Airborne bullets
// are absent from cell occupier lists. Only eligible rounds are kept, in
// stable ID order. Verify registration before dereferencing recycled slots.
std::map<int,FlowRef> marginalRounds;
uint64_t marginalGeneration{};
void TrackMarginal(BulletClass& b) {
    if (marginalGeneration && marginalGeneration==YR::Common::Scenario().generation)
        marginalRounds.insert_or_assign(b.Fetch_ID(),FlowRef(&b));
}
void ForgetMarginal(int id) {marginalRounds.erase(id);}
bool ReadyMarginalRounds() {
    const auto generation=YR::Common::Scenario().generation;
    if (!generation) return false;
    if (generation!=marginalGeneration) {
        marginalRounds.clear();
        marginalGeneration=generation;
        for (int i=0;i<Bullets.Count();++i) {
            auto* p=Bullets[i];
            if (p && p->Flow.interceptArmor) TrackMarginal(*p);
        }
    }
    return !marginalRounds.empty();
}
// Only consulted on an actual search or salvo. Never change the parent's
// damage attribution. Resolve the small house roster on fallback only.
HouseClass* FlowOwner(const BulletClass& b) {
    const auto* firer=b.Firing_Unit();
    auto* owner=firer ? firer->House:b.Firing_Owner();
    if (owner && !owner->IsDefeated) return owner;
    const int neutral=HouseTypeClass::From_Name("Neutral");
    return neutral<0 ? nullptr:HouseClass::FindByCountryIndex(neutral);
}
// Same gravity units as the subsequent AI steps. The child is still in
// limbo here, so supply the generation instead of looking up a live bullet.
double ChildGravity(const BulletClass& shot,const Coord& start) {
    using namespace GameExtensions::Battle;
    double gravity=shot.Class->IsFloater ? Get_Floater_Gravity():double(Rule->Gravity);
    if (Enabled(YR_B_GRAVITY) && gravity>=-8192. && gravity<=8192.) {
        auto e=Native(YR_B_GRAVITY,int(gravity*1024.));
        ProjectileContext(e);
        e.kind=YR_B_PROJECTILE;
        e.instance=shot.Fetch_ID();
        e.type_index=shot.Class->Fetch_ID();
        e.position={start.X,start.Y,start.Z};
        gravity=Reduce(e,-8388608,8388608)/1024.;
    }
    // Negative gravity has no real-valued ballistic solution.
    return (std::max)(0.,gravity);
}
TVelocity3D<double> ChildVelocity(const BulletClass& shot,const Coord& start,const Coord& end,bool head) {
    const double x=double(end.X)-start.X,y=double(end.Y)-start.Y,z=double(end.Z)-start.Z;
    if (shot.Class->IsArcing) {
        const double flat=std::sqrt(x*x+y*y);
        const double g=ChildGravity(shot,start);
        const double scale=shot.WeaponType->IsLobber || std::trunc(flat)<z ? .45 : z>0. ? .68 : 1.;
        const double speed=scale*std::sqrt(flat*g*1.2);
        if (flat<1.e-10 || speed<1.e-10) return {0.,0.,speed};
        const double factor=speed/flat;
        return {x*factor,y*factor,z*factor+g*flat/(2.*speed)};
    }
    if (head) {
        const double length=std::sqrt(x*x+y*y+z*z);
        const double k=length>0. ? shot.MaxSpeed/length:0.;
        return {x*k,y*k,z*k};
    }
    // Mix consumes one scenario draw even if a custom trajectory will
    // replace this downward vector during Unlimbo. Preserve its XY facing.
    const double angle=(8-Random_Pick(0,31))*(6.283185307179586/32.);
    const double flat=-2.44921270764e-16*shot.MaxSpeed;
    return {std::cos(angle)*flat,std::sin(angle)*flat,-double(shot.MaxSpeed)};
}
void PrepareDisperseChild(const BulletClass& parent,BulletClass& child,int ordinal,int count) {
    auto& f=child.Flow;
    const auto& p=parent.Flow;
    f.dispersed=true;
    f.shotSlot=ordinal;
    f.shotCount=count;
    f.mirrorSide=(parent.Class->TrajectoryFlags&YR_SHOT_CUSTOM) && p.mirrorSide;
    f.firepower=p.firepower;
    f.critFirepower=p.critFirepower;
    if (parent.Firing_Unit() && p.muzzle && p.mountID) {
        f.muzzle=p.muzzle;
        f.mountID=p.mountID;
        f.mountAngle=p.mountAngle;
        f.mountX=p.mountX;f.mountY=p.mountY;f.mountZ=p.mountZ;
    }
}
void MarginalRounds(BulletClass& b,HouseClass* owner,Coord aim,int range,const WarheadTypeClass& wh,int mask,
                    AbstractClass* exclude,std::vector<FlowRef>& pool) {
    if (!mask || !ReadyMarginalRounds()) return;
    for (const auto& [id,entry]:marginalRounds) {
        auto* p=static_cast<BulletClass*>(entry.live());
        if (!p || p==&b || p==exclude || !p->IsActive || p->IsInLimbo || p->SpawnNextAnim ||
            p->Get_Coord().Distance_To(aim)>range || !p->Flow.interceptArmor) continue;
        auto* other=p->Firing_Owner();
        const int relation=owner && owner==other ? 1:owner && other && owner->Is_Ally(other) ? 2:4;
        if (!(mask&relation) && !((mask&8) && other && other->Class && other->Class->IsMultiplayPassive)) continue;
        if (p->Flow.interceptArmor>0 && wh.Versus(ArmorType(p->Flow.interceptArmor-1))==0.) continue;
        pool.push_back(entry);
    }
}
bool FlowEligible(BulletClass& b,HouseClass* owner,TechnoClass& t,const WeaponTypeClass* w,const WarheadTypeClass& wh,int houses) {
    if (!owner || !t.House || !t.TClass || !t.IsActive || t.IsInLimbo || !t.IsDown || t.Strength<=0 ||
        t.IsSinking || t.DestructionSettled || !t.TClass->IsLegalTarget || t.IsBeingWarpedOut() ||
        (t.Fetch_RTTI()==RTTI_BUILDING && static_cast<BuildingClass&>(t).Class->IsInvisibleInGame)) return false;
    const int relation=owner==t.House ? 1 : owner->Is_Ally(t.House) || t.IsDisguisedAs(owner) ? 2 : 4;
    if (houses>=0 && !(houses&relation)) return false;
    if (relation==4 && t.Cloak==CLOAKED && (!t.Get_Cell_Ptr() || !t.Get_Cell_Ptr()->Is_Sensed(owner->HeapID))) return false;
    int armor=int(t.TClass->Armor);
    GameExtensions::Shield::TargetArmor(t,wh,armor);
    if (wh.Versus(ArmorType(armor))==0.) return false;
    auto* firer=b.Firing_Unit();
    return !w || (GameExtensions::Battle::SplitEffectsAllow(firer,&t,*w) &&
        (!firer || GameExtensions::Battle::Special::Allowed(*firer,&t,*w,0,false)));
}
// Spatial bins are only visited on an eligible retry or firing tick.
// Do not use FillCurrentVector here: nested salvos must not disturb its cursor.
template<class Visit> void FlowAir(Cell center,int range,Visit visit) {
    const int extent=(std::min)(MAP_CELL_W+MAP_CELL_H,range/CELL_LEPTON+2);
    const int lo=AircraftTracker.GetVectorIndex(Cell(center.X-extent,center.Y-extent));
    const int hi=AircraftTracker.GetVectorIndex(Cell(center.X+extent,center.Y+extent));
    for (int y=lo/20;y<=hi/20;++y) for (int x=lo%20;x<=hi%20;++x) {
        const auto& bucket=AircraftTracker.TrackerVectors[x+y*20];
        for (int i=0;i<bucket.Count();++i) visit(bucket[i]);
    }
}
template<class Accept> void OrderedFlightAir(Cell center,int range,Accept accept) {
    const int extent=std::clamp(range/CELL_LEPTON,1,MAP_CELL_W);
    const int lo=AircraftTracker.GetVectorIndex(Cell(center.X-extent,center.Y-extent));
    const int hi=AircraftTracker.GetVectorIndex(Cell(center.X+extent,center.Y+extent));
    FlightSearch::Air(AircraftTracker.GetVectorIndex(center),lo,hi,[&](int index) {
        const auto& bucket=AircraftTracker.TrackerVectors[index];
        for (int i=0;i<bucket.Count();++i) if (accept(bucket[i])) return true;
        return false;
    });
}
bool FlightInRange(const TechnoClass& target,Coord origin,double radius) {
    const auto pos=target.Get_Coord();
    const auto* building=target.Fetch_RTTI()==RTTI_BUILDING ? static_cast<const BuildingClass&>(target).Class:nullptr;
    const double padding=building ? 64.*(building->Width()+building->Height(false)):0.;
    const double x=double(pos.X)-origin.X,y=double(pos.Y)-origin.Y,z=double(pos.Z)-origin.Z;
    return radius>=0. && x*x+y*y+z*z<=(radius+padding)*(radius+padding);
}
TechnoClass* FlowTarget(BulletClass& b,HouseClass* owner,const YR_BFlightRulesV1& f,unsigned search) {
    if (!b.Warhead || f.radius<=0) return nullptr;
    TechnoClass* best=nullptr;
    Coord aim=(b.Class->TrajectoryFlags&YR_SHOT_TRACING) ? b.PositionCoord:b.TargetCoords;
    if (search&YR_B_SEEK_FORWARD) {
        const double speed=b.Velocity.Magnitude();
        if (std::isfinite(speed) && speed>1.e-10) {
            const double k=f.radius/speed;
            aim=b.PositionCoord+Coord(int(b.Velocity.X*k),int(b.Velocity.Y*k),0);
        }
    }
    const Cell center=aim.As_Cell();
    const auto* source=b.Firing_Unit();
    const Coord from=source ? source->Get_Coord() : b.SourceCoords;
    const int bonus=b.Flow.air && source && source->TClass ? source->TClass->AirRangeBonus : 0;
    auto accept=[&](TechnoClass* t) {
        if (!t || t->In_Air()!=b.Flow.air || !t->IsActive || t->IsInLimbo || !t->IsDown) return false;
        if (!FlightInRange(*t,aim,f.radius) || (b.WeaponType && !FlightInRange(*t,from,double(b.WeaponType->Range)+bonus)) ||
            !FlowEligible(b,owner,*t,b.WeaponType,*b.Warhead,f.houses)) return false;
        best=t;
        return true;
    };
    if (b.Flow.air) {
        OrderedFlightAir(center,f.radius,accept);
    } else FlightSearch::Ground(f.radius,[&](int x,int y) {
        const Cell cell(center.X+x,center.Y+y);
        if (!Map.Is_Valid(cell)) return false;
        auto& tile=Map[cell];
        for (auto* o=tile.Cell_Occupier(tile.IsUnderBridge);o;o=o->Next)
            if (accept(As_Techno(o))) return true;
        return false;
    });
    return best;
}
void FlowSalvo(BulletClass& b,HouseClass* owner,const YR_BFlightRulesV1& f,const WeaponTypeClass& w,
               AbstractClass* primary,int count,int houses,std::vector<FlowRef>& selected) {
    if (f.tendency && primary) selected.emplace_back(primary);
    if (int(selected.size())>=count) return;
    std::vector<FlowRef> pool[3]; // technos, marginal objects, fallback tiles
    const Coord aim=f.location ? b.Get_Coord() : b.TargetCoords;
    const Cell center=aim.As_Cell();
    const int range=(std::max)(0,int(w.Range));
    auto* firer=b.Firing_Unit();
    std::unordered_set<TechnoClass*> buildings;
    auto accept=[&](TechnoClass* t,bool air,int limit) {
        if (!t || (f.tendency && !f.repeat && t==primary) || t->In_Air()!=air ||
            !FlightInRange(*t,aim,limit) || !FlowEligible(b,owner,*t,&w,*w.WarheadPtr,houses)) return;
        if (t->Fetch_RTTI()!=RTTI_BUILDING || buildings.insert(t).second) pool[0].emplace_back(t);
    };
    FlightSearch::Ground(range,[&](int x,int y) {
        const Cell at(center.X+x,center.Y+y);
        if (!Map.Is_Valid(at)) return false;
        auto& cell=Map[at];
        if (cell.Center_Coord().Distance_To(aim)<=range &&
            (!firer || GameExtensions::Battle::Special::Allowed(*firer,&cell,w,0,false))) pool[2].emplace_back(&cell);
        if (b.Flow.air && !f.holistic) return false;
        for (auto* o=cell.Cell_Occupier(cell.IsUnderBridge);o;o=o->Next) {
            if (auto* t=As_Techno(o)) accept(t,false,range);
            else if (f.marginal && o!=&b && (!f.tendency || f.repeat || o!=primary) && o->IsActive &&
                o->Class_Of() && !o->Class_Of()->IsImmune && o->Get_Coord().Distance_To(aim)<=range)
                pool[1].emplace_back(o);
        }
        return false;
    });
    if (f.holistic || b.Flow.air) {
        const int bonus=firer && firer->TClass ? firer->TClass->AirRangeBonus : 0;
        const int radius=int(std::clamp<int64_t>(int64_t(range)+bonus,0,INT_MAX));
        OrderedFlightAir(center,radius,[&](TechnoClass* t){accept(t,true,radius);return false;});
        if (f.marginal) MarginalRounds(b,owner,aim,radius,*w.WarheadPtr,houses,
            f.tendency && !f.repeat ? primary:nullptr,pool[1]);
    }
    for (auto& choices:pool) {
        const int n=int(choices.size()),remaining=count-int(selected.size());
        if (!n || !remaining) continue;
        const int base=f.repeat ? remaining/n : 0;
        const int take=f.repeat ? remaining%n : (std::min)(n,remaining);
        if (take && take!=n) for (int i=n-1;i>0;--i) std::swap(choices[i],choices[Random_Pick(0,i)]);
        for (int i=0;i<(base ? n:take);++i)
            selected.insert(selected.end(),base+int(i<take),choices[i]);
    }
    if (selected.empty() && primary && f.force) selected.emplace_back(primary);
}
}
bool BulletClass::Terminal_Flight_Rules() {
    if (Flow.active<0 || (Flow.active && !Flow.cycles)) return false;
    unsigned search=0;
    const auto* config=FlightProfile(*this,&search);
    if (!config || !config->cycles || config->range>=0) return false;
    const auto snapshot=*config;
    return Advance_Flight_Rules(FlightPhase::Terminal,snapshot,search);
}
bool BulletClass::Advance_Flight_Rules(FlightPhase phase,const YR_BFlightRulesV1& f,unsigned search) {
    const bool terminal=phase==FlightPhase::Terminal;
    if (!Flow.active) {
        Flow.active=1;Flow.barriers=f.barriers&7;
        Flow.pass=(std::max)(0,f.initial-1);Flow.fire=(std::max)(0,f.start-1);Flow.cycles=f.cycles;Flow.left=f.count[0];
        Flow.damage=f.damage==INT_MIN ? (WeaponType ? WeaponType->Attack : Strength) : f.damage;
    }
    const YR::Common::Combat::Engine::Identity parent(this);
    auto alive=[&]() {return parent.Matches(this) && IsActive && !IsInLimbo && Class;};
    auto finish=[&]() {
        Mark();
        if (!f.silent && Warhead) GameExtensions::B3::EndFlight<YR::Common::Combat::Engine::Identity>(*this,true);
        else {
            if (!terminal && Flow.cycles && f.range<0 && Advance_Flight_Rules(FlightPhase::Terminal,f,search)) return true;
            Delete_Me();
        }
        return true;
    };
    if (phase==FlightPhase::Acquire) {
        if (auto* source=f.sync ? ShotCarrier(Payback):nullptr) {
            auto* next=source->TarCom;
            if (next!=TarCom && !f.lost) return finish();
            if (next && next->In_Air()!=Flow.air) next=nullptr;
            if (next!=TarCom) {
                Assign_Target(next);
                Flow.lost=!next;
                if (next) {
                    Flow.retry=Flow.age=0;
                    if (!(search&YR_B_SEEK_LOCKED)) Fuse.Arm_Fuse(PositionCoord,next->As_Coord(),As_Aircraft(next) ? 0 : Class->Arming);
                }
            }
            // Synchronize follows a moving target even when its ID is unchanged.
            if (next && !(search&YR_B_SEEK_LOCKED)) TargetCoords=next->As_Coord();
        }
        if (auto* t=TarCom ? As_Techno(TarCom) : nullptr; t && (t->IsSinking || !t->IsActive || !t->IsDown || t->IsInLimbo || t->Strength<=0)) {
            Assign_Target(nullptr);
            Flow.lost=true;
        }
        if (Flow.lost || !TarCom) {
            if (f.lost==0 || (Flow.technoTarget && f.radius<0)) return finish();
            if (Flow.retry>0) --Flow.retry;
            else if (f.radius>0 && Flow.technoTarget) {
                auto* owner=FlowOwner(*this);
                if (!owner) return finish();
                Flow.retry=(std::max)(1,f.interval)-1;
                if (auto* target=FlowTarget(*this,owner,f,search)) {
                    Assign_Target(target);
                    if (!(search&YR_B_SEEK_LOCKED)) {
                        TargetCoords=target->Get_Coord();
                        Fuse.Arm_Fuse(PositionCoord,TargetCoords,As_Aircraft(target) ? 0 : Class->Arming);
                    }
                    Flow.lost=false;Flow.age=Flow.retry=0;
                }
            }
            if ((Flow.lost || !TarCom) && f.lost>0) {
                if (Flow.age>=f.lost) return finish();
                ++Flow.age;
            }
        } else Flow.age=0;
        return false;
    }
    if (phase==FlightPhase::Pass) {
        if (Flow.pass>0) --Flow.pass;
        else if (f.pass) {
            Flow.pass=(std::max)(1,f.delay)-1;
            const int slot=GameExtensions::Battle::PrepareDefaultProjectile();
            auto* wh=unsigned(f.warhead)<unsigned(Warheads.Count()) ? Warheads[f.warhead] : Warhead;
            Coord point=PositionCoord;
            if (slot>=0 && wh && Map.Is_Valid(point.As_Cell())) {
                if (f.local) point.Z=Map.Get_Height_GL(point);
                const double range=Flow.attenuationRange;
                const double dist=PositionCoord.Distance_To(SourceCoords);
                const double edge=dist>=range ? f.edge : dist<=CELL_LEPTON ? 1. :
                    1.+(f.edge-1.)*(dist-CELL_LEPTON)/(range-CELL_LEPTON);
                const int damage=FlowDamage(Flow.damage,edge*Flow.firepower);
                if (auto* shot=Create_Bullet(BulletTypes[slot],nullptr,Payback,damage,wh,100,wh->IsBright)) {
                    shot->FiringOwnerSlot=FiringOwnerSlot;shot->FiringOwnerID=FiringOwnerID;
                    shot->SourceCoords=shot->TargetCoords=point;shot->PositionCoord=point;
                    const YR::Common::Combat::Engine::Identity issued(shot);
                    shot->Bullet_Explodes(true);
                    if (issued.Matches(shot)) shot->Release();
                    if (!alive()) return true;
                    Strength=FlowDamage(Strength,f.attenuation);
                    Flow.damage=FlowDamage(Flow.damage,f.attenuation);
                    Flow.proximityDamage=FlowDamage(Flow.proximityDamage,f.attenuation);
                }
            }
        }
        return false;
    }
    if (!Flow.cycles || (terminal ? f.range>=0 : f.range<0)) return false;
    if (!terminal) {
        if (Flow.fire>0) { --Flow.fire; return false; }
        if (f.range && TargetCoords.Distance_To(PositionCoord)>f.range) return false;
        if (f.face>0) {
            const int desired=::Direction(PositionCoord,TargetCoords).As_Int();
            const int facing=DirType(std::atan2(-Velocity.Y,Velocity.X)).As_Int();
            if (std::abs(int(short(desired-facing)))>f.face) return false;
        }
    }
    Flow.fire=0;
    const int group=Flow.group;
    if (unsigned(group)>=unsigned(f.groups)) {Flow.cycles=0;return false;}
    if (Flow.left) {
        auto* owner=FlowOwner(*this);
        if (!owner) return terminal ? false:finish();
        const int ownerSlot=owner->HeapID,ownerID=owner->Fetch_ID();
        Coord point=f.fromFirer ? ShotMuzzle(*this) : PositionCoord;
        // Only the original muzzle follows a moving source. A detached, replaced
        // or transformed weapon still has a valid saved launch point.
        if (f.fromFirer && !Flow.mountID && Payback && Payback->IsActive && (!Payback->IsInLimbo || Payback->Transporter) &&
            Flow.muzzle>0 && Flow.muzzle<=TechnoTypeClass::MAX_WEAPONS && Payback->Is_Valid_Weapon_Index(Flow.muzzle-1)) {
            const auto* slot=Payback->Get_Class_Weapon_Data(Flow.muzzle-1);
            if (slot && slot->Weapon==WeaponType) point=Payback->Fire_Coord(Flow.muzzle-1,Coord(0,0,0));
        }
        if (!f.fromFirer && (f.offset.x || f.offset.y || f.offset.z)) {
            const double angle=std::atan2(double(TargetCoords.Y)-point.Y,double(TargetCoords.X)-point.X);
            const double c=std::cos(angle),s=std::sin(angle);
            // Mix HorizontalRotate measures lateral displacement to the left.
            point+=Coord(int(f.offset.x*c+f.offset.y*s),int(f.offset.x*s-f.offset.y*c),f.offset.z);
        }
        if ((!TarCom && !f.force) || !Map.Is_Valid(point.As_Cell())) return false;
        if (!f.force && f.sync && WeaponType && TarCom) {
            const auto* source=Flow.muzzle>0 ? ShotCarrier(Payback):nullptr;
            const auto from=source ? source->Get_Coord():PositionCoord;
            auto target=TarCom->As_Coord();
            if (!source || Flow.air || source->In_Air()) target.Z=from.Z;
            if (from.Distance_To(target)>=int64_t(AdjustShotRange(*this,WeaponType->Range))+32) return false;
        }
        std::vector<FlowRef> selected;
        // Only this configured firing group is visited. All child effects
        // run through native Unlimbo with ownership and identity revalidation.
        for (int i=f.separate ? group:0;i<(f.separate ? group+1:f.weapons) && i<f.weapons;++i) {
            if (unsigned(f.weapon[i])>=unsigned(Weapons.Count()) || unsigned(f.burst[i])>4096) continue;
            auto* w=Weapons[f.weapon[i]];
            if (!w || !w->Bullet || !w->WarheadPtr) continue;
            if (f.burst[i]<=0 || (f.fromFirer && !Payback)) continue;
            AbstractClass* primary=TarCom;
            if (!primary && !Flow.air && Map.Is_Valid(TargetCoords.As_Cell())) primary=&Map[TargetCoords];
            selected.clear();
            if (f.retarget && !f.fromFirer) {
                // Older plans only populate masks for marginal targets.
                const int houses=(f.marginal || (search&YR_B_DISPERSE_HOUSES)) ? f.house_mask[i]:-1;
                FlowSalvo(*this,owner,f,*w,primary,f.burst[i],houses,selected);
            }
            else if (f.fromFirer || primary) selected.assign(f.burst[i],FlowRef(f.fromFirer ? this : primary));
            for (int ordinal=0;ordinal<int(selected.size());++ordinal) {
                auto* target=selected[ordinal].live();
                if (!target) continue;
                auto* child=Create_Bullet(w->Bullet,target,Payback,FlowDamage(w->Attack,Flow.firepower,false),w->WarheadPtr,w->MaxSpeed,w->IsBright);
                if (!child) break;
                child->FiringOwnerSlot=ownerSlot;child->FiringOwnerID=ownerID;
                child->Set_Weapon_Type(w);
                PrepareDisperseChild(*this,*child,ordinal,f.burst[i]);
                if (child->Class->FirersPalette) child->InheritedColor=owner->Scheme;
                const auto velocity=ChildVelocity(*child,point,target->Center_Coord(),false);
                if (!child->Unlimbo(point,velocity)) child->Release();
                else if (GameExtensions::Battle::Enabled(YR_B_SECONDARY))
                    GameExtensions::Battle::SecondaryEffects(*child,YR_B_DISPERSE_CHILD);
                if (!alive()) return true;
            }
        }
    }
    Flow.fire=(std::max)(1,f.wait[group])-1;
    if (Flow.left<0 || --Flow.left>0) return false;
    if (++Flow.group>=f.groups) {
        Flow.group=0;
        if (Flow.cycles>0 && !--Flow.cycles && f.suicide && !terminal) return finish();
    }
    Flow.left=f.count[Flow.group];
    return false;
}
