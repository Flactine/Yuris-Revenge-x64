// SPDX-License-Identifier: GPL-3.0-or-later
#include "capmgr.h"
#include "bullet.h"
#include "bullettype.h"
#include "classfactory.h"
#include "drive.h"
#include "parasite.h"
#include "persistence/stream_fixture.h"
#include "game/extensions/yrpp_a.h"
#include "game/ecs/lifetime.h"
#include "game/ecs/shield_deadlines.h"
#include "game/extensions/shields.h"
namespace RestoreFailures {
struct Fields final : StreamFixture {
    std::vector<ULARGE_INTEGER> ends;
    HRESULT STDMETHODCALLTYPE Write(const void *data, ULONG size, ULONG *count) override {
        const auto result = StreamFixture::Write(data, size, count);
        ULARGE_INTEGER end{};
        if (SUCCEEDED(result) && SUCCEEDED(Seek({}, STREAM_SEEK_CUR, &end))) ends.push_back(end);
        return result;
    }
};

// Corrupt each field independently, including count, payload, COM class ID
// and nested object fields. Descending offsets let us reuse one saved image.
template<class Save, class Read>
static void EachField(const char *name, Save save, Read read) {
    Fields image;
    bool ok = SUCCEEDED(save(&image)) && !image.ends.empty();
    for (size_t i = image.ends.size(); ok && i; --i) {
        StreamFixture shortWrite;
        shortWrite.shortWriteOn = unsigned(i);
        auto cut = image.ends[i - 1];
        --cut.QuadPart;
        ok = FAILED(save(&shortWrite)) && shortWrite.writes == i &&
            SUCCEEDED(image.SetSize(cut)) && SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr)) &&
            read(&image, false);
        if (!ok) std::printf("field failure at %zu in %s\n", i, name);
    }
    StreamFixture retry;
    Check(ok && SUCCEEDED(save(&retry)) && SUCCEEDED(retry.Seek({}, STREAM_SEEK_SET, nullptr)) &&
        read(&retry, true), name);
}

static void Counter() {
    CounterClass counter;
    counter.Increment(4);
    CounterClass restored;
    restored.Increment(2);
    EachField("counter rejects each incomplete field atomically and can reload",
        [&](IStream *stream) { return counter.Save(stream); },
        [&](IStream *stream, bool complete) {
            return SUCCEEDED(restored.Load(stream)) == complete && restored.Total() == 1 &&
                restored.Value(2) == int(!complete) && restored.Value(4) == int(complete);
        });
    for (int count : {1, -1, 1048577}) {
        StreamFixture bad;
        const int header[]{1, count};
        Check(SUCCEEDED(Write_Exact(&bad, header, sizeof(header))) &&
            SUCCEEDED(bad.Seek({}, STREAM_SEEK_SET, nullptr)) && FAILED(restored.Load(&bad)) &&
            restored.Value(4) == 1, "counter rejects missing array and out-of-range lengths");
    }
}

static void PathGraph() {
    struct Grid {
        CellSubzoneStruct CellSubzones[2]{};
        int CellZoneCount = 2;
        DynamicVectorClass<SubzoneTrackingStruct> SubzoneTracking[SUBZONE_COUNT];
        int SubzoneTrackingEntryCount[SUBZONE_COUNT]{};
    } source, copy;
    for (int level = 0; level < SUBZONE_COUNT; ++level) {
        auto &nodes = source.SubzoneTracking[level];
        nodes.Resize(4);
        nodes.Set_Active(4);
        source.SubzoneTrackingEntryCount[level] = 4;
        source.CellSubzones[1].SubzoneID[level] = 2;
        nodes[2].ParentSubzoneID = level == SUBZONE_COARSE ? 0 : 2;
        nodes[2].ThreatRegion = 17;
        nodes[2].Passability = PASSABLE_CRUSH;
        auto &edges = nodes[2].Connections;
        edges.Add(SubzoneConnectionStruct(3));
        edges.Add(SubzoneConnectionStruct(1));
        edges[0].IsCrossBlock = true;
    }
    source.CellSubzones[1].Height = 3;
    source.CellSubzones[1].ZoneID = 7;
    EachField("truncated path graph fails and a retry preserves ordered edges and threat data",
        [&](IStream *stream) { return NativeSave::PathGraph::Save(stream, source) ? S_OK : E_FAIL; },
        [&](IStream *stream, bool complete) {
            if (!NativeSave::PathGraph::Load(stream, copy)) return !complete;
            auto &node = copy.SubzoneTracking[0][2];
            return complete && copy.CellSubzones[1].Height == 3 && copy.CellSubzones[1].ZoneID == 7 &&
                copy.CellSubzones[1].SubzoneID[2] == 2 && node.ParentSubzoneID == 2 &&
                node.Passability == PASSABLE_CRUSH && node.ThreatRegion == 17 &&
                node.Connections.Count() == 2 && node.Connections[0].SubzoneID == 3 &&
                node.Connections[0].IsCrossBlock && node.Connections[1].SubzoneID == 1;
        });
    StreamFixture bad;
    const unsigned invalid = 4;
    LARGE_INTEGER offset{};
    // Cell count, block size, three level counts, then the first cell's fine ID.
    offset.QuadPart = 2 * sizeof(int) + SUBZONE_COUNT * sizeof(unsigned);
    Check(NativeSave::PathGraph::Save(&bad, source) && SUCCEEDED(bad.Seek(offset, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(Write_Exact(&bad, &invalid, sizeof(invalid))) && SUCCEEDED(bad.Seek({}, STREAM_SEEK_SET, nullptr)) &&
        !NativeSave::PathGraph::Load(&bad, copy), "path graph rejects a cell pointing past its level");
}

static void TechnoOrder() {
    struct Spy : UnitClass {
        int *sequence{};
        int called{};
        bool Restore_Mission() override { called = ++*sequence; return false; }
        void Assign_Target(AbstractClass* next) override { TarCom = next; }
        void Detach(AbstractClass const *, bool) override { called = ++*sequence; }
    };
    UnitClass target;
    int sequence = 0;
    Spy second, first;
    first.sequence = second.sequence = &sequence;
    first.Create_ID();
    second.Create_ID();
    first.TarCom = &target;
    second.TarCom = &target;
    DynamicVectorClass<TechnoClass *> source, loaded;
    DynamicVectorClass<FootClass *> feet;
    source.Add(&first);
    source.Add(&second);
    loaded.Add(&second);
    loaded.Add(&first);
    feet.Add(&second);
    feet.Add(&first);
    StreamFixture stream;
    SwizzleLoadScope scope;
    ObjectLinks::Restoring(&second);
    ObjectLinks::Restoring(&first);
    const int duplicate[] = {2, first.Fetch_ID(), first.Fetch_ID()};
    StreamFixture invalid;
    Check(SUCCEEDED(Write_Exact(&invalid, duplicate, sizeof(duplicate))) &&
        SUCCEEDED(invalid.Seek({}, STREAM_SEEK_SET, nullptr)) &&
        !NativeSave::LoadTechnoOrder(&invalid, loaded, feet) && loaded[0] == &second && loaded[1] == &first,
        "duplicate target order leaves both original registry slots intact");
    Check(NativeSave::SaveTechnoOrder(&stream, source) && SUCCEEDED(stream.Seek({}, STREAM_SEEK_SET, nullptr)) &&
        NativeSave::LoadTechnoOrder(&stream, loaded, feet) && SUCCEEDED(Swizzler.Reset()) &&
        loaded[0] == &first && feet[0] == &first && loaded[1] == &second && feet[1] == &second &&
        ObjectLinks::Dispatch(&target, true) == 2 && first.called == 1 && second.called == 2,
        "loaded selection, mobile and target invalidation order follows the saved list");
    sequence = 0;
    target.BecomeUntargetable();
    Check(sequence == 2 && second.called == 1 && first.called == 2 && !second.TarCom && !first.TarCom,
        "E12 attack release follows reverse saved techno order, not allocation order");
}

// Rebuild both sides from native images. Malformed requests must fail before
// a destructor can see a saved address or a partially fixed-up ownership graph.
static void OwnedSlots() {
    enum class Image { Planner, PathTwice, SuperTwice, WrongType, Good };
    auto restore = [](Image mode) {
        HouseClass source;
        source.Paths[0] = new WaypointPathClass;
        auto* power = new SuperClass;
        power->House = &source;
        source.SuperWeapon.Add(power);
        if (mode == Image::PathTwice) source.Paths[1] = source.Paths[0];
        if (mode == Image::SuperTwice) source.SuperWeapon.Add(power);
        if (mode == Image::Planner) source.Expansion.step = 1025;
        StreamFixture image;
        const bool stored = SUCCEEDED(source.Save(&image, FALSE));
        source.Paths[1] = nullptr;
        if (mode == Image::SuperTwice) source.SuperWeapon.Delete_Index(source.SuperWeapon.Count() - 1);
        if (!stored || FAILED(source.Paths[0]->Save(&image, FALSE)) || FAILED(power->Save(&image, FALSE)) ||
            FAILED(image.Seek({}, STREAM_SEEK_SET, nullptr))) return false;

        WaypointPathClass path;
        SuperClass restored;
        HouseClass copy;
        SwizzleLoadScope scope;
        const auto loaded = copy.Load(&image);
        bool ok = !copy.Paths[0] && !copy.Paths[1];
        if (mode == Image::Planner) {
            ok = ok && loaded == STG_E_INVALIDHEADER && Swizzler.Reset() == STG_E_INVALIDHEADER;
        } else {
            ok = ok && SUCCEEDED(loaded) && SUCCEEDED(path.Load(&image)) &&
                copy.SuperWeapon.Count() == 1 + int(mode == Image::SuperTwice) && !copy.SuperWeapon[0];
            if (mode == Image::WrongType) {
                ok = ok && SUCCEEDED(Swizzler.Announce(reinterpret_cast<SwizzleID>(power), &source, RTTI_HOUSE));
            } else {
                ok = ok && SUCCEEDED(restored.Load(&image));
            }
            const auto result = Swizzler.Reset();
            if (mode == Image::Good) {
                ok = ok && SUCCEEDED(result) && copy.Paths[0] == &path &&
                    copy.SuperWeapon[0] == &restored && restored.House == &copy;
            } else {
                ok = ok && result == (mode == Image::WrongType ? DISP_E_TYPEMISMATCH : STG_E_INVALIDHEADER) &&
                    !copy.Paths[0] && !copy.Paths[1] && !copy.SuperWeapon[0] && !restored.House &&
                    (mode != Image::SuperTwice || !copy.SuperWeapon[1]);
            }
        }
        // The fixture owns the replacements on its stack.
        copy.Paths[0] = copy.Paths[1] = nullptr;
        copy.SuperWeapon.Clear();
        restored.House = nullptr;
        return ok;
    };
    Check(restore(Image::Planner), "E12 early planner rejection disarms saved path addresses");
    Check(restore(Image::PathTwice), "E12 duplicate house paths leave all ownership slots unbound");
    Check(restore(Image::SuperTwice), "E12 duplicate supers reject the entire ownership graph");
    Check(restore(Image::WrongType), "E12 a wrong super type cannot publish a valid sibling path");
    Check(restore(Image::Good), "E12 retry rebinds paths, supers and the reciprocal house link");
}

static void HouseState() {
    HouseClass source;
    source.MapForcedEnemy = -2;
    source.MapRadarMode = 3;
    source.MapTeamDelay = 78;
    source.Base.Nodes.Add(BaseNodeClass(STRUCT_NONE, Cell(3, 4)));
    source.Base.InnerCells.Add(Cell(5, 6));
    source.Base.OuterCells.Add(Cell(7, 8));
    source.ScoutNodes.Add(ScoutStruct(&source));
    source.StartingUnits.Add(new HouseClass::StartingTechnoStruct{nullptr, Cell(9, 10)});
    auto all = [](HouseClass &h, auto test) {
        return test(h.BQuantity) && test(h.UQuantity) && test(h.IQuantity) && test(h.AQuantity) &&
            test(h.ABQuantity) && test(h.AUQuantity) && test(h.AIQuantity) && test(h.AAQuantity) &&
            test(h.PBQuantity) && test(h.PUQuantity) && test(h.PIQuantity) && test(h.PAQuantity);
    };
    all(source, [](CounterClass &c) { c.Increment(3); return true; });
    source.CapturedBuildings.Populate_Unit_Count(700);
    source.CapturedBuildings.Increment_Unit_Total(699);
    source.DestroyedUnits.Populate_Unit_Count(513);
    source.DestroyedUnits.Increment_Unit_Total(512);
    source.DestroyedUnits.Increment_Unit_Total(512);
    EachField("house propagates truncated statistics, counters, graph and startup fields and can reload",
        [&](IStream *stream) { return source.Save(stream, FALSE); },
        [&](IStream *stream, bool complete) {
            HouseClass copy;
            SwizzleLoadScope scope;
            const auto result = copy.Load(stream);
            if (!complete) {
                Swizzler.Discard();
                return FAILED(result) && SUCCEEDED(Swizzler.Reset());
            }
            return SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) &&
                copy.MapForcedEnemy == -2 && copy.MapRadarMode == 3 && copy.MapTeamDelay == 78 &&
                copy.Base.Nodes.Count() == 1 && copy.Base.InnerCells.Count() == 1 &&
                copy.Base.OuterCells.Count() == 1 && copy.ScoutNodes.Count() == 1 &&
                copy.ScoutNodes[0].House == &copy && copy.StartingUnits.Count() == 1 &&
                copy.StartingUnits[0]->CellID == Cell(9, 10) &&
                copy.CapturedBuildings.Get_Unit_Count() == 700 &&
                copy.CapturedBuildings.Get_All_Totals() != source.CapturedBuildings.Get_All_Totals() &&
                copy.CapturedBuildings.Get_All_Totals()[699] == 1 &&
                copy.DestroyedUnits.Get_Unit_Count() == 513 && copy.DestroyedUnits.Get_All_Totals()[512] == 2 &&
                all(copy, [](CounterClass &c) { return c.Value(3) == 1 && c.Total() == 1; });
        });
}

static void Factory(HouseClass &owner) {
    using Orders = YR::Common::Production::Engine::Orders;
    VehicleOrder type("RG_ORDER");
    type.BuildLimit = 10;
    Queue source(owner, type);
    Check(source.Add(type), "save fixture has one queued item");
    auto *product = source.factory.Get_Object();
    EachField("factory rejects truncated queued pointers and short writes then restores FIFO",
        [&](IStream *stream) { return source.factory.Save(stream, FALSE); },
        [&](IStream *stream, bool complete) {
            FactoryClass copy;
            SwizzleLoadScope scope;
            const auto result = copy.Load(stream);
            if (!complete) {
                Swizzler.Discard();
                return FAILED(result) && !Orders::Queued(copy, 0) && !copy.Get_Object();
            }
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(product), product);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&owner), &owner);
            return SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) && copy.Get_Object() == product &&
                Orders::Queued(copy, 0) == &type && !Orders::Queued(copy, 1);
        });
}

