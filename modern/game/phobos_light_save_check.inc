// SPDX-License-Identifier: GPL-3.0-or-later

#include "game/extensions/unit_spawn.h"
#include "game/extensions/hub_geometry.h"

static void PhobosLightSaveChecks()
{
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
    building->LightSource = nullptr;
    building->PluginOrder.delay = -1;
    ok = ok && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(building->Load(stream)) && building->LightSource == nullptr &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&original), &restored)) &&
        SUCCEEDED(Swizzler.Reset());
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
