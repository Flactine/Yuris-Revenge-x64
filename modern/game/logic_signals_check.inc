// SPDX-License-Identifier: GPL-3.0-or-later
// Use the real map parser, tag, timer and power action. The reference path is
// the native periodic TIME/RANDOM_TIME pair with no other raised flags.
static void CheckLogicSignals()
{
    using Signals = YR::ECS::LogicSignals;
    using Work = Signals::Work;
    namespace Battle = GameExtensions::Battle;
    HouseTypeClass country("E12CLKOWN");
    HouseClass owner(&country);
    CCINIClass ini;
    char row[128]{};
    sprintf_s(row, "%d,Clock,E12CLKTR", int(PERSISTENT));
    ini.Put_String("Tags", "E12CLKTAG", row);
    ini.Put_String("Triggers", "E12CLKTR", "E12CLKOWN,<none>,Clock,0,1,1,1,0");
    sprintf_s(row, "1,%d,0,2", int(TEVENT_TIME));
    ini.Put_String("Events", "E12CLKTR", row);
    sprintf_s(row, "1,146,11,%d,0,0,0,0,7", int(country.House));
    ini.Put_String("Actions", "E12CLKTR", row);
    TagTypeClass definition("E12CLKTAG");
    const bool loaded = definition.Read_INI(ini) && definition.FirstTrigger &&
        definition.FirstTrigger->Read_INI(ini) && definition.FirstTrigger->FirstEvent &&
        definition.FirstTrigger->FirstEvent->Event == TEVENT_TIME &&
        definition.FirstTrigger->FirstEvent->Data.Value == 2 && definition.FirstTrigger->FirstAction;
    Check(loaded, "E12 periodic map clock and power action load from INI");
    if (!loaded) return;
    definition.FirstTrigger->House = &country;
    auto* condition = definition.FirstTrigger->FirstEvent;
    const auto savedFrame = Frame;
    const auto savedRandom = Scen->RandomNumber;
    const bool crate = Scen->IsCrateBeenPickedUp, globals = Scen->IsGlobalChanged,
        ambient = Scen->IsAmbientLightChanged, active = GameActive, debug = Debug_Map;
    GameActive = true;
    Debug_Map = false;
    Frame = 120;
    TagClass tag(&definition);
    auto* runtime = tag.Trigger;
    runtime->Enable();
    Scen->IsCrateBeenPickedUp = Scen->IsGlobalChanged = Scen->IsAmbientLightChanged = true;
    bool priority = Signals::First(*Scen) == TEVENT_PICKUP_CRATE_ANY;
    Scen->IsCrateBeenPickedUp = false;
    priority &= Signals::First(*Scen) == TEVENT_GLOBAL_SET;
    Scen->IsGlobalChanged = false;
    priority &= Signals::First(*Scen) == TEVENT_AMBIENT_LESS_THAN;
    Scen->IsAmbientLightChanged = false;
    Check(priority && Signals::First(*Scen) == TEVENT_TIME,
        "E12 periodic dispatch takes the first active signal in original order");
    const int initial = owner.AuxiliaryPower;
    Frame += 2 * TICKS_PER_SECOND - 1;
    Check(Signals::Select(tag) == Work::None && Signals::Poll(tag, *Scen) &&
        owner.AuxiliaryPower == initial, "E12 pending timer skips a false wake one frame before expiry");
    ++Frame;
    Check(Signals::Select(tag) == Work::First && Signals::Poll(tag, *Scen) &&
        owner.AuxiliaryPower == initial + 7 && Signals::Select(tag) == Work::None,
        "E12 due persistent clock fires a real action exactly once and rearms");
    runtime->Flag_Event_Tripped(0);
    Check(Signals::Select(tag) == Work::First && Signals::Poll(tag, *Scen) &&
        owner.AuxiliaryPower == initial + 14 && !runtime->Is_Event_Tripped(0),
        "E12 remembered clock bypasses the pending check and clears on rearm");
    runtime->Disable();
    Frame += 3 * TICKS_PER_SECOND;
    Check(Signals::Select(tag) == Work::None && Signals::Poll(tag, *Scen) &&
        owner.AuxiliaryPower == initial + 14, "E12 disabled clock skips an expired timer");
    {
        TriggerClass sibling(definition.FirstTrigger);
        sibling.Enable();
        runtime->LinkedTo = &sibling;
        Frame += 3 * TICKS_PER_SECOND;
        Check(!Signals::Poll(tag, *Scen) && tag.Spring(TEVENT_TIME) && owner.AuxiliaryPower == initial + 21,
            "E12 disabled head cannot mask an enabled sibling");
        runtime->LinkedTo = nullptr;
    }
    runtime->Enable();
    {
        TEventClass extra;
        extra.Event = TEVENT_GAME_TIME;
        extra.Data.Value = 0;
        condition->Next = &extra;
        Check(!Signals::Poll(tag, *Scen), "E12 pending clock in an AND chain retains all native signals");
        condition->Next = nullptr;
    }
    condition->Event = TEVENT_LEAVES_MAP;
    Check(!Signals::Poll(tag, *Scen), "E12 non-whitelisted native events retain full dispatch");
    condition->Event = TEVENT_RANDOM_TIME;
    condition->Data.Value = 4;
    const auto seed = Scen->RandomNumber;
    const auto clockCRC = [&] { CRCEngine crc; runtime->Compute_CRC(crc); return crc(); };
    const auto start = Frame;
    runtime->Reset_All_Timed_Events();
    const auto afterArm = Scen->RandomNumber.Diagnostic_State_Hash();
    Check(Signals::Select(tag) == Work::None && Signals::Poll(tag, *Scen) &&
        afterArm == Scen->RandomNumber.Diagnostic_State_Hash(),
        "E12 waiting on a random clock consumes no additional draw");
    Frame += 8 * TICKS_PER_SECOND;
    const int before = owner.AuxiliaryPower;
    const bool consumed = Signals::Poll(tag, *Scen);
    const auto afterFire = Scen->RandomNumber.Diagnostic_State_Hash();
    const auto afterCRC = clockCRC();
    Frame = start;
    Scen->RandomNumber = seed;
    runtime->Reset_All_Timed_Events();
    Frame += 8 * TICKS_PER_SECOND;
    if (!tag.Spring(TEVENT_TIME)) tag.Spring(TEVENT_RANDOM_TIME);
    Check(consumed && owner.AuxiliaryPower == before + 14 && afterFire != afterArm &&
        afterFire == Scen->RandomNumber.Diagnostic_State_Hash() && afterCRC == clockCRC(),
        "E12 random expiry matches native action count, rearmed timer CRC and random state");
    // An extension can accept the second signal even if the native timer is pending.
    struct Probe { int count{}; int raised[2]{}; } probe;
    const auto* api = Battle::Service();
    Battle::Connecting(true);
    auto handle = api->subscribe(YR_B_CONDITION, 0, 0xE12015,
        [](void* data, const YR_BEventV1* event, YR_BReplyV1* reply) -> int32_t {
            auto& sample = *static_cast<Probe*>(data);
            if (sample.count < 2) sample.raised[sample.count] = event->data.dispatch.raised;
            ++sample.count;
            if (event->data.dispatch.raised != TEVENT_RANDOM_TIME) return YR_B_PASS;
            reply->value = 1;
            return YR_B_SET;
        }, &probe);
    Battle::Connecting(false);
    Battle::EnableSimulation(true);
    const auto power = owner.AuxiliaryPower;
    const bool full = !Signals::Poll(tag, *Scen);
    LogicTags.Add(&tag);
    Signals::Run();
    LogicTags.Delete(&tag);
    Check(handle && full && probe.count == 2 && probe.raised[0] == TEVENT_TIME &&
        probe.raised[1] == TEVENT_RANDOM_TIME && owner.AuxiliaryPower == power + 7,
        "E12 subscribed condition sees both signals and overrides a pending random clock");
    Battle::EnableSimulation(false);
    Check(handle && api->unsubscribe(handle) && Signals::Select(tag) == Work::None,
        "E12 condition release restores timer admission on the same tag");
    runtime->Flag_Event_Untripped(0);
    condition->Data.Value = -1;
    const auto baseline = owner.AuxiliaryPower;
    for (auto code : {TEVENT_GLOBAL_SET, TEVENT_LOCAL_SET, TEVENT_GLOBAL_CLEAR, TEVENT_LOCAL_CLEAR}) {
        runtime->Flag_Event_Untripped(0);
        condition->Event = code;
        const int expected = (code == TEVENT_GLOBAL_CLEAR || code == TEVENT_LOCAL_CLEAR) ? 7 : 0;
        const auto previous = owner.AuxiliaryPower;
        Check(Signals::Select(tag) == Work::First && Signals::Poll(tag, *Scen) &&
            owner.AuxiliaryPower == previous + expected,
            "E12 single variable condition retains native invalid-index truth value");
    }
    sprintf_s(row, "%d,Clock,E12CLKTR", int(SEMIPERSISTENT));
    ini.Put_String("Tags", "E12CLKTAG", row);
    const auto semi = definition.Read_INI(ini) && definition.FirstTrigger == runtime->Class;
    tag.AttachCount = 2;
    condition->Event = TEVENT_GAME_TIME;
    condition->Data.Value = 0;
    runtime->Flag_Event_Untripped(0);
    Check(semi && Signals::Poll(tag, *Scen) && owner.AuxiliaryPower == baseline + 14 &&
        !tag.IsToDie && !runtime->Is_Marked_To_Delete() && tag.AttachCount == 2,
        "E12 semi-persistent global check leaves both attachments intact");
    tag.AttachCount = 0;
    tag.Unlink(runtime);
    delete runtime;
    Frame = savedFrame;
    Scen->RandomNumber = savedRandom;
    Scen->IsCrateBeenPickedUp = crate;
    Scen->IsGlobalChanged = globals;
    Scen->IsAmbientLightChanged = ambient;
    GameActive = active;
    Debug_Map = debug;
}