static void Building(HouseClass &owner) {
    BuildingTypeClass type("RG_FIELDS");
    WarheadTypeClass effect("RG_SAVED_FX");
    effect.Effect.Duration = 3;
    InfantryClass troop;
    CommonSyncChecks::Site source(type, owner);
    FactoryClass factory;
    CaptureManagerClass controller(&source, 1, false);
    source.Factory = &factory;
    source.DropCrateOverride = 18;
    source.CaptureManager = &controller;
    source.RadioLinks[0] = &troop;
    source.Overpowerers.Add(&troop);
    source.Occupants.Add(&troop);
    source.Effects.Apply(source, effect);
    source.CurrentTargets.Add(&troop);
    StreamFixture invalid;
    Check(source.Save(&invalid, FALSE) == STG_E_INVALIDHEADER && !invalid.writes,
        "mismatched threat arrays cannot be saved");
    source.CurrentTargetThreatValues.Add(23);
    source.AttackedTargets.Add(&troop);
    // The record keeps the source ID. Only its eventual copy may register it.
    TargetTracker.Remove_Index(source.Fetch_ID());
    EachField("radio, effects, targeting and occupants discard borrowed objects on failure then restore",
        [&](IStream *stream) { return source.Save(stream, FALSE); },
        [&](IStream *stream, bool complete) {
            auto image = std::make_unique<unsigned char[]>(sizeof(BuildingClass));
            auto *copy = new (image.get()) BuildingClass(NoInitClass());
            ObjectLinks::Register(copy);
            SwizzleLoadScope scope;
            const auto result = copy->Load(stream);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&owner), &owner);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&troop), &troop);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&effect), &effect);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&factory), &factory);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&controller), &controller);
            const auto resolved = Swizzler.Reset();
            const bool ok = complete ? SUCCEEDED(result) && SUCCEEDED(resolved) &&
                copy->Class == &type && copy->House == &owner &&
                copy->DropCrateOverride == 18 && copy->Factory == &factory && copy->CaptureManager == &controller &&
                copy->RadioLinkCount() == 1 && copy->RadioLinks[0] == &troop &&
                copy->Overpowerers.Count() == 1 && copy->Overpowerers[0] == &troop &&
                copy->Occupants.Count() == 1 && copy->Occupants[0] == &troop &&
                copy->Effects.Query(effect).remaining == 3 && copy->CurrentTargets.Count() == 1 &&
                copy->CurrentTargets[0] == &troop && copy->CurrentTargetThreatValues[0] == 23 &&
                copy->AttackedTargets.Count() == 1 && copy->AttackedTargets[0] == &troop :
                FAILED(result) && FAILED(resolved) && !copy->Class && !copy->House &&
                !copy->Factory && !copy->CaptureManager && !copy->Occupants.Count() && !copy->Overpowerers.Count() &&
                (!copy->CurrentTargets.Count() || !copy->CurrentTargets[0]);
            if (complete) {
                // The two registered fixtures are borrowed, and this copy was never placed.
                copy->Factory = nullptr;
                copy->CaptureManager = nullptr;
                copy->IsInLimbo = true;
                copy->IsDown = false;
                copy->CountedAsOwned = false;
            }
            copy->~BuildingClass();
            return ok && source.Factory == &factory && source.CaptureManager == &controller;
        });
    source.CaptureManager = nullptr;
    source.Factory = nullptr;
}

template<class T>
struct RegisteredFactory {
    DWORD cookie{};
    explicit RegisteredFactory(const CLSID &clsid) {
        auto *factory = new TClassFactory<T>;
        factory->AddRef();
        const HRESULT status = CoRegisterClassObject(clsid, factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie);
        factory->Release();
        if (FAILED(status)) cookie = 0;
    }
    RegisteredFactory(const RegisteredFactory &) = delete;
    ~RegisteredFactory() { if (cookie) CoRevokeClassObject(cookie); }
};

static bool ReadOLE(StreamFixture &image) {
    IUnknown *object = nullptr;
    if (FAILED(image.Seek({}, STREAM_SEEK_SET, nullptr)) ||
        FAILED(OleLoadFromStream(&image, IID_IUnknown, reinterpret_cast<void **>(&object))) || !object)
        return false;
    object->Release();
    return true;
}

static bool TrimOneByte(StreamFixture &image) {
    ULARGE_INTEGER end{};
    if (FAILED(image.Seek({}, STREAM_SEEK_END, &end)) || !end.QuadPart) return false;
    --end.QuadPart;
    return SUCCEEDED(image.SetSize(end));
}

