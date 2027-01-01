// SPDX-License-Identifier: GPL-3.0-or-later

#include "game/extensions/unit_spawn.h"
#include "game/extensions/hub_geometry.h"
#include "game/extensions/unit_parts.h"
#include "game/extensions/carrier_deck.h"
#include "game/extensions/observation_runtime.h"

// Exercise the native techno stream independently of a foot locomotor.
// The final NoInit follows the same success/failure boundary as LoadTechnoImage.
static void NativePartImageChecks()
{
    namespace Parts = GameExtensions::Units::Parts;
    namespace Deck = GameExtensions::Units::Deck;
    alignas(UnitClass) unsigned char storage[sizeof(UnitClass)]{};
    auto* unit = new (storage) UnitClass(NoInitClass());
    unit->ID = 70002;
    IStream *data=nullptr, *image=nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&data)) ||
        FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&image))) {
        if (data) data->Release();
        Check(false,"native part image streams");
        return;
    }
    auto stage=[&](const auto& record) {
        ULONG bytes{};
        return data->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && data->SetSize({})==S_OK &&
            data->Write(record,sizeof record,&bytes)==S_OK && bytes==sizeof record &&
            data->Seek({},STREAM_SEEK_SET,nullptr)==S_OK;
    };
    const int child[]={70001,63,0}, parent[]={-1,-1,1,70003,-1};
    const int selfParent[]={70002,0,0}, selfChild[]={-1,-1,1,70002,-1};
    const int repeated[]={-1,-1,2,70003,-1,70003,-1}, truncated[]={-1,-1,1,70003};
    const int plane[]={1,70004,0,0,-1,0}, selfPlane[]={1,70002,0,0,-1,0};
    // Obs::Save prefixes every record with the attached-effects stream version,
    // including contributor-only records with no attached layers.
    // One contributor is followed by seeded, the 64-bit sequence and innateBorn.
    const int hits[]={4,1048576,1,70005,70006,21,0,0,0,-1};
    const int shortHits[]={4,1048576,1,70005,70006,21,0,0,0};
    const int previousHits[]={3,1048576,1,70005,70006,21,0,0,0};
    const int futureHits[]={5,1048576,1,70005,70006,21,0,0,0};
    const int unversionedHits[]={1048576,1,70005,70006,21,0,0,0};
    Check(stage(shortHits) && GameExtensions::Obs::Load(*unit,data)==STG_E_INVALIDHEADER &&
        !unit->Observations,"native contributor rejects v4 missing the innate birth field");
    Check(stage(previousHits) && GameExtensions::Obs::Load(*unit,data)==STG_E_INVALIDHEADER &&
        !unit->Observations,"native contributor rejects the original v3 stream");
    Check(stage(futureHits) && GameExtensions::Obs::Load(*unit,data)==STG_E_INVALIDHEADER &&
        !unit->Observations,"native contributor rejects an unknown observation version");
    Check(stage(unversionedHits) && GameExtensions::Obs::Load(*unit,data)==STG_E_INVALIDHEADER &&
        !unit->Observations,"native contributor rejects an unversioned observation stream");
    auto badPart=[&](const auto& words,bool vehicle) {
        return stage(words) && Parts::Load(*unit,data,vehicle)==STG_E_INVALIDHEADER && !Parts::Word(*unit);
    };
    Check(badPart(child,false) && badPart(selfParent,true) && badPart(selfChild,true) &&
        badPart(repeated,true) && badPart(truncated,true),"native parts reject wrong type, both self-links, duplicates and truncation");
    Check(stage(plane) && Deck::Load(*unit,data,false)==STG_E_INVALIDHEADER &&
        stage(selfPlane) && Deck::Load(*unit,data,true)==STG_E_INVALIDHEADER && !Deck::Word(*unit),
        "native deck rejects wrong type and self-link");
    auto roundTrip=[&](const auto& relation,bool damage) {
        if (!stage(relation) || Parts::Load(*unit,data,true)!=S_OK ||
            !stage(plane) || Deck::Load(*unit,data,true)!=S_OK ||
            image->Seek({},STREAM_SEEK_SET,nullptr)!=S_OK || image->SetSize({})!=S_OK ||
            unit->TechnoClass::Save(image,FALSE)!=S_OK) return false;
        const auto parts=Parts::Word(*unit), deck=Deck::Word(*unit);
        Parts::Forget(*unit);
        Deck::DiscardLoad(*unit);
        if (damage) {
            ULARGE_INTEGER size{};
            if (image->Seek({},STREAM_SEEK_CUR,&size)!=S_OK || !size.QuadPart) return false;
            --size.QuadPart;
            if (image->SetSize(size)!=S_OK) return false;
        }
        LARGE_INTEGER pos{};
        pos.QuadPart=sizeof(SwizzleID)+(reinterpret_cast<unsigned char*>(static_cast<IRTTITypeInfo*>(unit))-storage);
        const void* empty=nullptr;
        ULONG n{};
        if (image->Seek(pos,STREAM_SEEK_SET,nullptr)!=S_OK ||
            image->Write(&empty,sizeof empty,&n)!=S_OK || n!=sizeof empty ||
            image->Seek({},STREAM_SEEK_SET,nullptr)!=S_OK) return false;
        Swizzler.Discard();
        const auto hr=unit->TechnoClass::Load(image);
        unit=new (storage) UnitClass(NoInitClass());
        const bool valid=damage ? FAILED(hr) && !Parts::Word(*unit) && !Deck::Word(*unit) && !unit->Observations :
            hr==S_OK && SUCCEEDED(Swizzler.Reset()) && unit->Fetch_ID()==70002 && unit->Fetch_RTTI()==RTTI_UNIT &&
            parts && parts==Parts::Word(*unit) && deck && deck==Deck::Word(*unit) && unit->Observations;
        Swizzler.Discard();
        Parts::Forget(*unit);
        Deck::DiscardLoad(*unit);
        return valid;
    };
    Check(stage(hits) && GameExtensions::Obs::Load(*unit,data)==S_OK &&
        roundTrip(parent,false),"native foreign image restores a positive child ID, deck and contributor");
    Check(roundTrip(child,true),"native truncated tail drops part, deck and observation indexes");
    Check(stage(hits) && GameExtensions::Obs::Load(*unit,data)==S_OK &&
        roundTrip(child,false),"native foreign image restores parent slot 63 and reuses aircraft ID after failure");
    // A second late failure must also drop the restored contributor index.
    Check(roundTrip(parent,true),"native part cleanup after second load");
    image->Release();
    data->Release();
}

