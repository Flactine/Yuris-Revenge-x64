// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

static void InterfaceChecks()
{
    CCINIClass ini;
    const char* id = "UI_SIDE";
    ini.Put_String(id, "Sidebar.MixFileIndex", "4");
    ini.Put_String(id, "Sidebar.YuriFileNames", "yes");
    ini.Put_String(id, "Sidebar.GDIPositions", "no");
    ini.Put_String(id, "ToolTipColor", "191,239,255");
    ini.Put_String(id, "MessageTextColor", "DarkBlue");
    ini.Put_String(id, "LoadingTheme", "NUMLOAD");
    ini.Put_String(id, "CampaignScore.Transition", "anim.shp");
    ini.Put_String(id, "MultiplayerScore.Bars", "bar~~.pcx");
    ini.Put_String(id, "GraphicalText.Palette", "text.pal");
    SideClass side(id);
    side.Read_Defaults(ini);
    const int index = Sides.Count() - 1;
    const auto& ui = AresUI::ForSide(index);
    Check(&ui == &side.UI && ui.mix == 4 && AresUI::Style(index) == 2 && AresUI::Yuri(index),
        "custom sidebar files and layout resolve by selected side");
    Check(ui.hasColor && ui.red == 191 && ui.green == 239 && ui.blue == 255 &&
        !strcmp(ui.message, "DarkBlue"), "side message and tooltip colors are independent");
    Check(!strcmp(ui.loading, "NUMLOAD") && !strcmp(ui.transition, "anim.shp") &&
        !strcmp(ui.bannerPal, "text.pal"), "loading, result banner and score assets");
    AresUI::Name bar{};
    Check(ui.Bar(0, bar) && !strcmp(bar, "bar01.pcx") && ui.Bar(9, bar) && !strcmp(bar, "bar10.pcx") &&
        !ui.Bar(-1, bar) && !ui.Bar(10, bar), "multiplayer bars use bounded one-based substitution");
    CCINIClass overlay;
    overlay.Put_String(id, "Sidebar.MixFileIndex", "-2");
    overlay.Put_String(id, "Sidebar.YuriFileNames", "no");
    overlay.Put_String(id, "ToolTipColor", "1,2");
    overlay.Put_String(id, "MultiplayerScore.Bars", "fixed%s.pcx");
    side.Read_Defaults(overlay);
    Check(ui.mix == 4 && !AresUI::Yuri(index) && ui.red == 191 && !strcmp(ui.loading, "NUMLOAD") &&
        ui.Bar(2, bar) && !strcmp(bar, "fixed%s.pcx"), "UI overlays preserve absent and invalid fields");
    Check(!AresUI::ForSide(-1).mix && !AresUI::ForCountry(HouseTypes.Count()).title[0],
        "invalid country and side use empty overrides");
    ini.Put_String(id, "File.LoadScreen", "custom.shp");
    ini.Put_String(id, "File.LoadScreenPAL", "custom.pal");
    ini.Put_String(id, "LoadScreenText.SpecialName", "Name:Special");
    ini.Put_String(id, "File.ObserverFlagAltPalette", "yes");
    AresUI::Country country{};
    country.Read(ini, id);
    Check(!strcmp(country.screen, "custom.shp") && !strcmp(country.palette, "custom.pal") &&
        !strcmp(country.special, "Name:Special") && country.altFlag, "country loading and observer assets");
    ini.Put_String(id, "LoadingTheme", "NATION");
    ini.Put_String(id, "File.Taunt", "Taunts\\long%country~~.wav");
    country.Read(ini, id);
    country.Read(overlay, id);
    AresUI::Name wav{};
    Check(country.Taunt(1, wav) && !strcmp(wav, "Taunts\\long%country01.wav") &&
        country.Taunt(8, wav) && !strcmp(wav, "Taunts\\long%country08.wav") &&
        !country.Taunt(0, wav) && !country.Taunt(9, wav), "country taunts use literal paths and bounded IDs");
    overlay.Put_String(id, "File.Taunt", "Taunts\\bad.wav");
    country.Read(overlay, id);
    Check(!country.Taunt(1, wav), "invalid taunt template defers to the stock sound");
    {
        ThemeClass music;
        ini.Put_String("Themes", "1", "LOADING");
        ini.Put_String("Themes", "2", "NUMLOAD");
        ini.Put_String("Themes", "3", "NATION");
        music.Init_Themes(ini);
        Check(AresUI::LoadingTheme(music, country.loading, ui.loading) == 2 &&
            AresUI::LoadingTheme(music, "UNKNOWN", ui.loading) == 1 &&
            AresUI::LoadingTheme(music, "", "UNKNOWN") == 0 &&
            AresUI::LoadingTheme(music, "none", nullptr) == THEME_NONE,
            "loading music prefers country, falls back to side and stock, and honors mission silence");
        Check(music.Next_Song(THEME_NONE) == THEME_NONE,
            "automatic selection never falls back to a missing intro");
        music.Free_Themes();
        music.Set_Shuffle(true);
        Check(music.Next_Song(THEME_NONE) == THEME_NONE,
            "empty playlist after teardown cannot select a random index");
    }
    {
        constexpr auto section = "UISettings";
        AresUI::MenuSettings menu;
        ini.Put_String(section, "QuickExit", "yes");
        ini.Put_String(section, "NetworkButton", "DISABLE");
        ini.Put_String(section, "CampaignButton", "hide");
        ini.Put_String(section, "WWOnlineButton", "invalid");
        ini.Put_String(section, "MoviesAndCreditsButton", "credits");
        ini.Put_String(section, "SkirmishButton", "SneakPeek");
        ini.Put_String(section, "ViewCreditsButton", "message");
        menu.Read(ini);
        using A = AresUI::MenuAction;
        Check(menu.quickExit && menu.actions[0] == A::Default && menu.actions[1] == A::Default &&
            menu.actions[2] == A::Disable && menu.actions[3] == A::Credits && menu.actions[4] == A::Hide &&
            menu.actions[5] == A::SneakPeek && menu.actions[8] == A::Message,
            "front end menu actions are independent and case insensitive");
        menu.Read(overlay);
        Check(!menu.quickExit && menu.actions[4] == A::Default, "menu reload restores exit confirmation and defaults");

        CampaignClass a("UIA"), b("UIB"), c("UIC"), d("UID");
        strcpy(a.ScenarioName, "a.map");
        strcpy(b.ScenarioName, "b.map");
        strcpy(c.ScenarioName, "c.map");
        strcpy(d.ScenarioName, "d.map");
        ini.Put_String(section, "Campaign1", "UIA");
        ini.Put_String(section, "Campaign2", "UIB");
        ini.Put_String(section, "Campaign3", "UIC");
        ini.Put_String(section, "Campaign3.Image", "third.shp");
        ini.Put_String(section, "Campaign3.Subline", "TXT_THIRD");
        ini.Put_String(section, "Campaign4", "UID");
        ini.Put_String(section, "Campaign4.Image", "fourth.shp");
        ini.Put_String(section, "Campaign4.Palette", "fourth.pal");
        ini.Put_String(section, "Campaign4.Tooltip", "TXT_FOURTH");
        CampaignSelection choices;
        choices.Read(ini);
        Check(choices.Count == 4 && choices.TopCount == 2 && !choices.List &&
            choices.Pick(0x6ea) == CampaignClass::From_Name("UIA") &&
            choices.Pick(0x6ec) == CampaignClass::From_Name("UIB") &&
            choices.Pick(0x6eb) == CampaignClass::From_Name("UIC") &&
            choices.Pick(0x6ed) == CampaignClass::From_Name("UID") &&
            !strcmp(choices.Icons[2].tooltip, "TXT_THIRD") && !strcmp(choices.Icons[3].tooltip, "TXT_FOURTH") &&
            !strcmp(choices.Icons[3].image, "fourth.shp") && !strcmp(choices.Icons[3].palette, "fourth.pal"),
            "four campaign controls keep their own battles, palettes, shapes and tooltips");
        ini.Put_String(section, "Campaign4", "no");
        choices.Read(ini);
        Check(choices.Count == 3 && choices.TopCount == 1 && choices.Pick(0x6ed) == CAMPAIGN_NONE,
            "third campaign forms an upright triangle");
        ini.Put_String(section, "Campaign3", "no");
        ini.Put_String(section, "Campaign4", "UIA");
        choices.Read(ini);
        Check(choices.Count == 3 && choices.TopCount == 2 && choices.Pick(0x6eb) == CAMPAIGN_NONE &&
            choices.Pick(0x6ed) == choices.Pick(0x6ea), "fourth campaign inverts triangle and permits duplicate battles");
    }
    {
        UnitTypeClass hull("UIAMPH"), water("UIFLOAT");
        CCINIClass config;
        config.Put_String(hull.Name(), "WaterImage", water.Name());
        Check(hull.Read_INI(config) && hull.WaterImage == &water, "WaterImage resolves an existing vehicle type");
        SHPStruct sprite{};
        sprite.Count = 1;
        water.ImageData = &sprite;
        hull.IsVoxel = water.IsVoxel = false;
        Check(hull.Water_Art(LAND_WATER, false) == &water && !hull.Water_Art(LAND_WATER, true) &&
            !hull.Water_Art(LAND_CLEAR, false) && !hull.Water_Art(LAND_BEACH, false),
            "water art only replaces the vehicle off bridges on open water");
        water.IsVoxel = true;
        Check(!hull.Water_Art(LAND_WATER, false), "SHP vehicles reject voxel water art");
        hull.IsVoxel = true;
        Check(!hull.Water_Art(LAND_WATER, false), "missing water voxel retains the original vehicle");
        water.IsVoxel = false;
        Check(!hull.Water_Art(LAND_WATER, false), "voxel vehicles reject SHP water art");
        hull.IsVoxel = false;
        water.ImageData = nullptr;
        Check(!hull.Water_Art(LAND_WATER, false), "missing water shape retains the original vehicle");
        CCINIClass layer;
        layer.Put_String(hull.Name(), "CanBeach", "yes");
        Check(hull.Read_INI(layer) && hull.WaterImage == &water, "map overlays retain an omitted WaterImage");
        const int before = UnitTypes.Count();
        layer.Put_String(hull.Name(), "WaterImage", "UI_UNKNOWN");
        Check(hull.Read_INI(layer) && !hull.WaterImage && UnitTypes.Count() == before,
            "unknown WaterImage clears the override without creating a type");

        UnitTypeClass saved("UIAMPHSAVE");
        saved.WaterImage = &water;
        IStream* stream = nullptr;
        bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && SUCCEEDED(saved.Save(stream, FALSE));
        saved.WaterImage = nullptr;
        ok = ok && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(saved.Load(stream)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&water), &hull)) && SUCCEEDED(Swizzler.Reset());
        if (stream) stream->Release();
        Swizzler.Discard();
        Check(ok && saved.WaterImage == &hull, "vehicle save restores the water art reference by identity");
        saved.Detach(&hull, false);
        Check(saved.WaterImage == &hull, "temporary detach preserves water art");
        saved.Detach(&hull, true);
        Check(!saved.WaterImage, "permanent detach releases water art");
    }
    ini.Put_String(id, "CameoPalette", "unit.pal");
    ini.Put_String(id, "CameoPCX", "unit.pcx");
    ini.Put_String(id, "AltCameoPCX", "vet.pcx");
    ini.Put_String(id, "SidebarPalette", "special.pal");
    ini.Put_String(id, "SidebarPCX", "special.pcx");
    AresUI::Cameo unit{}, special{};
    unit.Read(ini, id, false);
    special.Read(ini, id, true);
    Check(!strcmp(unit.palette, "unit.pal") && !strcmp(unit.pcx, "unit.pcx") && !strcmp(unit.veteran, "vet.pcx")
        && !strcmp(special.palette, "special.pal") && !strcmp(special.pcx, "special.pcx") && !special.veteran[0],
        "techno and special cameos use separate INI namespaces");
    Check(!AresUI::Shape("bad.pal") && !AresUI::Asset("bad.shp", nullptr, true) &&
        !AresUI::Picture("") && !AresUI::Palette("", nullptr), "invalid asset types never reach the renderer");
    auto* stock = AresUI::Banner();
    std::snprintf(side.UI.banner, sizeof side.UI.banner, "yr-ui-%lu.shp", GetCurrentProcessId());
    HANDLE out = CreateFileA(side.UI.banner, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(out != INVALID_HANDLE_VALUE, "create isolated side banner fixture");
    if (out != INVALID_HANDLE_VALUE) {
        unsigned char data[sizeof(SHPStruct) + 4 * sizeof(SHPFrame) + 1]{};
        data[2] = data[4] = 1;
        data[6] = 4;
        SHPFrame last{};
        last.Width = last.Height = 1;
        last.Offset = int(sizeof(data) - 1);
        memcpy(data + sizeof(SHPStruct) + 3 * sizeof(SHPFrame), &last, sizeof last);
        data[last.Offset] = 42;
        DWORD written = 0;
        Check(WriteFile(out, data, sizeof data, &written, nullptr) && written == sizeof data, "write side banner");
        CloseHandle(out);
        AresUI::PrepareSide(index);
        auto* image = AresUI::Banner();
        Check(image && image != stock && image->Get_Count() == 4 &&
            image->GetPixels(3) && *image->GetPixels(3) == 42, "side banner loads after selecting faction");
        AresUI::PrepareSide(-1);
        Check(DeleteFileA(side.UI.banner) && AresUI::Banner() == stock,
            "switching factions releases the override and restores stock banner");
    }
    // An odd-width observer image has a padding byte at the end of each row.
    char filename[72];
    std::snprintf(filename, sizeof filename, "yr-ui-%lu.PCX", GetCurrentProcessId());
    auto write = [&](unsigned char run, bool flag=false) {
        unsigned char data[128 + 4 + 769]{};
        data[0] = 10; data[1] = 5; data[2] = 1; data[3] = 8;
        data[10] = 1; data[65] = 1; data[66] = 2;
        data[128] = run; data[129] = 1; data[130] = 0; data[131] = 0;
        data[132] = 12; data[136] = data[138] = 255; data[137] = flag ? 0 : 255;
        HANDLE out = CreateFileA(filename, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        bool ok = WriteFile(out, data, sizeof data, &written, nullptr) && written == sizeof data;
        CloseHandle(out);
        return ok;
    };
    const bool created = write(0xc2);
    auto image = created ? AresUI::Picture(filename) : nullptr;
    Check(image && image->Get_Width() == 1 && image->Get_Height() == 2 &&
        image->Get_Pixel(Point2D(0, 0)) == DSurface::Build_Hicolor_Pixel(255, 255, 255) &&
        image->Get_Pixel(Point2D(0, 1)) == 0, "indexed UI PCX respects scanline padding");
    Check(created && DeleteFileA(filename) && image && AresUI::Picture(filename) == image,
        "cached PCX survives source closure");
    AresUI::ResetAssets();
    const bool flagWritten = write(0xc2,true);
    auto* flag = flagWritten ? AresUI::CountryFlag(filename) : nullptr;
    auto* opaque = flagWritten ? AresUI::Picture(filename) : nullptr;
    Check(flag && opaque && flag!=opaque && !flag->Get_Pixel({0,0}) && flag->Get_Pixel({0,1}) &&
        opaque->Get_Pixel({0,0})==DSurface::Build_Hicolor_Pixel(255,0,255) && !opaque->Get_Pixel({0,1}),
        "observer flag keys magenta at index 1 while retaining black at index 0 and opaque art");
    Check(flagWritten && DeleteFileA(filename) && flag && AresUI::CountryFlag(filename)==flag,
        "flag cache survives source closure");
    AresUI::ResetAssets();
    const bool corrupt = write(0xc3);
    const bool rejected = corrupt && !AresUI::Picture(filename) && !AresUI::CountryFlag(filename);
    Check(corrupt && DeleteFileA(filename) && rejected,
        "invalid scanline run rejected after theater reset");
    AresUI::ResetAssets();

    // Padded planar PCX. Black remains opaque adjacent to the magenta key.
    unsigned char planar[128+8]{};
    planar[0]=10; planar[1]=5; planar[2]=1; planar[3]=8;
    planar[8]=1; planar[65]=3; planar[66]=2;
    planar[128]=0xc1; planar[129]=255;
    // R=[255,0], G=[0,0], B=[255,0].
    planar[133]=0xc1; planar[134]=255; planar[135]=0;
    const HANDLE pcx=CreateFileA(filename,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    DWORD n=0;
    const bool planarWritten=pcx!=INVALID_HANDLE_VALUE && WriteFile(pcx,planar,sizeof(planar),&n,nullptr)
        && n==sizeof(planar);
    if (pcx!=INVALID_HANDLE_VALUE) CloseHandle(pcx);
    auto* rgbFlag=planarWritten ? AresUI::CountryFlag(filename) : nullptr;
    Check(rgbFlag && !rgbFlag->Get_Pixel({0,0}) && rgbFlag->Get_Pixel({1,0}),
        "planar observer flag preserves non-key black");
    Check(planarWritten && DeleteFileA(filename), "release planar observer flag");
    AresUI::ResetAssets();

    // Three planes, each padded to 62 bytes. The first run crosses from R
    // into G, while the final run must stop exactly at the scanline boundary.
    std::snprintf(unit.pcx, sizeof unit.pcx, "yr-rgb-%lu.PCX", GetCurrentProcessId());
    unit.veteran[0] = 0;
    auto writeRGB = [&](unsigned char blueRun) {
        unsigned char data[128 + 48 * 6]{};
        data[0] = 10; data[1] = 5; data[2] = 1; data[3] = 8;
        data[8] = 59; data[10] = 47; data[65] = 3; data[66] = 62;
        for (int y = 0; y < 48; ++y) {
            auto row = data + 128 + 6 * y;
            row[0] = 0xff; row[1] = 240;
            row[2] = 0xfd; row[3] = 48;
            row[4] = blueRun; row[5] = static_cast<unsigned char>(16 + y);
        }
        HANDLE file = CreateFileA(unit.pcx, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        bool ok = WriteFile(file, data, sizeof data, &written, nullptr) && written == sizeof data;
        CloseHandle(file);
        return ok;
    };
    const bool rgbCreated = writeRGB(0xfe);
    auto rgb = rgbCreated ? unit.Image(false) : nullptr;
    Check(rgb && rgb == unit.Image(true) &&
        rgb->Get_Pixel(Point2D(0, 0)) == DSurface::Build_Hicolor_Pixel(240, 240, 16) &&
        rgb->Get_Pixel(Point2D(59, 47)) == DSurface::Build_Hicolor_Pixel(240, 48, 63),
        "24-bit PCX cameo decodes padded RGB planes and supports veteran fallback");
    Check(rgbCreated && DeleteFileA(unit.pcx), "release RGB cameo source");
    AresUI::ResetAssets();
    const bool rgbCorrupt = writeRGB(0xff);
    const bool rgbRejected = rgbCorrupt && !unit.Image(false);
    Check(rgbCorrupt && DeleteFileA(unit.pcx) && rgbRejected, "reject RGB PCX run across rows");
    AresUI::ResetAssets();
}
