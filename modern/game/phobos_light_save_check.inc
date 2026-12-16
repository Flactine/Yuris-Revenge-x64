// SPDX-License-Identifier: GPL-3.0-or-later

static void PhobosLightSaveChecks()
{
    auto *building = new (new unsigned char[sizeof(BuildingClass)]{}) BuildingClass(NoInitClass());
    BuildingTypeClass type("PHOBOSLIGHTSAVE");
    building->Class = &type;
    building->IsOn = true;
    LightSourceClass original, restored;
    const int lights = LightSources.Count();
    building->LightSource = &original;
    IStream *stream = nullptr;
    Swizzler.Discard();
    bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(building->Save(stream, FALSE));
    building->LightSource = nullptr;
    ok = ok && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(building->Load(stream)) && building->LightSource == nullptr &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&original), &restored)) &&
        SUCCEEDED(Swizzler.Reset());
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
    // NoInit registers Technos, and Load registers the target ID. Remove both
    // before freeing the zero-world fixture without its map-dependent destructor.
    Technos.Delete(building);
    TargetTracker.Remove_Index(building->Fetch_ID());
    delete [] reinterpret_cast<unsigned char *>(building);
}
