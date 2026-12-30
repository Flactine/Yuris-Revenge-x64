// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "game/building_index.h"
#include "game/ares_engineer.h"
#include "shapeset.h"
#include "unit.h"
#include "unittype.h"
#include "house.h"
#include "houstype.h"
#include "building.h"
#include "builtype.h"
#include "infantry.h"
#include "infatype.h"
#include "aircraft.h"
#include "airctype.h"
#include "spawnmgr.h"
#include "rocket.h"
#include "persistence/load_scenario.h"
#include "_rules.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "map.h"
#include "cell.h"
#include "ccini.h"
#include "crc.h"
#include "mouse.h"
#include "goptions.h"
#include "xsurface.h"
#include "dsurface.h"
#include "scheme.h"
#include "progress.h"
#include "warhead.h"
#include "super.h"
#include "lightstorm.h"
#include "suprtype.h"
#include "capmgr.h"
#include "factory.h"
#include "bomb.h"
#include "temporal.h"
#include "weapon.h"
#include "tactical.h"
#include "_tactica.h"
#include "anim.h"
#include "animtype.h"
#include "vanim.h"
#include "vanimtype.h"
#include "swizzle.h"
#include "combat.h"
#include "display/bloom_settings.h"
#include "hover.h"

#include <cstdio>
#include <new>
#include <climits>
#include <cstring>
#include <cmath>
#include <dbghelp.h>
#pragma comment(lib,"dbghelp.lib")
extern DynamicVectorClass<BuildingClass*> DAT_008B41E0;
extern Matrix3D SlopeMatrices[];
namespace FPSCounter { extern unsigned CurrentFrameRate; extern bool ReducedEffects; }
namespace Detail { unsigned GetMinFrameRate(); }
template<class T> T& Make() { return *new (new unsigned char[sizeof(T)]{}) T(NoInitClass()); }
// Fixtures call native entry points without starting a game. Zeroed NoInit objects
// intentionally live until process exit; their normal destructors require a live world.
int checks=0;
void Check(bool ok, const char* text) { std::printf("%s %s\n",ok?"PASS":"FAIL",text); if(!ok) ++checks; }
class Building : public BuildingClass {
 public: Building(NoInitClass const& n):BuildingClass(n){}
 bool online=true;
 bool IsPowerOnline() const override {return online;}
 Coord Docking_Coord(TechnoClass*) const override {return Coord(1024,1024,0);}
};
class Infantry : public InfantryClass {
 public: Infantry(NoInitClass const& n):InfantryClass(n){}
 void Assign_Destination(AbstractClass*,bool) override {}
};
class Aircraft : public AircraftClass {
 public: Aircraft(NoInitClass const& n):AircraftClass(n){}
 int deleted=0;
 void Delete_Me() override { ++deleted; }
};