template<class MobileType>
static void MobileOLE(MobileType &source, ParasiteClass &parasite) {
    using Definition = std::remove_pointer_t<decltype(source.Class)>;
    Definition type("RG_MOBILE");
    source.Class = &type;
    CLSID clsid{};
    StreamFixture full, truncated;
    const bool saved = SUCCEEDED(source.GetClassID(&clsid)) && SUCCEEDED(OleSaveToStream(&source, &full)) &&
        SUCCEEDED(OleSaveToStream(&source, &truncated)) && TrimOneByte(truncated);
    source.Class = nullptr;
    if (!saved) {
        Check(false, "prepare OLE mobile records");
        return;
    }
    RegisteredFactory<MobileType> factory(clsid);
    if (!factory.cookie) {
        Check(false, "register native mobile class");
        return;
    }
    const int id = source.Fetch_ID(), serial = Scen->UniqueID;
    const auto sequence = TargetTracker.PowerSequence();
    const auto rng = Scen->RandomNumber.Diagnostic_State_Hash();
    auto counts = [] { return std::array{Objects.Count(), Technos.Count(), Feet.Count(),
        Units.Count(), Infantry.Count(), Aircraft.Count(), TargetTracker.Count()}; };
    const auto baseline = counts();
    {
        SwizzleLoadScope scope;
        Check(!ReadOLE(truncated), "truncated OLE drive rejects a factory-created mobile");
    }
    Check(counts() == baseline && !TargetTracker[id] && source.ParasiteImUsing == &parasite,
        "failed mobile restore removes every registration without destroying borrowed objects");
    {
        SwizzleLoadScope scope;
        const bool read = ReadOLE(full);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&parasite), &parasite);
        // Keep the address valid even if an older loader ignores the category.
        Swizzler.Announce(reinterpret_cast<SwizzleID>(&type), &type, RTTI_BUILDINGTYPE);
        const auto result = Swizzler.Reset();
        Check(read && result == DISP_E_TYPEMISMATCH && counts() == baseline && !TargetTracker[id],
            "mobile rejects a building type before publishing any references");
        if (SUCCEEDED(result)) {
            if (auto *copy = dynamic_cast<MobileType *>(TargetTracker[id])) {
                copy->ParasiteImUsing = nullptr;
                delete copy;
            }
        }
    }
    {
        SwizzleLoadScope scope;
        const bool read = ReadOLE(full);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&parasite), &parasite);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
        auto *copy = read && SUCCEEDED(Swizzler.Reset()) ? dynamic_cast<MobileType *>(TargetTracker[id]) : nullptr;
        Check(copy && copy != &source && copy->Class == &type && copy->Locomotion && copy->RouteQueue.Count() == 1 &&
            copy->RouteQueue[0] == copy && copy->ParasiteImUsing == &parasite &&
            Scen->UniqueID == serial && Scen->RandomNumber.Diagnostic_State_Hash() == rng &&
            TargetTracker.PowerSequence() == sequence, "OLE mobile retry restores identity without allocating a game ID");
        if (copy) {
            copy->ParasiteImUsing = nullptr;
            delete copy;
        }
    }
    Check(counts() == baseline, "OLE mobile retry has exactly one set of registrations");
}

template<class MobileType>
static void MobileFields(const char *name) {
    MobileType source;
    auto original=std::make_unique<HouseClass>();
    auto restored=std::make_unique<HouseClass>();
    source.PassengerOriginalHouse=original.get();
    source.HiddenTick=TechnoClass::HiddenRole::Passenger;
    source.SpawnSlot=317; // timer, not a member index
    source.SpawnDelay=27;
    source.AutoDeathType=12;
    source.AutoDeathSince=47;
    source.YieldDeadline=unsigned(Frame)+38;
    source.SpawnRounds=2;
    source.SpawnMask=(1ull<<63)|1;
    source.SquadHead=source.Fetch_ID()+1;
    source.SquadPlan=17;
    source.IsInLimbo=true;
    if constexpr (std::is_same_v<MobileType,UnitClass>) {
        source.RetainMoveTarget=1;
        source.TarCom=&source;
        source.AutoDeployCell=42;
        source.AutoDeployOwner=3;
        source.AutoDeployDeadline=875;
        source.DeploySiteOnly=1;
    }
    ParasiteClass parasite(&source);
    source.ParasiteImUsing = &parasite;
    source.Locomotion = static_cast<ILocomotion *>(new DriveLocomotionClass);
    source.Locomotion->Link_To_Object(&source);
    source.RouteQueue.Add(&source);
    source.NavQueue.Add(&source);
    TargetTracker.Remove_Index(source.Fetch_ID());
    EachField(name,
        [&](IStream *stream) { return source.Save(stream, FALSE); },
        [&](IStream *stream, bool complete) {
            MobileType copy;
            SwizzleLoadScope scope;
            const auto result = copy.Load(stream);
            if constexpr (std::is_same_v<MobileType,UnitClass>) {
                if (!complete && (copy.RetainMoveTarget || copy.AutoDeployCell || copy.DeploySiteOnly || copy.AutoDeployDeadline)) return false;
                if (complete && (copy.RetainMoveTarget!=1 || copy.AutoDeployCell!=42 || copy.AutoDeployOwner!=3 ||
                    copy.AutoDeployDeadline!=875 || copy.DeploySiteOnly!=1)) return false;
            }
            if (!complete) {
                return FAILED(result) && FAILED(Swizzler.Reset()) && !copy.Class && !copy.PassengerOriginalHouse &&
                    !copy.RouteQueue.Count() && !copy.NavQueue.Count() && !copy.Locomotion &&
                    !copy.ParasiteImUsing && copy.LastFlightMapCoords == CELL_NONE &&
                    copy.CurrentJumpjetMapCoords == CELL_NONE && source.ParasiteImUsing == &parasite;
            }
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(original.get()), restored.get());
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&parasite), &parasite);
            const bool ok = SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) && copy.Locomotion &&
                copy.PassengerOriginalHouse == restored.get() && copy.Hidden_Fire_Blocked() &&
                copy.SpawnSlot==317 && copy.SpawnDelay==27 && copy.SpawnRounds==2 &&
                copy.AutoDeathType==12 && copy.AutoDeathSince==47 &&
        copy.YieldDeadline==source.YieldDeadline && copy.Is_Yielding() &&
                copy.SpawnMask==source.SpawnMask && copy.SquadHead==source.SquadHead && copy.SquadPlan==17 &&
                copy.ParasiteImUsing == &parasite && (!std::is_same_v<MobileType,UnitClass> || copy.TarCom==&copy) &&
                copy.RouteQueue.Count() == 1 && copy.NavQueue.Count() == 1 &&
                copy.RouteQueue[0] == &copy && copy.NavQueue[0] == &copy;
            copy.ParasiteImUsing = nullptr;
            return ok;
        });
    if constexpr (std::is_same_v<MobileType,UnitClass>) {
        source.TarCom=nullptr;
        source.RetainMoveTarget=2;
        {
            StreamFixture invalid;
            MobileType copy;
            SwizzleLoadScope scope;
            Check(SUCCEEDED(source.Save(&invalid,FALSE)) && SUCCEEDED(invalid.Seek({},STREAM_SEEK_SET,nullptr)) &&
                FAILED(copy.Load(&invalid)) && FAILED(Swizzler.Reset()) && !copy.RetainMoveTarget,
                "F162 corrupt movement flag rejects image and clears retention");
        }
        source.RetainMoveTarget=0;
        source.DeploySiteOnly=2;
        StreamFixture invalid;
        MobileType copy;
        SwizzleLoadScope scope;
        Check(SUCCEEDED(source.Save(&invalid,FALSE)) && SUCCEEDED(invalid.Seek({},STREAM_SEEK_SET,nullptr)) &&
            FAILED(copy.Load(&invalid)) && FAILED(Swizzler.Reset()) && !copy.AutoDeployCell &&
            !copy.DeploySiteOnly && !copy.AutoDeployDeadline,"invalid deployment mode fails without a stale site");
        source.DeploySiteOnly=1;
    }
    {
        StreamFixture invalid;
        MobileType copy;
        SwizzleLoadScope scope;
        source.HiddenTick=static_cast<TechnoClass::HiddenRole>(255);
        Check(SUCCEEDED(source.Save(&invalid,FALSE)) && SUCCEEDED(invalid.Seek({},STREAM_SEEK_SET,nullptr)) &&
            FAILED(copy.Load(&invalid)) && FAILED(Swizzler.Reset()) && copy.HiddenTick==TechnoClass::HiddenRole::None,
            "bad hidden update role rejects image without a stale scheduling mode");
    }
    source.HiddenTick=TechnoClass::HiddenRole::None;
    {
        StreamFixture invalid;
        MobileType copy;
        SwizzleLoadScope scope;
        source.SpawnParent=source.Fetch_ID()+2; // slot 317 is invalid for a member
        Check(SUCCEEDED(source.Save(&invalid,FALSE)) && SUCCEEDED(invalid.Seek({},STREAM_SEEK_SET,nullptr)) &&
            FAILED(copy.Load(&invalid)) && FAILED(Swizzler.Reset()) && copy.SpawnParent==-1 &&
            copy.SpawnSlot==-1 && copy.SquadHead==-1 && !copy.SpawnMask && !copy.SpawnRounds,
            "invalid member slot rejects the roster and clears pending gifts");
    }
    source.SpawnParent=source.SpawnSlot=source.SpawnDelay=source.SquadHead=source.SquadPlan=-1;
    source.SpawnMask=source.SpawnRounds=0;
    source.PassengerOriginalHouse=nullptr;
    MobileOLE(source, parasite);
    source.ParasiteImUsing = nullptr;
}

static void ScenarioRandom() {
    // Exercise ScenarioClass::Load itself. Building CRCs alone cannot detect
    // a reset generator. Advance both table indices across a wrap as well.
    ScenarioClass scene;
    const int previousSeed = ::Seed;
    for (const unsigned seed : {0u, 382u, 7819u, 0xffffffffu}) {
        ::Seed = static_cast<int>(seed);
        scene.RandomNumber = Random2Class(seed);
        for (int i = 0; i < 19; ++i) scene.RandomNumber();
        const auto saved = scene.RandomNumber;
        StreamFixture stream;
        bool ok = SUCCEEDED(scene.Save(&stream));
        for (int attempt = 0; ok && attempt < 2; ++attempt) {
            auto continuous = saved;
            scene.RandomNumber = Random2Class(743 + attempt);
            ::Seed = 743 + attempt;
            ok = SUCCEEDED(stream.Seek({}, STREAM_SEEK_SET, nullptr)) &&
                SUCCEEDED(scene.Load(&stream)) && ::Seed == static_cast<int>(seed) &&
                continuous.Diagnostic_State_Hash() == scene.RandomNumber.Diagnostic_State_Hash();
            for (int i = 0; ok && i <= 2 * Random2Class::TABLE_SIZE; ++i)
                ok = continuous() == scene.RandomNumber();
        }
        Check(ok, "reloading one save twice preserves the next 501 draws across both cursor wraps");
        ::Seed = 743;
        scene.RandomNumber = Random2Class(743);
        scene.RandomNumber();
        const auto previous = scene.RandomNumber.Diagnostic_State_Hash();
        Check(TrimOneByte(stream) && SUCCEEDED(stream.Seek({}, STREAM_SEEK_SET, nullptr)) &&
            FAILED(scene.Load(&stream)) && ::Seed == 743 && scene.RandomNumber.Diagnostic_State_Hash() == previous,
            "truncated scenario changes neither the seed nor the previous random stream");
    }
    struct InvalidCursor : Random2Class {
        InvalidCursor() { Index2 = TABLE_SIZE; }
    };
    scene.RandomNumber = InvalidCursor{};
    StreamFixture broken;
    const bool prepared = SUCCEEDED(scene.Save(&broken)) && SUCCEEDED(broken.Seek({}, STREAM_SEEK_SET, nullptr));
    scene.RandomNumber = Random2Class(743);
    scene.RandomNumber();
    const auto previous = scene.RandomNumber.Diagnostic_State_Hash();
    Check(prepared && scene.Load(&broken) == STG_E_INVALIDHEADER && scene.RandomNumber.Valid_State() &&
        scene.RandomNumber.Diagnostic_State_Hash() == previous, "invalid random cursor preserves existing generator");

    const auto active = Scen->RandomNumber;
    const int loading = Session.LoadGame;
    ::Seed = 743;
    Scen->RandomNumber = Random2Class(743);
    Scen->RandomNumber();
    Session.LoadGame = true;
    Init_Random();
    Check(Scen->RandomNumber.Diagnostic_State_Hash() == previous && ::Seed == 743,
        "late initialization does not reseed a loaded game");
    Session.LoadGame = loading;
    Scen->RandomNumber = active;
    ::Seed = previousSeed;
}

