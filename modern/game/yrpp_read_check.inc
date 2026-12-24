// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/yrpp_cell.hpp"
#include "game/engine_lifetime.h"
#include "game/extensions/rules_session.h"
#include "jumpjet.h"
#include "weapon.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace YRppCheck {
namespace Ref = GameExtensions::TechnoRefs;
namespace Native = YR::Common;
using Probe = decltype(YR_TechnoReaderV1::read_foot);

struct Registry {
    YR_TechnoReaderV1 table = *Ref::Reader();
    uint32_t bytes = sizeof(table);
    static const void* __cdecl Find(void* context, const char* key, uint32_t version, uint32_t size) {
        auto& r = *static_cast<Registry*>(context);
        return version == 1 && !std::strcmp(key,YR_TECHNO_READER_SERVICE) && size <= r.bytes
            ? &r.table : nullptr;
    }
};

void CheckPrefixes(const YR_TechnoRefV1& ref, int owner) {
    Registry r;
    YR_ServicesV1 services{sizeof(services),1,&r,nullptr,Registry::Find};
    YRpp::Reader sdk;
    YRpp::TechnoView t;
    YRpp::FootView f;
    const auto basic = [&] {
        return sdk.Read(ref,t) == YR_TECHNO_OK && t.Health() == 73 && t.OwnerID() == owner &&
            t.TypeIndex() >= 0 && !t.InLimbo();
    };
    const auto unavailable = [&] {
        f.value.techno.strength = 9;
        return sdk.ReadFoot(ref,f) == YRpp::Unavailable && !f.Techno().Health();
    };
    sdk.Connect(nullptr);
    Verify(!basic() && unavailable(),"S1 no registry");
    r.bytes = 0;
    sdk.Connect(&services);
    Verify(!basic() && unavailable(),"S1 no reader");
    r.bytes = offsetof(YR_TechnoReaderV1,read_effect_summary);
    sdk.Connect(&services);
    Verify(basic() && unavailable(),"S1 16-byte registration cannot expose optional tail");
    r.bytes = sizeof(r.table);
    r.table.struct_size = offsetof(YR_TechnoReaderV1,read_foot);
    sdk.Connect(&services);
    Verify(basic() && unavailable(),"S1 32-byte table remains a valid base reader");
    r.table.struct_size = sizeof(r.table);
    r.table.read_foot = nullptr;
    sdk.Connect(&services);
    Verify(basic() && unavailable(),"S1 missing optional function");
    r.table = *Ref::Reader();
    YRpp::HouseView house;
    YR_CellSnapshotV1 cell{};
    r.bytes = offsetof(YR_TechnoReaderV1, read_relation);
    sdk.Connect(&services);
    Verify(sdk.ReadFoot(ref,f) == YR_TECHNO_OK && sdk.ReadRelation(ref,ref,house) == YRpp::Unavailable &&
        sdk.ReadCell({10,9},0,&ref,cell) == YRpp::Unavailable, "S5 old 40 byte reader preserves S1");
    r.bytes = sizeof(r.table);
    r.table.struct_size = offsetof(YR_TechnoReaderV1, read_cell);
    sdk.Connect(&services);
    Verify(sdk.ReadRelation(ref,ref,house) == YR_TECHNO_OK && house.SameOwner() &&
        sdk.ReadCell({10,9},0,&ref,cell) == YRpp::Unavailable, "S6 truncated table keeps S5");
    YR_AreaSnapshotV1 area{};
    const auto unavailableArea = [&] {
        area.valid = 42;
        return sdk.ReadArea({10,9},0,0,&ref,area) == YRpp::Unavailable && !area.valid;
    };
    r.table = *Ref::Reader();
    r.bytes = offsetof(YR_TechnoReaderV1,read_area);
    sdk.Connect(&services);
    Verify(unavailableArea() && sdk.ReadCell({10,9},0,&ref,cell) == YR_TECHNO_OK,
        "S6 old registered length retains single-cell access");
    r.bytes = sizeof(r.table);
    r.table.struct_size = offsetof(YR_TechnoReaderV1,read_area);
    sdk.Connect(&services);
    Verify(unavailableArea(), "S6 area function beyond reported length");
    r.table = *Ref::Reader();
    r.table.read_area = nullptr;
    sdk.Connect(&services);
    Verify(unavailableArea(), "S6 null area function");
    YRpp::StatusView actor;
    YR_OwnerEconomyV1 economy{};
    r.table=*Ref::Reader();
    r.bytes=offsetof(YR_TechnoReaderV1,read_status);
    sdk.Connect(&services);
    Verify(sdk.ReadArea({10,9},0,0,&ref,area)==YR_TECHNO_OK &&
        sdk.ReadStatus(ref,actor)==YRpp::Unavailable && sdk.ReadEconomy(ref,economy)==YRpp::Unavailable,
        "S11 64 byte registration retains area only");
    r.bytes=sizeof(r.table);
    r.table.struct_size=offsetof(YR_TechnoReaderV1,read_economy);
    sdk.Connect(&services);
    Verify(sdk.ReadStatus(ref,actor)==YR_TECHNO_OK && actor.Techno().Health()==73 &&
        sdk.ReadEconomy(ref,economy)==YRpp::Unavailable,"S11 72 byte status prefix");
    r.table=*Ref::Reader();
    YRpp::PoseView pose;
    YRpp::GroundView ground;
    YRpp::OwnerView identity;
    r.bytes=offsetof(YR_TechnoReaderV1,read_pose);
    sdk.Connect(&services);
    Verify(sdk.ReadEconomy(ref,economy)==YR_TECHNO_OK && sdk.ReadPose(ref,pose)==YRpp::Unavailable &&
        sdk.ReadOwner(ref,identity)==YRpp::Unavailable && sdk.ReadGround({10,9},0,ground)==YRpp::Unavailable,
        "S16 pre-existing 80 byte registration preserves economy");
    r.bytes=sizeof(r.table);
    r.table.struct_size=offsetof(YR_TechnoReaderV1,read_owner)+1;
    sdk.Connect(&services);
    Verify(sdk.ReadPose(ref,pose)==YR_TECHNO_OK && sdk.ReadOwner(ref,identity)==YRpp::Unavailable,
        "S16 advertised partial pointer disabled");
    r.table=*Ref::Reader();
    r.table.read_pose=nullptr;
    sdk.Connect(&services);
    Verify(sdk.ReadPose(ref,pose)==YRpp::Unavailable && !pose.Techno().Health() &&
        sdk.ReadOwner(ref,identity)==YR_TECHNO_OK && identity.value.id==owner &&
        sdk.ReadGround({10,9},0,ground)==YR_TECHNO_OK,"S16 independent tails after null pose");
    r.table=*Ref::Reader();
    r.bytes=104;
    sdk.Connect(&services);
    YRpp::SessionView scene;
    YRpp::ConditionView condition;
    YRpp::LinkView link;
    YRpp::ActorTypeView actorType;
    Verify(sdk.ReadGround({10,9},0,ground)==YR_TECHNO_OK &&
        sdk.ReadSession(scene)==YRpp::Unavailable && sdk.GetTechnoType(ref,actorType)==YRpp::Unavailable &&
        sdk.ReadCondition(ref,condition)==YRpp::Unavailable &&
        sdk.ReadLink(ref,YR_LINK_CONTROLLER,link)==YRpp::Unavailable &&
        sdk.ReadHouse(1,0,1,identity)==YRpp::Unavailable,"S19 preserves 104 byte reader");
    r.bytes=sizeof(r.table);
    r.table.struct_size=offsetof(YR_TechnoReaderV1,read_condition)+1;
    sdk.Connect(&services);
    Verify(sdk.GetTechnoType(ref,actorType)==YR_TECHNO_OK &&
        sdk.ReadCondition(ref,condition)==YRpp::Unavailable,"S19 partial condition pointer");
    r.table=*Ref::Reader();
    r.table.read_actor_type=nullptr;
    sdk.Connect(&services);
    Verify(sdk.GetTechnoType(ref,actorType)==YRpp::Unavailable && !*actorType.ID() &&
        sdk.ReadCondition(ref,condition)==YR_TECHNO_OK,"S19 null slot leaves later methods usable");
    r.table=*Ref::Reader();
    r.table.read_status=nullptr;
    sdk.Connect(&services);
    Verify(sdk.ReadStatus(ref,actor)==YRpp::Unavailable && !actor.Techno().Health() &&
        sdk.ReadEconomy(ref,economy)==YR_TECHNO_OK && economy.id==owner,
        "S11 independent economy after missing status callback");
    r.table = *Ref::Reader();
    r.table.read_cell = nullptr;
    r.table.read_relation = nullptr;
    sdk.Connect(&services);
    Verify(sdk.ReadRelation(ref,ref,house) == YRpp::Unavailable && !house.Known() &&
        sdk.ReadCell({10,9},0,&ref,cell) == YRpp::Unavailable, "S5/S6 null optional functions");
    r.table = *Ref::Reader();
    r.table.read = nullptr;
    sdk.Connect(&services);
    Verify(!basic() && unavailable(),"S1 missing required function");
    r.table = *Ref::Reader();
    sdk.Connect(&services);
    Verify(basic() && sdk.ReadFoot(ref,f) == YR_TECHNO_OK && f.GetCoords().Z == 17 &&
        f.GetCell().MapCoords.X == 10 && f.GetCell().MapCoords.Y == 9 && f.GetCell().Level == 3 &&
        f.GetCell().HasBridge && !f.IsOnBridge() && !f.HasDestination() && !f.IsMovingNow(),
        "S1 views distinguish deck availability from current layer");
    --services.struct_size;
    sdk.Connect(&services);
    Verify(!basic() && unavailable(),"S1 truncated registry drops previous binding");
    ++services.struct_size;
    ++services.abi_version;
    sdk.Connect(&services);
    Verify(!basic() && unavailable(),"S1 rejects unknown registry version");
    --services.abi_version;
    sdk.Connect(&services);
    sdk.Disconnect();
    Verify(!basic() && unavailable(),"S1 disconnected SDK clears callbacks");
}

