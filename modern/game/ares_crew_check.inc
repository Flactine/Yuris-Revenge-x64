// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "ptype.h"
#include "psystype.h"
#include "tiberium.h"
#include "game/ares_csf.h"
#include "game/ares_rmg.h"
#include "stringtable.h"
#include "llf_check.inc"

static void CrewStrings()
{
    using Bytes = std::vector<unsigned char>;
    auto make = [](int language, const char *label, const wchar_t *value, const char *extra = nullptr) {
        Bytes bytes;
        auto append = [&](const void *data, size_t length) {
            const auto *p = static_cast<const unsigned char *>(data);
            bytes.insert(bytes.end(), p, p + length);
        };
        auto integer = [&](int n) { append(&n, sizeof(n)); };
        integer(CSF_SIGNATURE); integer(3); integer(1); integer(1); integer(0); integer(language);
        integer(CSF_LABEL_SIGNATURE); integer(1); integer(int(strlen(label))); append(label, strlen(label));
        integer(extra ? CSF_EXVALUE_SIGNATURE : CSF_VALUE_SIGNATURE);
        integer(int(wcslen(value)));
        while (*value) {
            const wchar_t encoded = wchar_t(~*value++);
            append(&encoded, sizeof(encoded));
        }
        if (extra) { integer(int(strlen(extra))); append(extra, strlen(extra)); }
        return bytes;
    };
    AresCSF::Table table;
    auto base = make(CSF_US, "Name:Base", L"  Old    value  ", "voice");
    auto replacement = make(CSF_US, "NAME:BASE", L"New");
    CheckLLF(base, replacement);
    auto neutral = make(-1, "Name:Second", L"\u4e2d\u6587");
    auto foreign = make(CSF_GERMAN, "Name:Base", L"Falsch");
    auto broken = replacement;
    broken.pop_back();
    Check(table.Merge(base, true) && table.Find("name:base") && table.Find("name:base")->Text == L"Old value" &&
        table.Find("name:base")->Extra == "voice", "CSF reads extended values and normalizes spaces");
    Check(!table.Merge(broken, false) && !table.Merge(foreign, false) && table.Find("name:base") &&
        table.Find("name:base")->Extra == "voice", "truncated and other-language files leave the base unchanged");
    Check(table.Merge(replacement, false) && table.Merge(neutral, false) && table.Count() == 2 &&
        table.Find("Name:Base") && table.Find("Name:Base")->Text == L"New" && table.Find("Name:Base")->Extra.empty() &&
        table.Find("Name:Second") && table.Find("Name:Second")->Text == L"\u4e2d\u6587",
        "case-insensitive overrides remove stale extras and neutral CSFs retain Unicode");
    Check(table.Merge(foreign, false, true) && table.Find("Name:Base")->Text == L"New" &&
        table.Merge(make(CSF_GERMAN, "Name:Third", L"Drei"), false, true) &&
        table.Find("Name:Third")->Text == L"Drei" && table.Language == CSF_US && table.Values == 3,
        "shadowed client CSFs supply only missing labels without changing language or inflating counts");
    {
        AresCSF::Table longKeys;
        std::string prefix(31,'A'),left=prefix+"First",right=prefix+"Second",limit(63,'Z');
        auto patch=make(CSF_US,left.c_str(),L"Changed");
        auto malformed=make(CSF_US,right.c_str(),L"Bad");
        patch.insert(patch.end(),malformed.begin()+24,malformed.end()-1);
        const int two=2;
        memcpy(patch.data()+8,&two,4);
        memcpy(patch.data()+12,&two,4);
        Check(longKeys.Merge(make(CSF_US,left.c_str(),L"Left"),true) &&
            longKeys.Merge(make(CSF_US,right.c_str(),L"Right"),false) &&
            !longKeys.Merge(patch,false) && longKeys.Count()==2 &&
            longKeys.Find(left) && longKeys.Find(left)->Text==L"Left" &&
            longKeys.Find(right) && longKeys.Find(right)->Text==L"Right" && !longKeys.Find(prefix),
            "CSF extended names sharing 31 bytes remain distinct and truncated patch stays atomic");
        Check(longKeys.Merge(make(CSF_US,(prefix+"FIRST").c_str(),L"Override"),false) &&
            longKeys.Find(left)->Text==L"Override" && longKeys.Count()==2 &&
            longKeys.Merge(make(CSF_US,limit.c_str(),L"Limit"),false) &&
            !longKeys.Merge(make(CSF_US,(limit+"X").c_str(),L"Bad"),false) &&
            longKeys.Find(limit) && !longKeys.Find(limit+"X") && longKeys.Longest==63,
            "CSF long replacement, 63-byte boundary and no truncated alias");
    }
    const int tooMany = AresCSF::Table::Limit + 1;
    memcpy(base.data() + 8, &tooMany, sizeof(tooMany));
    Check(!table.Merge(base, false) && table.Count() == 3, "CSF rejects more than 20000 labels before allocation");
    auto note = make(CSF_US, "TXT_RELEASE_NOTE", L"Beta");
    Check(table.Merge(note, true) && !table.HasReleaseNote && table.Merge(note, false) && table.HasReleaseNote,
        "release notes only activate in a supplementary string table");
    Check(table.Merge(make(CSF_US, "TXT_RELEASE_NOTE", L""), false) && !table.HasReleaseNote,
        "an empty later release note clears the overlay");
    char *extra = nullptr;
    auto *literal = StringTable::LoadString("NOSTR:Sonar Pulse", &extra, __FILE__, __LINE__);
    Check(!extra && !wcscmp(literal, L"Sonar Pulse") &&
        literal == StringTable::LoadString("NOSTR:Sonar Pulse", nullptr, __FILE__, __LINE__) &&
        !wcscmp(StringTable::LoadString("NOSTR:12345678901234567890123456", nullptr, __FILE__, __LINE__),
            L"1234567890123456789012345"), "NOSTR interns literal names and honors the 31-byte label limit");
}