static void ScheduledLists() {
    Kamikaze tasks, copy;
    BombListClass visible, restored;
    tasks.UpdateTimer = 17;
    visible.UpdateDelay = 9;
    auto roundtrip = [](auto &source, auto &destination) {
        StreamFixture stream;
        destination.Clear();
        return SUCCEEDED(source.Save(&stream)) && SUCCEEDED(stream.Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(destination.Load(&stream));
    };
    Check(roundtrip(tasks, copy) && copy.UpdateTimer.Value() == 17,
        "empty aircraft task list keeps the next update frame");
    Check(roundtrip(visible, restored) && restored.UpdateDelay == 9,
        "empty visibility list keeps the exact next refresh");

    AircraftClass plane;
    CellClass tile;
    tasks.Nodes.Add(new KamikazeControl{&plane, &tile});
    tasks.Nodes.Add(new KamikazeControl{&plane, nullptr});
    EachField("aircraft task records discard short reads and restore both reference slots",
        [&](IStream *stream) { return tasks.Save(stream); },
        [&](IStream *stream, bool complete) {
            SwizzleLoadScope scope;
            const auto result = copy.Load(stream);
            if (!complete) return FAILED(result) && !copy.Nodes.Count() && FAILED(Swizzler.Reset());
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&plane), &plane);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&tile), &tile);
            return SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) && copy.UpdateTimer.Value() == 17 &&
                copy.Nodes.Count() == 2 && copy.Nodes[0]->Item == &plane && copy.Nodes[0]->Cell == &tile &&
                copy.Nodes[1]->Item == &plane && !copy.Nodes[1]->Cell;
        });
    BombClass entry;
    visible.Bombs.Add(&entry);
    visible.AddDetector(&plane);
    EachField("visibility lists discard partial references and restore together",
        [&](IStream *stream) { return visible.Save(stream); },
        [&](IStream *stream, bool complete) {
            SwizzleLoadScope scope;
            const auto result = restored.Load(stream);
            if (!complete) return FAILED(result) && !restored.Bombs.Count() &&
                !restored.Detectors.Count() && FAILED(Swizzler.Reset());
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&entry), &entry);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&plane), &plane);
            return SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) && restored.UpdateDelay == 9 &&
                restored.Bombs.Count() == 1 && restored.Bombs[0] == &entry &&
                restored.Detectors.Count() == 1 && restored.Detectors[0] == &plane;
        });
}

static void RadarRestore() {
    auto &events = RadarEventClass::RadarEvents;
    if (events.Count()) { Check(false, "radar test needs an empty event list"); return; }
    const Cell location(7, 11);
    const Cell expired(5, 9);
    Reset_Radar_Event_Cells();
    { RadarEventClass previous(RADAREVENT_UNIT_LOST, expired); }
    new RadarEventClass(RADAREVENT_UNIT_PRODUCED, location);
    StreamFixture image;
    const bool saved = RadarEventClass::Save(&image);
    RadarEventClass::Clear();
    Reset_Radar_Event_Cells();
    Check(saved && SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr)) && RadarEventClass::Load(&image) &&
        events.Count() == 1 && events[0]->Location == location && Recall_Radar_Event_Cell() == location &&
        Recall_Previous_Radar_Event_Cell() == expired, "radar recall retains active and expired event locations");
    RadarEventClass::Clear();
    Reset_Radar_Event_Cells();
    Check(TrimOneByte(image) && SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr)) &&
        !RadarEventClass::Load(&image) && !events.Count() && Recall_Radar_Event_Cell() == CELL_NONE,
        "truncated radar record leaves no event or phantom history");
    RadarEventClass::Clear();
    Reset_Radar_Event_Cells();
}

static void VeinSchedule() {
    using Vein = VeinholeMonsterClass;
    auto &list = Vein::VeinholeMonsters;
    if (list.Count()) { Check(false, "vein test needs an empty registry"); return; }
    const auto play = Map.PlayRect;
    const int previousLimit = Rule->MaxVeinholeGrowth;
    const int previousID = Scen->UniqueID;
    const int registered = Objects.Count();
    Map.PlayRect = Rect(0, 0, 10, 10);
    const int cells = Map_Cell_Count();
    Rule->MaxVeinholeGrowth = 8;
    std::vector<unsigned char> empty(sizeof(int) + cells);
    StreamFixture initial;
    Check(SUCCEEDED(Write_Exact(&initial, empty.data(), ULONG(empty.size()))) &&
        SUCCEEDED(initial.Seek({}, STREAM_SEEK_SET, nullptr)) && Vein::Load_All(&initial),
        "empty vein schedule restores the global cell flags");
    auto *source = new Vein;
    source->Create_ID();
    const int id = source->Fetch_ID();
    list.Add(source);
    auto &growth = source->GrowthLogic;
    growth.GrowthNodes = new CellNode[8]();
    growth.GrowthState = new bool[cells]();
    growth.GrowthQueue = new PriorityQueueClass<CellNode>(8);
    growth.GrowthCount = 7;
    growth.GrowthTimer = 37;
    for (int i : {2, 4, 6}) {
        growth.GrowthNodes[i].Element = Cell(6 + i, 10);
        growth.GrowthNodes[i].Score = 4.0f;
        growth.GrowthQueue->Insert(growth.GrowthNodes[i]);
    }
    Fields image;
    const bool saved = Vein::Save_All(&image);
    bool shortWrites = saved;
    for (unsigned field = 1; shortWrites && field <= image.writes; ++field) {
        StreamFixture cut;
        cut.shortWriteOn = field;
        shortWrites = !Vein::Save_All(&cut) && cut.writes == field;
    }
    Check(shortWrites, "vein save propagates every partial field including the heap indices");
    Vein::Reset();
    auto read = [&] { return SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr)) && Vein::Load_All(&image); };
    {
        SwizzleLoadScope scope;
        Check(saved && read() && FAILED(Swizzler.ResolveChecked([] { return false; })) &&
            !list.Count() && !TargetTracker[id] && Objects.Count() == registered,
            "failed final validation retires restored vein objects before map teardown");
    }
    {
        SwizzleLoadScope scope;
        bool ok = saved && read() && SUCCEEDED(Swizzler.Reset()) && list.Count() == 1 &&
            TargetTracker[id] == list[0] && Objects.Count() == registered + 1;
        if (ok) {
            auto &data = list[0]->GrowthLogic;
            ok = data.GrowthTimer.Value() == 37 && data.GrowthCount == 7 && data.GrowthQueue->Count() == 3 &&
                &data.GrowthQueue->Heap_Entry(0) == data.GrowthNodes + 2 &&
                &data.GrowthQueue->Heap_Entry(1) == data.GrowthNodes + 4 &&
                &data.GrowthQueue->Heap_Entry(2) == data.GrowthNodes + 6;
        }
        Check(ok, "vein retry preserves timer, used slots and heap order at equal priority");
    }
    Vein::Reset();
    bool clean = saved;
    for (size_t i = image.ends.size(); clean && i; --i) {
        SwizzleLoadScope scope;
        auto end = image.ends[i - 1];
        --end.QuadPart;
        clean = SUCCEEDED(image.SetSize(end)) && !read() && FAILED(Swizzler.Reset()) &&
            !list.Count() && Objects.Count() == registered && !TargetTracker[id];
    }
    Check(clean, "each truncated vein field leaves no pending object or target registration");
    Vein::Reset();
    Vein::Clear_Global_Data();
    Map.PlayRect = play;
    Rule->MaxVeinholeGrowth = previousLimit;
    Scen->UniqueID = previousID;
}

static void OreSchedule() {
    const auto play = Map.PlayRect;
    Map.PlayRect = Rect(0, 0, 10, 10);
    const int capacity = Map_Cell_Count();
    TiberiumClass source("RG_ORE"), copy("RG_COPY");
    source.GrowthTimer = 27;
    source.SpreadTimer = 91;
    source.GrowthNodes = new CellNode[capacity];
    source.GrowthQueue = new PriorityQueueClass<CellNode>(capacity);
    source.GrowthState = new bool[capacity]();
    source.GrowthCount = capacity - 1;
    // Distinct cells with tied priorities and holes in the original arena.
    for (int i : {2, 4, 6}) {
        auto &task = source.GrowthNodes[i];
        task.Element = Cell(6 + i, 10);
        task.Score = i == 2 ? 1.0f : 4.0f;
        source.GrowthQueue->Insert(task);
        source.GrowthState[Map_Cell_Index(task.Element)] = true;
    }
    source.SpreadNodes = new CellNode[capacity];
    source.SpreadQueue = new PriorityQueueClass<CellNode>(capacity);
    source.SpreadState = new bool[capacity]();
    source.SpreadCount = 1;
    source.SpreadNodes[0] = source.GrowthNodes[2];
    source.SpreadQueue->Insert(source.SpreadNodes[0]); // cancelled, flag already cleared
    EachField("ore timers, heap tie order, cancelled spread and arena usage survive rollback and retry",
        [&](IStream *stream) { return source.Save(stream, FALSE); },
        [&](IStream *stream, bool complete) {
            SwizzleLoadScope scope;
            const auto result = copy.Load(stream);
            if (!complete) {
                Swizzler.Discard();
                return FAILED(result) && !copy.GrowthQueue && !copy.SpreadQueue &&
                    !copy.GrowthNodes && !copy.SpreadNodes && !copy.GrowthState && !copy.SpreadState;
            }
            if (FAILED(result) || FAILED(Swizzler.Reset()) || !copy.GrowthQueue || !copy.SpreadQueue ||
                copy.GrowthTimer.Value() != 27 || copy.SpreadTimer.Value() != 91 ||
                copy.GrowthCount != capacity - 1 || copy.GrowthQueue->Count() != 3 ||
                copy.SpreadQueue->Count() != 1 || copy.SpreadState[Map_Cell_Index(Cell(8, 10))]) return false;
            for (int i = 0; i < 3; ++i) {
                const auto &task = copy.GrowthQueue->Heap_Entry(i);
                if (task.Element != source.GrowthQueue->Heap_Entry(i).Element ||
                    task.Score != source.GrowthQueue->Heap_Entry(i).Score ||
                    !copy.GrowthState[Map_Cell_Index(task.Element)]) return false;
            }
            return true;
        });
    Map.PlayRect = play;
}