static void PhobosLightSaveChecks()
{
    NativePartImageChecks();
    auto *building = new (new unsigned char[sizeof(BuildingClass)]{}) BuildingClass(NoInitClass());
    BuildingTypeClass type("PHOBOSLIGHTSAVE");
    // This fixture bypasses the normal constructor. Slot zero means a live
    // order, so use the same empty sentinel as a newly created building.
    building->PluginOrder = GameExtensions::UpgradeWork::fresh;
    building->PluginOrder.delay = 17;
    building->SiegeHit = building->SiegeReview = -1;
    building->Class = &type;
    building->IsOn = true;
    LightSourceClass original, restored;
    const int lights = LightSources.Count();
    // Loading a building precedes the type rebind. Exercise the sparse
    // first and last slots and cleanup after an incomplete stream.
    IStream* timers=nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&timers))) {
        namespace Units=GameExtensions::Units;
        const uint64_t expected[]={1ull|(1ull<<63),101,701};
        const int32_t expectedTotals[]={50,900};
        {
            ULONG count{};
            uint64_t readBack[3]{};
            timers->Write(expected,sizeof expected,&count);
            timers->Seek({},STREAM_SEEK_SET,nullptr);
            Check(SUCCEEDED(Units::LoadPatrol(*building,timers)),"patrol restores independent deadlines for first and last slots");
            timers->Seek({},STREAM_SEEK_SET,nullptr);
            Check(SUCCEEDED(Units::SavePatrol(*building,timers)) && SUCCEEDED(timers->Seek({},STREAM_SEEK_SET,nullptr)) &&
                timers->Read(readBack,sizeof readBack,&count)==S_OK && count==sizeof readBack &&
                !memcmp(readBack,expected,sizeof expected),"patrol preserves each pending deadline without postponing the first");
            ULARGE_INTEGER length{}; length.QuadPart=sizeof(uint64_t);
            timers->SetSize(length);
            timers->Seek({},STREAM_SEEK_SET,nullptr);
            Check(FAILED(Units::LoadPatrol(*building,timers)),"truncated patrol slot dates fail closed");
            timers->Seek({},STREAM_SEEK_SET,nullptr);
            Check(SUCCEEDED(Units::SavePatrol(*building,timers)) && SUCCEEDED(timers->Seek({},STREAM_SEEK_SET,nullptr)) &&
                timers->Read(readBack,sizeof(uint64_t),&count)==S_OK && readBack[0]==0,"failed patrol load removes previous deadlines");
            length.QuadPart=0;
            timers->SetSize(length);
            timers->Seek({},STREAM_SEEK_SET,nullptr);
        }
        struct ManualSites {
            int32_t source;
            uint32_t count;
            uint64_t first;
            int16_t x[64]{},y[64]{};
        } manual{type.Fetch_Heap_ID(),64,2};
        manual.x[0]=-64;
        manual.y[63]=64;
        ULONG n{};
        const uint8_t automatic=0;
        uint8_t restoredMode=1;
        timers->Write(&automatic,sizeof automatic,&n);
        timers->Write(expected,sizeof expected,&n);
        timers->Write(expected,sizeof(uint64_t),&n);
        timers->Write(expectedTotals,sizeof expectedTotals,&n);
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        Check(SUCCEEDED(Units::LoadHub(*building,timers)),"hub restores nonconsecutive deadlines and sale durations");
        Units::ResetTypes();
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        ULARGE_INTEGER zero{};
        timers->SetSize(zero);
        uint64_t actual[3]{};
        uint64_t totalMask{};
        int32_t actualTotals[2]{};
        Check(SUCCEEDED(Units::SaveHub(*building,timers)) && SUCCEEDED(timers->Seek({},STREAM_SEEK_SET,nullptr)) &&
            timers->Read(&restoredMode,sizeof restoredMode,&n)==S_OK && n==sizeof restoredMode && restoredMode==automatic &&
            timers->Read(actual,sizeof actual,&n)==S_OK && n==sizeof actual &&
            !memcmp(expected,actual,sizeof actual) &&
            timers->Read(&totalMask,sizeof totalMask,&n)==S_OK && n==sizeof totalMask && totalMask==expected[0] &&
            timers->Read(actualTotals,sizeof actualTotals,&n)==S_OK && n==sizeof actualTotals &&
            !memcmp(expectedTotals,actualTotals,sizeof actualTotals),"hub deadlines and exact sale durations survive type binding");
        Check(Units::HubGeometry::Progress(25,actualTotals[0])==20 &&
            Units::HubGeometry::Progress(450,actualTotals[1])==20,"restored sale durations retain their exact progress ratios");
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        zero.QuadPart=sizeof(automatic)+sizeof(expected)+sizeof(totalMask)+sizeof(expectedTotals)-1;
        timers->SetSize(zero);
        Check(FAILED(Units::LoadHub(*building,timers)),"truncated hub duration rejected after valid deadlines");
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        zero.QuadPart=0;
        timers->SetSize(zero);
        restoredMode=1;
        Check(SUCCEEDED(Units::SaveHub(*building,timers)) && SUCCEEDED(timers->Seek({},STREAM_SEEK_SET,nullptr)) &&
            timers->Read(&restoredMode,sizeof restoredMode,&n)==S_OK && n==sizeof restoredMode && restoredMode==automatic &&
            timers->Read(actual,sizeof(uint64_t),&n)==S_OK && n==sizeof(uint64_t) && !actual[0],
            "failed hub restore leaves no deadlines");
        Check(timers->Read(&totalMask,sizeof totalMask,&n)==S_OK && n==sizeof totalMask && !totalMask,
            "failed hub restore leaves no duration records");
        const auto rejectMode=[&](uint8_t mode) {
            return timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && timers->SetSize(zero)==S_OK &&
                timers->Write(&mode,sizeof mode,&n)==S_OK && n==sizeof mode &&
                timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && Units::LoadHub(*building,timers)==STG_E_INVALIDHEADER;
        };
        Check(rejectMode(1),"truncated hub manual sites rejected");
        Check(rejectMode(2),"invalid hub placement mode rejected");
        const auto writeManual=[&](uint64_t durationMask,const int32_t* durations,ULONG size) {
            const uint8_t mode=1;
            const uint64_t noTimers=0;
            return timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && timers->SetSize(zero)==S_OK &&
                timers->Write(&mode,sizeof mode,&n)==S_OK && n==sizeof mode &&
                timers->Write(&manual,sizeof manual,&n)==S_OK && n==sizeof manual &&
                timers->Write(&noTimers,sizeof noTimers,&n)==S_OK && n==sizeof noTimers &&
                timers->Write(&durationMask,sizeof durationMask,&n)==S_OK && n==sizeof durationMask &&
                timers->Write(durations,size,&n)==S_OK && n==size &&
                timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK;
        };
        const int32_t blockedTotals[]={0,900};
        Check(writeManual(expected[0],blockedTotals,sizeof blockedTotals) &&
            SUCCEEDED(Units::LoadHub(*building,timers)),"manual sites restore zero and sold durations while waiting for space");
        Units::ResetTypes();
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        timers->SetSize(zero);
        ManualSites restoredSites{};
        Check(SUCCEEDED(Units::SaveHub(*building,timers)) && timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK &&
            timers->Read(&restoredMode,sizeof restoredMode,&n)==S_OK && n==sizeof restoredMode && restoredMode==1 &&
            timers->Read(&restoredSites,sizeof restoredSites,&n)==S_OK && n==sizeof restoredSites &&
            !memcmp(&manual,&restoredSites,sizeof manual) &&
            timers->Read(actual,sizeof(uint64_t),&n)==S_OK && n==sizeof(uint64_t) && !actual[0] &&
            timers->Read(&totalMask,sizeof totalMask,&n)==S_OK && n==sizeof totalMask && totalMask==expected[0] &&
            timers->Read(actualTotals,sizeof actualTotals,&n)==S_OK && n==sizeof actualTotals &&
            !memcmp(blockedTotals,actualTotals,sizeof actualTotals),"manual plots and waiting-space durations round trip exactly");
        Check(Units::HubGeometry::Progress(0,actualTotals[0])==40 &&
            Units::HubGeometry::Progress(0,actualTotals[1])==40,"zero-duration and expired sale timers remain complete while blocked");
        const int32_t invalidTotals[]={0,-1};
        Check(writeManual(expected[0],invalidTotals,sizeof invalidTotals) &&
            Units::LoadHub(*building,timers)==STG_E_INVALIDHEADER,"negative final duration rolls back manual plots and totals");
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        timers->SetSize(zero);
        Check(SUCCEEDED(Units::SaveHub(*building,timers)) && timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK &&
            timers->Read(&restoredMode,sizeof restoredMode,&n)==S_OK && n==sizeof restoredMode && !restoredMode &&
            timers->Read(actual,2*sizeof(uint64_t),&n)==S_OK && n==2*sizeof(uint64_t) && !actual[0] && !actual[1],
            "late duration failure leaves no manual plots timers or totals");
        Check(writeManual(2,blockedTotals,sizeof(int32_t)) && Units::LoadHub(*building,timers)==STG_E_INVALIDHEADER,
            "duration record cannot overlap a manual first placement");
        building->SpawnMask=1ull<<63;
        Check(writeManual(expected[0],blockedTotals,sizeof blockedTotals) &&
            Units::LoadHub(*building,timers)==STG_E_INVALIDHEADER,"duration record cannot overlap a surviving child");
        building->SpawnMask=0;
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        timers->SetSize(zero);
        const uint64_t missingDurations=0;
        Check(timers->Write(&automatic,sizeof automatic,&n)==S_OK && n==sizeof automatic &&
            timers->Write(expected,sizeof expected,&n)==S_OK && n==sizeof expected &&
            timers->Write(&missingDurations,sizeof missingDurations,&n)==S_OK && n==sizeof missingDurations &&
            timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && Units::LoadHub(*building,timers)==STG_E_INVALIDHEADER,
            "outstanding deadlines require matching per-slot duration records");
        timers->Seek({},STREAM_SEEK_SET,nullptr);
        timers->SetSize(zero);
        Check(timers->Write(&automatic,sizeof automatic,&n)==S_OK && n==sizeof automatic &&
            timers->Write(expected,sizeof expected-1,&n)==S_OK && n==sizeof expected-1 &&
            timers->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && Units::LoadHub(*building,timers)==STG_E_INVALIDHEADER,
            "truncated hub deadlines rejected before duration records");
        Units::ForgetHub(*building);
        timers->Release();
    } else Check(false,"hub timer stream created");
    building->LightSource = &original;
    IStream *stream = nullptr;
    Swizzler.Discard();
    bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(building->Save(stream, FALSE));
    // A different process cannot use the writer's IRTTITypeInfo vtable.
    // Clear just that slot in the saved image, after the swizzle identifier.
    const int savedID = building->ID;
    LARGE_INTEGER slot{};
    slot.QuadPart = sizeof(SwizzleID) +
        (reinterpret_cast<const unsigned char*>(static_cast<IRTTITypeInfo*>(building)) -
         reinterpret_cast<const unsigned char*>(building));
    const void* emptyTable = nullptr;
    ULONG written{};
    ok = ok && SUCCEEDED(stream->Seek(slot, STREAM_SEEK_SET, nullptr)) &&
        stream->Write(&emptyTable, sizeof(emptyTable), &written) == S_OK && written == sizeof(emptyTable);
    building->LightSource = nullptr;
    building->PluginOrder.delay = -1;
    ok = ok && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(building->Load(stream)) && building->LightSource == nullptr &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&original), &restored)) &&
        SUCCEEDED(Swizzler.Reset());
    Check(ok && building->Fetch_ID()==savedID,"native load restores RTTI before querying the saved identity");
    Check(ok && building->PluginOrder.delay==17,"saved building keeps its independent upgrade delay");
    Check(ok && building->LightSource == &restored && LightSources.Count() == lights,
        "building load relocates its saved light without creating a duplicate source");
    Swizzler.Discard();
    if (stream) stream->Release();

    const bool recalc = LightSourceClass::Recalc;
    LightSourceClass::Recalc = false; // Exercise real registration without a render world.
    restored.Position = Coord(1024, 1024, 0);
    restored.Visibility = 512;
    auto registered = [&] {
        int count = 0;
        LocalLighting::Active.ForEach(1024, 1024,
            [&](LightSourceClass *light) { count += light == &restored; });
        return count;
    };
    building->Power_On();
    building->Power_On();
    Check(restored.Is_Enabled() && registered() == 1,
        "restored building power-on registers its light once");
    building->Power_Off();
    building->Power_Off();
    Check(!restored.Is_Enabled() && registered() == 0,
        "restored building power-off removes all grid membership");
    building->Power_On();
    stream = nullptr;
    ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(building->Save(stream, FALSE)) && SUCCEEDED(restored.Save(stream, FALSE)) &&
        SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(building->Load(stream)) && SUCCEEDED(restored.Load(stream)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type)) &&
        SUCCEEDED(Swizzler.Reset());
    Check(ok && building->LightSource == &restored && restored.Is_Enabled() && registered() == 1 &&
        LightSources.Count() == lights,
        "second building and enabled-light roundtrip retains one source and one grid membership");
    if (stream) stream->Release();
    Swizzler.Discard();
    building->Power_Off();
    Check(registered() == 0, "reloaded building can switch its light off without residual membership");
    LightSourceClass::Recalc = recalc;
    building->Detach(&restored, true);
    Check(!building->LightSource, "destroyed restored light clears its building reference");

    LightSourceClass::Recalc = false;
    auto *removed = new LightSourceClass(Coord(1024, 1024, 0), 512, 100, 10, 20, 30);
    building->LightSource = removed;
    removed->Enable();
    int active = 0;
    LocalLighting::Active.ForEach(1024, 1024,
        [&](LightSourceClass *light) { active += light == removed; });
    Check(active == 1 && LightSources.Count() == lights + 1,
        "a replacement building light participates in the real source registry and grid");
    delete removed;
    active = 0;
    LocalLighting::Active.ForEach(1024, 1024,
        [&](LightSourceClass *light) { active += light == removed; });
    Check(active == 0 && LightSources.Count() == lights,
        "actual light destruction removes source registry and spatial membership");
    // The owning building clears this pointer in its destruction path.
    building->LightSource = nullptr;
    {
        const auto oldLighting = Scen->NormalLighting;
        const auto oldRect = Map.PlayRect;
        const int length = Map.Array.Length();
        const int first = 1 + 2 * MAP_CELL_H, end = 2 + MAP_CELL_H;
        auto *oldFirst = first < length ? Map.Array[first] : nullptr;
        auto *oldEnd = end < length ? Map.Array[end] : nullptr;
        Map.Array.Resize(MAX(length, 3 * MAP_CELL_H + 4));
        CellClass lit;
        lit.CellID = Cell(1, 2);
        Map.PlayRect = Rect(0, 0, 2, 2);
        Map.Array[first] = &lit;
        Map.Array[end] = nullptr;
        Scen->NormalLighting.RedTint = Scen->NormalLighting.GreenTint = Scen->NormalLighting.BlueTint = 100;
        LightSourceClass lamp(lit.CellID.As_Coord(), 512, 120, -100, -200, 0);
        lamp.DetailLevel = 0;
        lamp.Enable();
        TActionClass action;
        action.Action = TActionType(142);
        action.Data.Value = 70;
        lit.Init_Drawer();
        const bool success = action(nullptr, nullptr, nullptr, CELL_NONE);
        const int red = lit.RedTint, green = lit.GreenTint, blue = lit.BlueTint;
        lit.Init_Drawer();
        Check(success && red == lit.RedTint && green == lit.GreenTint && blue == lit.BlueTint &&
            red < green && green < blue && lamp.Is_Enabled(),
            "D12 map retint keeps local RGB and agrees with rebuilding the lit cell");
        action.Action = TActionType(143);
        action.Data.Value = 60;
        action(nullptr, nullptr, nullptr, CELL_NONE);
        action.Action = TActionType(144);
        action.Data.Value = 90;
        action(nullptr, nullptr, nullptr, CELL_NONE);
        // (600,400,900) is stored normalized to peak 1000 with a 16.16 intensity of 0.9.
        Check(lit.RedTint == 666 && lit.GreenTint == 444 && lit.BlueTint == 1000 && lit.Intensity == 58982,
            "D12 successive green and blue changes preserve red and apply local light only once");
        lamp.Disable();
        Map.Array[first] = oldFirst;
        Map.Array[end] = oldEnd;
        Map.IterCell = nullptr;
        Map.Array.Resize(length);
        Map.PlayRect = oldRect;
        Scen->NormalLighting = oldLighting;
    }
    LightSourceClass::Recalc = recalc;
    // Only Load registers the target ID on this raw NoInit fixture.
    TargetTracker.Remove_Index(building->Fetch_ID());
    delete [] reinterpret_cast<unsigned char *>(building);
}
