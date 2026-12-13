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
    LightSourceClass::Recalc = recalc;
    // NoInit registers Technos, and Load registers the target ID. Remove both
    // before freeing the zero-world fixture without its map-dependent destructor.
    Technos.Delete(building);
    TargetTracker.Remove_Index(building->Fetch_ID());
    delete [] reinterpret_cast<unsigned char *>(building);
}