static void TypeRetirement(HouseClass &owner) {
    BuildingTypeClass base("RG_RECEIVER");
    CommonSyncChecks::Site receiver(base, owner);
    UnitClass tank, passenger;
    CellClass tile;
    const int length = Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto *saved = length ? Map.Array[0] : nullptr;
    Map.Array[0] = &tile;
    const int selected = CurrentObject.Count();
    auto *follow = Map.Object_To_Follow();
    auto *pending = Map.PendingObjectPtr;
    auto *copy = Map.CurrentBuildingCopy;
    auto *copyType = Map.CurrentBuildingTypeCopy;
    const auto copyOwner = Map.CurrentBuildingOwnerArrayIndexCopy;
    const auto space = owner.StorageSpace, supply = owner.StorageSupply;
    const auto capacity = owner.Capacity;
    const auto stock = owner.Tiberium;
    auto link = [&](BuildingClass *site, bool select) {
        Map.Set_To_Follow(site);
        Map.PendingObjectPtr = Map.CurrentBuildingCopy = site;
        Map.CurrentBuildingTypeCopy = site->Class;
        if (select) site->IsSelected = CurrentObject.Add(site);
        site->Storage.Increase_Amount(1, 0);
        AresIncome::Register(owner, *site);
        Check(owner.StorageSpace == site && owner.StorageSupply == site,
            "partly filled building is on both storage lists");
    };
    auto checkReleased = [&] {
        Check(!Map.Object_To_Follow() && !Map.PendingObjectPtr && !Map.CurrentBuildingCopy &&
            !Map.CurrentBuildingTypeCopy && CurrentObject.Count() == selected,
            "building destruction clears selection, follow and placement references");
        Check(owner.StorageSpace == space && owner.StorageSupply == supply && owner.Capacity == capacity &&
            owner.Tiberium.Get_Amount(0) == stock.Get_Amount(0),
            "building destruction unlinks both storage lists and balances house stock");
        if (CurrentObject.Count() > selected) CurrentObject.Delete_Index(selected);
        owner.StorageSpace = space;
        owner.StorageSupply = supply;
        owner.Capacity = capacity;
        owner.Tiberium = stock;
    };
    const int init = ScenarioInit;
    ScenarioInit = 0;
    {
        // An inactive, still-placed building can be deleted after other cell
        // occupants. The cell array is going away, but live links must retire.
        using Disposal = YR::Common::Engine::MapDisposal;
        const bool active = GameActive;
        GameActive = false;
        BuildingTypeClass type("RG_DISPOSAL");
        type.IsFootprint = true;
        auto *site = new BuildingClass(&type, &owner);
        site->Position = Coord(128, 128, 0);
        site->IsInLimbo = false;
        site->IsDown = true;
        tile.Flag.Occupy.Building = true;
        receiver.ArchivedTarget = site;
        const int id = site->Fetch_ID();
        if (site->CountedAsOwned) owner.Tracking_Remove(site);
        {
            const Disposal disposal;
            ++ScenarioInit; // Delete_All_Objects suppresses live base-area updates.
            delete site;
            --ScenarioInit;
            Check(tile.Flag.Occupy.Building && !receiver.ArchivedTarget && !TargetTracker[id],
                "whole-map disposal retires a placed building without updating discarded cells");
        }
        Check(!Disposal::Active(), "ordinary building removal resumes after whole-map disposal");
        tile.Flag.Occupy.Building = false;
        GameActive = active;
    }
    for (bool retireType : {false, true}) {
        auto type = std::make_unique<BuildingTypeClass>("RG_RETIRING");
        type->Capacity = 4;
        auto *site = new BuildingClass(type.get(), &owner);
        // A sale or scripted removal can destroy a still healthy building.
        site->IsActive = true;
        site->Strength = 100;
        tank.BunkerLinkedItem = site;
        site->BunkerLinkedItem = &tank;
        passenger.Transporter = site;
        passenger.IsInTransport = passenger.InOpenToppedTransport = true;
        // Limbo can send a full detach while the host is still alive.
        ObjectLinks::Dispatch(site, true);
        Check(tank.BunkerLinkedItem == site && passenger.Transporter == site &&
            passenger.IsInTransport && passenger.InOpenToppedTransport,
            "non-destructive detach keeps active bunker and carrier associations");
        receiver.ArchivedTarget = site;
        receiver.RadioLinks[0] = site;
        receiver.Overpowerers.Add(site);
        receiver.Overpowerers.Add(&tank);
        receiver.Overpowerers.Add(site);
        link(site, retireType);
        if (retireType) {
            site->Position = Coord(128, 128, 0);
            tank.MegaTarget = site;
            type->BombSight = 1;
            site->IsInLimbo = false;
            BombListInstance.AddDetector(site);
        }
        const int id = site->Fetch_ID();
        if (!GameActive && site->CountedAsOwned) owner.Tracking_Remove(site);
        if (retireType) {
            type.reset();
            Check(BombListInstance.Detectors.ID(site) < 0,
                "building type retirement unregisters its visibility provider before deletion");
            BombListInstance.RemoveDetector(site);
        }
        const bool detached = !retireType || !site->Class;
        delete site;
        checkReleased();
        if (retireType) {
            Check(!tank.MegaTarget && tank.MegaDestination == &tile,
                "route keeps the last cell after the target building loses its type");
            tank.MegaDestination = nullptr;
        }
        Check(detached && !TargetTracker[id] && !receiver.ArchivedTarget && !receiver.RadioLinks[0],
            retireType ? "type-first destruction still invalidates archive and dock" :
                "ordinary building destruction invalidates archive and dock");
        Check(!tank.BunkerLinkedItem, "building destruction releases the tank's bunker link");
        Check(!passenger.Transporter && !passenger.IsInTransport && !passenger.InOpenToppedTransport,
            "building destruction clears a pending passenger's carrier and transport state");
        Check(receiver.Overpowerers.Count() == 1 && receiver.Overpowerers[0] == &tank,
            "building destruction removes all duplicate power links without disturbing other providers");
        receiver.Overpowerers.Clear();
        tank.BunkerLinkedItem = nullptr;
        passenger.Transporter = nullptr;
        receiver.ArchivedTarget = nullptr;
        receiver.RadioLinks[0] = nullptr;
    }
    base.Capacity = 4;
    base.Prism.Roles = AresPrism::Forward;
    auto *failed = new BuildingClass(&base, &owner);
    base.BombSight = 1;
    BombListInstance.AddDetector(failed);
    failed->IsActive = true;
    failed->IsInLimbo = false;
    link(failed, true);
    AresPrism::Connect(*failed, receiver);
    const int key = failed->Fetch_ID();
    BuildingIndex::Synchronize(failed);
    Check(BuildingIndex::Forwarders().contains(key) && receiver.Prism.First == failed,
        "in-place restore starts with a registered prism sender");
    receiver.ArchivedTarget = failed;
    receiver.RadioLinks[0] = failed;
    if (!GameActive && failed->CountedAsOwned) owner.Tracking_Remove(failed);
    auto *previousView = TacticalMap;
    {
        Tactical view;
        Check(view.Add_To_Selectables(failed, Point2D(0, 0)) &&
            view.Add_To_Selectables(&receiver, Point2D(1, 1)), "tactical view holds both building candidates");
        {
            StreamFixture empty;
            SwizzleLoadScope scope;
            Check(FAILED(failed->Load(&empty)), "in-place restore rejects an empty building image");
            Check(BombListInstance.Detectors.ID(failed) < 0,
                "failed building replacement drops the original visibility provider");
            BombListInstance.RemoveDetector(failed);
        }
        delete failed;
        Check(!view.Selectable_Object(0) && view.Selectable_Object(1) == &receiver,
            "failed building restore removes only its own tactical selection candidate");
        view.Detach(&receiver, true);
    }
    TacticalMap = previousView;
    checkReleased();
    Check(!BuildingIndex::Forwarders().contains(key) && !receiver.Prism.First,
        "failed in-place restore releases the forwarder index and prism chain");
    Check(!receiver.ArchivedTarget && !receiver.RadioLinks[0],
        "failed in-place building restore still retires pre-existing references");
    receiver.ArchivedTarget = nullptr;
    receiver.RadioLinks[0] = nullptr;
    Map.Set_To_Follow(follow);
    Map.PendingObjectPtr = pending;
    Map.CurrentBuildingCopy = copy;
    Map.CurrentBuildingTypeCopy = copyType;
    Map.CurrentBuildingOwnerArrayIndexCopy = copyOwner;
    Map.Array[0] = saved;
    if (!length) Map.Array.Resize(0);
    ScenarioInit = init;
}