// Keep a loader reference only for testing disconnect. Never call code after
// FreeLibrary, even if a previous load used the same address.
struct Resident {
    HMODULE dll{};
    Probe read{};
    decltype(YR_TechnoReaderV1::read_area) area{};
    decltype(YR_TechnoReaderV1::read_status) statusRead{};
    decltype(YR_TechnoReaderV1::read_pose) poseRead{};
    using CellProbe = int32_t (__cdecl *)(const YR_TechnoRefV1*,int32_t,int32_t,uint8_t,uint8_t,int32_t*);
    CellProbe eligible{};
    uint64_t (__cdecl *control)(uint64_t){};
    explicit Resident(const wchar_t* path) {
        Verify(GetModuleHandleExW(0,path,&dll) != 0,"S1 expected DLL actually loaded");
        read = reinterpret_cast<Probe>(GetProcAddress(dll,"YRPP_S1_Read"));
        Verify(read != nullptr,"S1 probe export");
        eligible = reinterpret_cast<CellProbe>(GetProcAddress(dll,"YRPP_CellEligible"));
        Verify(eligible != nullptr,"S9 cell eligibility test export");
        area = reinterpret_cast<decltype(area)>(GetProcAddress(dll,"YRPP_ReadArea"));
        Verify(area != nullptr,"S6 area test export");
        statusRead=reinterpret_cast<decltype(statusRead)>(GetProcAddress(dll,"YRPP_ReadStatus"));
        Verify(statusRead!=nullptr,"S11 actor status test export");
        poseRead=reinterpret_cast<decltype(poseRead)>(GetProcAddress(dll,"YRPP_ReadPose"));
        Verify(poseRead!=nullptr,"S16 pose test export");
        control=reinterpret_cast<decltype(control)>(GetProcAddress(dll,"YRPP_ControlProbe"));
        Verify(control!=nullptr,"S17 control test export");
    }
    void Expect(const YR_TechnoRefV1& ref,int status,bool s1Only = false) const {
        YR_FootSnapshotV1 out{};
        out.techno.strength = 1;
        Verify(read(&ref,-1,&out) == status && (status == YR_TECHNO_OK ?
            out.techno.strength == 73 && out.cell_x == 10 && out.cell_y == 9 :
            !out.techno.strength), "S1 DLL read status and data");
        int32_t answer = 99;
        const int expected = s1Only ? YRpp::Unavailable : status;
        YR_ObjectPoseV1 position{};
        position.techno.strength=1;
        Verify(poseRead(&ref,-1,&position)==expected && (expected==YR_TECHNO_OK ?
            position.techno.strength==73 && position.cell_x==10 && position.cell_y==9 :
            !position.techno.strength && !position.flags),"S16 DLL pose or safe failure");
        YR_ActorStatusV1 statusOut{};
        statusOut.techno.strength=1;
        Verify(statusRead(&ref,-1,-1,&statusOut)==expected &&
            statusOut.techno.strength==(expected==YR_TECHNO_OK ? 73 : 0),
            "S11 DLL actor status or safe fallback");
        Verify(eligible(&ref,10,9,YRMask(),1,&answer) == expected && answer == (expected == YR_TECHNO_OK),
            "S9 complete cell filter or safe failure");
        YR_AreaSnapshotV1 result{};
        result.valid = 2;
        Verify(area(&ref,10,9,0,0,&result) == expected && (expected == YR_TECHNO_OK ?
            result.valid == 1 && result.count == 1 && result.objects[0].object.ref.id == ref.id :
            !result.valid && !result.count), "S6 DLL area data or safe failure");
    }
    static constexpr uint8_t YRMask() {
        return uint8_t(YRpp::AffectedTarget::Land | YRpp::AffectedTarget::Unit);
    }
    void Unload(const wchar_t* path) {
        read = nullptr;
        area = nullptr;
        statusRead = nullptr;
        poseRead = nullptr;
        eligible = nullptr;
        control = nullptr;
        Verify(FreeLibrary(dll) && !GetModuleHandleW(path),"S1 complete DLL unload");
    }
};

