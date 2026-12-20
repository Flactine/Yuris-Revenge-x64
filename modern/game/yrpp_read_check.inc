// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/yrpp_read.hpp"
#include "jumpjet.h"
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
    explicit Resident(const wchar_t* path) {
        Verify(GetModuleHandleExW(0,path,&dll) != 0,"S1 expected DLL actually loaded");
        read = reinterpret_cast<Probe>(GetProcAddress(dll,"YRPP_S1_Read"));
        Verify(read != nullptr,"S1 probe export");
    }
    void Expect(const YR_TechnoRefV1& ref,int status) const {
        YR_FootSnapshotV1 out{};
        out.techno.strength = 1;
        Verify(read(&ref,-1,&out) == status && (status == YR_TECHNO_OK ?
            out.techno.strength == 73 && out.cell_x == 10 && out.cell_y == 9 :
            !out.techno.strength), "S1 DLL read status and data");
    }
    void Unload(const wchar_t* path) {
        read = nullptr;
        Verify(FreeLibrary(dll) && !GetModuleHandleW(path),"S1 complete DLL unload");
    }
};

void Pair(GameExtensions::Module& host, const wchar_t* first, const wchar_t* second,
          const YR_TechnoRefV1& ref, int expected) {
    Verify(!_wputenv_s(L"YR_X64_EXTENSION",first) && !_wputenv_s(L"YR_X64_EXTENSIONS",second),
        "S1 configure isolated process");
    host.Load_Configured();
    Resident a(first);
    Resident b(second);
    a.Expect(ref,expected);
    b.Expect(ref,expected);
    host.Stop();
    a.Expect(ref,YRpp::Unavailable);
    b.Expect(ref,YRpp::Unavailable);
    b.Unload(second);
    a.Unload(first);
}

void Run(HouseClass& owner, const wchar_t* p, const wchar_t* k) {
    Native::Engine::Transition start(Native::Phase::Initializing);
    Verify(start.Begin(GAME_NORMAL),"S1 start native reference lifetime");
    start.Commit();
    const auto previous = Map.PlayRect;
    Map.PlayRect = Rect(0,0,12,12);
    const int slot = 10 + 9 * MAP_CELL_H;
    const int length = Map.Array.Length();
    if (length <= slot) Verify(Map.Array.Resize(slot+1),"S1 fixture cell storage");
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
    const auto read = Ref::Reader()->read_foot;
    YR_FootSnapshotV1 out{};
    const auto expect = [&](int status) {
        out.flags = 42;
        return read(&ref,type.Fetch_Heap_ID(),&out) == status &&
            (status == YR_TECHNO_OK || (!out.techno.strength && !out.x && !out.flags));
    };
    actor.IsOnBridge = true;
    actor.NavCom = &tile;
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
    actor.IsInLimbo = false;
    actor.Class = &other;
    Verify(expect(YR_TECHNO_TYPE_CHANGED),"S1 conversion rechecks type");
    actor.Class = &type;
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
    bool rejected = false;
    std::thread worker([&]{ rejected = expect(YR_TECHNO_WRONG_PHASE); });
    worker.join();
    Verify(rejected,"S1 rejects worker thread before map lookup");
    auto& host = GameExtensions::GameModule();
    for (auto path : {p,k}) {
        Verify(!host.Load(path),"S1 standalone DLL");
        Resident single(path);
        single.Expect(ref,YR_TECHNO_OK);
        host.Stop();
        single.Expect(ref,YRpp::Unavailable);
        single.Unload(path);
    }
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
    Verify(TargetTracker.Remove_Index(ref.id) && TargetTracker.Add_Index(ref.id,&actor)
        && expect(YR_TECHNO_EXPIRED),"S1 reused ID and address do not revive a handle");
    const auto replacement = Ref::Make(actor);
    Native::Engine::Transition next(Native::Phase::Initializing);
    Verify(next.Begin(GAME_NORMAL) && read(&replacement,-1,&out) == YR_TECHNO_WRONG_PHASE,
        "S1 no reads during transition");
    next.Commit();
    Verify(read(&replacement,-1,&out) == YR_TECHNO_EXPIRED,"S1 old reference retired on next scenario");
    Pair(host,p,k,replacement,YR_TECHNO_EXPIRED);
    actor.IsInLimbo = true;
    actor.Class = nullptr;
    actor.House = nullptr;
    Map.Array[slot] = saved;
    if (length <= slot) Map.Array.Resize(length);
    Map.PlayRect = previous;
    Native::Engine::Retire();
}
} // namespace YRppCheck