template<class Manager, class Node, class Target>
static void ManagerNodes(const char *name, DynamicVectorClass<Node *> Manager::*list, Target *Node::*link) {
    Manager source;
    std::conditional_t<std::is_same_v<Target, TechnoClass>, UnitClass, Target> child;
    for (int n = 0; n < 2; ++n) {
        auto *node = new Node{};
        node->*link = &child;
        (source.*list).Add(node);
    }
    EachField(name, [&](IStream *stream) { return source.Save(stream, FALSE); },
        [&](IStream *stream, bool complete) {
            Manager copy;
            SwizzleLoadScope scope;
            const auto result = copy.Load(stream);
            auto &nodes = copy.*list;
            if (!complete) return FAILED(result) && !nodes.Count() && !copy.Owner;
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&child), &child);
            return SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) && nodes.Count() == 2 &&
                nodes[0] != (source.*list)[0] && nodes[0]->*link == &child && nodes[1]->*link == &child;
        });
}

static void UnownedRecords() {
    // Run before any test worlds are constructed. Never delete fixture-owned objects.
    auto empty = [] { return !AnimPtrTracker.Count() && !Actions.Count() && !Events.Count() && !WaypointPaths.Count() &&
        !SuperWeapons.Count() && !SlaveManagers.Count(); };
    if (!empty()) {
        Check(false, "orphan cleanup requires empty startup registries");
        return;
    }
    new TActionClass;
    new TEventClass;
    new WaypointPathClass;
    auto *super = new SuperClass;
    // No fixed-up animation exists, as in a failed in-place load.
    ObjectLinks::RestoreAnimationWatch(super, true);
    new SlaveManagerClass;
    Check(Actions.Count() == 1 && Events.Count() == 1 && WaypointPaths.Count() == 1 &&
        SuperWeapons.Count() == 1 && SlaveManagers.Count() == 1 && ObjectLinks::Unresolved(super) && !AnimPtrTracker.Count(),
        "unresolved records exist before owner fixups");
    NativeSave::DiscardWorldRecords(NativeSave::RestoreOwnership::Pending, [&] {
        Check(empty(), "E12 a rejected fixup discards unowned records before map disposal");
    });
    Check(empty(), "failed world releases unowned triggers, paths, supers and slave managers");
    NativeSave::DiscardUnownedRecords();
    Check(empty(), "repeated cleanup leaves no unowned records");

    // A later refusal leaves each restored link live. Exercise the engine
    // destructors in their actual order, without initializing graphics.
    const bool wasActive = GameActive;
    GameActive = false;
    HouseTypeClass faction("ROLLBACK");
    auto* house = new HouseClass(&faction);
    auto* trigger = new TriggerTypeClass("ROLLBACK_TR");
    trigger->FirstAction = new TActionClass;
    trigger->FirstEvent = new TEventClass;
    house->Paths[0] = new WaypointPathClass;
    auto* power = new SuperClass;
    power->House = house;
    house->SuperWeapon.Add(power);
    auto* carrier = new UnitClass;
    auto* manager = new SlaveManagerClass;
    carrier->SlaveManager = manager;
    manager->Owner = carrier;
    // Stand in for a slot whose prior occupant was already retired. No
    // manager is allowed to write a release into the replacement worker.
    UnitClass other;
    InfantryClass replacement;
    replacement.SlaveOwner = &other;
    auto* slot = new SlaveManagerClass::SlaveControl{};
    slot->Slave = &replacement;
    slot->State = 0;
    manager->SlaveCount = 1;
    manager->SlaveNodes.Add(slot);
    new TActionClass;
    new TEventClass;
    new WaypointPathClass;
    new SuperClass;
    new SlaveManagerClass;
    NativeSave::DiscardWorldRecords(NativeSave::RestoreOwnership::Linked, [&] {
        YR::Common::Engine::MapDisposal disposal;
        Check(Actions.Count() == 2 && Events.Count() == 2 && WaypointPaths.Count() == 2 &&
            SuperWeapons.ID(power) >= 0 && SlaveManagers.ID(manager) >= 0,
            "E12 linked owners retain their live children when a module rejects activation");
        delete carrier;
        delete house;
        delete trigger;
        Check(Actions.Count() == 1 && Events.Count() == 1 && WaypointPaths.Count() == 1 &&
            SuperWeapons.Count() == 1 && SlaveManagers.Count() == 1 && replacement.SlaveOwner == &other,
            "E12 inactive world disposal releases only owned records without gameplay writes");
    });
    replacement.SlaveOwner = nullptr;
    Check(empty(), "E12 linked rollback drains remaining orphan records after their owners");
    GameActive = wasActive;
}

static void RestoreRegistries() {
    HouseClass house;
    FactoryClass queue;
    CLSID houseID{}, factoryID{};
    StreamFixture houseImage, factoryImage, cut;
    if (FAILED(house.GetClassID(&houseID)) || FAILED(queue.GetClassID(&factoryID)) ||
        FAILED(OleSaveToStream(&house, &houseImage)) || FAILED(OleSaveToStream(&queue, &factoryImage)) ||
        FAILED(OleSaveToStream(&queue, &cut)) || !TrimOneByte(cut)) {
        Check(false, "prepare house and factory OLE images");
        return;
    }
    RegisteredFactory<HouseClass> houses(houseID);
    RegisteredFactory<FactoryClass> factories(factoryID);
    if (!houses.cookie || !factories.cookie) {
        Check(false, "register house and factory OLE classes");
        return;
    }
    const int owners = Houses.Count(), queues = Factories.Count();
    {
        SwizzleLoadScope scope;
        Check(ReadOLE(houseImage) && ReadOLE(factoryImage) && !ReadOLE(cut),
            "short factory record follows a complete house and factory");
    }
    Check(Houses.Count() == owners && Factories.Count() == queues,
        "aborted OLE batch releases the house and both complete and incomplete factory allocations");
    if (Factories.Count() != queues || Houses.Count() != owners) return;
    {
        SwizzleLoadScope scope;
        Check(ReadOLE(houseImage) && ReadOLE(factoryImage) && SUCCEEDED(Swizzler.Reset()) &&
            Houses.Count() == owners + 1 && Factories.Count() == queues + 1,
            "house and factory retry transfers ownership exactly once");
    }
    if (Factories.Count() > queues) delete Factories[queues];
    if (Houses.Count() > owners) delete Houses[owners];
}

static void FailedScenarioLists() {
    // Unresolved slots are already null, but their counts are still visible.
    auto &layer = Map.Layer[LAYER_GROUND];
    Check(!CurrentObject.Count() && !Logic.Count() && !layer.Count() && !LogicTags.Count() &&
        !MapTags.Count() && !ShowTimers.Count(), "restore begins with empty scenario reference lists");
    CurrentObject.Add(nullptr);
    Logic.Add(nullptr);
    layer.Add(nullptr);
    LogicTags.Add(nullptr);
    MapTags.Add(nullptr);
    ShowTimers.Add(nullptr);
    NativeSave::DiscardScenarioReferences();
    Check(!CurrentObject.Count() && !Logic.Count() && !layer.Count() && !LogicTags.Count() &&
        !MapTags.Count() && !ShowTimers.Count(), "abort removes unresolved slots from scenario lists and layers");
    NativeSave::DiscardScenarioReferences();
    Check(!CurrentObject.Count() && !Logic.Count() && !layer.Count() && !LogicTags.Count() &&
        !MapTags.Count() && !ShowTimers.Count(), "repeated reference cleanup remains empty");
}

static void FactoryRestore(HouseClass &owner) {
    // Use the registered COM class, including the default construction and
    // release paths skipped by in-place Load tests.
    CLSID clsid{};
    StreamFixture full, truncated;
    BuildingTypeClass type("RG_COM");
    int id;
    SwizzleID savedSite;
    {
        CommonSyncChecks::Site source(type, owner), second(type, owner);
        id = source.Fetch_ID();
        savedSite = reinterpret_cast<SwizzleID>(&source);
        if (FAILED(source.GetClassID(&clsid)) || FAILED(OleSaveToStream(&source, &full)) ||
            FAILED(OleSaveToStream(&second, &truncated)) || !TrimOneByte(truncated)) {
            Check(false, "prepare OLE building records");
            return;
        }
    }
    RegisteredFactory<BuildingClass> factory(clsid);
    Check(factory.cookie != 0, "register native building factory for restore");
    if (!factory.cookie) return;
    auto counts = [] { return std::array{Objects.Count(), Buildings.Count(), Technos.Count(), TargetTracker.Count()}; };
    const auto baseline = counts();
    enum class Failure { Truncated, MissingType, WrongOwner, WrongPlayer, NullPlayer };
    for (auto failure : {Failure::Truncated, Failure::MissingType, Failure::WrongOwner,
                         Failure::WrongPlayer, Failure::NullPlayer}) {
        {
            YR::Common::Engine::Transition load(YR::Common::Phase::Loading);
            Check(load.Begin(GAME_NORMAL), "begin OLE restore after previous cleanup");
            {
                SwizzleLoadScope scope;
                const bool ok = ReadOLE(full);
                Swizzler.Announce(reinterpret_cast<SwizzleID>(&owner), &owner,
                    failure == Failure::WrongOwner ? RTTI_BUILDING : owner.Fetch_RTTI());
                if (failure == Failure::Truncated) {
                    Check(ok && !ReadOLE(truncated), "short OLE record aborts after a complete building");
                } else if (failure == Failure::MissingType) {
                    Check(ok && FAILED(Swizzler.Reset()), "unresolved OLE building type aborts restore");
                } else if (failure == Failure::WrongOwner) {
                    Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
                    Check(ok && Swizzler.Reset() == DISP_E_TYPEMISMATCH,
                        "wrong owner type aborts restore before the building enters the world");
                } else {
                    Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
                    auto *bad = failure == Failure::WrongPlayer ? &type : nullptr;
                    StreamFixture root;
                    const bool ready = SUCCEEDED(Write_Exact(&root, &bad, sizeof(bad))) &&
                        SUCCEEDED(root.Seek({}, STREAM_SEEK_SET, nullptr));
                    const auto result = NativeSave::ReadSwizzledReference(&root, PlayerPtr, RTTI_HOUSE,
                        NativeSave::Presence::Required);
                    if (bad) {
                        Check(ready && ok && SUCCEEDED(result) && Swizzler.Reset() == DISP_E_TYPEMISMATCH &&
                            !PlayerPtr, "wrong player type rejects the entire pending OLE restore");
                    } else {
                        Check(ready && ok && result == STG_E_INVALIDHEADER,
                            "missing required player rejects the pending OLE restore");
                    }
                }
            }
            NativeSave::DiscardScenarioReferences();
        }
        Check(counts() == baseline && !TargetTracker[id] && YR::Common::Scenario().phase == YR::Common::Phase::Idle,
            "aborted OLE restore releases every staged building before retry");
    }
    {
        SwizzleLoadScope scope;
        auto *pending = reinterpret_cast<BuildingClass *>(savedSite);
        const bool read = ReadOLE(full);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&owner), &owner);
        Swizzle_Pointer(&pending);
        // A matching category alone does not establish registry membership.
        int missing = 0;
        PlayerPtr = reinterpret_cast<HouseClass *>(&missing);
        NativeSave::RequestReference(PlayerPtr, RTTI_HOUSE);
        Swizzler.Announce(reinterpret_cast<SwizzleID>(&missing), &missing, RTTI_HOUSE);
        const bool rejected = Swizzler.ResolveChecked(NativeSave::ValidateScenarioRoots) == STG_E_INVALIDHEADER;
        NativeSave::DiscardScenarioReferences();
        Check(read && rejected && !PlayerPtr && !pending && counts() == baseline && !TargetTracker[id],
            "late root rejection rolls back resolved slots and the staged OLE building");
        if (auto *copy = dynamic_cast<BuildingClass *>(TargetTracker[id])) {
            copy->IsInLimbo = true;
            copy->IsDown = copy->CountedAsOwned = false;
            delete copy;
        }
    }
    {
        SwizzleLoadScope scope;
        const int serial = Scen->UniqueID;
        const auto sequence = TargetTracker.PowerSequence();
        const auto rng = Scen->RandomNumber.Diagnostic_State_Hash();
        const bool loaded = ReadOLE(full);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&owner), &owner);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type);
        const bool resolved = loaded && SUCCEEDED(Swizzler.Reset());
        auto *copy = resolved ? dynamic_cast<BuildingClass *>(TargetTracker[id]) : nullptr;
        Check(copy && copy->Class == &type && copy->House == &owner && Scen->UniqueID == serial &&
            Scen->RandomNumber.Diagnostic_State_Hash() == rng && TargetTracker.PowerSequence() == sequence + 1,
            "OLE restore registers only the saved building without consuming an ID or random number");
        if (copy) {
            copy->IsInLimbo = true;
            copy->IsDown = false;
            copy->CountedAsOwned = false;
            delete copy;
        }
        Check(counts() == baseline, "successful OLE retry leaves no duplicate registration");
    }
}