void Pair(GameExtensions::Module& host, const wchar_t* first, const wchar_t* second,
          const YR_TechnoRefV1& ref, int expected, bool s1Only = false) {
    Verify(!_wputenv_s(L"YR_X64_EXTENSION",first) && !_wputenv_s(L"YR_X64_EXTENSIONS",second),
        "S1 configure isolated process");
    host.Load_Configured();
    Resident a(first);
    Resident b(second);
    a.Expect(ref,expected,s1Only);
    b.Expect(ref,expected,s1Only);
    const auto left=a.control(0), right=b.control(0);
    if (host.Widgets()) {
        Verify(left && right && left!=right && !a.control(right) && !b.control(left),
            "S17 two real clients cannot close one another's controls");
        Verify(a.control(left)==1 && !a.control(left) && b.control(right)==1,
            "S17 close once only, independent providers");
    } else Verify(!left && !right,"S17 both clients handle old host");
    host.Stop();
    Verify(!a.control(0) && !b.control(0),"S17 no controls after disconnect");
    a.Expect(ref,YRpp::Unavailable);
    b.Expect(ref,YRpp::Unavailable);
    b.Unload(second);
    a.Unload(first);
}

void CheckFullSquare(YRpp::Reader& sdk, UnitClass& actor, const YR_TechnoRefV1& ref) {
    constexpr int size = YR_AREA_CELLS;
    constexpr uint64_t lastBit = uint64_t(1) << (size-1);
    const auto slot = [](int i) { return 9+i/7 + (8+i%7)*MAP_CELL_H; };
    const int length = Map.Array.Length();
    if (length <= slot(size-1)) Verify(Map.Array.Resize(slot(size-1)+1),"S6 full square storage");
    CellClass* saved[size]{};
    auto cells = std::make_unique<CellClass[]>(size);
    for (int i=0; i<size; ++i) {
        if (slot(i)<length) saved[i]=Map.Array[slot(i)];
        Map.Array[slot(i)]=&cells[i];
        cells[i].CellID=Cell(9+i/7,8+i%7);
        cells[i].Land=LAND_CLEAR;
        cells[i].IsUnderBridge=false;
        cells[i].OccupierPtr=nullptr;
    }
    cells[0].OccupierPtr=cells[size-1].OccupierPtr=&actor;
    YR_AreaSnapshotV1 area{};
    const auto batch = [&] {
        if (sdk.ReadArea({12,11},3,0,&ref,area)!=YR_TECHNO_OK || area.valid!=2*lastBit-1 ||
            area.count!=1 || area.objects[0].object.ref.id!=ref.id) return uint64_t(0);
        return area.objects[0].cells;
    };
    const auto separate = [&] {
        uint64_t mask=0;
        YR_CellSnapshotV1 cell;
        for (int i=0; i<size; ++i) {
            if (sdk.ReadCell({9+i/7,8+i%7},0,&ref,cell)!=YR_TECHNO_OK) return uint64_t(0);
            if (cell.count && cell.objects[0].ref.id==ref.id) mask|=uint64_t(1)<<i;
        }
        return mask;
    };
    Verify(batch()==(lastBit|1) && separate()==(lastBit|1) && area.top_techno==(lastBit|1),
        "S6 complete square includes both extreme bits and matches 49 single reads");
    wchar_t measure[2]{};
    if (GetEnvironmentVariableW(L"YRPP_MEASURE_AREA",measure,2)==1 && *measure==L'1') {
        // Same owner, same native reader and same two occupied positions. Only
        // time the queries, including output and scratch, never map setup.
        using Clock=std::chrono::steady_clock;
        constexpr int rounds=7, iterations=1000;
        int64_t singles[rounds]{}, batches[rounds]{};
        uint64_t errors=0;
        const auto time = [&](auto query) {
            const auto start=Clock::now();
            for (int i=0; i<iterations; ++i) errors |= query()^(lastBit|1);
            return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        };
        for (int i=0; i<rounds; ++i) {
            if (!(i%2)) singles[i]=time(separate);
            batches[i]=time(batch);
            if (i%2) singles[i]=time(separate);
        }
        std::sort(singles,singles+rounds);
        std::sort(batches,batches+rounds);
        Verify(!errors,"S6 repeated area and reference queries agree");
        std::printf("AREA median ns/square singles=%lld batch=%lld rounds=%d iterations=%d\n",
            singles[rounds/2]/iterations,batches[rounds/2]/iterations,rounds,iterations);
    }
    cells[0].OccupierPtr=cells[size-1].OccupierPtr=nullptr;
    for (int i=0; i<size; ++i) Map.Array[slot(i)]=saved[i];
    if (length <= slot(size-1)) Map.Array.Resize(length);
}

