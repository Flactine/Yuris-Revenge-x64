// SPDX-License-Identifier: GPL-3.0-or-later
// Two independently compiled test providers share only the host and public ABI.
#define INCLUDE_COM
#include <winsock2.h>
#include "always.h"
#include "geometry.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "session.h"
#include "event.h"
#include "queue.h"
#include "game/spawn_replay_orders.h"
#include "game/spawn_replay.h"
#include "game/spawn_replay_reader.h"
#include <cstring>
#include "unit.h"
#include "building.h"
#include "aircraft.h"
#include "infantry.h"
#include "particle.h"
#include "partsys.h"
#include "bullet.h"
#include "anim.h"
#include "terrain.h"
#include "logic.h"
#include "_logic.h"
#include "swizzle.h"
#include <memory>
#include "game/extensions/yrpp_a_refs.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "terrtype.h"
#include "animtype.h"
#include "bullettype.h"
#include "ptype.h"
#include "psystype.h"
#include "weapon.h"
#include "warhead.h"
#include "suprtype.h"
#include "game/engine_scenario.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/yrpp_a_probe.h"
#include "team.h"
#include "teamtype.h"
#include "taskforc.h"
#include "game/team_production.h"
#include "game/extensions/rules_session.h"
#include "game/yrpp_b_probe.h"
#include "persistence/module_snapshot.h"
#include <cstdio>
#include <cstdlib>