static void LauncherRestore() {
    BulletTypeClass shell("RG_RETURN");
    WarheadTypeClass impact("RG_IMPACT");
    UnitClass launcher, rebound;
    launcher.IsInLimbo=rebound.IsInLimbo=true;
    BulletClass shot;
    shot.Construct(&shell,nullptr,&launcher,10,&impact,40,false);
    shot.ReturnMode=7;
    TargetTracker.Remove_Index(shot.Fetch_ID());
    EachField("N166 in-flight launcher rejects truncated records and relocates only its own shooter",
        [&](IStream* out) { return shot.Save(out,FALSE); },
        [&](IStream* in,bool complete) {
            BulletClass copy;
            SwizzleLoadScope scope;
            const auto result=copy.Load(in);
            if (!complete) {
                Swizzler.Discard();
                return FAILED(result);
            }
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&shell),&shell);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&impact),&impact);
            Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&launcher),&rebound);
            return SUCCEEDED(result) && SUCCEEDED(Swizzler.Reset()) && copy.ReturnMode==7 &&
                copy.Firing_Unit()==&rebound && copy.Class==&shell;
        });
    StreamFixture invalid;
    BulletClass copy;
    SwizzleLoadScope scope;
    shot.ReturnMode=2;
    Check(SUCCEEDED(shot.Save(&invalid,FALSE)) && SUCCEEDED(invalid.Seek({},STREAM_SEEK_SET,nullptr)) &&
        FAILED(copy.Load(&invalid)) && !copy.ReturnMode && FAILED(Swizzler.Reset()),
        "N166 bad return flag fails the entire restore");
}
static void Mobile(HouseClass &owner) {
    const auto init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ManagerNodes("spawn manager rejects truncated nodes, frees partial records and retries",
        &SpawnManagerClass::SpawnedNodes, &SpawnManagerClass::SpawnControl::Unit);
    ManagerNodes("slave manager rejects truncated nodes, frees partial records and retries",
        &SlaveManagerClass::SlaveNodes, &SlaveManagerClass::SlaveControl::Slave);
    ManagerNodes("capture manager rejects truncated links and restores independent control nodes",
        &CaptureManagerClass::ControlNodes, &ControlNode::Unit);
    FailedScenarioLists();
    RestoreRegistries();
    FactoryRestore(owner);
    LauncherRestore();
    {
        RegisteredFactory<DriveLocomotionClass> drive(CLSID_DriveLocomotion);
        Check(drive.cookie != 0, "register in-process native drive for restore fixture");
        if (drive.cookie) {
            MobileFields<UnitClass>("vehicle routes and drive discard each truncated field then restore");
            MobileFields<InfantryClass>("infantry routes and drive discard each truncated field then restore");
            MobileFields<AircraftClass>("aircraft routes and drive discard each truncated field then restore");
        }
    }
    if (SUCCEEDED(init)) CoUninitialize();
}
}