void CheckArea(YRpp::Reader& sdk, UnitClass& actor, UnitClass& peer, CellClass& tile,
               const YR_TechnoRefV1& ref) {
    // Isolate a sparse 3x3 patch, including holes within the playable diamond.
    const int length = Map.Array.Length();
    const int last = 11 + 10*MAP_CELL_H;
    if (length <= last) Verify(Map.Array.Resize(last+1),"S6 area storage");
    CellClass* saved[9]{};
    CellClass cells[4];
    const auto slot = [](int i) { return 9+i/3+(8+i%3)*MAP_CELL_H; };
    for (int i=0; i<9; ++i) {
        if (slot(i)<length) saved[i] = Map.Array[slot(i)];
        Map.Array[slot(i)] = i == 4 ? &tile : nullptr;
    }
    auto& first = cells[1];
    first.CellID = Cell(9,9);
    first.Land = LAND_CLEAR;
    first.IsUnderBridge = false;
    first.OccupierPtr = &peer;
    Map.Array[slot(1)] = &first;
    actor.Next = &peer;
    YR_AreaSnapshotV1 out{};
    const auto read = [&](int layer=0) { return sdk.ReadArea({10,9},1,layer,&ref,out); };
    Verify(read() == YR_TECHNO_OK && out.valid == 18 && out.bridge == 16 && out.water == 16 &&
        out.top_techno == 18 && out.height[4] == 3 && out.count == 2 &&
        out.objects[0].object.ref.id == peer.Fetch_ID() && out.objects[0].cells == 18 &&
        out.objects[1].object.ref.id == ref.id && out.objects[1].cells == 16,
        "S6 sparse cells, first encounter order, shared occupant and layer masks");
    const bool mapped = tile.IsMapped;
    tile.IsMapped = !mapped;
    Verify(read(YR_CELL_DECK) == YR_TECHNO_OK && out.valid == 16 && out.count == 1 &&
        out.objects[0].object.ref.id == peer.Fetch_ID() && out.objects[0].cells == 16,
        "S6 deck skips ground and missing cells, local shroud has no effect");
    tile.IsMapped = mapped;
    peer.Next = &actor;
    Verify(read() == YR_CELL_OVERFLOW && !out.valid && !out.count && !out.objects[0].cells,
        "S6 deduplication never hides chain cycles");
    peer.Next = nullptr;
    actor.Next = nullptr;
    peer.IsInLimbo = true;
    Verify(read() == YR_TECHNO_LIMBO && !out.count && !out.valid,"S6 area rejects off-map occupant");
    peer.IsInLimbo = false;
    actor.DestructionSettled = true;
    Verify(sdk.ReadArea({10,9},1,0,nullptr,out) == YR_TECHNO_INACTIVE && !out.valid &&
        !out.count && !out.objects[0].object.ref.registration,"S6 late failure clears earlier cells");
    actor.DestructionSettled = false;
    Verify(sdk.ReadArea({10,9},4,0,&ref,out) == YR_TECHNO_INVALID &&
        sdk.ReadArea({10,9},-1,0,&ref,out) == YR_TECHNO_INVALID &&
        sdk.ReadArea({65546,9},1,0,&ref,out) == YR_TECHNO_INVALID &&
        read(2) == YR_TECHNO_INVALID, "S6 radius, position and layer bounds");

    auto units = std::make_unique<UnitClass[]>(YR_AREA_LIMIT+1);
    for (int i=0; i<=YR_AREA_LIMIT; ++i) {
        auto& unit=units[i];
        unit.Class=actor.Class;
        unit.House=actor.House;
        unit.Strength=1;
        unit.IsActive=true;
        unit.IsInLimbo=false;
        unit.Next=i%YR_CELL_LIMIT ? &units[i-1] : nullptr;
    }
    for (int i=0; i<4; ++i) {
        cells[i].CellID=Cell(9+i/3,8+i%3);
        cells[i].Land=LAND_CLEAR;
        cells[i].IsUnderBridge=false;
        cells[i].OccupierPtr=&units[(i+1)*YR_CELL_LIMIT-1];
        Map.Array[slot(i)]=&cells[i];
    }
    tile.OccupierPtr=&units[0];
    Verify(read() == YR_TECHNO_OK && out.count == YR_AREA_LIMIT && out.objects[15].cells == 17,
        "S6 full area accepts another occurrence of an existing identity");
    tile.OccupierPtr=&units[YR_AREA_LIMIT];
    Verify(read() == YR_CELL_OVERFLOW && !out.valid && !out.count && !out.objects[63].cells,
        "S6 65th distinct identity rejects entire area");
    tile.OccupierPtr=&actor;
    for (int i=0; i<=YR_AREA_LIMIT; ++i) {
        units[i].Next=nullptr;
        units[i].IsInLimbo=true;
        units[i].Class=nullptr;
        units[i].House=nullptr;
    }
    for (auto& c:cells) c.OccupierPtr=nullptr;
    for (int i=0; i<9; ++i) Map.Array[slot(i)]=saved[i];
    if (length <= last) Map.Array.Resize(length);
}