static void CrewCheck(HouseClass &owner, HouseTypeClass &country)
{
    CrewStrings();
    SideClass side("CRSIDE");
    const auto previous = country.Side;
    country.Side = static_cast<SideType>(Sides.ID(&side));
    InfantryTypeClass normal("CRORD"), alternate("CRALT"), tech("CRTECH");
    side.Crew.Specified = side.Technician.Specified = side.Engineer.Specified = true;
    side.Crew.Value = &normal;
    side.Technician.Value = &tech;
    side.Engineer.Value = &alternate;
    VehicleOrder transport("CRBUS"), weapon("CRWEAP");
    BuildingTypeClass structure("CRBASE");
    struct Vehicle final : UnitClass {
        ~Vehicle() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        int Get_Height_AGL() const override { return 0; }
        TechnoClass *credit = nullptr;
        Cell open = CELL_NONE;
        int placements = 0;
        MoveType Can_Enter_Cell(CellClass const *cell, FacingType, int, CellClass const *, bool) const override {
            return cell->CellID == open ? MOVE_OK : MOVE_NO;
        }
        bool Unlimbo(Coord const &pos, Dir256) override {
            ++placements;
            Position = pos;
            return true;
        }
        void Scatter(Coord const &, bool, bool) override {}
        void QueueMission(MissionType, bool) override {}
        void RegisterDestruction(TechnoClass *killer) override { credit = killer; }
        void Delete_Me() override { IsActive = false; }
        bool Limbo() override { IsInLimbo = true; return true; }
    } bus, passenger, target, controller;
    HouseClass enemy(&country);
    bus.Class = &transport;
    passenger.Class = controller.Class = target.Class = &weapon;
    bus.House = passenger.House = controller.House = &owner;
    target.House = &enemy;
    bus.IsInLimbo = false;
    bus.IsActive = passenger.IsActive = true;
    Check(!bus.How_Many_Survivors() && transport.PilotChance[1] == -1 &&
        transport.PassengerChance[2] == -1 && transport.Loss_Voice() == -2 && structure.Loss_Voice() == -1 &&
        transport.Experience.FromPassengers && !transport.Experience.PromotePassengers &&
        transport.Experience.SpawnOwner == 0. && transport.Experience.Spawn == 1., "survivor, loss and XP defaults");
    CCINIClass ini;
    AresRMG::Roster urban;
    ini.Put_String("Urban", "Structures", "BADCR, CRBASE");
    ini.Put_String("Urban", "Vehicles", "CRBUS");
    ini.Put_String("Urban", "Infantry", "CRORD, BADCR");
    urban.Read(ini);
    Check(urban.Building(0) == &structure && !urban.Building(1) && urban.Unit(0) == &normal &&
        urban.Unit(1) == &transport && !urban.Unit(2), "RMG accepts single structure and combines valid mobile choices");
    ini.Put_String("Urban", "Structures", "<none>");
    ini.Put_String("Urban", "Vehicles", "BADCR");
    ini.Put_String("Urban", "Infantry", "none");
    urban.Read(ini);
    Check(!urban.Building(0) && !urban.Unit(0), "RMG reload removes stale and invalid choices before sampling");
    char key[48];
    sprintf_s(key, "Survivor.Side%d", int(country.Side));
    ini.Put_String("CRBUS", key, "CRALT");
    ini.Put_Int("CRBUS", "Survivor.Pilots", 2);
    ini.Put_Int("CRBUS", "Survivor.VeteranPilotChance", 0);
    ini.Put_Int("CRBUS", "Survivor.VeteranPassengerChance", 0);
    ini.Put_String("CRBUS", "EVA.Lost", "none");
    ini.Put_String("CRBUS", "Experience.PassengerModifier", "50%");
    ini.Put_String("CRBUS", "Experience.PromotePassengers", "yes");
    ini.Put_String("CRBUS", "Experience.SpawnOwnerModifier", "25%");
    ini.Put_String("CRBUS", "Experience.SpawnModifier", "75%");
    ini.Put_String("CRWEAP", "Experience.MindControlSelfModifier", "25%");
    ini.Put_String("CRWEAP", "Experience.MindControlVictimModifier", "50%");
    Check(transport.TechnoTypeClass::Read_INI(ini) && weapon.TechnoTypeClass::Read_INI(ini) &&
        bus.How_Many_Survivors() == 2 && bus.Crew_Type() == &alternate && transport.Loss_Voice() == -1 &&
        transport.Experience.Passenger == .5, "explicit pilot count, side override, rank chances and silent loss");
    structure.LostVoice = 7;
    Check(structure.Loss_Voice() == 7, "structure opts into per-type voice");
    structure.Spawned = true;
    Check(structure.Loss_Voice() == -1, "spawned structures suppress custom loss");
    structure.Spawned = false;
    structure.DontScore = true;
    Check(structure.Loss_Voice() == -1, "unscored structures suppress custom loss");
    structure.DontScore = false;
    structure.IsInsignificant = true;
    Check(structure.Loss_Voice() == -1, "insignificant structures suppress custom loss");
    if (transport.SurvivorBySide.Count() > int(country.Side)) {
        IStream *stream = nullptr;
        LARGE_INTEGER zero{};
        TypeList<InfantryTypeClass const *> saved;
        bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
            SUCCEEDED(transport.SurvivorBySide.Save(stream)) && SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(saved.Load(stream)) && saved.Count() == transport.SurvivorBySide.Count();
        if (ok) Swizzle_Pointer(&saved[country.Side]);
        Check(ok && SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&alternate), &normal)) &&
            SUCCEEDED(Swizzler.Reset()) && saved[country.Side] == &normal, "survivor roster relocates to the restored infantry type");
        Swizzler.Discard();
        if (stream) stream->Release();
    }
    ini.Put_String("CRBUS", key, "<none>");
    Check(transport.TechnoTypeClass::Read_INI(ini) && bus.Crew_Type() == &normal, "map layer clears a side override");
    transport.TechnicianChance = 100;
    Check(bus.Crew_Type() == &tech, "vehicle technician override");
    const double ratio = Rule->VeteranRatio, cap = Rule->VeteranCap;
    Rule->VeteranRatio = 1.;
    Rule->VeteranCap = 2.;
    transport.Cost = weapon.Cost = 100;
    bus.Veterancy.Experience = passenger.Veterancy.Experience = controller.Veterancy.Experience = 0;
    passenger.InOpenToppedTransport = true;
    passenger.Transporter = &bus;
    target.Credit_Kill_Experience(passenger, 100);
    Check(bus.Veterancy.Experience == 1.f && !passenger.Veterancy.Experience, "open topped kills promote the vehicle");
    bus.Veterancy.Set_Elite(true);
    target.Credit_Kill_Experience(passenger, 100);
    Check(passenger.Veterancy.Experience == .5f, "elite transport passes weighted XP to shooter");
    passenger.InOpenToppedTransport = false;
    passenger.Transporter = nullptr;
    passenger.SpawnOwner = &bus;
    bus.MindControlledBy = &controller;
    bus.Veterancy.Experience = passenger.Veterancy.Experience = 0;
    target.Credit_Kill_Experience(passenger, 200);
    Check(controller.Veterancy.Experience == .5f && bus.Veterancy.Experience == .25f &&
        passenger.Veterancy.Experience == .75f, "controller receives its own share before the controlled spawn split");
    bus.MindControlledBy = nullptr;
    passenger.SpawnOwner = nullptr;
    const auto score = owner.PointTotal;
    target.House = &owner;
    target.Credit_Kill_Experience(passenger, 100);
    target.House = &enemy;
    target.Credit_Kill_Experience(passenger, 0);
    Check(passenger.Veterancy.Experience == .75f && owner.PointTotal == score,
        "allied victims and zero points give no native XP or extra score");
    // Match the fixed and scaled outputs of the extension's policy vectors.
    passenger.Veterancy.Experience = 0;
    target.Credit_Kill_Experience(passenger, 60);
    Check(passenger.Veterancy.Experience == .6f && owner.PointTotal == score && weapon.Cost == 100,
        "60 XP is applied once without changing price or score");
    passenger.Veterancy.Experience = 0;
    target.Credit_Kill_Experience(passenger, 150);
    Check(passenger.Veterancy.Experience == 1.5f && owner.PointTotal == score && weapon.Cost == 100,
        "150 XP is already weighted when it reaches the native distributor");
    passenger.Veterancy.Experience = .75f;
    weapon.IsTrainable = false;
    target.Credit_Kill_Experience(passenger, 100);
    Check(passenger.Veterancy.Experience == .75f, "untrainable attackers gain no XP");
    Rule->VeteranRatio = ratio;
    Rule->VeteranCap = cap;
    bus.Veterancy.Experience = 1.25f;
    bus.Cargo.Attach(&passenger);
    passenger.Transporter = &bus;
    bus.Spawn_Survivors(&target, false, false, false);
    Check(bus.SurvivorsDone && !bus.Cargo.How_Many() && !passenger.Transporter &&
        passenger.credit == &target && !passenger.IsActive, "zero passenger chance credits killer and drains cargo");
    {
        const auto play = Map.PlayRect, local = Map.LocalRect;
        Map.PlayRect = Map.LocalRect = Rect(0, 0, 10, 10);
        const int length = Map.Array.Length();
        if (length < MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
        CellClass cells[9];
        CellClass *saved[9]{};
        for (int i = 0; i < 9; ++i) {
            const Cell c(7 + i % 3, 7 + i / 3);
            cells[i].CellID = c;
            const int index = c.X + c.Y * MAP_CELL_H;
            if (index < length) saved[i] = Map.Array[index];
            Map.Array[index] = &cells[i];
        }
        const auto random = Scen->RandomNumber;
        bus.Position = Coord(cells[4].CellID) + Coord(30, 40, 0);
        auto eject = [&](int chance, Cell open, bool forced = false) {
            transport.PassengerChance[1] = chance;
            passenger.open = open;
            passenger.placements = 0;
            passenger.credit = nullptr;
            passenger.IsActive = true;
            passenger.Transporter = &bus;
            bus.Cargo.Attach(&passenger);
            bus.SurvivorsDone = false;
            bus.Spawn_Survivors(&target, forced, false, false);
        };
        transport.Crashable = transport.JumpJet = bus.IsToExplode = false;
        eject(100, cells[4].CellID, true);
        Check(!passenger.placements && passenger.credit == &target && !bus.Cargo.How_Many() &&
            Scen->RandomNumber.Diagnostic_State_Hash() == random.Diagnostic_State_Hash(),
            "forced passenger death consumes no survival or placement draw");
        eject(0, cells[4].CellID);
        Check(!passenger.placements && passenger.credit == &target &&
            Scen->RandomNumber.Diagnostic_State_Hash() == random.Diagnostic_State_Hash(),
            "zero passenger chance consumes no random draw");
        auto stockRandom = random;
        stockRandom(0, 7);
        eject(-1, cells[4].CellID);
        Check(passenger.placements == 1 && passenger.Position == Coord(cells[4].CellID) && !passenger.Transporter &&
            Scen->RandomNumber.Diagnostic_State_Hash() == stockRandom.Diagnostic_State_Hash(),
            "a vehicle survivor from a moving transport uses the destination cell center");
        auto expected = Scen->RandomNumber;
        expected(1, 100);
        const int direction = expected(0, 7);
        expected(0, 7);
        const Cell free = cells[direction == FACING_N ? 7 : 1].CellID;
        eject(100, free);
        Check(passenger.placements == 1 && passenger.Position == Coord(free) && !passenger.Transporter &&
            !passenger.credit && Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
            "a blocked first direction finds the only legal neighbour with one placement and no reroll");
        auto quarter = Scen->RandomNumber;
        const bool survives = quarter(1, 100) <= 25;
        if (survives) {
            quarter(0, 7); // direction
            quarter(0, 7); // facing
        }
        eject(25, free);
        Check(passenger.placements == int(survives) && passenger.credit == (survives ? nullptr : &target) &&
            Scen->RandomNumber.Diagnostic_State_Hash() == quarter.Diagnostic_State_Hash(),
            "25 percent escape uses exactly one decision draw and only successful placement rolls");
        eject(100, CELL_NONE);
        Check(!passenger.placements && !passenger.IsActive && passenger.credit == &target && !bus.Cargo.How_Many(),
            "a fully blocked survivor is credited to the killer without a placement attempt");
        Scen->RandomNumber = random;
        for (int i = 0; i < 9; ++i) {
            const auto c = cells[i].CellID;
            Map.Array[c.X + c.Y * MAP_CELL_H] = saved[i];
        }
        if (length < MAP_CELL_TOTAL) Map.Array.Resize(length);
        Map.PlayRect = play;
        Map.LocalRect = local;
    }
    country.Side = previous;

    TiberiumClass ore("CRGEM");
    WarheadTypeClass blast("CRBLAST");
    ParticleSystemTypeClass smoke("CRSMOKE"), spark("CRSPARK");
    ParticleTypeClass gas("CRGAS");
    smoke.BehavesLike = PSYS_BEHAVIOR_SMOKE;
    spark.BehavesLike = PSYS_BEHAVIOR_SPARK;
    Check(!ore.HasExplosionDamage && ore.DebrisChance == 33 && !ore.ExplosionWarhead &&
        !gas.DamageRange && !gas.ParticlePalette[0], "ore chain and gas defaults");
    ini.Put_String(ore.Name(), "ExplosionWarhead", blast.Name());
    ini.Put_Int(ore.Name(), "ExplosionDamage", 0);
    ini.Put_Int(ore.Name(), "Debris.Chance", 100);
    ini.Put_String(gas.Name(), "DamageRange", "2.5");
    ini.Put_String(gas.Name(), "Palette", "CRTEST.PAL");
    Check(ore.Read_INI(ini) && ore.HasExplosionDamage && !ore.ExplosionDamage &&
        ore.ExplosionWarhead == &blast && ore.DebrisChance == 100, "ore explosion overrides distinguish zero from fallback");
    ore.Detach(&blast, true);
    Check(!ore.ExplosionWarhead && gas.Read_INI(ini) && gas.DamageRange == 2.5 &&
        !_stricmp(gas.ParticlePalette, "CRTEST.PAL"), "ore releases removed warheads and gas reads palette and radius");
    transport.DamageParticleSystems.Add(&smoke);
    transport.DamageParticleSystems.Add(&spark);
    transport.Resolve_Damage_Particles();
    Check(transport.DamageSmoke.Count() == 1 && transport.DamageSmoke[0] == &smoke &&
        transport.DamageSparks.Count() == 1 && transport.DamageSparks[0] == &spark, "preselect legacy smoke and spark systems");
    ini.Put_String("CRBUS", "DamageSparks", "yes");
    ini.Put_String("CRBUS", "DamageSparksParticleSystems", smoke.Name());
    transport.TechnoTypeClass::Read_INI(ini);
    transport.Resolve_Damage_Particles();
    Check(transport.IsDamageSparks && transport.DamageSparks.Count() == 1 &&
        transport.DamageSparks[0] == &smoke, "explicit spark lists allow any particle system");
    transport.Detach(&smoke, true);
    Check(!transport.DamageSmoke.Count() && !transport.DamageSparks.Count(), "particle references detach from resolved lists");
    const int bonus = Rule->RandomCrateMoney;
    ini.Put_Int("CrateRules", "RandomCrateMoney", 0);
    Rule->Crate_Rules(ini);
    Check(!Rule->RandomCrateMoney, "zero disables random money crate bonus");
    Rule->RandomCrateMoney = bonus;
}