namespace N=YR::Common;
namespace M=GameExtensions::Modules;
namespace B=GameExtensions::Battle;
static unsigned checks;
static bool traceJoint;
#define CHECK(x) do { ++checks; if (traceJoint) std::printf("joint check %u line %d\n",checks,__LINE__); if (!(x)) { std::printf("FAIL %d %s\n",__LINE__,#x); std::exit(1); } } while(0)
int Build_Send_Packet(void*,int,int,int,int,int&);
int __fastcall Extract_Compressed_Events(void*,int);
namespace {
// Dedicated loopback peer for the two selected actors, with no client files
// or game port. Both ends use the engine queue codec and the real event size.
struct LocalSocket {
    SOCKET fd;
    sockaddr_in address{};
    LocalSocket() {
        WSADATA data{};
        CHECK(!WSAStartup(MAKEWORD(2,2),&data));
        fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        CHECK(fd!=INVALID_SOCKET);
        address.sin_family=AF_INET;
        address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        CHECK(!bind(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address)));
        int n=sizeof(address);
        CHECK(!getsockname(fd,reinterpret_cast<sockaddr*>(&address),&n));
        DWORD timeout=10000;
        CHECK(!setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout)));
    }
    ~LocalSocket() { closesocket(fd); WSACleanup(); }
    void pair(sockaddr_in other) {
        CHECK(other.sin_addr.s_addr==htonl(INADDR_LOOPBACK) && other.sin_port);
        CHECK(!connect(fd,reinterpret_cast<sockaddr*>(&other),sizeof(other)));
    }
};
int ReceiveOrders(int port) {
    CHECK(port>0 && port<=65535);
    LocalSocket reader;
    auto peer=reader.address;
    peer.sin_port=htons(static_cast<u_short>(port));
    reader.pair(peer);
    const DWORD pid=GetCurrentProcessId();
    CHECK(send(reader.fd,reinterpret_cast<const char*>(&pid),sizeof(pid),0)==sizeof(pid));
    char buffer[512];
    const int bytes=recv(reader.fd,buffer,sizeof(buffer),0);
    CHECK(bytes>0 && !DoList.Count);
    CHECK(Extract_Compressed_Events(buffer,bytes-1)==-1 && !DoList.Count);
    CHECK(Extract_Compressed_Events(buffer,bytes)==3 && DoList.Count==3);
    CHECK(DoList.First().Type==EventClass::FRAMEINFO &&
        DoList[1].Type==EventClass::MODULE_INPUT && DoList[2].Type==EventClass::MODULE_INPUT);
    EventClass received[]{DoList[1],DoList[2]};
    CHECK(send(reader.fd,reinterpret_cast<const char*>(received),sizeof(received),0)==sizeof(received));
    return 0;
}
void TransferOrders(EventClass (&orders)[2]) {
    CHECK(OutList.Count==2 && !DoList.Count && EventClass::EventLength[EventClass::MODULE_INPUT]==104);
    char buffer[512]{};
    // Use the same frame header as Send_Packets. With a one-frame delay
    // and a five-frame cadence, commands issued on frame two execute on five.
    const auto protocol=Session.CommProtocol;
    const auto rate=Session.FrameSendRate;
    Session.CommProtocol=COMM_PROTOCOL_MULTI_E_COMP;
    Session.FrameSendRate=5;
    constexpr int prefix=offsetof(EventClass,Data)+sizeof(EventClass::EventData::FrameInfo);
    int added{};
    CHECK(Build_Send_Packet(buffer,prefix+104,1,0,2,added)==prefix &&
        !added && OutList.Count==2 && !DoList.Count);
    const int bytes=Build_Send_Packet(buffer,sizeof(buffer),1,0,2,added);
    Session.CommProtocol=protocol;
    Session.FrameSendRate=rate;
    CHECK(added==2 && bytes==prefix+210 && !OutList.Count && DoList.Count==2);
    LocalSocket sender;
    wchar_t path[32768];
    const auto len=GetModuleFileNameW(nullptr,path,_countof(path));
    CHECK(len && len<_countof(path));
    std::wstring command=L"\""+std::wstring(path)+L"\" --joint-receive "+
        std::to_wstring(ntohs(sender.address.sin_port));
    STARTUPINFOW info{sizeof(info)};
    PROCESS_INFORMATION process{};
    CHECK(CreateProcessW(path,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
        nullptr,nullptr,&info,&process));
    CloseHandle(process.hThread);
    sockaddr_in remote{};
    int n=sizeof(remote);
    DWORD pid{};
    CHECK(recvfrom(sender.fd,reinterpret_cast<char*>(&pid),sizeof(pid),0,
        reinterpret_cast<sockaddr*>(&remote),&n)==sizeof(pid) && pid==process.dwProcessId);
    sender.pair(remote);
    CHECK(send(sender.fd,buffer,bytes,0)==bytes);
    EventClass received[2];
    CHECK(recv(sender.fd,reinterpret_cast<char*>(received),sizeof(received),0)==sizeof(received));
    DWORD code{};
    CHECK(WaitForSingleObject(process.hProcess,10000)==WAIT_OBJECT_0 &&
        GetExitCodeProcess(process.hProcess,&code) && !code);
    CloseHandle(process.hProcess);
    // IsExecuted is a one-bit field. The other seven bits are not part of
    // the command and need not be copied by the native queue.
    auto same=[](const EventClass& a,const EventClass& b) {
        return a.Type==b.Type && a.IsExecuted==b.IsExecuted && a.ID==b.ID &&
            a.Frame==b.Frame && !std::memcmp(&a.Data,&b.Data,sizeof(a.Data));
    };
    CHECK(same(received[0],DoList[0]) && same(received[1],DoList[1]));
    CHECK(same(received[0],orders[0]) && same(received[1],orders[1]));
    orders[0]=received[0];
    orders[1]=received[1];
    DoList.Init();
}
template<class T> struct Parked final : T {
    template<class K> Parked(K& kind,HouseClass& owner) {
        this->Class=&kind;
        this->House=&owner;
        this->IsActive=true;
        this->IsInLimbo=true;
        this->Strength=30;
    }
    ~Parked() override { this->Class=nullptr; this->House=nullptr; }
};
struct Actor final : UnitClass {
    void Assign_Destination(AbstractClass* target,bool) override { NavCom=target; }
    ~Actor() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
};
}
int wmain(int argc,wchar_t** argv) {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    traceJoint=std::getenv("YR_JOINT_TRACE")!=nullptr;
    CHECK(argc==3);
    if (!std::wcscmp(argv[1],L"--joint-receive")) return ReceiveOrders(_wtoi(argv[2]));
    RulesClass rules;
    Rule=&rules;
    ScenarioClass scenario;
    Scen=&scenario;
    Cell waypoint(1,2);
    CHECK(!Scen->WaypointAt(-1,waypoint) && waypoint==Cell(1,2));
    Scen->Set_Waypoint(702,Cell(16,20));
    Scen->Set_Waypoint(INT32_MAX,Cell(8,14));
    CHECK(Scen->WaypointAt(702,waypoint) && waypoint==Cell(16,20));
    CHECK(Scen->WaypointAt(INT32_MAX,waypoint) && waypoint==Cell(8,14));
    Scen->Clear_Waypoint(702);
    CHECK(!Scen->WaypointAt(702,waypoint) && Scen->Is_Valid_Waypoint(INT32_MAX));
    Scen->Clear_All_Waypoints();
    CHECK(!Scen->WaypointAt(INT32_MAX,waypoint));
    Session.Type=GAME_NORMAL;
    Scen->RandomNumber=Random2Class(123);
    {
        Cell point(3,4);
        CHECK(!Scen->Pick_Waypoint(point) && point==Cell(3,4));
        Scen->Set_Waypoint(INT32_MAX,Cell(10,12));
        CHECK(Scen->Pick_Waypoint(point) && point==Cell(10,12));
        Scen->Set_Waypoint(1,Cell(4,7));
        Scen->Set_Waypoint(71234,Cell(7,8));
        Scen->Shift_Waypoints(Cell(-1,2));
        CHECK(Scen->WaypointAt(INT32_MAX,point) && point==Cell(9,14));
        CHECK(Scen->WaypointAt(1,point) && point==Cell(3,9));
        CHECK(Scen->WaypointAt(71234,point) && point==Cell(6,10));
        unsigned seen=0;
        for (unsigned n=0;n<64;++n) {
            if (!Scen->Pick_Waypoint(point)) break;
            seen|=point==Cell(3,9)?1u:point==Cell(6,10)?2u:point==Cell(9,14)?4u:8u;
        }
        CHECK(seen==7);
        Scen->Shift_Waypoints(Cell(-7,0));
        CHECK(!Scen->Is_Valid_Waypoint(1) && !Scen->Is_Valid_Waypoint(71234) &&
            Scen->Pick_Waypoint(point) && point==Cell(2,14));
        Scen->Clear_All_Waypoints();
        CHECK(!Scen->Pick_Waypoint(point));
        Scen->RandomNumber=Random2Class(123);
    }
    HouseTypeClass country("JOINT");
    HouseClass player(&country);
    PlayerPtr=&player;
    UnitTypeClass type("JOINT_UNIT");
    InfantryTypeClass sampleInfantry("J_Infantry");
    AircraftTypeClass sampleAircraft("J_Aircraft");
    BuildingTypeClass sampleBuilding("J_Building");
    TerrainTypeClass sampleTerrain("J_Terrain");
    AnimTypeClass sampleAnim("J_Anim");
    BulletTypeClass sampleBullet("J_Bullet");
    ParticleTypeClass sampleParticle("J_Particle");
    ParticleSystemTypeClass sampleParticleSystem("J_ParticleSystem");
    WeaponTypeClass sampleWeapon("J_Weapon");
    WarheadTypeClass sampleWarhead("J_Warhead");
    SuperWeaponTypeClass sampleSuperWeapon("J_SuperWeapon");
    Parked<InfantryClass> soldier(sampleInfantry,player);
    Parked<AircraftClass> aircraft(sampleAircraft,player);
    Parked<BuildingClass> structure(sampleBuilding,player);
    type.MaxStrength=100;
    Actor actor;
    actor.Class=&type;
    actor.House=&player;
    actor.IsActive=true;
    actor.IsInLimbo=false;
    actor.Strength=50;

    auto& module=GameExtensions::GameModule();
    const YR_TestProbe* a{};
    const BattleProbe* b{};
    auto open=[&](int first,int second) {
        CHECK(!_wputenv_s(L"YR_X64_EXTENSION",argv[first]));
        CHECK(!_wputenv_s(L"YR_X64_EXTENSIONS",argv[second]));
        module.Load_Configured();
        a=static_cast<const YR_TestProbe*>(module.FindService("test.modules",1,sizeof(*a)));
        b=static_cast<const BattleProbe*>(module.FindService("test.battle.results",1,sizeof(*b)));
        CHECK(a && a->struct_size>=sizeof(*a) && a->set && a->read);
        CHECK(b && b->struct_size>=sizeof(*b) && b->read);
    };
    auto close=[&] {
        a=nullptr;
        b=nullptr;
        module.Stop();
        CHECK(!M::Registered() && !B::Enabled(YR_B_KEY));
        CHECK(!module.FindService("test.modules",1,1) && !module.FindService("test.battle.results",1,1));
        CHECK(!GetModuleHandleW(argv[1]) && !GetModuleHandleW(argv[2]));
    };
    YR_ObjectRefV1 scene{},extra[4]{};
    auto tick=[&] {
        const auto ref=B::Ref(&actor);
        CHECK(ref.registration && B::Target(YR_B_SIGHT,&actor,nullptr,4,0,64)==6);
        YR_TestInput input{ref,{}, {ref.generation,ref.kind,type.Fetch_Heap_ID()},
            {ref.generation,player.Fetch_Heap_ID(),player.Fetch_ID()},{-1,-1,0},TestGuard};
        input.typeSlots[0]=sampleInfantry.Fetch_Heap_ID();
        input.typeSlots[1]=type.Fetch_Heap_ID();
        input.typeSlots[2]=sampleAircraft.Fetch_Heap_ID();
        input.typeSlots[3]=sampleBuilding.Fetch_Heap_ID();
        input.typeSlots[4]=sampleTerrain.Fetch_Heap_ID();
        input.typeSlots[5]=sampleAnim.Fetch_Heap_ID();
        input.typeSlots[6]=sampleBullet.Fetch_Heap_ID();
        input.typeSlots[7]=sampleParticle.Fetch_Heap_ID();
        input.typeSlots[8]=sampleParticleSystem.Fetch_Heap_ID();
        input.typeSlots[9]=sampleWeapon.Fetch_Heap_ID();
        input.typeSlots[10]=sampleWarhead.Fetch_Heap_ID();
        input.typeSlots[11]=sampleSuperWeapon.Fetch_Heap_ID();
        input.family[0]=B::Ref(&soldier);
        input.family[1]=ref;
        input.family[2]=B::Ref(&aircraft);
        input.family[3]=B::Ref(&structure);
        CHECK(input.family[0].registration && input.family[2].registration && input.family[3].registration);
        input.scene=scene;
        for (int i=0;i<4;++i) input.extra[i]=extra[i];
        a->set(&input);
        N::Engine::SimulationBatch batch;
        M::Tick();
        M::Tick();
        M::AfterLogic();
        M::AfterLogic();
    };
    auto admission=[&](bool sentient,bool animated,bool spawn,bool expected) {
        struct TileObject final : TerrainClass {
            bool Mark(MarkType) override { return true; }
            LayerType In_Which_Layer() const override { return LAYER_NONE; }
            void Detach_All(bool) override {}
        } tree;
        TerrainTypeClass treeType("J_TREE");
        treeType.IsSentient=sentient;
        treeType.IsAnimated=animated;
        treeType.IsTiberiumSpawn=spawn;
        tree.Class=&treeType;
        tree.IsActive=tree.IsInLimbo=true;
        const auto active=GameActive;
        const int count=Logic.Count();
        GameActive=true;
        ++ScenarioInit;
        CHECK(tree.ObjectClass::Unlimbo(Coord(128,128,0),DIR_N));
        CHECK(tree.IsSubmittedToLayer==expected && Logic.Count()==count+int(expected));
        CHECK(tree.ObjectClass::Limbo() && !tree.IsSubmittedToLayer && Logic.Count()==count);
        --ScenarioInit;
        GameActive=active;
        tree.Class=nullptr;
    };
    admission(true,true,false,false);
    admission(true,false,true,true);
    open(1,2);
    N::Engine::Transition start(N::Phase::Initializing);
    CHECK(!B::Enabled(YR_B_TERRAIN_CYCLE));
    CHECK(start.Begin(GAME_NORMAL));
    CHECK(!M::Coordinated() && !B::Enabled(YR_B_SIGHT));
    Session.Type=GAME_IPX;
    CHECK(!B::Enabled(YR_B_ORE_RAMP));
    admission(true,true,false,false);
    Session.Type=GAME_NORMAL;
    Session.Record=true;
    admission(true,true,false,false);
    Session.Record=false;
    Session.Play=true;
    CHECK(!B::Enabled(YR_B_ORE_RAMP));
    Session.Play=false;
    CHECK(B::Enabled(YR_B_ORE_RAMP) && B::Enabled(YR_B_TERRAIN_CYCLE));
    CHECK(B::Scene(YR_B_ORE_RAMP,0,-1,0,{},{1},0,0,1)==1);
    CHECK(B::Scene(YR_B_ORE_RAMP,0,-1,0,{},{3},0,0,1)==0);
    admission(true,true,false,true);
    start.Commit();
    CHECK(B::Enabled(YR_B_TERRAIN_CYCLE));
    admission(false,true,false,false);
    admission(true,false,false,false);
    admission(true,true,false,true);
    {
        HouseClass ai(&country);
        UnitTypeClass actual("B_UNIT"), requested("B_ALIAS1"), alternate("B_ALIAS2");
        ai.IsHuman=false;
        CHECK(GameExtensions::RecruitAliases(&ai));
        CHECK(GameExtensions::SameRecruit(&actual,&requested) && GameExtensions::SameRecruit(&actual,&alternate) &&
            !GameExtensions::SameRecruit(&requested,&actual));
        ai.IsHuman=true;
        CHECK(!GameExtensions::RecruitAliases(&ai));
        ai.IsHuman=false;
        TaskForceClass force("A_ROWS");
        TeamTypeClass kind("A_GROUP");
        kind.TaskForce=&force;
        force.ClassCount=2;
        force.Members[0].Class=&requested;
        force.Members[1].Class=&alternate;
        force.Members[0].Quantity=force.Members[1].Quantity=1;
        Actor first,second,extra;
        auto prepare=[&](Actor& v,UnitTypeClass& t) {
            v.Class=&t;
            v.House=&ai;
            v.IsActive=v.IsTeamRecruitable=v.IsAutocreateRecruitable=true;
            v.IsInLimbo=false;
            v.Strength=30;
            v.CurrentMission=v.MissionQueue=MISSION_NONE;
        };
        prepare(first,actual);
        prepare(second,actual);
        prepare(extra,requested);
        ++ScenarioInit;
        {
            TeamClass team(nullptr,&ai);
            team.Class=&kind;
            ++kind.Number;
            team.Zone=&structure;
            CHECK(team.AddMember(&first,false) && first.RecruitRow==0);
            CHECK(team.AddMember(&second,false) && second.RecruitRow==1);
            CHECK(!team.AddMember(&extra,false) && extra.RecruitRow==-1);
            CHECK(team.AddMember(&extra,true) && extra.RecruitRow==-1);
            CHECK(team.Remove(&extra,0,true) && team.Quantity[0]==1 && team.Quantity[1]==1);
            CHECK(team.Remove(&first,1,true) && first.RecruitRow==-1 && !team.Quantity[0] && team.Quantity[1]==1);
            TEAM_MEMBER_LIST missing;
            team.Team_Members(missing);
            CHECK(missing.Count()==1 && missing[0]==&requested);
            struct OneTeam {
                TeamClass* team;
                int Count() const { return 1; }
                TeamClass* operator[](int) const { return team; }
            };
            int needed=0;
            team.IsHasBeen=team.IsForcedActive=false;
            TeamProduction::Collect(OneTeam{&team},&ai,[&](const TechnoTypeClass* t,int n,int) {
                CHECK(t==&requested && n==1);
                needed+=n;
            });
            CHECK(needed==1);
            second.Class=&requested;
            CHECK(team.Remove(&second,-1,true) && !team.Quantity[0] && !team.Quantity[1] && second.RecruitRow==-1);
            team.Zone=&structure; // The old leader left. This fixture has no map.
            force.Members[1].Class=&requested;
            CHECK(team.AddMember(&extra,false) && team.AddMember(&second,false) && second.RecruitRow==1);
            CHECK(team.Remove(&second,-1,true) && team.Quantity[0]==1 && !team.Quantity[1]);
            CHECK(team.Remove(&extra,-1,true) && !team.Quantity[0]);
        }
        --ScenarioInit;
        kind.TaskForce=nullptr;
    }
    namespace R=GameExtensions::References;
    const auto* refs=R::Service();
    CHECK(!refs->track(YR_REF_ALL));
    auto particle=std::make_unique<ParticleClass>();
    particle->Create_ID();
    CHECK(refs->find(YR_REF_PARTICLE,particle->ID,&scene) && refs->valid(&scene));
    CHECK(!refs->find(YR_REF_SYSTEM,particle->ID,&scene));
    YR_SavedObjectV1 forbidden{};
    CHECK(!refs->persist(&scene,&forbidden) && !refs->bind(&forbidden,&scene));
    auto prior=scene;
    particle->Create_ID();
    CHECK(!refs->valid(&prior) && refs->find(YR_REF_PARTICLE,particle->ID,&scene));
    std::unique_ptr<BulletClass> bullet;
    std::unique_ptr<AnimClass> animation;
    std::unique_ptr<ParticleSystemClass> system;
    std::unique_ptr<TerrainClass> terrain;
    // Optional non-overwriting OLE file. Save the same five native images
    // and module archive, close every stream, then reopen after teardown.
    const auto* disk=_wgetenv(L"YR_JOINT_ARCHIVE");
    const bool onDisk=disk && *disk;
    constexpr auto rw=STGM_READWRITE|STGM_SHARE_EXCLUSIVE;
    constexpr auto ro=STGM_READ|STGM_SHARE_EXCLUSIVE;
    const wchar_t* names[]={L"Bullet",L"Animation",L"System",L"Terrain",L"Particle"};
    IStoragePtr storage;
    if (onDisk) CHECK(SUCCEEDED(StgCreateDocfile(disk,rw|STGM_FAILIFTHERE,0,&storage)));
    auto createImage=[&](int i,IStreamPtr& stream) {
        if (onDisk) CHECK(SUCCEEDED(storage->CreateStream(names[i],rw,0,0,&stream)));
        else CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
    };
    IStreamPtr images[4];
    SwizzleID invoker{};
    CHECK(SUCCEEDED(Swizzler.Fetch_Swizzle_ID(&actor,&invoker)));
    auto saveObject=[&]<class T>(std::unique_ptr<T>& obj,int i,uint32_t kind) {
        obj=std::make_unique<T>();
        obj->Create_ID();
        if constexpr (std::is_same_v<T,BulletClass>) {
            CHECK(obj->FiringOwnerSlot==-1 && obj->FiringOwnerID==-1);
            obj->FiringOwnerSlot=player.Fetch_Heap_ID();
            obj->FiringOwnerID=player.Fetch_ID();
            CHECK(obj->Firing_Owner()==&player);
        }
        if constexpr (std::is_same_v<T,AnimClass>) {
            if (traceJoint) std::printf("default palette initial byte=%u\n",unsigned(static_cast<unsigned char>(obj->PaletteName[0])));
            CHECK(!obj->PaletteName[0] && obj->LightConvertIndex==-1 && !obj->LightConvert);
            obj->OwnerObject=bullet.get();
            obj->AnchorMode=1;
            obj->AnimationInvoker=&actor;
        }
        CHECK(refs->find(kind,obj->ID,extra+i) && refs->valid(extra+i));
        createImage(i,images[i]);
        CHECK(SUCCEEDED(obj->Save(images[i],FALSE)));
    };
    saveObject(bullet,0,YR_REF_BULLET);
    saveObject(animation,1,YR_REF_ANIM);
    saveObject(system,2,YR_REF_SYSTEM);
    saveObject(terrain,3,YR_REF_TERRAIN);
    IStreamPtr particleImage;
    createImage(4,particleImage);
    CHECK(SUCCEEDED(particle->Save(particleImage,FALSE)));
    Frame=7;
    tick();
    YR_TestResult ar{};
    BattleResults br{};
    b->read(&br);
    CHECK(a->read(&ar) && !ar.errors && ar.calls==1 && !ar.events && ar.accepted==YR_SIM_QUEUED);
    CHECK(br.ticks==1 && br.calls[YR_B_SIGHT]==1);
    auto old=B::Ref(&actor);
    NativeSave::ModuleSnapshot first,loaded,second;
    ILockBytesPtr memory;
    if (!onDisk) {
        CHECK(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)));
        CHECK(SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|rw,0,&storage)));
    }
    CHECK(M::Capture(first.bytes) && first.Write(storage));
    if (onDisk) {
        for (auto& image:images) image=nullptr;
        particleImage=nullptr;
        CHECK(SUCCEEDED(storage->Commit(STGC_DEFAULT)));
        storage=nullptr;
    }
    particle.reset();
    bullet.reset();
    animation.reset();
    system.reset();
    terrain.reset();
    for (auto& oldRef:extra) CHECK(!refs->valid(&oldRef));
    CHECK(!refs->valid(&scene));
    NativeSave::ModuleSnapshot invalid;
    CHECK(!M::Capture(invalid.bytes) && invalid.bytes.empty());
    N::Engine::Retire();
    close();

    CHECK(!module.Load(argv[1]));
    if (onDisk) {
        CHECK(SUCCEEDED(StgOpenStorage(disk,nullptr,ro,nullptr,0,&storage)));
        for (int i=0;i<4;++i)
            CHECK(SUCCEEDED(storage->OpenStream(names[i],nullptr,ro,0,&images[i])));
        CHECK(SUCCEEDED(storage->OpenStream(names[4],nullptr,ro,0,&particleImage)));
    }
    CHECK(loaded.Read(storage) && !M::Preflight(loaded.bytes,true));
    close();
    open(2,1);
    CHECK(M::Preflight(loaded.bytes,true) && !M::Preflight(loaded.bytes,false));
    N::Engine::Transition load(N::Phase::Loading);
    CHECK(load.Begin(GAME_NORMAL));
    CHECK(!B::Enabled(YR_B_ORE_RAMP) && !B::Enabled(YR_B_TERRAIN_CYCLE));
    LARGE_INTEGER startOfImage{};
    CHECK(SUCCEEDED(particleImage->Seek(startOfImage,STREAM_SEEK_SET,nullptr)));
    particle=std::make_unique<ParticleClass>();
    CHECK(SUCCEEDED(particle->Load(particleImage)));
    auto loadObject=[&]<class T>(std::unique_ptr<T>& obj,int i) {
        CHECK(SUCCEEDED(images[i]->Seek(startOfImage,STREAM_SEEK_SET,nullptr)));
        obj=std::make_unique<T>();
        CHECK(SUCCEEDED(obj->Load(images[i])));
    };
    loadObject(terrain,3);
    loadObject(system,2);
    loadObject(animation,1);
    loadObject(bullet,0);
    CHECK(SUCCEEDED(Swizzler.Here_I_Am(invoker,static_cast<InfantryClass*>(&soldier))));
    CHECK(SUCCEEDED(Swizzler.Reset()));
    CHECK(animation->OwnerObject==bullet.get() && animation->AnchorMode==1 && animation->AnimationInvoker==&soldier);
    animation->Detach(&soldier,true);
    CHECK(!animation->AnimationInvoker && animation->OwnerObject==bullet.get());
    animation->Detach(bullet.get(),true);
    CHECK(!animation->OwnerObject && !animation->AnchorMode);
    CHECK(bullet->Firing_Owner()==&player);
    ++bullet->FiringOwnerID;
    CHECK(!bullet->Firing_Owner());
    --bullet->FiringOwnerID;
    CHECK(M::Restore(loaded.bytes,true));
    load.Commit();
    b->read(&br);
    CHECK(br.restores==1 && !br.ticks);
    CHECK(a->read(&ar) && ar.restores==1 && ar.ref.id==old.id && ar.ref.generation!=old.generation);
    YR_ManifestV1 roster{};
    CHECK(!refs->valid(&scene) && refs->valid(&ar.scene) && R::Resolve(ar.scene)==particle.get());
    CHECK(ar.scene.registration!=scene.registration && ar.scene.generation!=scene.generation);
    scene=ar.scene;
    const ObjectClass* loadedObjects[]={bullet.get(),animation.get(),system.get(),terrain.get()};
    for (int i=0;i<4;++i) {
        CHECK(!refs->valid(extra+i) && refs->valid(ar.extra+i));
        CHECK(extra[i].registration!=ar.extra[i].registration && R::Resolve(ar.extra[i])==loadedObjects[i]);
        extra[i]=ar.extra[i];
    }
    CHECK(M::World()->manifest(&old,-1,&roster)==YR_SIM_EXPIRED);
    CHECK(M::World()->manifest(&ar.ref,-1,&roster)==1);
    CHECK(M::Capture(second.bytes) && second.bytes==first.bytes);
    Frame=7;
    tick();
    b->read(&br);
    CHECK(!br.ticks && a->read(&ar) && !ar.calls && !ar.events);
    ++Frame;
    tick();
    b->read(&br);
    CHECK(br.ticks==1 && br.calls[YR_B_SIGHT]==2);
    CHECK(a->read(&ar) && !ar.errors && ar.calls==1 && ar.events==1 && ar.value==42);

    // B restores first by stable key. Failure in A must invalidate both.
    {
        N::Engine::Transition failed(N::Phase::Loading);
        CHECK(failed.Begin(GAME_NORMAL));
        actor.DestructionSettled=true;
        CHECK(!M::Restore(loaded.bytes,true));
        actor.DestructionSettled=false;
    }
    b->read(&br);
    CHECK(N::Scenario().phase==N::Phase::Idle && br.restores==2 && br.clears==2);
    CHECK(a->read(&ar) && ar.clears==2 && !ar.ref.registration);
    CHECK(!B::Enabled(YR_B_ORE_RAMP) && !B::Enabled(YR_B_TERRAIN_CYCLE));
    {
        N::Engine::Transition again(N::Phase::Initializing);
        CHECK(again.Begin(GAME_NORMAL));
        admission(true,true,false,true);
        again.Commit();
        CHECK(B::Enabled(YR_B_SIGHT));
        N::Engine::Retire();
        CHECK(!B::Enabled(YR_B_TERRAIN_CYCLE));
    }
    close();
    CHECK(!module.Load(argv[1]));
    a=static_cast<const YR_TestProbe*>(module.FindService("test.modules",1,sizeof(*a)));
    CHECK(a && !M::Input(77,0));
    N::Engine::Transition fresh(N::Phase::Initializing);
    CHECK(fresh.Begin(GAME_NORMAL));
    fresh.Commit();
    Frame=1;
    player.IsHuman=true;
    player.IsPlayerControl=true;
    player.IsDefeated=false;
    OutList.Init();
    const auto live=B::Ref(&actor);
    YR_TestInput command{live,{}, {live.generation,live.kind,type.Fetch_Heap_ID()},
        {live.generation,player.Fetch_Heap_ID(),player.Fetch_ID()},{-1,-1,0},TestGuard};
    a->set(&command);
    { N::Engine::SimulationBatch batch; M::Tick(); M::AfterLogic(); }
    CHECK(M::Coordinated() && !M::Input(76,0) && M::Input(77,0));
    CHECK(OutList.Count==1 && OutList.First().Type==EventClass::MODULE_INPUT);
    auto order=OutList.First();
    OutList.Init();
    auto spoof=order;
    spoof.Data.DataBuffer[28]^=1;
    spoof.Execute();
    order.Frame=Frame;
    EventClass batch[]={order,order};
    const auto beforeInput=M::SyncWord();
    CHECK(beforeInput && !YR::Spawn::Replay::Inject(batch) && beforeInput==M::SyncWord());
    CHECK(YR::Spawn::Replay::Inject({&order,1}) && beforeInput!=M::SyncWord());
    CHECK(!YR::Spawn::Replay::Inject({&order,1}));
    order.Execute();
    ++Frame;
    { N::Engine::SimulationBatch batch; M::Tick(); M::AfterLogic(); }
    CHECK(a->read(&ar) && !ar.errors && ar.events==2 && ar.inputs==1 && ar.calls==2 && ar.post==2);
    {
        Actor companion;
        companion.Class=&type;
        companion.House=&player;
        companion.IsActive=true;
        companion.IsInLimbo=false;
        companion.Strength=50;
        CHECK(!CurrentObject.Count() && CurrentObject.Add(&companion) && CurrentObject.Add(&actor));
        CHECK(M::Input(78,0) && OutList.Count==2);
        EventClass selected[]={OutList[0],OutList[1]};
        CHECK(Frame==2);
        selected[0].Frame=selected[1].Frame=5;
        TransferOrders(selected);
        CurrentObject.Delete(&actor);
        CurrentObject.Delete(&companion);
        auto advance=[] {
            ++Frame;
            N::Engine::SimulationBatch batch;
            M::Tick();
            M::AfterLogic();
        };
        advance();
        advance();
        advance();
        CHECK(Frame==5 && a->read(&ar) && ar.inputs==1);
        const auto beforeReplay=M::SyncWord();
        EventClass reversed[]={selected[1],selected[0]};
        CHECK(!YR::Spawn::Replay::Inject(reversed) && beforeReplay==M::SyncWord());
        EventClass corrupt[]={selected[0],selected[1]};
        corrupt[1].Data.DataBuffer[103]=1; // invalid kind on last member
        CHECK(!YR::Spawn::Replay::Inject(corrupt) && beforeReplay==M::SyncWord());
        // A malformed final member must not consume the valid first
        // member's serial or alter the module digest.
        auto rejectTail=[&](unsigned offset) {
            corrupt[1]=selected[1];
            corrupt[1].Data.DataBuffer[offset]^=0x80;
            CHECK(!YR::Spawn::Replay::Inject(corrupt) && beforeReplay==M::SyncWord());
        };
        rejectTail(7);  // provider
        rejectTail(15); // manifest
        rejectTail(23); // event index
        rejectTail(27); // length
        rejectTail(31); // sender
        rejectTail(95); // last unused payload byte
        rejectTail(99); // negative actor ID
        // Exercise the file codec with real DLL orders. Isolate both launch
        // inputs and the recording from existing game and user files.
        namespace R=YR::Spawn::Replay;
        wchar_t prior[MAX_PATH]{}, root[MAX_PATH]{};
        const auto len=GetCurrentDirectoryW(MAX_PATH,prior);
        const auto tmp=GetTempPathW(MAX_PATH,root);
        CHECK(len && len<MAX_PATH && tmp && tmp<MAX_PATH);
        const auto folder=std::wstring(root)+L"yr-joint-"+std::to_wstring(GetCurrentProcessId())+
            L"-"+std::to_wstring(GetTickCount64());
        CHECK(CreateDirectoryW(folder.c_str(),nullptr) && SetCurrentDirectoryW(folder.c_str()));
        auto writeInput=[](const char* path,const char* text) {
            FILE* file{};
            CHECK(!fopen_s(&file,path,"wbx") && file);
            CHECK(std::fputs(text,file)>=0 && !std::fclose(file));
        };
        writeInput("spawn.ini","[Settings]\nScenario=spawnmap.ini\nEnableReplayRecording=true\n");
        writeInput("spawnmap.ini","[Map]\nTheater=SNOW\n");
        YR::Spawn::Config record{};
        record.recordReplay=true;
        const auto randomState=Scen->RandomNumber.Diagnostic_State_Hash();
        R::Snapshot(&record);
        R::Begin(&record);
        CHECK(R::Active() && order.Frame==1 && Frame==5);
        R::EndFrame(0);
        R::Accept(order);
        R::EndFrame(1);
        R::EndFrame(2);
        R::EndFrame(3);
        R::EndFrame(4);
        R::Accept(selected[0]);
        R::Accept(selected[1]);
        R::EndFrame(5);
        R::EndFrame(6);
        R::Finish();
        R::Metadata meta;
        R::DecodedFrame decoded;
        std::wstring error;
        CHECK(R::Open(record.replayFileOut,meta,error));
        CHECK(R::ReadFrame(0,decoded,error) && decoded.events.empty());
        CHECK(R::ReadFrame(1,decoded,error) && decoded.events.size()==1 &&
            decoded.events[0].Type==EventClass::MODULE_INPUT &&
            !std::memcmp(&decoded.events[0].Data,&order.Data,104));
        CHECK(R::ReadFrame(2,decoded,error) && decoded.events.empty());
        CHECK(R::ReadFrame(3,decoded,error) && decoded.events.empty());
        CHECK(R::ReadFrame(4,decoded,error) && decoded.events.empty());
        CHECK(R::ReadFrame(5,decoded,error) && decoded.events.size()==2);
        CHECK(decoded.events[0].ID==selected[0].ID && decoded.events[1].ID==selected[1].ID &&
            !std::memcmp(&decoded.events[0].Data,&selected[0].Data,104) &&
            !std::memcmp(&decoded.events[1].Data,&selected[1].Data,104));
        CHECK(M::SyncWord()==beforeReplay && Scen->RandomNumber.Diagnostic_State_Hash()==randomState);
        CHECK(R::Inject(decoded.events) && beforeReplay!=M::SyncWord());
        CHECK(!R::Inject(decoded.events));
        CHECK(R::ReadFrame(6,decoded,error) && decoded.events.empty());
        R::Close();
        CHECK(SetCurrentDirectoryW(prior));
        ++Frame;
        { N::Engine::SimulationBatch batch; M::Tick(); M::AfterLogic(); }
        CHECK(a->read(&ar) && !ar.errors && ar.inputs==3 && ar.ref.id==live.id &&
            ar.ref.registration==live.registration);
    }
    N::Engine::Retire();
    close();
    CHECK(!M::Coordinated() && !M::Input(77,0));
    admission(true,true,false,false);
    PlayerPtr=nullptr;
    std::printf("PASS %u joint DLL checks\n",checks);
    return 0;
}