// Persist actual engine objects. Leave the world and UI outside this fixture.
static void CheckCommonRestore(HouseClass& other) {
    using namespace YR::Common;
    static YR::ECS::ShieldTimers<false> shieldTimers;
    using ShieldBinding = YR::ECS::Lifetime<shieldTimers>;
    namespace Index = YR::Common::House::Index;
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) {
        Check(false, "create native graph stream");
        return;
    }
    auto* const player = PlayerPtr;
    auto* const gas = GasSystem;
    const auto random = Scen->RandomNumber;
    RestoreFailures::Counter();
    RestoreFailures::HouseState();
    RestoreFailures::PathGraph();
    RestoreFailures::TechnoOrder();
    RestoreFailures::Factory(other);
    RestoreFailures::Building(other);
    RestoreFailures::Mobile(other);
    RestoreFailures::ScenarioRandom();
    RestoreFailures::ScheduledLists();
    RestoreFailures::RadarRestore();
    RestoreFailures::VeinSchedule();
    RestoreFailures::OreSchedule();
    RestoreFailures::TypeRetirement(other);
    HouseTypeClass country("RG_COUNTRY");
    TagTypeClass label("RG_SIGNAL");
    BuildingTypeClass type("RG_PLANT"), upgrade("RG_UP");
    type.MaxStrength = 100;
    type.ToBuild = RTTI_UNITTYPE;
    HouseClass rival;
    rival.Class = &country;
    WarheadTypeClass effect("RG_FX");
    effect.Effect.Duration = 2;
    type.DistributedFire = true;
    CommonSyncChecks::Site first(type, rival), second(type, rival);
    first.Strength = second.Strength = 100;
    first.IsActive = second.IsActive = true;
    auto checksum = [](const BuildingClass& site) {
        CRCEngine crc;
        site.Compute_CRC(crc);
        return crc();
    };
    {
        const auto clean=checksum(first);
        first.SpawnSlot=11;
        const auto timer=checksum(first);
        first.SpawnMask=1ull<<63;
        const auto high=checksum(first);
        first.SpawnMask=1;
        const auto low=checksum(first);
        first.SquadHead=second.Fetch_ID();
        Check(clean!=timer && timer!=high && high!=low && low!=checksum(first),
            "gift timer, high and low roster bits and member ID affect simulation CRC");
        first.SquadHead=first.SpawnSlot=-1;
        first.SpawnMask=0;
    }
    auto replay = [&](BuildingClass& site) {
        const int frame = Frame;
        std::array<std::pair<int, unsigned>, 4> trace{};
        site.IsOn = true;
        site.CurrentTargets.Add(&first);
        site.CurrentTargetThreatValues.Add(47);
        site.CurrentTargets.Add(&second);
        site.CurrentTargetThreatValues.Add(31);
        for (int i = 0; i < 4; ++i) {
            ++Frame;
            if (i == 2) site.AttackedTargets.Reset_Active();
            site.Distribute_Fire();
            auto *target = site.TarCom;
            Check(target == (i % 2 ? &second : &first), "distributed fire chooses highest untried threat");
            if (target) site.AttackedTargets.Add(target);
            site.Effects.Tick(site);
            trace[i] = {target ? target->Fetch_ID() : -1, checksum(site)};
        }
        Frame = frame;
        return trace;
    };
    decltype(replay(first)) continuous{};
    unsigned initialCRC = 0;
    TechnoRef before;
    bool saved;
    {
        Engine::Transition start(Phase::Initializing);
        start.Begin(GAME_NORMAL);
        start.Commit();
        HouseClass source;
        source.Class = &country;
        TagClass marker(&label);
        source.HouseTags.Add(&marker);
        source.Credits = 731;
        source.DidRepair = true;
        source.RepairTimer = 37;
        source.ScoutNodes.Add(ScoutStruct(&source));
        source.ScoutNodes.Add(ScoutStruct(&other));
        source.ScoutNodes[0].IsScouted = true;
        CommonSyncChecks::Site building(type, source);
        building.Attach_Tag(&marker);
        building.Strength = 67;
        // This host has no provider. An empty binding is valid, but the
        // following opaque six-clock image is deliberately *invalid*. It
        // probes relocation and the ECS shadow index only. It must never
        // qualify as a successful native shield load.
        Check(!GameExtensions::Shield::HasCatalog() && GameExtensions::Shield::Restore(building),
            "unbound factory is valid in a provider-free host");
        building.ShieldProfile = 42;
        building.ShieldData.HP = 13;
        auto& clocks=building.ShieldData.Timers;
        clocks.SelfHealing.Start(45);
        clocks.Respawn.Start(29);
        clocks.Respawn.Pause();
        clocks.SelfHealing_WHModifier.Start(30);
        clocks.Respawn_WHModifier.Start(31);
        clocks.SelfHealing_CombatRestart.Start(32);
        clocks.Respawn_CombatRestart.Start(33);
        Check(!GameExtensions::Shield::Restore(building),
            "raw projection fixture has no registered shield identity and must fail shield validation");
        building.ArchivedTarget = &building;
        building.IsActive = true;
        building.IsOn = false;
        building.UpgradeLevel = 1;
        building.Upgrades[0] = &upgrade;
        building.CurrentTargets.Add(&building);
        building.CurrentTargetThreatValues.Add(23);
        building.AttackedTargets.Add(&building);
        building.Effects.Apply(building, effect);
        initialCRC = checksum(building);
        source.Buildings.Add(&building);
        before = Reference(building);
        auto* root = &source;
        saved = before.generation && SUCCEEDED(Write_Exact(stream, &root, sizeof(root))) &&
            SUCCEEDED(source.Save(stream, FALSE)) && SUCCEEDED(building.Save(stream, FALSE)) &&
            SUCCEEDED(marker.Save(stream, FALSE));
        continuous = replay(building);
        source.HouseTags.Clear();
        building.Attach_Tag(nullptr);
        source.Buildings.Delete(&building);
        building.Upgrades[0] = nullptr;
        building.UpgradeLevel = 0;
    }
    Check(saved, "save native graph with two scout references and an upgraded factory");
    enum class Fixture { MissingScout, MissingUpgrade, WrongUpgrade, WrongClass, Conflict, Complete };
    auto restore = [&](Fixture fixture) {
        const bool complete = fixture == Fixture::Complete;
        Engine::Transition load(Phase::Loading);
        load.Begin(GAME_NORMAL);
        SwizzleLoadScope scope;
        // Heap destinations cannot reuse the source objects' stack addresses.
        auto marker = std::make_unique<TagClass>(&label);
        auto house = std::make_unique<HouseClass>();
        auto image = std::make_unique<unsigned char[]>(sizeof(BuildingClass));
        auto* site = new (image.get()) BuildingClass(NoInitClass());
        ObjectLinks::Register(site);
        // This relocation fixture bypasses CreateLoadTarget's ordinary
        // constructor. Mirror its roster slot, removed by the destructor.
        Check(Technos.Add(site), "register native load destination in the techno roster");
        GasSystem = nullptr;
        const bool read = SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(NativeSave::ReadSwizzledReference(stream, PlayerPtr, RTTI_HOUSE, NativeSave::Presence::Required)) &&
            SUCCEEDED(house->Load(stream)) && SUCCEEDED(site->Load(stream)) && SUCCEEDED(marker->Load(stream));
        const bool slots = read && house->HouseTags.Count() == 1 &&
            house->ScoutNodes.Count() == 2 && house->Buildings.Count() == 1 &&
            site->CurrentTargets.Count() == 1 && site->CurrentTargetThreatValues.Count() == 1 &&
            site->AttackedTargets.Count() == 1;
        Check(slots && !PlayerPtr && !site->Tag && !house->HouseTags[0] && !marker->Class &&
            !house->ScoutNodes[0].House && !house->ScoutNodes[1].House &&
            !site->CurrentTargets[0] && !site->AttackedTargets[0] &&
            !house->Buildings[0] && !site->House && !site->ArchivedTarget && !site->Class && !site->Upgrades[0] &&
            !Reference(*site).generation, "native graph holds all references until swizzle");
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&country), &country);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&label), &label);
        Swizzler.Announce(reinterpret_cast<SwizzleID>(&type), &type,
            fixture == Fixture::WrongClass ? RTTI_UNITTYPE : type.Fetch_RTTI());
        if (read) site->Effects.Tick(*site); // Unresolved definition must never be dereferenced.
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&effect), &effect);
        const auto upgradeId = reinterpret_cast<SwizzleID>(&upgrade);
        if (fixture == Fixture::WrongUpgrade) Swizzle_Here_I_Am(upgradeId, &country);
        else if (fixture != Fixture::MissingUpgrade) Swizzle_Here_I_Am(upgradeId, &upgrade);
        if (fixture == Fixture::Conflict) Swizzle_Here_I_Am(upgradeId, &type);
        if (fixture != Fixture::MissingScout) Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&other), &rival);
        const auto status = Swizzler.Reset();
        const auto expected = complete ? S_OK : fixture == Fixture::Conflict ? E_INVALIDARG :
            fixture == Fixture::WrongUpgrade || fixture == Fixture::WrongClass ? DISP_E_TYPEMISMATCH :
            HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        Check(read && status == expected, "native graph distinguishes missing, wrong and conflicting mappings");
        if (complete && slots && SUCCEEDED(status) && NativeSave::ValidateScenarioRoots()) {
            Check(!GameExtensions::Shield::Restore(*site),
                "successful swizzle does not make the malformed shield acceptable for native restore");
            site->Effects.Tick(*site);
            Check(site->Effects.Query(effect).remaining == 2 && site->CurrentTargets[0] == site &&
                site->AttackedTargets[0] == site && site->CurrentTargetThreatValues[0] == 23 &&
                !site->Upgrades[1] && checksum(*site) == initialCRC,
                "relocated target lists, nullable slots, frozen effects and CRC match before commit");
            Check(!Index::NextFactory(*house, RTTI_UNITTYPE, false, 0).site &&
                !Index::Upgrade(*house, upgrade.HeapID), "native graph starts without derived indexes");
            NativeSave::RebuildScenarioIndexes();
            Check(!ShieldBinding::Active() && !shieldTimers.Size(),
                "shield index stays unpublished until references and native indexes are committed");
            // Commit the isolated graph to exercise its observers. This
            // fixture does not enter the native world loader or run shield AI.
            load.Commit();
            GameExtensions::Modules::RebuildRestoredRadar();
            const auto* restoredDue = shieldTimers.Get(Reference(*site));
            Check(ShieldBinding::Active() && !shieldTimers.Get(before) && restoredDue &&
                *restoredDue == Frame + 45 && site->ShieldData.HP == 13 && site->ShieldProfile == 42 &&
                !site->ShieldData.Timers.Respawn.IsTicking() && site->ShieldData.Timers.Respawn.GetTimeLeft()==29 &&
                site->ShieldData.Timers.SelfHealing.IsTicking() &&
                site->ShieldData.Timers.SelfHealing_WHModifier.IsTicking() &&
                site->ShieldData.Timers.Respawn_WHModifier.IsTicking() &&
                site->ShieldData.Timers.SelfHealing_CombatRestart.IsTicking() &&
                site->ShieldData.Timers.Respawn_CombatRestart.IsTicking() &&
                site->ShieldData.Timers.SelfHealing_WHModifier.GetTimeLeft()==30 &&
                site->ShieldData.Timers.Respawn_WHModifier.GetTimeLeft()==31 &&
                site->ShieldData.Timers.SelfHealing_CombatRestart.GetTimeLeft()==32 &&
                site->ShieldData.Timers.Respawn_CombatRestart.GetTimeLeft()==33,
                "ECS shadow deadline and all six raw timers relocate to the new graph generation");
            Check(!GameExtensions::Shield::Restore(*site),
                "publishing the shadow index cannot legitimize an unknown shield identity");
            const int savedFrame = Frame;
            const bool coolingDown = house->DidRepair && house->RepairTimer.Value() == 37;
            Frame = savedFrame + 36;
            const bool lastTick = house->RepairTimer.Value() == 1;
            Frame = savedFrame + 37;
            Check(coolingDown && lastTick && house->RepairTimer.Value() == 0,
                "restored AI repair cooldown expires on the original frame");
            Frame = savedFrame;
            Check(PlayerPtr == house.get() && house->Class == &country && house->Credits == 731 &&
                house->ScoutNodes[0].House == house.get() && house->ScoutNodes[0].IsScouted &&
                house->ScoutNodes[1].House == &rival && !house->ScoutNodes[1].IsScouted,
                "restore graph relocates player and independent scout references");
            Check(site->House == house.get() && house->Buildings[0] == site && site->Class == &type &&
                site->Strength == 67 && !site->IsOn && site->Upgrades[0] == &upgrade &&
                Index::NextFactory(*house, RTTI_UNITTYPE, false, 0).site == site &&
                Index::Upgrade(*house, upgrade.HeapID), "restore graph rebuilds factory and upgrade indexes");
            const auto after = Reference(*site);
            Check(before.id == after.id && Resolve(before).status == LookupStatus::Expired &&
                Resolve(after).object == site, "restore graph invalidates same-ID references across loads");
            Check(replay(*site) == continuous && !site->Effects.Query(effect).stacks,
                "each post-load distributed selection and CRC matches uninterrupted play");
            const bool sameTag = marker->Class == &label && marker->AttachCount == 1 &&
                site->Tag == marker.get() && house->HouseTags[0] == marker.get();
            Detach_This_From_All(marker.get(), true);
            Check(sameTag && !site->Tag && !house->HouseTags.Count() && !marker->AttachCount,
                "E12 restored house and factory detach from the relocated shared tag exactly once");
            const bool self = site->ArchivedTarget == site;
            ObjectLinks::Dispatch(site, true);
            Check(self && !site->ArchivedTarget, "restored receiver subscribes to relocated address");
            PlayerPtr = nullptr;
        } else {
            Check(slots && !PlayerPtr && !site->Tag && !house->HouseTags[0] && !marker->Class &&
                !site->House && !site->Class && !site->Upgrades[0] && !site->CurrentTargets[0] &&
                !house->Buildings[0] && !Index::Upgrade(*house, upgrade.HeapID),
                "failed relocation publishes neither roots, target slots nor derived indexes");
            NativeSave::DiscardScenarioReferences();
            Check(!complete && !PlayerPtr && !GasSystem, "native graph failure discards roots");
        }
        house->HouseTags.Clear(); // Marker lifetime belongs to the fixture.
        // No world placement took place. Failed loads must be destructible as-is.
        house->Buildings.Clear();
        if (SUCCEEDED(status)) {
            site->IsInLimbo = true;
            site->IsDown = false;
            site->Upgrades[0] = nullptr;
            site->UpgradeLevel = 0;
        }
        site->~BuildingClass();
    };
    if (saved) {
        restore(Fixture::MissingScout);
        Check(ShieldBinding::Install(27), "install shield observer after rejected graph");
        restore(Fixture::MissingUpgrade);
        restore(Fixture::WrongUpgrade);
        restore(Fixture::WrongClass);
        restore(Fixture::Conflict);
        Check(Scenario().phase == Phase::Idle && !ShieldBinding::Active() && !shieldTimers.Size(),
            "native graph failure returns to idle without stale shield timers");
        restore(Fixture::Complete);
        Check(!shieldTimers.Size() && ShieldBinding::Uninstall(), "restored building retires its timer");
    }
    Engine::Retire();
    PlayerPtr = player;
    GasSystem = gas;
    Scen->RandomNumber = random;
    stream->Release();
}
