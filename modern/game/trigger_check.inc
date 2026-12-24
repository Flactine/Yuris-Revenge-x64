// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
static void TriggerChecks(RulesClass&)
{
    HouseTypeClass country("TRGOWNER"), other("TRGOTHER");
    SuperWeaponTypeClass sw("TRGPOWER");
    sw.Type = SUPER_BATTERY;
    sw.UseChargeDrain = true;
    sw.RechargeTime = 100;
    HouseClass owner(&country), enemy(&other);
    VehicleOrder unit("TRGUNIT");
    unit.DontScore = true;
    unit.KeepAlive = 1;
    TEventClass event;
    CDTimerClass<FrameTimerClass> timer(0);
    auto matches = [&](int id, HouseClass& house, int threshold, int raised = 0, TechnoClass *source = nullptr) {
        event.Event = TEventType(id);
        event.Data.Value = threshold;
        bool active = false;
        return event(TEventType(raised), &house, nullptr, timer, active, source);
    };
    char events[] = "1,81,2,1,TRGUNIT";
    strtok(events, ",");
    event.Read_INI();
    char out[96]{};
    event.Build_INI_Entry(out);
    Check(!strcmp(out, "81,2,1,TRGUNIT") && !event.Is_Time_Based() &&
        !event.Is_To_Flag_As_Tripped(), "Ares map event type/count round trip and situational flag");
    {
        Product vehicle(unit, owner, RTTI_UNIT);
        vehicle.IsActive = true;
        Check(YR::Common::TriggerCount(owner, unit) == 1 &&
            YR::Common::Owned(owner, YR::Common::TypeKey::From(unit)) == 0 &&
            YR::Common::Active(owner, {RTTI_UNITTYPE, -1}) == 0 &&
            YR::Common::Produced(owner, {RTTI_UNITTYPE, INT_MAX}) == 0,
            "trigger counts include unscored types without creating missing counter slots");
        Check(matches(81, owner, 1) && !matches(82, owner, 1) && matches(82, enemy, 1) &&
            matches(60, enemy, 1) && !matches(61, owner, 0) && matches(86, enemy, 1) &&
            !matches(86, owner, 0), "Ares owner/global count boundaries include unscored vehicles");
        Check(!matches(87, enemy, country.House) && matches(88, enemy, country.House),
            "Ares KeepAlive unit only blocks all-objects defeat");
        Check(matches(84, enemy, country.House, 84, &vehicle) &&
            !matches(84, enemy, other.House, 84, &vehicle) &&
            !matches(84, enemy, country.House, 85, &vehicle) && !event.Is_To_Flag_As_Tripped() &&
            matches(85, enemy, country.House, 85, &vehicle) && event.Is_To_Flag_As_Tripped(),
            "Ares incidental damage respects source and only destruction persists");
        TActionClass group;
        char actions[] = "1,149,0,35,0,0,0,0,A";
        strtok(actions, ",");
        group.Read_INI();
        Check(group(&owner, &vehicle, nullptr, CELL_NONE) && vehicle.Group == 35 &&
            !group(&owner, nullptr, nullptr, CELL_NONE), "Ares group action requires a techno");
    }
    Check(matches(61, enemy, 0) && matches(87, enemy, country.House) && event.Is_To_Flag_As_Tripped(),
        "Ares removal balances unscored and KeepAlive accounting");

    CCINIClass ini;
    char row[96];
    sprintf(row, "%d,Super,TRGSW", int(PERSISTENT));
    ini.Put_String("Tags", "TRGTAG", row);
    ini.Put_String("Triggers", "TRGSW", "TRGOWNER,<none>,Super,0,1,1,1,0");
    sprintf(row, "2,75,0,%d,76,0,%d", int(sw.HeapID), int(sw.HeapID));
    ini.Put_String("Events", "TRGSW", row);
    sprintf(row, "1,146,11,%d,0,0,0,0,-20", int(country.House));
    ini.Put_String("Actions", "TRGSW", row);
    TagTypeClass tagType("TRGTAG");
    const bool loaded = tagType.Read_INI(ini) && tagType.FirstTrigger &&
        tagType.FirstTrigger->Read_INI(ini) && tagType.FirstTrigger->FirstAction;
    Check(loaded, "Ares editor-format Tags/Triggers/Events/Actions loaded");
    if (!loaded) return;
    auto *power = tagType.FirstTrigger->FirstAction;
    out[0] = 0;
    power->Build_INI_Entry(out);
    sprintf(row, "146,11,%d,0,0,0,0,-20", int(country.House));
    Check(!strcmp(out, row), "Ares signed auxiliary power action round trip");
    TagClass tag(&tagType);
    owner.HouseTags.Add(&tag);
    auto *triggerEvent = tagType.FirstTrigger->FirstEvent;
    const int activation = triggerEvent->Event == 75 ? 0 : 1;
    if (activation) triggerEvent = triggerEvent->Next;
    enemy.HouseTags.Add(&tag);
    AresTriggers::Super(enemy, sw.HeapID, CELL_NONE, true);
    enemy.HouseTags.Delete(&tag);
    AresTriggers::Super(enemy, sw.HeapID, CELL_NONE, false);
    Check(!tag.Trigger->Is_Event_Tripped(activation), "B04 event 75 ignores activation by another house");
    triggerEvent->Data.Value = sw.HeapID + 1;
    AresTriggers::Super(owner, sw.HeapID, CELL_NONE, true);
    Check(!tag.Trigger->Is_Event_Tripped(activation), "B04 event 75 ignores a different super type");
    triggerEvent->Data.Value = sw.HeapID;
    auto *deactivation = activation ? tagType.FirstTrigger->FirstEvent : triggerEvent->Next;
    deactivation->Data.Value = sw.HeapID + 1;
    AresTriggers::Super(owner, sw.HeapID, CELL_NONE, false);
    Check(!tag.Trigger->Is_Event_Tripped(1 - activation), "B04 event 76 ignores a different super type");
    deactivation->Data.Value = sw.HeapID;
    auto &battery = *owner.SuperWeapon[sw.HeapID];
    battery.IsPresent = true;
    battery.Forced_Charge(false);
    Check(owner.Place_Special_Blast(sw.HeapID, CELL_NONE) && !owner.AuxiliaryPower,
        "Ares super activation waits for matching deactivation");
    Check(owner.Place_Special_Blast(sw.HeapID, CELL_NONE) && !battery.IsReady,
        "turning off the actual battery raises the deactivation event");
    AresTriggers::Super(owner, sw.HeapID, CELL_NONE, false);
    Check(owner.AuxiliaryPower == -20 && owner.RecalcPower && !enemy.AuxiliaryPower,
        "Ares persistent super chain resets after one power action");
    owner.HouseTags.Delete(&tag);
    // Use the map's general tag list for a named SW, regardless of who fired.
    auto *first = tagType.FirstTrigger->FirstEvent;
    auto *second = first->Next;
    first->Next = nullptr;
    tag.Trigger->Flag_Event_Untripped(0);
    first->Event = TEventType(77);
    first->String = TStringID<24>("TRGPOWER");
    first->Data.Value = 7;
    auto point = Scen->Get_Waypoint_Cell(7);
    Scen->Set_Waypoint(7, Cell(10, 10));
    LogicTags.Add(&tag);
    first->String = TStringID<24>("OTHER");
    AresTriggers::Super(enemy, sw.HeapID, Cell(10, 10), true);
    first->String = TStringID<24>("trgpower");
    first->Data.Value = WAYPT_COUNT;
    AresTriggers::Super(enemy, sw.HeapID, Cell(10, 10), true);
    first->Data.Value = 7;
    AresTriggers::Super(enemy, -1, Cell(10, 10), true);
    Check(owner.AuxiliaryPower == -20, "B04 event 77 rejects invalid waypoint, index and wrong name");
    Scen->Set_Waypoint(7, Cell(1, 1));
    AresTriggers::Super(enemy, sw.HeapID, CELL_NONE, true);
    Check(owner.AuxiliaryPower == -20, "B04 event 77 ignores untargeted super near map origin");
    Scen->Set_Waypoint(7, Cell(10, 10));
    AresTriggers::Super(enemy, sw.HeapID, Cell(14, 14), true);
    const bool outOfRange = owner.AuxiliaryPower == -20;
    AresTriggers::Super(enemy, sw.HeapID, Cell(13, 14), true);
    Check(outOfRange && owner.AuxiliaryPower == -40, "Ares SW near waypoint uses the inclusive five-cell radius");
    LogicTags.Delete(&tag);
    Scen->Set_Waypoint(7, point);
    first->Next = second;
    // The normal frame cleanup queue isn't run by this fixture.
    auto *runtime = tag.Trigger;
    tag.Unlink(runtime);
    delete runtime;

    struct Captive final : InfantryClass {
        ~Captive() override { House = nullptr; Class = nullptr; IsInLimbo = true; }
        bool Limbo() override { return IsInLimbo = true; }
        void Assign_Destination(AbstractClass *, bool) override {}
        void Assign_Target(AbstractClass *) override {}
        void QueueMission(MissionType mission, bool) override { CurrentMission = mission; }
        bool refuse{};
        bool Captured(HouseClass *owner, bool) override { if (refuse) return false; House = owner; return true; }
    };
    InfantryTypeClass prisoner("TRGINF");
    prisoner.MaxStrength = 100;
    prisoner.Size = 1;
    Captive victim;
    victim.House = &enemy;
    victim.Class = &prisoner;
    victim.IsActive = true;
    victim.IsInLimbo = false;
    victim.Strength = 50;
    VehicleOrder carrier("TRGCAR");
    carrier.MaxPassengers = carrier.SizeLimit = 1;
    carrier.PassengerTurret = true;
    carrier.TurretCount = 2;
    Product transport(carrier, owner, RTTI_UNIT);
    transport.IsActive = true;
    transport.IsInLimbo = false;
    transport.Strength = 100;
    WeaponTypeClass beam("TRGBEAM");
    beam.Abductor = beam.AbductorChangeOwner = true;
    beam.AbductorBelow = 0.25f;
    Check(!AresTriggers::Abduct(victim, transport, beam, false) && !victim.IsInLimbo,
        "Ares abduction threshold leaves target available for normal damage");
    beam.AbductorBelow = 0.5f;
    prisoner.ImmuneToAbduction = true;
    Check(!AresTriggers::Abduct(victim, transport, beam, false), "Ares abduction immunity");
    prisoner.ImmuneToAbduction = false;
    Check(AresTriggers::Abduct(victim, transport, beam, false) && victim.IsInLimbo &&
        victim.House == &owner && victim.Transporter == &transport && transport.FUN_0070DCF0() == 1,
        "Ares successful abduction attaches a single passenger and selects passenger turret");
    transport.Cargo.Detach_Object();
    victim.Transporter = nullptr;
    auto driver=[&](bool reset,bool ignore,bool passive,bool refuse,bool temporal,HouseClass* expected,bool killed) {
        victim.IsInLimbo=false;
        victim.House=&enemy;
        victim.DriverKilled=true;
        victim.refuse=refuse;
        country.IsMultiplayPassive=passive;
        beam.AbductorResetDriver=reset;
        beam.AbductorIgnoreDriver=ignore;
        beam.AbductorTemporal=temporal;
        Check(AresTriggers::Abduct(victim,transport,beam,temporal) && victim.IsInLimbo &&
            victim.Transporter==&transport && victim.House==expected && victim.DriverKilled==killed &&
            transport.Cargo.How_Many()==1,"abduction preserves boarding independently of driver and capture");
        transport.Cargo.Detach_Object();
        victim.Transporter=nullptr;
    };
    const bool passive=country.IsMultiplayPassive;
    driver(true,false,false,false,false,&owner,false);
    driver(false,false,false,false,true,&owner,true);
    driver(true,true,false,false,false,&enemy,true);
    driver(true,false,true,false,true,&owner,true);
    driver(true,false,false,true,false,&enemy,true);
    country.IsMultiplayPassive=passive;
    transport.IsInLimbo = true;

    CampaignClass mission("TRGMIS"), debug("TRGDBG");
    strcpy(mission.ScenarioName, "MISSION.MAP");
    strcpy(debug.ScenarioName, "DEBUG.MAP");
    debug.DebugOnly = true;
    auto normalIndex = CampaignClass::From_Name("TRGMIS");
    auto debugIndex = CampaignClass::From_Name("TRGDBG");
    CampaignSelection selection;
    ini.Put_String("UISettings", "CampaignList", "yes");
    ini.Put_String("UISettings", "CampaignListSize", "20");
    selection.Read(ini);
    Check(selection.Rows == 14 && selection.Visible(normalIndex) && !selection.Visible(debugIndex),
        "Ares campaign list filters debug missions without reindexing");
    ini.Put_String("UISettings", "ShowSummary", "no");
    ini.Put_String("UISettings", "ShowDebugCampaigns", "yes");
    selection.Read(ini);
    Check(selection.Rows == 18 && selection.Visible(debugIndex),
        "Ares campaign list can show debugging missions and hide summary");
    ini.Put_String("UISettings", "CampaignList", "no");
    ini.Put_String("UISettings", "Campaign1", "no");
    ini.Put_String("UISettings", "Campaign4", "TRGMIS");
    selection.Read(ini);
    Check(selection.ExtraSlots && selection.Slots[0] == CAMPAIGN_NONE &&
        selection.Slots[3] == normalIndex && selection.Visible(normalIndex) && !selection.Visible(debugIndex),
        "Ares disabled and custom campaign slots select the intended battle");

    VoxClass line("TRGVOICE");
    ini.Put_String("TRGVOICE", "Allied", "A1");
    ini.Put_String("TRGVOICE", "Russian", "R1");
    line.LoadFromINI(ini);
    auto voice = [&](int id) {
        AresTriggers::Action(148, id, 0, nullptr, nullptr);
        return line.GetFilename();
    };
    Check(!strcmp(voice(1), "R1") && !*voice(-1) && !strcmp(voice(0), "A1"),
        "Ares EVA action selects, silences and restores voice");
    auto restoreVoice = [&](int id, const char *expected) {
        IStream *stream = nullptr;
        voice(id);
        const bool saved = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
            Speech_Save(stream) == S_OK && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr));
        voice(0);
        const bool restored = saved && Speech_Load(stream) == S_OK && !strcmp(line.GetFilename(), expected);
        if (stream) stream->Release();
        return restored;
    };
    Check(restoreVoice(1, "R1") && restoreVoice(-1, ""), "speech load restores the selected EVA index and silence");
    voice(0);
}
