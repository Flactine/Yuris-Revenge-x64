// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckVariableClocks()
{
    const auto savedRandom = Scen->RandomNumber;
    const auto make = [](const char* id, TEventType clock, int seconds, TEventType variable, int key) {
        auto* def = new TriggerTypeClass(id);
        auto* e = def->FirstEvent = new TEventClass();
        e->Event = clock;
        e->Data.Value = seconds;
        e = e->Next = new TEventClass();
        e->Event = variable;
        e->Data.Value = key;
        return def;
    };
    TagTypeClass a("E12CA"), b("E12CB"), local("E12CL"), other("E12CO"), blank("E12CN");
    a.FirstTrigger = make("E12CA1", TEVENT_RANDOM_TIME, 21, TEVENT_GLOBAL_SET, 17);
    auto* extra = a.FirstTrigger->FirstEvent->Next->Next = new TEventClass();
    extra->Event = TEVENT_GLOBAL_CLEAR;
    extra->Data.Value = 17;
    b.FirstTrigger = make("E12CB1", TEVENT_RANDOM_TIME, 46, TEVENT_GLOBAL_CLEAR, 17);
    local.FirstTrigger = make("E12CL1", TEVENT_TIME, 4, TEVENT_LOCAL_SET, 17);
    other.FirstTrigger = make("E12CO1", TEVENT_TIME, 6, TEVENT_LOCAL_CLEAR, 70000);
    TagClass first(&a), empty(&blank), nearby(&local), second(&b), sparse(&other);
    const auto state = [](TriggerClass& t) { CRCEngine crc; t.Compute_CRC(crc); return crc(); };
    const auto checkOrder = [&](const char* description) {
        const auto seed = Scen->RandomNumber;
        first.Trigger->Flag_Event_Tripped(0);
        second.Trigger->Flag_Event_Tripped(0);
        TagClass::All_Timer_Global_Reset(17);
        const auto hash = Scen->RandomNumber.Diagnostic_State_Hash();
        const auto x = state(*first.Trigger), y = state(*second.Trigger);
        Scen->RandomNumber = seed;
        first.Timer_Global_Reset(17);
        second.Timer_Global_Reset(17);
        Check(hash == Scen->RandomNumber.Diagnostic_State_Hash() &&
            hash != seed.Diagnostic_State_Hash() && x == state(*first.Trigger) &&
            y == state(*second.Trigger), description);
    };
    nearby.Trigger->Flag_Event_Tripped(0);
    sparse.Trigger->Flag_Event_Tripped(0);
    checkOrder("E12 indexed clocks match native tag order and count duplicate conditions once");
    Check(nearby.Trigger->Is_Event_Tripped(0) && sparse.Trigger->Is_Event_Tripped(0) &&
        !first.Trigger->Is_Event_Tripped(0) && !second.Trigger->Is_Event_Tripped(0),
        "E12 global clock change skips same-number local and unrelated clocks");
    first.Trigger->Flag_Event_Tripped(0);
    TagClass::All_Timer_Local_Reset(17);
    Check(first.Trigger->Is_Event_Tripped(0) && !nearby.Trigger->Is_Event_Tripped(0) &&
        sparse.Trigger->Is_Event_Tripped(0), "E12 local clock wakes only its own dependency");
    TagClass::All_Timer_Local_Reset(70000);
    Check(!sparse.Trigger->Is_Event_Tripped(0), "E12 clock index keeps sparse high variable IDs intact");

    auto* late = new TagClass(&a);
    auto* child = late->Trigger;
    child->Flag_Event_Tripped(0);
    TagClass::All_Timer_Global_Reset(17);
    Check(!child->Is_Event_Tripped(0), "E12 late object-only tag joins warm clock directory");
    delete late;
    ObjectsToDelete.Delete(child);
    delete child;
    checkOrder("E12 deleting a warm tag unregisters it without changing the surviving order");

    auto* linked = new TriggerClass(b.FirstTrigger);
    nearby.Link(linked);
    linked->Flag_Event_Tripped(0);
    linked->LinkedTo->Flag_Event_Tripped(0);
    TagClass::All_Timer_Global_Reset(17);
    Check(!linked->Is_Event_Tripped(0) && linked->LinkedTo->Is_Event_Tripped(0),
        "E12 link edit rebinds clock dependencies while keeping sibling timers separate");
    nearby.Unlink(linked);
    linked->Flag_Event_Tripped(0);
    checkOrder("E12 unlink removes the extra random clock before the next dispatch");
    Check(linked->Is_Event_Tripped(0), "E12 detached trigger receives no clock reset");
    delete linked;
    // Direct member writes must notify both the pointer and clock indexes.
    auto* appended = new TriggerClass(a.FirstTrigger);
    nearby.Trigger->LinkedTo = appended;
    appended->Flag_Event_Tripped(0);
    TagClass::All_Timer_Global_Reset(17);
    Check(!appended->Is_Event_Tripped(0), "E12 direct sibling binding introduces a new timed dependency");
    delete appended;
    checkOrder("E12 retiring that sibling drops its random clock dependency");
    // Save latched clocks, then compare the next real reset to the
    // uninterrupted sequence. The new tags and clocks live at new addresses.
    StreamFixture image;
    first.Trigger->Flag_Event_Tripped(0);
    second.Trigger->Flag_Event_Tripped(0);
    const bool saved = SUCCEEDED(first.Save(&image, FALSE)) &&
        SUCCEEDED(first.Trigger->Save(&image, FALSE)) && SUCCEEDED(second.Save(&image, FALSE)) &&
        SUCCEEDED(second.Trigger->Save(&image, FALSE));
    const auto before = Scen->RandomNumber;
    first.Timer_Global_Reset(17);
    second.Timer_Global_Reset(17);
    const auto nativeA = state(*first.Trigger), nativeB = state(*second.Trigger);
    const auto nativeRng = Scen->RandomNumber.Diagnostic_State_Hash();
    for (auto* tag : {&first, &nearby, &second, &sparse}) {
        auto* t = tag->Trigger;
        tag->Unlink(t);
        delete t;
    }
    {
        SwizzleLoadScope load;
        TriggerClass x(nullptr), y(nullptr);
        TagClass left(&blank), right(&blank);
        TagClass::All_Timer_Global_Reset(17); // Prime the now-empty route.
        const bool loaded = saved && SUCCEEDED(image.Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(left.Load(&image)) && SUCCEEDED(x.Load(&image)) &&
            SUCCEEDED(right.Load(&image)) && SUCCEEDED(y.Load(&image));
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&a), &a);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&b), &b);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(a.FirstTrigger), a.FirstTrigger);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(b.FirstTrigger), b.FirstTrigger);
        const auto result = Swizzler.Reset();
        const bool rebound = loaded && SUCCEEDED(result) && left.Trigger == &x &&
            right.Trigger == &y && x.Class == a.FirstTrigger && y.Class == b.FirstTrigger &&
            x.Is_Event_Tripped(0) && y.Is_Event_Tripped(0);
        Scen->RandomNumber = before;
        if (rebound) TagClass::All_Timer_Global_Reset(17);
        Check(rebound && state(x) == nativeA && state(y) == nativeB &&
            Scen->RandomNumber.Diagnostic_State_Hash() == nativeRng,
            "E12 first variable change after tag and trigger stream relocation matches continuous clocks and RNG");
        Detach_This_From_All(&x, true);
        Check(rebound && !left.Trigger && right.Trigger == &y,
            "E12 the restored tag head subscribes to the relocated trigger and no other clock");
        left.Unlink(&x);
        right.Unlink(&y);
    }
    Scen->RandomNumber = savedRandom;
}