class VoiceUnit : public UnitClass {
 public: VoiceUnit(NoInitClass const& n):UnitClass(n){}
 int slot=0;
 int What_Weapon_Should_I_Use(AbstractClass*) const override {return slot;}
 WeaponDataStruct const* Get_Class_Weapon_Data(int=0) const override {static WeaponDataStruct data{};return &data;}
};
class DamageTarget : public UnitClass {
 public: DamageTarget(NoInitClass const& n):UnitClass(n){}
 int hits=0,received=0;
 ResultType Take_Damage(int& damage,int,WarheadTypeClass const*,TechnoClass*,bool,bool,HouseClass*) override {
  ++hits;received=damage;damage=1;Next=nullptr;return RESULT_NONE;
 }
};
class BouncingAnim : public AnimClass {
 public: BouncingAnim(NoInitClass const& n):AnimClass(n){}
 void Set_Coord(Coord const& c) override {Position=c;}
};
class LostSurface : public XSurface {
 public: LostSurface():XSurface(256,256){}
 void* Lock(Point2D) const override {return nullptr;}
 int Bytes_Per_Pixel() const override {return 2;}
 int Stride() const override {return 512;}
};
class TestCRC : public CRCEngine { public: using CRCEngine::Submit; };
class NativeAresHoverCheck {
 public:
 static void Prepare(HoverLocomotionClass& loco,FootClass& foot,Coord head,bool moving=true) {
  loco.LinkedTo=&foot;loco.IsPowered=true;loco.HeadToCoord=head;
  loco.DestinationCoord=moving?Coord(Cell(12,10)):COORD_NONE;
  loco.Height=moving?1.0:0.0;loco.Acceleration=moving?1.0:0.0;loco.Bounciness=0;
 }
 static void Tick(HoverLocomotionClass& loco) {loco.Gravity_AI();}
 static double Velocity(HoverLocomotionClass const& loco) {return loco.Bounciness;}
 static void Power(HoverLocomotionClass& loco,bool on) {loco.IsPowered=on;}
};
void CheckHoverCliffs() {
 auto& foot=Make<UnitClass>();auto& type=Make<UnitTypeClass>();foot.Class=&type;
 auto& loco=Make<HoverLocomotionClass>();
 auto& from=Make<CellClass>();auto& next=Make<CellClass>();
 const Cell origin(10,10);const Cell east(11,10);
 Map.Array[10+MAP_CELL_W*10]=&from;Map.Array[11+MAP_CELL_W*10]=&next;
 from.CellID=origin;next.CellID=east;from.Height=0;next.Height=4;
 Rule->HoverHeight=120;Rule->HoverBob=0.1;Rule->HoverDampen=0.9;Rule->Gravity=1;
 foot.ID=0;Frame=0;
 auto prepare=[&](Coord head,bool moving=true) {
  foot.Position=Coord(origin,Rule->HoverHeight);foot.IsDown=false;foot.IsOnBridge=false;
  foot.Path[0]=FACING_E;from.Height=0;from.Ramp=0;next.Height=4;next.Ramp=0;
  NativeAresHoverCheck::Prepare(loco,foot,head,moving);
 };
 prepare(COORD_NONE,false);loco.Process();
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover idle path facing cliff does not create lift");
 prepare(COORD_NONE);NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover waiting for rejected cliff path does not create lift");
 prepare(Coord(origin));NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover current flat segment ignores a future cliff path");
 prepare(Coord(east));NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover multiple-level cliff never grants ramp lift");
 int cellHeight=0;bool bridge=false;
 Check(foot.Can_Reach(&next,FACING_E,cellHeight,bridge,&from)==MOVE_NO,"hover ordinary reachability still rejects the cliff");
 prepare(Coord(east));from.Ramp=1;next.Height=1;foot.Position.Z+=Map.Get_Height_GL(foot.Position);
 NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)>0,"hover accepted uphill segment retains anticipatory lift");
 cellHeight=0;
 Check(foot.Can_Reach(&next,FACING_E,cellHeight,bridge,&from)==MOVE_OK,"hover ordinary reachability still accepts a ramp");
 prepare(Coord(east));next.Height=0;NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover flat movement retains ordinary gravity");
 prepare(Coord(east));from.Height=1;foot.Position.Z+=LEVEL_LEPTON_H;next.Height=0;
 NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover downhill segment does not gain cliff lift");
 prepare(Coord(east));from.Ramp=1;next.Height=1;foot.Position.Z+=Map.Get_Height_GL(foot.Position);foot.Path[0]=FACING_NONE;
 NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)>0,"hover final accepted uphill segment works without another queued step");
 prepare(COORD_NONE,false);foot.Path[0]=FACING_COUNT;loco.Process();
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover idle tube marker does not sample an adjacent direction");
 prepare(COORD_NONE,false);foot.IsOnBridge=true;foot.Position.Z+=BRIDGE_LEPTON_HEIGHT;
 loco.Process();
 Check(NativeAresHoverCheck::Velocity(loco)<0&&foot.Position.Z==Rule->HoverHeight+BRIDGE_LEPTON_HEIGHT,"hover idle bridge deck keeps its surface-relative height");
 prepare(COORD_NONE,false);foot.Position.Z=0;loco.Process();
 Check(NativeAresHoverCheck::Velocity(loco)>0,"hover powered low altitude still recovers");
 prepare(COORD_NONE,false);foot.Position.Z=-10;loco.Process();
 Check(foot.Position.Z==0,"hover negative altitude still clamps to the ground");
 prepare(Coord(east));from.Ramp=1;next.Height=1;foot.Position.Z+=Map.Get_Height_GL(foot.Position);
 loco.Stop_Moving();NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)>0,"hover stop finishes the already accepted ramp segment");
 prepare(COORD_NONE,false);foot.Position.Z=Rule->HoverHeight/2;NativeAresHoverCheck::Power(loco,false);loco.Process();
 Check(NativeAresHoverCheck::Velocity(loco)<0,"hover power loss still descends without new lift");
 prepare(Coord(east));from.Ramp=1;next.Height=1;next.Ramp=1;
 foot.Position.X=10*CELL_LEPTON_W+1;foot.Position.Z=Map.Get_Height_GL(foot.Position)+Rule->HoverHeight;
 NativeAresHoverCheck::Tick(loco);
 Check(NativeAresHoverCheck::Velocity(loco)>0,"hover continuous ramp keeps lift across a rise larger than one level sample");
 // Repeated stop/move commands against a rejected path must not pump altitude.
 prepare(COORD_NONE,false);
 for(int i=0;i<240;++i) {Frame=i;NativeAresHoverCheck::Tick(loco);}
 Check(foot.Get_Height_AGL()<Rule->HoverHeight+LEVEL_LEPTON_H/4,"hover repeated blocked ticks cannot accumulate cliff-climbing height");
 Map.Array[10+MAP_CELL_W*10]=nullptr;Map.Array[11+MAP_CELL_W*10]=nullptr;Frame=0;
}
void __cdecl Detach_This_From_All(AbstractClass const*, bool);
namespace YR::Tests {
struct RocketChecks {
 static void Boost(RocketLocomotionClass& motion,Coord aim) {
  motion.MissionState=3;
  motion.Unknown50=true; // Already submitted on takeoff.
  motion.MovingDestination=aim;
  motion.CurrentSpeed=CELL_LEPTON_W;
  motion.CurrentPitch=0;
  motion.TrailerTimer=30;
 }
};
}
class CarrierPlane : public Aircraft {
public:
 using Aircraft::Aircraft;
 void QueueMission(MissionType mission,bool) override { MissionQueue=mission; }
 void Assign_Target(AbstractClass* target) override { TarCom=target; }
 void Assign_Destination(AbstractClass* dest,bool) override { NavCom=dest; }
};
void CheckCarrierBoundary() {
 const auto play=Map.PlayRect;
 Map.PlayRect=Rect(0,0,8,8);
 auto& carrier=Make<UnitClass>();
 carrier.Class=&Make<UnitTypeClass>();carrier.House=PlayerPtr;carrier.Position=Coord(Cell(6,6));
 auto& plane=Make<CarrierPlane>();
 plane.Class=&Make<AircraftTypeClass>();plane.Ammo=1;plane.Position=Coord(Cell(1,6),512);
 auto& target=Make<Aircraft>();
 target.Class=plane.Class;target.Position=Coord(Cell(5,5),512);
 auto& manager=Make<SpawnManagerClass>();
 manager.Owner=&carrier;manager.Status=2;manager.Target=&target;
 SpawnManagerClass::SpawnControl bay{};
 bay.Unit=&plane;bay.Status=SPAWN_ATTACKING;
 manager.SpawnedNodes.Add(&bay);
 auto tick=[&]{manager.UpdateTimer=0;manager.AI();};
 tick();
 Check(bay.Status==SPAWN_ATTACKING && plane.TarCom==&target,"turning outside does not cancel a valid attack");
 target.Position=Coord(Cell(1,5),512);
 tick();
 Check(bay.Status==SPAWN_RETURNING && plane.NavCom==&carrier && !plane.TarCom &&
  plane.MissionQueue==MISSION_MOVE,"outbound pursuit returns to carrier");
 plane.Position=Coord(Cell(1,8),512);
 tick();
 Check(bay.Status==SPAWN_RETURNING && !plane.TarCom,"return does not reacquire off-map target");
 target.Position=Coord(Cell(5,5),512);
 tick();
 Check(bay.Status==SPAWN_ATTACKING && plane.TarCom==&target,"re-entering target can be attacked again");
 Map.PlayRect=play;
}
void CheckMissileBoundary() {
 const auto play=Map.PlayRect;
 Map.PlayRect=Rect(0,0,8,8);
 auto& type=Make<AircraftTypeClass>();
 type.CustomMissile=type.MissileSpawn=true;
 type.MaxSpeed=static_cast<MPHType>(200);
 type.Missile.Altitude=4096;
 auto& missile=Make<Aircraft>();
 missile.Class=&type;missile.Strength=100;missile.IsActive=true;
 missile.Position=Coord(Cell(1,8),512);
 missile.PrimaryFacing.Set(DirType(DIR_N));
 missile.LastFlightMapCoords=CELL_NONE;
 AircraftTracker.Add(&missile);
 const int bin=AircraftTracker.GetVectorIndex(missile.Get_Cell());
 RocketLocomotionClass motion;
 motion.Link_To_Object(&missile);
 YR::Tests::RocketChecks::Boost(motion,Coord(Cell(5,5)));
 Check(motion.Process() && !missile.deleted && AircraftTracker.TrackerVectors[bin].Count()==1,
  "missile turning at the edge retains a reachable destination");
 YR::Tests::RocketChecks::Boost(motion,Coord(Cell(1,6)));
 Check(!motion.Process() && missile.deleted==1 && missile.LastFlightMapCoords==CELL_NONE &&
  !AircraftTracker.TrackerVectors[bin].Count(),"lost missile with unreachable aim retires at the edge");
 AircraftTracker.Clear();
 Map.PlayRect=play;
}
void CheckAircraftPartitioner() {
 Map.MapRect=Rect(0,0,200,200);
 AircraftTracker.Clear();
 auto& a=Make<Aircraft>();auto& b=Make<Aircraft>();auto& c=Make<Aircraft>();
 a.LastFlightMapCoords=b.LastFlightMapCoords=c.LastFlightMapCoords=CELL_NONE;
 a.Position=b.Position=Coord(Cell(25,25));c.Position=Coord(Cell(125,125));
 AircraftTracker.Add(&a);AircraftTracker.Add(&b);AircraftTracker.Add(&c);
 const int first=AircraftTracker.GetVectorIndex(Cell(25,25));
 const int second=AircraftTracker.GetVectorIndex(Cell(125,125));
 Check(AircraftTracker.TrackerVectors[first].Count()==2,"partition registers local aircraft");
 AircraftTracker.Add(&a);
 Check(AircraftTracker.TrackerVectors[first].Count()==2,"partition repeated registration is unique");
 AircraftTracker.Append_Bin(first);AircraftTracker.Append_Bin(second);
 AircraftTracker.CurrentVector.Add(&a); // A repeated snapshot reference must also disappear.
 AircraftTracker.FUN_00413490(&a);
 Check(a.LastFlightMapCoords==CELL_NONE&&AircraftTracker.TrackerVectors[first].Count()==1,"partition invalidation removes live membership");
 Check(AircraftTracker.CurrentVector.Count()==2&&AircraftTracker.Get()==&b&&AircraftTracker.Get()==&c&&AircraftTracker.Get()==nullptr,"partition pending query discards all dead references and preserves order");
 Check(AircraftTracker.TrackerVectors[second].Count()==1,"partition unrelated region retained");
 AircraftTracker.FUN_00413490(&a);
 Check(AircraftTracker.TrackerVectors[first].Count()==1,"partition repeated invalidation is harmless");
 AircraftTracker.Update(&b,Cell(1,1),Cell(125,125));
 Check(AircraftTracker.TrackerVectors[first].Count()==0&&AircraftTracker.TrackerVectors[second].Count()==2,"partition movement uses recorded membership instead of stale caller cell");
 AircraftTracker.Update(&b,Cell(125,125),Cell(126,126));
 Check(AircraftTracker.TrackerVectors[second].Count()==2&&b.LastFlightMapCoords==Cell(126,126),"partition same region movement is unique");
 AircraftTracker.Append_Bin(second);AircraftTracker.Remove(&b);
 Check(b.LastFlightMapCoords==CELL_NONE&&AircraftTracker.Get()==&c&&AircraftTracker.Get()==nullptr,"partition landing clears pending query");
 AircraftTracker.Update(&b,CELL_NONE,Cell(25,25));
 Check(AircraftTracker.TrackerVectors[first].Count()==1&&b.LastFlightMapCoords==Cell(25,25),"partition movement can register an absent aircraft");
 b.AbstractFlags|=2;
 Detach_This_From_All(&b,false);
 Check(b.LastFlightMapCoords==Cell(25,25)&&AircraftTracker.TrackerVectors[first].Count()==1,"partition temporary hiding preserves membership");
 AircraftTracker.Append_Bin(first);
 Detach_This_From_All(&b,true);
 Check(b.LastFlightMapCoords==CELL_NONE&&AircraftTracker.Get()==nullptr,"partition global destruction invalidation clears query");
 auto& ground=Make<UnitClass>();ground.LastFlightMapCoords=CELL_NONE;
 AircraftTracker.FUN_00413490(&ground);AircraftTracker.FUN_00413490(nullptr);
 Check(AircraftTracker.TrackerVectors[second].Count()==1,"partition unregistered and null targets leave unrelated aircraft");
 AircraftTracker.Remove(&c);AircraftTracker.Add(&c);
 Check(AircraftTracker.TrackerVectors[second].Count()==1,"partition landing and takeoff register once");
 IStream* stream=nullptr;HRESULT saved=CreateStreamOnHGlobal(nullptr,TRUE,&stream);
 if(SUCCEEDED(saved)) saved=AircraftTracker.Save(stream);
 Check(SUCCEEDED(saved),"partition native reference vectors save");
 if(SUCCEEDED(saved)) {
  AircraftTracker.Clear();LARGE_INTEGER zero{};stream->Seek(zero,STREAM_SEEK_SET,nullptr);
  HRESULT loaded=AircraftTracker.Load(stream);
  if(SUCCEEDED(loaded)) loaded=Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&c),&c);
  if(SUCCEEDED(loaded)) loaded=Swizzler.Reset();
  Check(SUCCEEDED(loaded)&&AircraftTracker.TrackerVectors[second].Count()==1&&AircraftTracker.TrackerVectors[second][0]==&c,"partition loaded aircraft references resolve");
  AircraftTracker.Append_Bin(second);AircraftTracker.FUN_00413490(&c);
  Check(c.LastFlightMapCoords==CELL_NONE&&AircraftTracker.TrackerVectors[second].Count()==0&&AircraftTracker.Get()==nullptr,"partition restored aircraft invalidation clears membership and query");
  Swizzler.Discard();
 }
 if(stream) stream->Release();
 auto& jumper=Make<UnitClass>();auto& flyer=Make<Infantry>();
 jumper.LastFlightMapCoords=flyer.LastFlightMapCoords=CELL_NONE;
 jumper.Position=flyer.Position=Coord(Cell(25,25));
 AircraftTracker.Add(&jumper);AircraftTracker.Add(&flyer);AircraftTracker.Append_Bin(first);
 AircraftTracker.FUN_00413490(&jumper);AircraftTracker.FUN_00413490(&flyer);
 Check(AircraftTracker.TrackerVectors[first].Count()==0&&AircraftTracker.Get()==nullptr,"partition invalidates flying vehicles and infantry as well as aircraft");
 AircraftTracker.Clear();
 Check(AircraftTracker.CurrentVector.Count()==0&&AircraftTracker.TrackerVectors[second].Count()==0,"partition scenario clear drops query and region");
 const int origin=AircraftTracker.GetVectorIndex(CELL_NONE);
 auto& region=AircraftTracker.TrackerVectors[origin];
 auto& edge=Make<Aircraft>();edge.LastFlightMapCoords=CELL_NONE;
 edge.Position=Coord(-1,1,256);
 AircraftTracker.Add(&edge);
 Check(edge.Get_Cell()==CELL_NONE && !region.Count(),"origin cannot alias an unregistered aircraft");
 edge.Position=Coord(Cell(1,8));
 AircraftTracker.Add(&edge);
 AircraftTracker.Append_Bin(origin);
 AircraftTracker.Update(&edge,Cell(1,8),CELL_NONE);
 Check(!region.Count() && !AircraftTracker.Get(),"crossing origin drops membership and pending hits");
 AircraftTracker.Update(&edge,CELL_NONE,Cell(-1,2));
 AircraftTracker.Update(&edge,Cell(-1,2),Cell(1,8));
 Check(region.Count()==1 && region[0]==&edge,"negative coordinates and re-entry register once");
 AircraftTracker.Update(&edge,Cell(1,8),Cell(25,25));
 AircraftTracker.Append_Bin(first);
 AircraftTracker.Update(&edge,Cell(25,25),CELL_NONE);
 AircraftTracker.FUN_00413490(&edge);
 Check(!region.Count() && !AircraftTracker.TrackerVectors[first].Count() && !AircraftTracker.Get(),
  "cross-bin exit and destruction leave no dangling reference");
 AircraftTracker.Add(&edge);
 AircraftTracker.Add(&c);
 region.Add(&a);region.Add(&edge);region.Add(&c);
 NativeSave::RebuildScenarioIndexes();
 Check(region.Count()==1 && region[0]==&edge && AircraftTracker.TrackerVectors[second].Count()==1,
  "restore discards stale, duplicate and relocated references only from origin bin");
 AircraftTracker.Remove(&edge);AircraftTracker.Remove(&c);
 CheckCarrierBoundary();
 CheckMissileBoundary();
 Map.MapRect=Rect(0,0,1,1);
 Check(AircraftTracker.GetVectorIndex(Cell(-1,-1))==0&&AircraftTracker.GetVectorIndex(Cell(32767,32767))==399,"partition tiny map and boundary coordinates do not divide by zero");
 Map.MapRect=Rect(0,0,200,200);
}
class MapEditClass {public: static void SetAllies(HouseClass& h,int bits){h.Allies=bits;}};
void CheckBrightBloom() {
 auto& anim=Make<AnimClass>();auto& other=Make<AnimClass>();auto& wh=Make<WarheadTypeClass>();
 Check(Mark_Bright_Anim(nullptr,&wh,true)==nullptr,"Bright marker accepts absent animation");
 Mark_Bright_Anim(&anim,&wh,false);
  Check(!anim.BloomFromBright&&anim.BloomFromCombat&&!other.BloomFromCombat&&
   YR::Display::Animation_Bloom_Emission(-1,false,true,anim.BloomFromCombat)==4,
   "non-Bright impact uses combat strength without changing ordinary animations");
 wh.IsBright=true;Mark_Bright_Anim(&anim,&wh,false);
 Check(anim.BloomFromBright&&!other.BloomFromBright,"warhead Bright marks only its animation instance");
 wh.IsBright=false;Mark_Bright_Anim(&other,&wh,true);
 Check(other.BloomFromBright,"weapon Bright marks its animation even with non-Bright warhead");
  for(unsigned source=0;source<4;++source) {
   anim.BloomFromBright=(source&1)!=0;anim.BloomFromCombat=(source&2)!=0;
   anim.LightConvert=nullptr;anim.LightConvertIndex=-1;
  IStream* stream=nullptr;HRESULT result=CreateStreamOnHGlobal(nullptr,TRUE,&stream);
  if(SUCCEEDED(result)) result=anim.Save(stream,FALSE);
  if(SUCCEEDED(result)) {LARGE_INTEGER zero{};result=stream->Seek(zero,STREAM_SEEK_SET,nullptr);}
   anim.BloomFromBright=!anim.BloomFromBright;anim.BloomFromCombat=!anim.BloomFromCombat;
  if(SUCCEEDED(result)) result=anim.Load(stream);
  if(SUCCEEDED(result)) result=Swizzler.Reset();
   Check(SUCCEEDED(result)&&anim.BloomFromBright==((source&1)!=0)&&anim.BloomFromCombat==((source&2)!=0),
    "animation Bright and combat source survive actual native Save/Load");
  Swizzler.Discard();if(stream) stream->Release();
 }
 Check(YR::Display::Animation_Bloom_Emission(0,true)==0&&
  YR::Display::Animation_Bloom_Emission(5,true)==5,"authored zero and positive animation emission override Bright");
}
LONG WINAPI Crash(EXCEPTION_POINTERS* e) {
 SymInitialize(GetCurrentProcess(),nullptr,TRUE);
 unsigned char data[sizeof(SYMBOL_INFO)+512]{};auto* symbol=reinterpret_cast<SYMBOL_INFO*>(data);symbol->SizeOfStruct=sizeof(SYMBOL_INFO);symbol->MaxNameLen=511;
 DWORD64 delta=0;SymFromAddr(GetCurrentProcess(),e->ContextRecord->Rip,&delta,symbol);
 std::printf("exception=%lx %s+%llu\n",e->ExceptionRecord->ExceptionCode,symbol->Name,delta);
 return EXCEPTION_EXECUTE_HANDLER;
}
int main() {
 SetUnhandledExceptionFilter(Crash);
 std::setvbuf(stdout,nullptr,_IONBF,0);
 Rule=&Make<RulesClass>(); Scen=&Make<ScenarioClass>();
 Rule->VeteranRatio=10; Rule->VeteranCap=2;
 auto& house=Make<HouseClass>(); auto& ht=Make<HouseTypeClass>();
 house.Class=&ht; PlayerPtr=&house;Session.Type=GAME_SKIRMISH;
 auto** cells=new CellClass*[MAP_CELL_TOTAL]{}; Map.Array.Resize(MAP_CELL_TOTAL,cells);
 CheckAircraftPartitioner();
 CheckBrightBloom();
 CheckHoverCliffs();
 CCINIClass ini;
 ini.Put_String("Unit","Other","present");
 for(int i=-1;i<20;++i) Check(ini.Get_PipEnum("Unit","Pip",static_cast<PipEnum>(i))==i,"pip absent preserves exact default");
 ini.Put_String("Unit","Pip","17"); Check(ini.Get_PipEnum("Unit","Pip",PIP_GREEN)==17,"pip numeric");
 ini.Put_String("Unit","Pip","nonsense"); Check(ini.Get_PipEnum("Unit","Pip",PIP_RED)==PIP_RED,"pip invalid default");
 ini.Put_String("Unit","Pip","999999999999999999999999"); Check(ini.Get_PipEnum("Unit","Pip",PIP_RED)==PIP_RED,"pip integer overflow rejected");
 ini.Put_String("Unit","Pip","green"); Check(ini.Get_PipEnum("Unit","Pip",PIP_RED)==PIP_GREEN,"pip named");
 struct Guard { TestCRC crc; unsigned guard=0xa19bf0ce; } crc;
 for(int i=0;i<32;++i) crc.crc.Submit(static_cast<char>(i));
 Check(crc.guard==0xa19bf0ce,"checksum four-byte boundary canary");
 auto& unit=Make<UnitClass>(); auto& ut=Make<UnitTypeClass>(); unit.Class=&ut; unit.House=&house;
 unit.InOpenToppedTransport=true; Check(unit.Approach_Target(false)==nullptr,"open topped never approaches");
 unit.InOpenToppedTransport=false; unit.ShouldLoseTargetNow=true; Check(unit.Approach_Target(false)==nullptr,"pending lost target never approaches");
 unit.ShouldLoseTargetNow=false; unit.CurrentMission=MISSION_GUARD;
 auto& aircraft=Make<Aircraft>();  unit.TarCom=&aircraft;
 Check(unit.Approach_Target(false)==nullptr,"guard does not chase aircraft");
 auto& it=Make<InfantryTypeClass>(); auto& inf=Make<Infantry>();
 inf.Class=&it; inf.House=&house; it.Deployer=true; it.UndeployDelay=100; inf.Doing=static_cast<DoType>(0x1e);
 Check(inf.Do_MISSION_UNLOAD()==1,"deployed infantry never falls through default unload");
 ht.CostUnitsMult=1; house.CostUnitsMult=1;
 ut.CameoData=reinterpret_cast<void*>(1); ut.AltCameoData=reinterpret_cast<void*>(2); ut.IsTrainable=true;
 house.WarFactoryInfiltrated=true;
 Check(ut.Get_Cameo_Data()==ut.AltCameoData,"land veteran cameo");
 ut.Naval=true; Check(ut.Get_Cameo_Data()==ut.CameoData,"naval cameo not veteran from war factory");
 auto& building=Make<Building>(); auto& bt=Make<BuildingTypeClass>(); building.Class=&bt; building.House=&house;
 building.IsActive=true; building.BeforeRaid=-1; bt.Fort.UnitSell=-1; ut.Defence.Unsellable=-1;
 bt.IsCanUnitRepair=true; unit.SetLinkCount(1); unit.RadioLinks[0]=&building;
 unit.PositionCoord=Coord(1024,1024,0); building.PositionCoord=Coord(4096,4096,0);
 Check(unit.Can_Demolish(),"sell uses docker position rather than center");
 bt.Fort.UnitSell=0;
 Check(!unit.Can_Demolish(),"UnitSell=no overrides a repair dock");
 bt.Fort.UnitSell=1; ut.Defence.Unsellable=1;
 Check(!unit.Can_Demolish(),"Unsellable=yes blocks sale on an enabled dock");
 ut.Defence.Unsellable=-1; bt.Fort.UnitSell=-1; building.IsInLimbo=true;
 Check(!unit.Can_Demolish(),"stale link to removed dock cannot sell unit");
 building.IsInLimbo=false;
 Check(Map.Cell_Region(Cell(-1,4))==-1 && Map.Cell_Region(Cell(MAP_CELL_W,4))==-1,"invalid threat cells rejected");
 Check(Map.GetThreatPosed(Cell(-1,-1),&house)==0 && Map.GetThreatPosed(Cell(5,5),nullptr)==0,"invalid threat read");
 house.Adjust_Threat(-1,100); house.Adjust_Threat(MAP_TOTAL_REGIONS,100);
 house.Adjust_Threat(MAP_REGION_WIDTH-1,100);
 Check(house.Regions[MAP_REGION_WIDTH].Threat_Value()==0,"threat neighbour does not wrap row");
 Check(house.Regions[MAP_REGION_WIDTH-1].Threat_Value()==100,"valid threat center");
 house.Adjust_Threat(0,INT_MIN); Check(house.Regions[0].Threat_Value()==0,"negative extreme threat saturates");
 FPSCounter::ReducedEffects=true;
 Options.GameSpeed=6; FPSCounter::CurrentFrameRate=10;
 Check(Detail::GetMinFrameRate()<=10 && !FPSCounter::ReducedEffects,"slow desired speed retains effects");
 Options.GameSpeed=1; FPSCounter::CurrentFrameRate=9;
 Check(Detail::GetMinFrameRate()>9 && FPSCounter::ReducedEffects,"genuinely slow speed still reduces effects");
 auto& spawn=Make<SpawnManagerClass>(); spawn.Owner=&unit; unit.Strength=100; unit.IsActive=true;
 SpawnManagerClass::SpawnControl node{}; node.Status=SPAWN_IDLE; node.Unit=&aircraft; spawn.SpawnedNodes.Add(&node);
 spawn.KillNodes(true); Check(spawn.CountDockedSpawns()==1 && !aircraft.deleted,"temporal preserves docked spawn and body state");
 spawn.KillNodes(); Check(spawn.CountDockedSpawns()==0 && aircraft.deleted==1,"normal destruction still removes spawn");
 auto& a=Make<Building>(); auto& b=Make<Building>(); auto& c=Make<Building>();
 for(auto* x:{&a,&b,&c}) {x->Class=&bt;x->House=&house;x->IsActive=true;x->IsPoweredOn=true;x->Strength=100;x->CurrentMission=MISSION_GUARD;AresPrism::Connect(*x,building);Buildings.Add(x);}
 Check(building.Count_Prism_Support(false)==3,"prism live supporters");
 b.online=false;c.CurrentMission=MISSION_CONSTRUCTION;
 Check(building.Count_Prism_Support(false)==1,"prism offline/construction excluded");
 b.online=true;b.IsInLimbo=true;c.CurrentMission=MISSION_DECONSTRUCTION;
 Check(building.Count_Prism_Support(false)==1,"prism limbo/selling excluded");
 a.BeingWarpedOut=true; Check(building.Count_Prism_Support(false)==0,"prism temporal excluded");
 building.Count_Prism_Support(true); Check(!a.PrismSupportTarget&&!b.PrismSupportTarget&&!c.PrismSupportTarget,"prism volley clears references");
 a.BeingWarpedOut=false;AresPrism::Connect(a,building);
 building.TarCom=&unit;Rule->PrismType=&bt;
 building.TechnoClass::Assign_Target(nullptr); Check(!a.PrismSupportTarget,"target cancellation drops support");
 Buildings.Clear();
 // Secret labs independently sample the flattened list. More labs than boons stay populated.
 bt.SecretLab=true; b.IsInLimbo=false;
 ut.Requirements.LabRequired=it.Requirements.LabRequired=~0u;
 ut.Level=it.Level=-1;
 Rule->SecretUnits.Set_Growth_Step(1); Rule->SecretUnits.Add(&ut);
 DAT_008B41E0.Add(&building);DAT_008B41E0.Add(&a);DAT_008B41E0.Add(&b);DAT_008B41E0.Add(&c);
 Scen->FUN_0068C050(); Check(building.SecretProduction==&ut&&a.SecretProduction==&ut&&b.SecretProduction==&ut&&c.SecretProduction==&ut,"more labs than boons");
 Rule->SecretUnits.Clear();building.BoonPicked=a.BoonPicked=false;
 Scen->FUN_0068C050();Check(!building.SecretProduction&&!a.SecretProduction,"empty secret pool safe");
 Rule->SecretUnits.Add(&ut); bt.SecretUnit=&ut; building.SecretProduction=&bt;
 Scen->FUN_0068C050(); Check(building.SecretProduction==&bt,"fixed secret lab untouched");bt.SecretUnit=nullptr;

 Rule->SecretInfantry.Set_Growth_Step(1);Rule->SecretInfantry.Add(&it);
 auto& u2=Make<UnitTypeClass>();auto& u3=Make<UnitTypeClass>();
 u2.Requirements.LabRequired=u3.Requirements.LabRequired=~0u;
 u2.Level=u3.Level=-1;
 Rule->SecretUnits.Add(&u2);Rule->SecretUnits.Add(&u3);
 int counts[4]{};Scen->RandomNumber=Random2Class(12345);
 bt.Intelligence.GenerateOnCapture=true;
 auto repick=[&](){AresRequirements::PickBoon(building,true);return building.SecretProduction;};
 for(int i=0;i<10000;++i) {auto* x=repick();++counts[x==&it?0:x==&ut?1:x==&u2?2:3];}
 Check(counts[0]>2200&&counts[0]<2800&&counts[1]>2200&&counts[1]<2800&&counts[2]>2200&&counts[2]<2800&&counts[3]>2200&&counts[3]<2800,"secret labs uniform by boon, not category");
 Scen->RandomNumber=Random2Class(12345);auto* first=repick();
 Scen->RandomNumber=Random2Class(12345);Check(first==repick(),"secret lab fixed seed deterministic");
 bt.SecretLab=false;bt.Intelligence.GenerateOnCapture=false;
 for(auto* lab:{&building,&a,&b,&c}) BuildingIndex::Remove(lab);
 auto& bomb=Make<BombClass>();bomb.Target=&unit;bomb.DetonationFrame=1234;bomb.OwnerHouse=&house;
 unit.AttachedBomb=&bomb;unit.BombVisible=true;building.AttachedBomb=nullptr;
 unit.Transfer_Attached_Bomb(&building);
 Check(!unit.AttachedBomb&&!unit.BombVisible&&building.AttachedBomb==&bomb&&building.BombVisible&&bomb.Target==&building&&bomb.DetonationFrame==1234&&bomb.OwnerHouse==&house,"deploy bomb preserves owner/timer/visibility");
 building.Transfer_Attached_Bomb(&unit);
 Check(unit.AttachedBomb==&bomb&&bomb.Target==&unit&&!building.AttachedBomb,"undeploy bomb transfer");
 unit.Transfer_Attached_Bomb(&unit);unit.Transfer_Attached_Bomb(nullptr);
 Check(unit.AttachedBomb==&bomb&&bomb.Target==&unit,"bomb transfer rejects self/null");
 auto& targetType=Make<UnitTypeClass>();targetType.Warpable=false;auto& target=Make<UnitClass>();target.Class=&targetType;target.SpawnManager=&spawn;spawn.Owner=&target;
 node.Status=SPAWN_IDLE;node.Unit=&aircraft;aircraft.deleted=0;
 auto& temporal=Make<TemporalClass>();temporal.Owner=&unit;temporal.Fire(&target);
 Check(node.Status==SPAWN_IDLE&&!aircraft.deleted,"unwarpable target has no temporal side effects");
 DAT_008B41E0.Clear();

 CCINIClass overlay;overlay.Put_String("General","PrismSupportMax","3");
 Rule->PrismSupportModifier=150;Rule->General(overlay);Rule->General(overlay);
 Check(Rule->PrismSupportModifier==150,"missing prism multiplier survives repeated overlays");
 overlay.Put_String("General","PrismSupportModifier","250%");Rule->General(overlay);
 Check(Rule->PrismSupportModifier==250,"explicit prism multiplier percentage");
 {
  using namespace AresEngineer;
  CCINIClass engineers;
  engineers.Put_String("General","EngineerCaptureLevel","35%");
  engineers.Put_String("General","EngineerDamage","34%");
  engineers.Put_String("General","EngineerAlwaysCaptureTech","yes");
  engineers.Put_String("General","EnemyInsignia","no");
  Rule->General(engineers);
  auto decide=[](bool enabled,bool tech,double health) {
   return Decide(enabled,tech && Rule->EngineerAlwaysCaptureTech,health,Rule->EngineerCaptureLevel,Rule->EngineerDamage);
  };
  Check(decide(true,false,0.35)==Result::Capture && decide(true,false,0.36)==Result::Damage,"engineer exact threshold");
  Check(decide(false,false,1)==Result::Capture && decide(true,true,1)==Result::Capture,"campaign, opt-out and technology exemptions");
  Check(Damage(1000,Rule->EngineerDamage)==340 && Damage(101,Rule->EngineerDamage)==35,"engineer damage rounds up");
  Check(Decide(true,false,1,.35f,0)==Result::Denied,"zero damage cannot waste engineer");
  struct FixtureShape : ShapeSet { explicit FixtureShape(short n) { Count=n; } } pips(20),icon(2);
  ShapeSet const *image=&pips;
  AresInsignia icons{};
  Check(!icons.Visible(Rule->EnemyInsignia,false) && icons.Visible(false,true),"hidden insignia visible to observer");
  Check(icons.Rookie.Resolve(image,-1)==-1 && icons.Veteran.Resolve(image,14)==14 && icons.Elite.Resolve(image,15)==15,"stock chevrons");
  engineers.Put_String("TEST","Insignia.ShowEnemy","yes");
  engineers.Put_String("TEST","InsigniaFrame.Veteran","1");
  icons.Read(engineers,"TEST");
  icons.Veteran.Image=&icon;
  Check(icons.Visible(false,false) && icons.Veteran.Resolve(image,14)==1 && image==&icon,"custom chevron and visibility override");
  image=&pips;icons.Elite.Image=&icon;
  Check(icons.Elite.Resolve(image,15)==0 && image==&icon,"custom SHP starts at frame zero");
  image=&pips;icons.Veteran.Frame=99;
  Check(icons.Veteran.Resolve(image,14)==14 && image==&pips,"invalid custom frame uses stock chevron");
 }

 AllowVoice=true;auto& speaker=Make<VoiceUnit>();speaker.Class=&ut;speaker.House=&house;
 ut.VoicePrimaryEliteWeaponAttack=-1;ut.VoiceSecondaryEliteWeaponAttack=-1;
 ut.VoicePrimaryWeaponAttack=123;ut.VoiceSecondaryWeaponAttack=456;
 speaker.Veterancy.Set_Elite(true);speaker.Response_Attack(nullptr);
 Check(speaker.QueuedVoiceIndex==123,"elite primary firing voice falls back to normal weapon voice");
 speaker.slot=1;speaker.Response_Attack(nullptr);Check(speaker.QueuedVoiceIndex==456,"elite secondary firing voice fallback");
 ut.VoiceSecondaryEliteWeaponAttack=789;speaker.Response_Attack(nullptr);Check(speaker.QueuedVoiceIndex==789,"configured elite voice retained");
 // A pre-click is a source selection, not an actual discharge.
 // Use real types and a playable cell. An unregistered Type=-1 is no longer a valid launch.
 const auto oldRect=Map.PlayRect;
 Map.PlayRect=Rect(0,0,3,3);
 SuperWeaponTypeClass swt("TESTPOWER"), warp("TESTWARP");
 SuperClass sw(&swt,&house);
 sw.IsPresent=true;sw.IsReady=true;sw.Control.Start();
 swt.Type=SUPER_CHRONO_SPHERE;swt.PreClick=true;warp.Type=SUPER_CHRONO_WARP;
 house.ChronoSourceIndex=-1;
 sw.Discharged(false,Cell(2,2));Check(house.ChronoSourceIndex==swt.HeapID&&sw.IsReady&&!sw.AI(false),"source selection cannot cause another ready transition");
 house.ChronoSourceIndex=-1;
 const bool wasHuman=house.IsHuman;house.IsHuman=true;
 swt.Type=SUPER_SONAR_PULSE;swt.PreClick=false;sw.Discharged(false,Cell(2,2));Check(!sw.IsReady,"actual discharge consumes charge");
 sw.IsReady=true;sw.Control.Stop();auto before=sw.IsReady;sw.Discharged(false,Cell(2,2));Check(sw.IsReady==before,"unavailable SW rejected before state mutation");

 auto& defender=Make<HouseClass>();auto& defenderType=Make<HouseTypeClass>();defender.Class=&defenderType;
 defender.Difficulty=static_cast<DiffType>(0);defender.BaseCenter=Cell(2,2);defender.PreferredDefensiveCellStartTime=-100;
 Houses.Add(&defender);swt.AIDefendAgainst=true;Rule->AISuperDefenseDistance=INT_MAX;Rule->AISuperDefenseProbability.Set_Growth_Step(1);Rule->AISuperDefenseProbability.Add(100);
 house.SuperWeapon.Set_Growth_Step(1);house.SuperWeapon.Add(&sw);PlayerPtr=nullptr;
 sw.IsReady=true;sw.Control.Start();swt.Type=SUPER_LIGHTNING_STORM;LightningStorm::Deferment=50;
 house.Place_Special_Blast(static_cast<SuperWeaponType>(0),Cell(2,2));
 Check(defender.PreferredDefensiveCellStartTime==-100&&sw.IsReady,"rejected active storm cannot bait force shield");
 LightningStorm::Deferment=0;swt.Type=SUPER_SONAR_PULSE;
 house.Place_Special_Blast(static_cast<SuperWeaponType>(0),Cell(2,2));
 Check(defender.PreferredDefensiveCellStartTime==Frame&&defender.PreferredDefensiveCell==Cell(2,2)&&!sw.IsReady,"validated launch notifies defensive AI");
 Houses.Clear();house.SuperWeapon.Clear();PlayerPtr=&house;Map.PlayRect=oldRect;house.IsHuman=wasHuman;

 auto& enemy=Make<HouseClass>();enemy.Class=&ht;enemy.HeapID=static_cast<HousesType>(1);house.Enemy=static_cast<HousesType>(0);
 Houses.Add(&enemy);unit.Cloak=CLOAKED;Technos.Add(&unit);
 Check(house.PickIonCannonTarget()==CELL_NONE,"major super weapons ignore cloaked candidates");
 Technos.Clear();Houses.Clear();unit.Cloak=UNCLOAKED;
 house.HeapID=static_cast<HousesType>(0);MapEditClass::SetAllies(house,1<<1);
 bt.Power=100;house.PowerBlackoutTimer=0;
 building.Infiltrate(&enemy);Check(house.PowerBlackoutTimer==0,"allied spy cannot sabotage power");
 MapEditClass::SetAllies(house,0);bt.Power=0;
 // Campaign text color ignores the shared Yuri's Revenge CD number.
 for(char* name:{const_cast<char*>("AlliedLoad"),const_cast<char*>("SovietLoad"),const_cast<char*>("Purple")}) {
  auto* cs=new ColorScheme;cs->Name=name;cs->IntensityLevels=1;
 }
 auto* allied=ColorSchemes[0];auto* soviet=ColorSchemes[1];auto* purple=ColorSchemes[2];
 Progress.Set_Side(2);Session.Type=GAME_NORMAL;std::strcpy(Scen->ScenarioName,"ALL01UMD.MAP");
 Check(Progress.Side_Scheme()==allied,"allied campaign load color");
 std::strcpy(Scen->ScenarioName,"SOV01UMD.MAP");Check(Progress.Side_Scheme()==soviet,"soviet campaign load color");
 Session.Type=GAME_SKIRMISH;Check(Progress.Side_Scheme()==purple,"yuri load color fallback");
 auto* yuri=new ColorScheme;yuri->Name=const_cast<char*>("YuriLoad");yuri->IntensityLevels=1;
 Check(Progress.Side_Scheme()==yuri,"explicit yuri load color");ColorSchemes.Clear();
 auto& capture=Make<CaptureManagerClass>();capture.Owner=&unit;building.House=&house;
 capture.DecideUnitFate(&building);Check(building.MissionQueue==MISSION_GUARD,"freed mind-controlled building guards");
 // Bounce delivery writes only a per-hit local damage value, even if the victim mutates it.
 TacticalMap=&Make<Tactical>();SlopeMatrices[0].Make_Identity();
 auto& victim1=Make<DamageTarget>();auto& victim2=Make<DamageTarget>();
 victim1.Position=Coord(1024,1024,0);victim2.Position=Coord(1024,1024,0);victim1.Next=&victim2;
 InvalidCell.OccupierPtr=&victim1;InvalidCell.Overlay=OVERLAY_NONE;InvalidCell.Land=LAND_CLEAR;
 auto& at=Make<AnimTypeClass>();auto& va=Make<VoxelAnimTypeClass>();auto& wh=Make<WarheadTypeClass>();
 {
  auto& delivery=Make<WeaponTypeClass>();
  at.DamageWeapon=&delivery;
  at.Detach(&delivery,false);
  Check(at.DamageWeapon==&delivery,"temporary removal keeps animation delivery type");
  at.Detach(&delivery,true);
  Check(!at.DamageWeapon,"permanent invalidation clears animation delivery type");
  double accum=0;
  at.DamageDelay=3;at.Damage=4;
  Check(at.Damage_Tick(accum,false,false)==0 && at.Damage_Tick(accum,false,false)==0,"delay counts animation advances");
  double saved=accum;
  Check(at.Damage_Tick(accum,false,false)==4 && accum==0 && at.Damage_Tick(saved,true,false)==20,"animation delay resumes from saved accumulator");
  at.Damage=.25;
  Check(at.Damage_Tick(accum,false,false)==0 && accum==.25 && at.Damage_Tick(accum,true,false)==1 && accum==.5,"fractional damage ignores delay");
  at.DamageDelay=0;at.Damage=3;
  Check(at.Damage_Tick(accum,false,false)==3 && accum==.5 && !at.Damage_Tick(accum,false,true),"instant and inert animation ticks");
 }
 auto& anim=Make<BouncingAnim>();anim.Type=&at;at.DamageRadius=1000;at.Damage=20;at.Warhead=&wh;
 auto bounce=[&](BounceClass& b){b.MyCoord=Vector3(1024,1024,1);b.Velocity=Vector3(0,0,-10);b.Gravity=0;b.Elasticity=1;b.MaxVelocity=0;};
 bounce(anim.Bounce);anim.Bounce_AI();Check(victim1.hits==1&&victim2.hits==1&&at.Damage==20,"bounce traversal survives current object unlink");
 victim1.hits=victim2.hits=0;victim1.Next=&victim2;at.Warhead=nullptr;bounce(anim.Bounce);anim.Bounce_AI();
 Check(!victim1.hits&&!victim2.hits,"bouncing animation without warhead is harmless");
 auto& voxel=Make<VoxelAnimClass>();voxel.Class=&va;va.Damage=35;va.DamageRadius=1000;va.Warhead=&wh;va.StartSound=static_cast<VocType>(-1);
 voxel.IsActive=true;voxel.ECCounter=5;victim1.Next=&victim2;bounce(voxel);voxel.AI();
 Check(victim1.received==35&&victim2.received==35&&va.Damage==35,"voxel damage shared type never mutated");
 victim1.hits=victim2.hits=0;victim1.Next=&victim2;va.Warhead=nullptr;bounce(voxel);voxel.AI();
 Check(!victim1.hits&&!victim2.hits,"voxel without warhead harmless");
 InvalidCell.OccupierPtr=nullptr;

 auto& factory=Make<FactoryClass>();house.Primary_ForDefenses=&factory;
 house.Update_Factories(RTTI_BUILDINGTYPE,false,5);
 Check(house.Primary_ForDefenses==&factory&&factory.Get_Object()==nullptr,"captured conyard retains empty combat factory safely");
 unsigned char checksumData[32];for(int i=0;i<32;++i) checksumData[i]=static_cast<unsigned char>(i);
 Check(static_cast<int>(crc.crc)==CRC::Memory(checksumData,32,0),"checksum result matches contiguous reference");

 it.Occupier=true;inf.CurrentMission=MISSION_CAPTURE;inf.NavCom=&building;
 building.Strength=100;building.IsActive=true;building.CurrentMission=MISSION_GUARD;building.BeingWarpedOut=true;building.AbstractFlags|=2;
 inf.FootClass::Detach(&building,true);
 Check(inf.NavCom==nullptr,"erased occupation target never retained despite positive health");
 building.BeingWarpedOut=false;inf.NavCom=&building;
 inf.FootClass::Detach(&building,false);
 Check(inf.NavCom==&building,"live occupation target retained on temporary hiding");
 // No render target can be locked while minimized: this must never dereference null.
 auto* surface=new LostSurface;
 Check(!surface->Draw_Ellipse(Point2D(100,100),20,10,Rect(0,0,256,256),0),"lost radial surface safe");
 std::printf("failures=%d\n",checks); return checks?1:0;
}