void CheckWorld(HouseClass& owner, UnitClass& actor, CellClass& tile, const YR_TechnoRefV1& ref) {
    using Target = YRpp::AffectedTarget;
    using Mask = YRpp::AffectedHouse;
    Registry registry;
    const YR_ServicesV1 services{sizeof(services),1,&registry,nullptr,Registry::Find};
    YRpp::Reader sdk;
    sdk.Connect(&services);
    HouseTypeClass special("Special"), neutral("Neutral");
    special.IsMultiplayPassive = true;
    neutral.IsMultiplayPassive = false;
    HouseClass nature(&special), civilian(&neutral);
    UnitClass peer;
    peer.Class = actor.Class;
    peer.House = &nature;
    peer.IsActive = true;
    peer.IsInLimbo = false;
    peer.Strength = 12;
    const auto subject = Ref::Make(peer);
    YRpp::StatusView combat;
    YRpp::SessionView sessionView;
    YRpp::ActorTypeView info;
    YRpp::ConditionView condition;
    YRpp::LinkView link;
    YRpp::OwnerView current;
    Verify(sdk.ReadSession(sessionView)==YR_TECHNO_OK && sessionView.value.generation==ref.generation &&
        sessionView.value.width==Map.PlayRect.Width && sessionView.CurrentFrame()==Frame &&
        sdk.CurrentPlayer(sessionView,current)==YR_TECHNO_OK && current.value.id==owner.Fetch_ID(),
        "S19 current frame, map bounds and current player");
    Verify(sdk.ReadHouse(ref.generation,current.value.slot,nature.Fetch_ID(),current)==YR_TECHNO_EXPIRED &&
        !current.value.id && sdk.ReadHouse(ref.generation+1,owner.Fetch_Heap_ID(),owner.Fetch_ID(),current)==YR_TECHNO_EXPIRED,
        "S19 changed house slot owner or generation");
    Verify(sdk.GetTechnoType(ref,info)==YR_TECHNO_OK && !std::strcmp(info.ID(),actor.Class->Name()) &&
        info.ArrayIndex()==actor.Class->Fetch_Heap_ID() && info.value.kind==ref.kind &&
        info.value.cost==actor.Class->Cost && info.value.sight==actor.Class->SightRange &&
        info.value.passengers==actor.Class->MaxPassengers,"S19 current native type without label dependency");
    Verify(sdk.GetTechnoType(ref,info,info.ArrayIndex()+1)==YR_TECHNO_TYPE_CHANGED && !info.ID()[0],
        "S19 wrong type clears previous metadata");
    peer.Veterancy.Set_Elite(true);
    peer.IsInTransport=true;
    peer.IsInLimbo=true;
    peer.Transporter=&actor;
    peer.Cloak=CLOAKED;
    Verify(sdk.ReadCondition(subject,condition)==YR_TECHNO_OK && condition.IsElite() &&
        !condition.IsVeteran() && condition.IsInTransport() && condition.IsCloaked() &&
        sdk.ReadLink(subject,YR_LINK_TRANSPORTER,link)==YR_TECHNO_OK && link.Present() &&
        link.value.ref.registration==ref.registration,"S19 live boarded passenger is readable");
    peer.Transporter=nullptr;
    peer.IsInLimbo=false;
    peer.IsInTransport=false;
    peer.Cloak=UNCLOAKED;
    Verify(sdk.ReadLink(subject,YR_LINK_TRANSPORTER,link)==YR_TECHNO_OK &&
        !link.Present() && !link.value.ref.registration &&
        sdk.ReadLink(subject,99,link)==YR_TECHNO_INVALID,"S19 absent link distinct from bad relation");
    peer.SpawnOwner=&actor;
    Verify(sdk.ReadLink(subject,YR_LINK_SPAWN_OWNER,link)==YR_TECHNO_OK && link.Present() &&
        link.value.ref.id==ref.id,"S19 borrowed spawn parent becomes a checked reference");
    peer.SpawnOwner=nullptr;
    YRpp::OwnerView ownerInfo;
    YRpp::PoseView pose;
    YRpp::GroundView terrain;
    YR_OwnerEconomyV1 economy{};
    const auto mission=actor.MissionQueue;
    const auto ammo=actor.Ammo;
    const int capacity=actor.Class->MaxAmmo, health=actor.Class->MaxStrength;
    auto* priorWeapon=actor.Class->Weapons[0].Weapon;
    WeaponTypeClass gun("SDK11");
    gun.Range=1024;
    gun.MinimumRange=64;
    gun.AmmoCost=2;
    actor.Class->Weapons[0].Weapon=&gun;
    actor.Class->MaxStrength=125;
    actor.Class->MaxAmmo=5;
    actor.Ammo=2;
    actor.MissionQueue=MISSION_ATTACK;
    actor.TarCom=&peer;
    Verify(sdk.ReadStatus(ref,combat,0)==YR_TECHNO_OK && combat.HasBaseWeapon() &&
        combat.value.weapon_id==gun.Fetch_ID() && combat.value.range==1024 && combat.value.minimum_range==64 &&
        combat.value.ammo_cost==2 && combat.value.max_strength==125 && combat.Attacking() &&
        combat.Ammo().NeedsReload() && !combat.Ammo().Empty() && combat.HasTechnoTarget() &&
        combat.value.target.registration==subject.registration && !combat.IsBuilding(),
        "S11 typed target, mission, ammo and original weapon slot in one snapshot");
    actor.TarCom=&tile;
    Verify(sdk.ReadStatus(ref,combat)==YR_TECHNO_OK && combat.HasTarget() && !combat.HasTechnoTarget() &&
        !combat.value.target.registration && !combat.HasBaseWeapon(),"S11 cell target and skipped weapon");
    actor.TarCom=nullptr;
    Verify(sdk.ReadStatus(ref,combat,TechnoTypeClass::MAX_WEAPONS)==YR_TECHNO_INVALID &&
        !combat.value.max_strength && !combat.HasTarget() && sdk.ReadStatus(ref,combat,-2)==YR_TECHNO_INVALID,
        "S11 slot bounds and cleared failure");
    actor.Class->Weapons[0].Weapon=priorWeapon;
    actor.Class->MaxAmmo=capacity;
    actor.Class->MaxStrength=health;
    actor.Ammo=ammo;
    actor.MissionQueue=mission;
    Verify(sdk.ReadEconomy(subject,economy)==YR_TECHNO_OK && economy.id==nature.Fetch_ID() &&
        economy.slot==nature.Fetch_Heap_ID() && economy.available==nature.Available_Money() &&
        economy.power==nature.Power_Output() && economy.drain==nature.Power_Drain(),
        "S11 economy matches current owner's native values");
    const auto view = sdk.ReadObject(subject);
    Verify(view.InWorld() && view.Known() && view.HasOwner() && view.techno.OwnerID()==nature.Fetch_ID(),
        "S5 view carries owner, type and a refreshable identity");
    YRpp::HouseView relation;
    const auto refresh = [&] { return sdk.ReadRelation(ref,subject,relation); };
    using Detailed = YRpp::Telescope::AffectedHouse;
    const auto detailed = [&](Detailed mask) {
        return YRpp::Telescope::EnumFunctions::CanTargetHouseDetailed(mask,
            YRpp::TelescopeFacts(relation.value.flags));
    };
    Verify(refresh() == YR_TECHNO_OK && relation.Known() && relation.IsNeutral() &&
        relation.value.observer_id == owner.Fetch_ID() && relation.value.subject_id == nature.Fetch_ID() &&
        relation.value.subject_slot == nature.Fetch_Heap_ID() && detailed(Detailed::Special) &&
        !detailed(Detailed::Neutral), "S5 Special passive uses detailed Special first");
    Verify(sdk.ReadOwner(subject,ownerInfo)==YR_TECHNO_OK && ownerInfo.IsSpecialCountry() &&
        ownerInfo.IsPassive() && !ownerInfo.IsNeutralCountry(),"S16 actual Special owner");
    peer.House = &civilian;
    Verify(sdk.ReadOwner(subject,ownerInfo)==YR_TECHNO_OK && !ownerInfo.IsSpecialCountry() &&
        ownerInfo.IsNeutralCountry() && !ownerInfo.IsPassive() && ownerInfo.value.id==civilian.Fetch_ID(),
        "S16 ownership change re-resolves neutral without using passive");
    Verify(refresh() == YR_TECHNO_OK && !relation.IsNeutral() && detailed(Detailed::Neutral),
        "S5 country Neutral independent of passive");
    peer.House = &owner;
    Verify(sdk.ReadEconomy(subject,economy)==YR_TECHNO_OK && economy.id==owner.Fetch_ID(),
        "S11 economy immediately follows capture");
    Verify(refresh() == YR_TECHNO_OK && relation.SameOwner() && relation.IsAlliedWith(),
        "S5 owner transfer without a new reference");
    peer.House = nullptr;
    Verify(sdk.ReadOwner(subject,ownerInfo)==YR_TECHNO_INVALID && !ownerInfo.value.flags &&
        !ownerInfo.value.id,"S16 missing owner clears last country");
    Verify(sdk.ReadEconomy(subject,economy)==YR_TECHNO_INVALID && !economy.id &&
        sdk.ReadStatus(subject,combat)==YR_TECHNO_OK && combat.Techno().OwnerID()==-1,
        "S11 economy unavailable does not hide an unowned actor");
    Verify(!sdk.Refresh(view).HasOwner() && sdk.Refresh(view).InWorld(),"S5 unowned remains a live object");
    Verify(refresh() == YR_TECHNO_INVALID && !relation.Known(), "S5 missing owner is not a hostile house");
    peer.House = &nature;
    peer.IsInLimbo = true;
    Verify(sdk.ReadStatus(subject,combat)==YR_TECHNO_LIMBO && !combat.Techno().Health() &&
        sdk.ReadEconomy(subject,economy)==YR_TECHNO_LIMBO,"S11 reject limbo without stale output");
    const auto off = sdk.Refresh(view);
    Verify(off.Known() && !off.InWorld() && off.techno.InLimbo() && off.techno.Health()>0,
        "S5 limbo is known but unavailable for world actions");
    Verify(refresh() == YR_TECHNO_LIMBO && !relation.Known(), "S5 temporary removal");
    peer.IsInLimbo = false;
    nature.Add_Starting_Allies(owner.Spy_Mask());
    Verify(sdk.ReadRelation(subject,ref,relation) == YR_TECHNO_OK && relation.IsAlliedWith() &&
        refresh() == YR_TECHNO_OK && !relation.IsAlliedWith(), "S5 alliance is directional");
    const auto land = tile.Land;
    tile.Land = LAND_WATER;
    tile.OccupierPtr = &actor;
    tile.BridgeOccupierPtr = &peer;
    CheckArea(sdk,actor,peer,tile,ref);
    CheckFullSquare(sdk,actor,ref);
    YR_CellSnapshotV1 cell{};
    const auto query = [&](int layer) { return sdk.ReadCell({10,9},layer,&ref,cell); };
    Verify(query(YR_CELL_GROUND) == YR_TECHNO_OK && cell.count == 1 && cell.objects[0].ref.id == ref.id &&
        cell.height == 3 && cell.flags == (YR_CELL_WATER|YR_CELL_HAS_BRIDGE|YR_CELL_TOP_TECHNO) &&
        query(YR_CELL_DECK) == YR_TECHNO_OK && cell.count == 1 && cell.objects[0].ref.id == subject.id,
        "S6 separate chain and explicit deck");
    bool answer{};
    const auto test = [&](auto mask, bool empty = true, bool bridge = true) {
        return YRpp::EnumFunctions::AreCellAndObjectsEligible(sdk,{10,9},Target::Land|Target::Unit,
            mask,&ref,empty,true,bridge,answer);
    };
    Verify(test(Mask::Owner) == YR_TECHNO_OK && answer &&
        test(Mask::Owner,true,false) == YR_TECHNO_OK && !answer,
        "S9 bridge treats water as land only on request");
    tile.BridgeOccupierPtr = nullptr;
    Verify(test(Mask::Owner) == YR_TECHNO_OK && !answer && test(Mask::Owner,false) == YR_TECHNO_OK && answer,
        "S9 explicit empty uses top content while eligibility follows FirstObject");
    tile.IsUnderBridge = false;
    tile.Land = LAND_CLEAR;
    Verify(query(YR_CELL_GROUND) == YR_TECHNO_OK && (cell.flags & YR_CELL_TOP_TECHNO),
        "S6 primary chain on land");
    const auto mapped = tile.IsMapped;
    tile.IsMapped = !mapped;
    Verify(query(YR_CELL_GROUND) == YR_TECHNO_OK && cell.count == 1 && cell.objects[0].ref.id == ref.id,
        "S6 viewer mapping does not change simulation occupancy");
    tile.IsMapped = mapped;
    actor.Next = &peer;
    Verify(query(YR_CELL_DECK) == YR_TECHNO_INVALID && !cell.count &&
        query(YR_CELL_GROUND) == YR_TECHNO_OK && cell.count == 2 && cell.objects[0].ref.id == ref.id &&
        cell.objects[1].ref.id == subject.id && test(Mask::Owner) == YR_TECHNO_OK && !answer &&
        test(Mask::Owner|Mask::Neutral) == YR_TECHNO_OK && answer &&
        test(Detailed::Owner|Detailed::Neutral) == YR_TECHNO_OK && !answer,
        "S6/S9 later occupant veto, native order and different legacy masks");
    peer.House = nullptr;
    Verify(test(Mask::Enemies|Mask::Owner) == YR_TECHNO_INVALID && !answer &&
        test(Mask::All) == YR_TECHNO_OK && answer, "S9 missing relation never defaults to enemy");
    peer.House = &nature;
    peer.Next = &actor;
    Verify(query(0) == YR_CELL_OVERFLOW && !cell.count && !cell.objects[0].ref.registration,
        "S6 repeated chain rejected atomically");
    peer.Next = nullptr;
    peer.DestructionSettled = true;
    Verify(query(0) == YR_TECHNO_INACTIVE && !cell.count && !cell.flags, "S6 no partial batch on death");
    peer.DestructionSettled = false;
    Verify(TargetTracker.Remove_Index(subject.id) && query(0) == YR_TECHNO_EXPIRED && !cell.count &&
        TargetTracker.Add_Index(subject.id,&peer) && refresh() == YR_TECHNO_EXPIRED &&
        query(0) == YR_TECHNO_OK && cell.objects[1].ref.registration != subject.registration,
        "S6 retired identity rejected and replacement registered afresh");
    const auto retired = sdk.Refresh(view);
    Verify(retired.status == YR_TECHNO_EXPIRED && !retired.Known() && !retired.ref.registration &&
        !retired.techno.Health(), "S5 stale refresh clears identity and old fields");
    Verify(sdk.ReadCell({65546,9},0,nullptr,cell) == YR_TECHNO_INVALID &&
        sdk.ReadCell({-1,9},0,nullptr,cell) == YR_TECHNO_INVALID &&
        query(2) == YR_TECHNO_INVALID, "S6 reject before narrowing coordinate and layer");
    Session.Type = GAME_INTERNET;
    YR_AreaSnapshotV1 area{};
    const auto blocked = [&] {
        return sdk.ReadSession(sessionView)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadHouse(ref.generation,0,1,current)==YR_TECHNO_WRONG_PHASE &&
            sdk.GetTechnoType(ref,info)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadCondition(ref,condition)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadLink(ref,YR_LINK_CONTROLLER,link)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadArea({10,9},1,0,&ref,area)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadStatus(ref,combat)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadPose(ref,pose)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadOwner(ref,ownerInfo)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadGround({10,9},0,terrain)==YR_TECHNO_WRONG_PHASE &&
            sdk.ReadEconomy(ref,economy)==YR_TECHNO_WRONG_PHASE;
    };
    Verify(blocked() && query(0) == YR_TECHNO_WRONG_PHASE && refresh() == YR_TECHNO_WRONG_PHASE,
        "S5/S6 new experimental reads disabled online");
    Session.Type = GAME_NORMAL;
    Session.Record = true;
    Verify(blocked() && query(0) == YR_TECHNO_WRONG_PHASE, "S6 local probe disabled during recording");
    Session.Record = false;
    Session.Play = true;
    Verify(blocked() && refresh() == YR_TECHNO_WRONG_PHASE,"S5/S6 offline reads gated during playback");
    Session.Play = false;
    bool denied{};
    std::thread worker([&]{ denied = blocked() && query(0) == YR_TECHNO_WRONG_PHASE && refresh() == YR_TECHNO_WRONG_PHASE; });
    worker.join();
    Verify(denied,"S5/S6 worker cannot query native state");
    actor.Next = nullptr;
    tile.OccupierPtr = nullptr;
    tile.IsUnderBridge = true;
    tile.Land = land;
    peer.IsInLimbo = true;
    peer.Class = nullptr;
    peer.House = nullptr;
}

