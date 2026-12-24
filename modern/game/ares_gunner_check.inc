// SPDX-License-Identifier: GPL-3.0-or-later
namespace YR::Tests::Gunner {
void Run(void (*check)(bool, const char *))
{
    UnitTypeClass car("GUNCAR"), driver("GUNDRIVER"), restored("GUNLOAD");
    WeaponTypeClass normal("GUNNORMAL"), elite("GUNELITE");
    CCINIClass ini, overlay;
    auto section = car.Name();
    ini.Put_String(section, "Gunner", "yes");
    ini.Put_Int(section, "TurretCount", 127);
    ini.Put_Int(section, "WeaponCount", 127);
    ini.Put_Int(section, "NormalTurretWeapon", 0);
    ini.Put_Int(section, "NormalTurretIndex", 3);
    ini.Put_Int(section, "SniperTurretWeapon", 4);
    ini.Put_Int(section, "SniperTurretIndex", 2);
    ini.Put_Int(section, "WeaponTurretIndex5", 3);
    ini.Put_String(section, "WeaponUIName5", "NOSTR:Mode 5");
    ini.Put_Int(section, "WeaponTurretIndex127", 126);
    ini.Put_String(section, "WeaponUIName127", "NOSTR:Last mode");
    ini.Put_String(section, "Weapon127", normal.Name());
    ini.Put_String(section, "EliteWeapon127", elite.Name());
    const bool read = car.TechnoTypeClass::Read_INI(ini);
    check(read && car.Gunner && car.GunnerModes && car.Get_Turret_Weapon(0) == 3 &&
        car.Get_Turret_Weapon(1) == -1 && car.Get_Turret_Weapon(4) == 3,
        "non-FV mode defaults and numbered overrides take priority over legacy mappings");
    if (!read || !car.GunnerModes) return;
    struct Vehicle final : UnitClass {
        explicit Vehicle(UnitTypeClass &type) { Class = &type; }
        ~Vehicle() override { Class = nullptr; }
    } unit(car), passenger(driver);
    driver.IFVMode = 4;
    unit.ReceiveGunner(&passenger);
    check(unit.CurrentTurretNumber == 3 && unit.CurrentWeaponNumber == 4 &&
        !wcscmp(unit.Full_Name(), L"Mode 5"), "weapon-specific tooltip overrides a shared turret");
    driver.IFVMode = 126;
    unit.ReceiveGunner(&passenger);
    check(unit.CurrentTurretNumber == 126 && unit.GetTurretWeapon() &&
        unit.GetTurretWeapon()->Weapon == &normal && !wcscmp(unit.Full_Name(), L"Last mode"),
        "mode 126 uses Weapon127 with its own tooltip and turret");
    unit.Veterancy.Set_Elite(true);
    check(unit.GetTurretWeapon() && unit.GetTurretWeapon()->Weapon == &elite,
        "elite weapon data extends beyond the 18 inline slots");
    unit.RemoveGunner(&passenger);
    check(!unit.CurrentWeaponNumber && unit.CurrentTurretNumber == 3,
        "removing the gunner restores the empty vehicle mode");
    {
        TemporalClass native(&unit), loan(&passenger);
        unit.TemporalImUsing = &native;
        passenger.TemporalImUsing = &loan;
        unit.ReceiveGunner(&passenger);
        check(unit.TemporalImUsing == &loan && loan.Owner == &unit &&
            passenger.TemporalImUsing == &native && native.Owner == &unit,
            "temporal gunner lends its device without losing or activating the vehicle's own device");
        unit.RemoveGunner(&passenger);
        check(unit.TemporalImUsing == &native && native.Owner == &unit &&
            passenger.TemporalImUsing == &loan && loan.Owner == &passenger,
            "gunner exit restores each temporal device to its original owner");
        passenger.TemporalImUsing = nullptr;
        unit.ReceiveGunner(&passenger);
        unit.RemoveGunner(&passenger);
        check(unit.TemporalImUsing == &native && !passenger.TemporalImUsing,
            "abducting and releasing an ordinary gunner never gives it the vehicle device");
        unit.TemporalImUsing = nullptr;
        passenger.TemporalImUsing = nullptr;
    }
    unit.Set_Current_Weapon(127);
    check(!unit.CurrentWeaponNumber && car.Get_Turret_Weapon(-1) == -1 && !car.GetWeapon(127),
        "invalid IFVMode falls back to mode zero without accessing out-of-range data");
    overlay.Put_Int(section, "WeaponTurretIndex127", 127);
    overlay.Put_Int(section, "RepairTurretWeapon", -1);
    overlay.Put_Int(section, "InitiateTurretWeapon", 127);
    overlay.Put_String(section, "WeaponUIName5", "none");
    car.Read_Gunner_Modes(overlay);
    check(car.Get_Turret_Weapon(0) == 3 && car.Get_Turret_Weapon(126) == 126 &&
        !car.GunnerModes[4].Label[0] && !strcmp(car.GunnerModes[126].Label, "NOSTR:Last mode"),
        "sparse overrides preserve mappings, ignore invalid indices and clear explicit labels");
    IStream *stream = nullptr;
    restored.WeaponCount = restored.TurretCount = 127;
    bool saved = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(car.Save_Gunner_Modes(stream)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(restored.Load_Gunner_Modes(stream)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&normal), &elite)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&elite), &normal)) &&
        SUCCEEDED(Swizzler.Reset());
    Swizzler.Discard();
    check(saved && restored.Get_Turret_Weapon(126) == 126 &&
        !strcmp(restored.GunnerModes[126].Label, "NOSTR:Last mode") &&
        restored.GetWeapon(126)->Weapon == &elite && restored.GetEliteWeapon(126)->Weapon == &normal,
        "gunner stream relocates extended weapons and preserves names and turret indices");
    check(saved && SUCCEEDED(stream->SetSize({1})) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        FAILED(restored.Load_Gunner_Modes(stream)) && restored.Get_Turret_Weapon(126) == 126,
        "a truncated gunner stream never publishes an incomplete table");
    if (stream) stream->Release();
    stream = nullptr;
    check(!car.NumberedWeapons, "ordinary turret modes do not opt into numbered weapons");
    car.NumberedWeapons = true;
    const bool savedType = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(car.Save(stream, FALSE)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    car.NumberedWeapons = false;
    const bool loaded = savedType &&
        SUCCEEDED(car.Load(stream)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&normal), &normal)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&elite), &elite)) &&
        SUCCEEDED(Swizzler.Reset());
    Swizzler.Discard();
    if (stream) stream->Release();
    check(loaded && car.NumberedWeapons && car.GunnerModes && car.Get_Turret_Weapon(126) == 126 &&
        car.GetWeapon(126)->Weapon == &normal && car.GetEliteWeapon(126)->Weapon == &elite,
        "unit type post-load constructor keeps the gunner table and both extended slots");
    if (!loaded) return;
    CCINIClass reduced;
    reduced.Put_Int(section, "WeaponCount", 5);
    reduced.Put_Int(section, "TurretCount", 3);
    car.Read_Gunner_Modes(reduced);
    check(!car.GetWeapon(126) && car.Get_Turret_Weapon(4) == -1 && car.Get_Turret_Weapon(0) == -1,
        "shrinking the configured range discards out-of-range turret and weapon references");
}
}