struct LocalLog {
    HouseClass* owner{};
    unsigned calls{};
    YR_LocalNoticeV1 last{};
    static void __cdecl Record(void* context,const YR_LocalNoticeV1* event) {
        auto& log=*static_cast<LocalLog*>(context);
        ++log.calls;
        log.last=*event;
        // A nested map notification must not re-enter the local callback.
        if (log.calls==1 && log.owner) Native::Engine::SuperActivation(*log.owner,2).Handled(75);
    }
};

void Run(HouseClass& owner, const wchar_t* p, const wchar_t* k) {
    const auto savedMode = Session.Type;
    Session.Type = GAME_NORMAL;
    Native::Engine::Transition start(Native::Phase::Initializing);
    Verify(start.Begin(GAME_NORMAL),"S1 start native reference lifetime");
    start.Commit();
    const auto previous = Map.PlayRect;
    Map.PlayRect = Rect(0,0,12,12);
    const int slot = 10 + 9 * MAP_CELL_H;
    const int length = Map.Array.Length();
    if (length <= slot) {
        Verify(Map.Array.Resize(slot+1),"S1 fixture cell storage");
        for (int i=length; i<=slot; ++i) Map.Array[i]=nullptr;
    }
    auto* saved = length > slot ? Map.Array[slot] : nullptr;
    CellClass tile;
    tile.CellID = Cell(10,9);
    tile.Height = 3;
    tile.IsUnderBridge = true;
    Map.Array[slot] = &tile;
    UnitTypeClass type("S1_UNIT"), other("S1_OTHER");
    UnitClass actor;
    actor.Class = &type;
    actor.House = &owner;
    actor.Strength = 73;
    actor.IsActive = true;
    actor.IsInLimbo = false;
    actor.Position = Coord(10*CELL_LEPTON_W+5,9*CELL_LEPTON_H+3,17);
    const auto ref = Ref::Make(actor);
    CheckPrefixes(ref,owner.Fetch_ID());
    Registry registry;
    const YR_ServicesV1 services{sizeof(services),1,&registry,nullptr,Registry::Find};
    YRpp::Reader sdk;
    sdk.Connect(&services);
    const auto initial=sdk.ReadObject(ref);
    const auto read = Ref::Reader()->read_foot;
    YR_FootSnapshotV1 out{};
    const auto expect = [&](int status) {
        out.flags = 42;
        return read(&ref,type.Fetch_Heap_ID(),&out) == status &&
            (status == YR_TECHNO_OK || (!out.techno.strength && !out.x && !out.flags));
    };
    actor.IsOnBridge = true;
    actor.NavCom = &tile;
    YRpp::PoseView pose;
    YRpp::GroundView ground;
    Verify(sdk.ReadPose(ref,pose)==YR_TECHNO_OK && pose.IsOnBridge() &&
        pose.GetCoords().X==actor.Center_Coord().X && pose.GetHeight()==actor.Get_Height() &&
        pose.IsInAir()==actor.In_Air() && pose.IsMindControlled()==actor.IsMindControlled(),
        "S16 native pose queries do not infer flight from height");
    Verify(sdk.ReadGround({10,9},YR_CELL_DECK,ground)==YR_TECHNO_OK && ground.value.height==3 &&
        ground.HasBridge() && sdk.ReadGround({65546,9},0,ground)==YR_TECHNO_INVALID &&
        !ground.value.flags,"S16 read ground without occupant traversal and reject narrowing");
    {
        BuildingTypeClass siteType("S16_SITE");
        BuildingClass site(&siteType,&owner);
        site.Position=actor.Position;
        site.IsActive=true;
        site.IsInLimbo=false;
        site.Strength=30;
        const auto center=site.Center_Coord();
        const auto key=Ref::Make(site);
        YRpp::FootView onlyFoot{};
        Verify(sdk.ReadPose(key,pose)==YR_TECHNO_OK && pose.GetCoords().X==center.X &&
            pose.GetCoords().Y==center.Y && pose.AnchorCell()==YRpp::CellStruct{10,9} &&
            sdk.ReadFoot(key,onlyFoot)==YR_TECHNO_INVALID,
            "S16 building center and foundation anchor, no synthetic foot");
        site.IsInLimbo=true;
    }
    Verify(expect(YR_TECHNO_OK) && out.flags ==
        (YR_FOOT_HAS_BRIDGE | YR_FOOT_ON_BRIDGE | YR_FOOT_HAS_DESTINATION) &&
        out.x == actor.Position.X && out.y == actor.Position.Y, "S1 bridge layer, stationary destination");
    actor.NavCom = nullptr;
    actor.IsOnBridge = false;
    struct Moving final : JumpjetLocomotionClass {
        boolean STDMETHODCALLTYPE Is_Moving_Now() override { return true; }
    };
    actor.Locomotion = static_cast<ILocomotion*>(new Moving);
    actor.Locomotion->Link_To_Object(&actor);
    Verify(expect(YR_TECHNO_OK) && out.flags == (YR_FOOT_HAS_BRIDGE | YR_FOOT_MOVING),
        "S1 actual motion independent of destination and bridge flags");
    actor.Locomotion = nullptr;
    actor.IsInLimbo = true;
    Verify(expect(YR_TECHNO_LIMBO),"S1 off-map units have no spatial result");
    Verify(sdk.ReadPose(ref,pose)==YR_TECHNO_LIMBO && !pose.Techno().Health(),"S16 off-map pose unavailable");
    actor.IsInLimbo = false;
    actor.Class = &other;
    Verify(expect(YR_TECHNO_TYPE_CHANGED) && sdk.Refresh(initial).status==YR_TECHNO_TYPE_CHANGED &&
        sdk.ReadObject(ref).techno.TypeIndex()==other.Fetch_Heap_ID(),"S1/S5 conversion rechecks type");
    actor.Class = &type;
    Verify(sdk.Refresh(initial).InWorld(),"S5 type guard checks the current type after A to B to A");
    actor.House = nullptr;
    Verify(expect(YR_TECHNO_OK) && out.techno.owner_id == -1,"S1 fresh owner after transfer");
    actor.House = &owner;
    const auto point = actor.Position;
    actor.Position.X = -1;
    Verify(expect(YR_TECHNO_INVALID),"S1 negative lepton does not alias cell zero");
    actor.Position = point;
    Map.PlayRect = Rect(0,0,30,30);
    Verify(expect(YR_TECHNO_INVALID),"S1 allocated tile outside the playable diamond");
    Map.PlayRect = Rect(0,0,12,12);
    Map.Array[slot] = nullptr;
    Verify(expect(YR_TECHNO_INVALID),"S1 missing map tile");
    Map.Array[slot] = &tile;
    actor.DestructionSettled = true;
    Verify(expect(YR_TECHNO_INACTIVE),"S1 settled death");
    actor.DestructionSettled = false;
    CheckWorld(owner, actor, tile, ref);
    bool rejected = false;
    std::thread worker([&]{ rejected = expect(YR_TECHNO_WRONG_PHASE); });
    worker.join();
    Verify(rejected,"S1 rejects worker thread before map lookup");
    auto& host = GameExtensions::GameModule();
    tile.IsUnderBridge = false;
    tile.OccupierPtr = &actor;
    HouseTypeClass passive("S9_PASSIVE");
    passive.IsMultiplayPassive = true;
    HouseClass neutral(&passive);
    UnitClass second;
    second.Class = &type;
    second.House = &neutral;
    second.Strength = 8;
    second.IsActive = true;
    second.IsInLimbo = false;
    for (auto path : {p,k}) {
        Verify(!host.Load(path),"S1 standalone DLL");
        Resident single(path);
        single.Expect(ref,YR_TECHNO_OK);
        const auto button=single.control(0);
        Verify(button && single.control(button) && !single.control(button),"S17 standalone HUD handle");
        actor.Next = &second;
        int32_t answer = 99;
        Verify(single.eligible(&ref,10,9,Resident::YRMask(),1,&answer) == YR_TECHNO_OK && !answer &&
            single.eligible(&ref,10,9,Resident::YRMask(),9,&answer) == YR_TECHNO_OK && answer == (path == p),
            "S9 both plugins veto another owner, only Phobos ordinary mask 9 includes passive");
        actor.Next = nullptr;
        GameExtensions::ConfigureScenarioDisplay(nullptr);
        Verify(GameExtensions::RulesActive() && bool(GameExtensions::RuleViews::BuildingService())==(path==p),
            "building policy depends on its own provider even with another rules DLL active");
        {
            BuildingTypeClass cloner("SDK_CLONER");
            cloner.IsWeaponsFactory=true;
            cloner.FactoryRules.VehicleCloning=true;
            Verify(GameExtensions::RuleViews::RequiresExitLink(cloner)==(path==p),
                "X039 only the vehicle cloning provider changes the war factory exit");
        }
        GameExtensions::ClearScenarioDisplay();
        host.Stop();
        Verify(!GameExtensions::RuleViews::BuildingService(),"no building policy after disconnect");
        single.Expect(ref,YRpp::Unavailable);
        single.Unload(path);
    }
    second.IsInLimbo = true;
    second.Class = nullptr;
    second.House = nullptr;
    Pair(host,p,k,ref,YR_TECHNO_OK);
    Pair(host,k,p,ref,YR_TECHNO_OK);
    const auto logger = [](void*,const char*) {};
    GameExtensions::Module missing(logger);
    Pair(missing,p,k,ref,YRpp::Unavailable);
    GameExtensions::Module old(logger,nullptr,[](const YR_ServicesV1* services) -> int32_t {
        return services->publish(services->context,YR_TECHNO_READER_SERVICE,1,
            Ref::Reader(),offsetof(YR_TechnoReaderV1,read_foot));
    });
    Pair(old,k,p,ref,YRpp::Unavailable);
    GameExtensions::Module s1(logger,nullptr,[](const YR_ServicesV1* services) -> int32_t {
        return services->publish(services->context,YR_TECHNO_READER_SERVICE,1,
            Ref::Reader(),offsetof(YR_TechnoReaderV1,read_relation));
    });
    Pair(s1,p,k,ref,YR_TECHNO_OK,true);
    Verify(TargetTracker.Remove_Index(ref.id) && TargetTracker.Add_Index(ref.id,&actor)
        && expect(YR_TECHNO_EXPIRED),"S1 reused ID and address do not revive a handle");
    const auto replacement = Ref::Make(actor);
    LocalLog log{&owner};
    using GameExtensions::SimulationBridge::WatchLocal;
    auto hold=[](const Native::MapNotice&) noexcept {};
    Verify(Native::ObserveMap(31,hold) && !WatchLocal(7,LocalLog::Record,&log) &&
        Native::StopObservingMap(31,hold),"S20 occupied priority rolls back partial registration");
    Verify(WatchLocal(7,LocalLog::Record,&log),"S20 attach to an active scenario");
    Native::Engine::Created(actor,true);
    Verify(log.calls==1 && log.last.event==YR_NOTICE_CREATED &&
        log.last.subject.registration==replacement.registration &&
        log.last.owner_id==owner.Fetch_ID(),"S20 exact creation identity without reentry");
    Native::Engine::SuperActivation(owner,4).Handled(75);
    Verify(log.calls==2 && log.last.map_event==75 && log.last.super_index==4 &&
        log.last.actor_id==owner.Fetch_ID(),"S20 map event without replaying action");
    Session.Record=true;
    Native::Engine::Created(actor,true);
    Session.Record=false;
    Verify(log.calls==2,"S20 recording gate");
    {
        Native::Engine::OwnerTransfer change(actor,&neutral);
        actor.House=&neutral;
        change.Commit();
        Verify(log.calls==3 && log.last.event==YR_NOTICE_OWNER_CHANGED &&
            log.last.previous_owner_id==owner.Fetch_ID() && log.last.owner_id==neutral.Fetch_ID() &&
            log.last.reason==YR_REASON_CAPTURED,"S20 ownership after relink");
        actor.House=&owner;
    }
    {
        Native::Engine::Transition rejected(Native::Phase::Loading);
    }
    Verify(log.calls==4 && log.last.event==YR_NOTICE_REJECTED,"S20 rejected load preserves generation");
    Native::Engine::Transition next(Native::Phase::Initializing);
    Verify(next.Begin(GAME_NORMAL) && read(&replacement,-1,&out) == YR_TECHNO_WRONG_PHASE,
        "S1 no reads during transition");
    next.Commit();
    Verify(log.calls==6 && log.last.event==YR_NOTICE_READY &&
        log.last.generation!=replacement.generation,"S20 clearing then new game");
    {
        Native::Engine::Transition restore(Native::Phase::Loading);
        Verify(restore.Begin(GAME_NORMAL),"S20 start fixture restore");
        restore.Commit();
    }
    Verify(log.calls==8 && log.last.event==YR_NOTICE_RESTORED,"S20 restore rebinds once");
    Native::Engine::Created(actor,true);
    Verify(log.calls==9 && log.last.subject.generation==Native::Scenario().generation,
        "S20 only current generation published");
    const auto retired=log.last.subject;
    {
        Native::Engine::Sold(actor);
        Native::Engine::Removal removal(actor);
        removal.Unregister(retired.id);
    }
    Verify(log.calls==11 && log.last.event==YR_NOTICE_REMOVED && log.last.reason==YR_REASON_SOLD &&
        log.last.subject.registration==retired.registration && read(&retired,-1,&out)==YR_TECHNO_EXPIRED,
        "S20 leaving then removal invalidates the original identity");
    Verify(TargetTracker.Add_Index(retired.id,&actor) &&
        Ref::Make(actor).registration!=retired.registration,"S20 fixture reuses ID with a fresh registration");
    {
        Native::Engine::Transition failed(Native::Phase::Loading);
        Verify(failed.Begin(GAME_NORMAL),"S20 begin interrupted restore");
    }
    Native::Engine::Created(actor,true);
    Verify(log.calls==13 && log.last.event==YR_NOTICE_RESTORE_FAILED &&
        Native::Scenario().phase==Native::Phase::Idle,"S20 failed restore leaves no object observers");
    {
        Native::Engine::Transition resume(Native::Phase::Initializing);
        Verify(resume.Begin(GAME_NORMAL),"S20 restart after interrupted restore");
        resume.Commit();
    }
    Native::Engine::Created(actor,true);
    Verify(log.calls==15 && log.last.event==YR_NOTICE_CREATED &&
        log.last.subject.generation!=retired.generation,"S20 one observer after recovery");
    Verify(WatchLocal(0,nullptr,&log),"S20 shutdown detaches before unload");
    Native::Engine::Created(actor,true);
    Verify(log.calls==15,"S20 no callback after disconnect");
    Verify(read(&replacement,-1,&out) == YR_TECHNO_EXPIRED &&
        sdk.ReadObject(replacement).status==YR_TECHNO_EXPIRED,"S1/S5 old reference retired on next scenario");
    sdk.Disconnect();
    Pair(host,p,k,replacement,YR_TECHNO_EXPIRED);
    tile.OccupierPtr = nullptr;
    actor.IsInLimbo = true;
    actor.Class = nullptr;
    actor.House = nullptr;
    Map.Array[slot] = saved;
    if (length <= slot) Map.Array.Resize(length);
    Map.PlayRect = previous;
    Native::Engine::Retire();
    Session.Type = savedMode;
}
} // namespace YRppCheck
