// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/map_events.h"
#include "game/extensions/script_lists.h"
#include "game/building_index.h"
#include "persistence/policy_block.h"
#include "building.h"
#include "infantry.h"
#include "infatype.h"

static void CheckNativeMapEvents(HouseClass& player)
{
    using namespace GameExtensions;
    Verify(MapEvents::Available() && NativeSave::VariableVersion() >= 12, "Phobos map event version negotiated");
    CCINIClass input, output;
    UnitTypeClass tank("P5ENTRY");
    UnitClass unit;
    unit.Class = &tank;
    unit.House = &player;
    const int country = player.Class->House;
    char row[256]{};
    {
        InfantryTypeClass spyType("P5AGENT"), disguise("P5COVER");
        spyType.IsAgent=true;
        InfantryClass spy;
        spy.Class=&spyType;
        spy.House=&player;
        TriggerTypeClass identity("P5SPY");
        sprintf_s(row,"%s,<none>,Agent,0,1,1,1,0",player.Class->Name());
        input.Put_String("Triggers",identity.Name(),row);
        sprintf_s(row,"2,54,0,%d,53,0,%d",int(disguise.Fetch_Heap_ID()),country);
        input.Put_String("Events",identity.Name(),row);
        input.Put_String("Actions",identity.Name(),"1,510,0,0,1,0,0,0,A");
        Verify(identity.Read_INI(input) && (identity.Attaches_To()&ATTACH_OBJECT) &&
            (identity.Attaches_To()&ATTACH_CELL),"D265 spy identity can attach to site and cell");
        TriggerClass notify(&identity);
        const auto enter=[&] {
            const int first=notify.Should_Spring(TEventType(53),&spy,false,true);
            return first+int(notify.Should_Spring(TEventType(54),&spy,false,true));
        };
        spy.Disguised=true;
        spy.DisguisedAsHouse=nullptr;
        spy.Disguise=&disguise;
        Verify(enter()==0,"D265 local viewer is not the spy country");
        spy.DisguisedAsHouse=&player;
        spy.Disguise=nullptr;
        Verify(enter()==0,"D265 no invented default infantry or cross-entry latch");
        spy.Disguise=&disguise;
        Verify(enter()==1 && enter()==1 && !notify.Is_Event_Tripped(0) && !notify.Is_Event_Tripped(1),
            "D265 country and infantry both match once per entrant");
        {
            TriggerTypeClass triple("P5THREE");
            sprintf_s(row,"%s,<none>,Agent,0,1,1,1,0",player.Class->Name());
            input.Put_String("Triggers",triple.Name(),row);
            sprintf_s(row,"3,2,0,0,53,0,%d,54,0,%d",country,int(disguise.Fetch_Heap_ID()));
            input.Put_String("Events",triple.Name(),row);
            input.Put_String("Actions",triple.Name(),"1,510,0,0,1,0,0,0,A");
            Verify(triple.Read_INI(input),"D265 three separate spy conditions parse");
            TriggerClass all(&triple);
            // Only 53 and 54 form an identity pair. Infiltration (2) is
            // transient and cannot be remembered by a different signal.
            Verify(!all.Should_Spring(TEVENT_SPIED,&spy,false,true) &&
                !all.Should_Spring(TEventType(53),&spy,false,true) &&
                !all.Should_Spring(TEventType(54),&spy,false,true) &&
                !all.Is_Event_Tripped(0) && !all.Is_Event_Tripped(1) && !all.Is_Event_Tripped(2),
                "D265 infiltration is not a persistent prerequisite for identity");
        }
        spy.Disguised=false;
        Verify(!enter(),"D265 cleared disguise cannot satisfy stale identity");
        auto* head=identity.FirstEvent;
        head->Event=TEVENT_SPIED;
        auto* tail=head->Next;
        head->Next=nullptr;
        Verify(notify.Should_Spring(TEVENT_SPIED,&spy,false,true) && !notify.Is_Event_Tripped(0) &&
            !notify.Should_Spring(TEVENT_SPIED,&unit,false,true) &&
            !notify.Should_Spring(TEventType(54),&spy,false,true),
            "D265 event 2 accepts the infiltrating agent alone without latching");
        head->Next=tail;
        spy.Disguise=nullptr;
        spy.DisguisedAsHouse=nullptr;
        spy.House=nullptr;
        spy.Class=nullptr;
    }
    {
        TriggerTypeClass broken("P5BROKE");
        sprintf_s(row,"%s,<none>,Shield,0,1,1,1,0",player.Class->Name());
        input.Put_String("Triggers",broken.Name(),row);
        input.Put_String("Events",broken.Name(),"1,600,2,0,0");
        input.Put_String("Actions",broken.Name(),"1,510,0,0,1,0,0,0,A");
        Verify(broken.Read_INI(input) && broken.Attaches_To()==ATTACH_OBJECT &&
            broken.Write_INI(output) && output.Get_String("Events",broken.Name(),"",row,sizeof(row)) &&
            !strcmp(row,"1,600,2,0,0"),"600 shield break is an object event with two FA2 operands");
        TriggerClass notify(&broken);
        const auto event=TEventType(MapEvents::ShieldBroken);
        unit.ShieldData.HP=10;
        Verify(!notify.Should_Spring(event,&unit,false,true),"600 ignores a live shield");
        unit.ShieldData.HP=0;
        Verify(!notify.Should_Spring(TEVENT_TIME,&unit,false,true) &&
            !notify.Should_Spring(event,nullptr,false,true) && notify.Should_Spring(event,&unit,false,true),
            "600 requires the specific shield break signal and attached unit");
    }
    {
        TriggerTypeClass attached("P5FX");
        sprintf_s(row,"%s,<none>,Attach,0,1,1,1,0",player.Class->Name());
        input.Put_String("Triggers",attached.Name(),row);
        input.Put_String("Events",attached.Name(),"1,606,2,0,FX");
        input.Put_String("Actions",attached.Name(),"1,510,0,0,1,0,0,0,A");
        Verify(attached.Read_INI(input) && attached.Attaches_To()==ATTACH_OBJECT &&
            attached.Write_INI(output) && output.Get_String("Events",attached.Name(),"",row,sizeof(row)) &&
            !strcmp(row,"1,606,2,0,FX"),"606 preserves the named effect on the attached object");
        TriggerClass notify(&attached);
        const auto event=TEventType(MapEvents::EffectAttached);
        Verify(!notify.Should_Spring(event,&unit,false,true) &&
               !notify.Should_Spring(event,nullptr,false,true),"606 rejects missing recipient or effect");
    }
    TriggerTypeClass definition("P5ENTER");
    sprintf_s(row, "%s,<none>,Entry,0,1,1,1,0", player.Class->Name());
    input.Put_String("Triggers", definition.Name(), row);
    // TriggerType prepends events when reading and writes in linked-list order.
    const char* conditions = "2,605,2,-1,0,604,2,-2,p5entry";
    input.Put_String("Events", definition.Name(), conditions);
    input.Put_String("Actions", definition.Name(), "1,510,0,0,1,0,0,0,A");
    input.Put_String("AITargetTypes", "Tanks", "P5ENTRY");
    NativeSave::PolicyBlock previous;
    ScriptLists::Capture(previous);
    ScriptLists::Configure(&input, nullptr);
    Verify(definition.Read_INI(input) && definition.Attaches_To() == ATTACH_CELL &&
        definition.Write_INI(output) && output.Get_String("Events",definition.Name(),"",row,sizeof(row)) &&
        !strcmp(row,"2,604,2,-2,p5entry,605,2,-1,0"), "604/605 attach to cells and preserve adjacent FA2 operands");
    TriggerClass trigger(&definition);
    Verify(!trigger.Should_Spring(TEVENT_TIME,&unit,false,true) &&
        !trigger.Should_Spring(TEVENT_PLAYER_ENTERED,nullptr,false,true) &&
        trigger.Should_Spring(TEVENT_PLAYER_ENTERED,&unit,false,true) &&
        !trigger.Is_Event_Tripped(0) && !trigger.Is_Event_Tripped(1),
        "604/605 evaluate the same entrant only on entry and never latch");
    auto& first = *definition.FirstEvent;
    first.Data.Value = INT_MAX;
    Verify(!trigger.Should_Spring(TEVENT_PLAYER_ENTERED,&unit,false,true),
        "604 missing explicit owner cannot widen to wildcard");
    first.Data.Value = country;
    Verify(trigger.Should_Spring(TEVENT_PLAYER_ENTERED,&unit,false,true), "604 explicit country accepts its unit");
    first.Next->String = "2147483647";
    Verify(!trigger.Should_Spring(TEVENT_PLAYER_ENTERED,&unit,false,true), "605 out of range is false");
    first.Next->String = "0";
    ScriptLists::Clear();
    Verify(!trigger.Should_Spring(TEVENT_PLAYER_ENTERED,&unit,false,true), "605 has no stale list across maps");
    ScriptLists::Configure(nullptr, &previous);

    TEventClass event;
    CDTimerClass<FrameTimerClass> timer(0);
    bool repeat = true;
    const auto check = [&](int id) {
        event.Event = TEventType(id);
        return event(TEVENT_TIME,&player,nullptr,timer,repeat,nullptr);
    };
    char sequence[] = "2,601,2,4475,p5entry,602,2,4475,P5MISSING";
    strtok(sequence,",");
    event.Read_INI();
    const int slot = Scen->HouseIndices[0];
    Scen->HouseIndices[0] = Houses.ID(&player);
    Verify(Attaches_To(event.Event) == ATTACH_GENERAL && !check(601) && check(602),
        "601/602 valid absent unit via MP slot");
    player.UQuantity.Increment(tank.Fetch_Heap_ID());
    Verify(check(601) && !check(602), "601/602 use current ownership on each evaluation");
    Scen->HouseIndices[0] = -1;
    Verify(!check(601) && !check(602), "601/602 missing MP slot never triggers");
    Scen->HouseIndices[0] = slot;
    player.UQuantity.Decrement(tank.Fetch_Heap_ID());
    event.Read_INI();
    event.Data.Value = country;
    Verify(!check(601) && !check(602), "601/602 reject an unknown type after re-reading the event");

    BuildingTypeClass type("P5NOSCORE");
    type.DontScore = true;
    BuildingClass building;
    building.Class = &type;
    building.House = &player;
    building.IsActive = true;
    building.Strength = 100;
    building.IsInLimbo = false;
    char unscored[] = "1,601,2,0,P5NOSCORE";
    strtok(unscored,",");
    event.Read_INI();
    event.Data.Value = country;
    BuildingIndex::Synchronize(&building);
    BuildingIndex::Synchronize(&building);
    Verify(check(601) && !check(602), "unscored live building counts without ABQuantity");
    HouseTypeClass other("P5CAPT");
    HouseClass captor(&other);
    building.House = &captor;
    BuildingIndex::Synchronize(&building);
    Verify(check(602) && BuildingIndex::HasUnscored(&captor, type.Fetch_Heap_ID()),
        "capture transfers an unscored building without retaining its old owner");
    building.House = &player;
    BuildingIndex::Synchronize(&building);
    Verify(check(601) && !BuildingIndex::HasUnscored(&captor, type.Fetch_Heap_ID()),
        "recapture restores the event and removes the temporary owner's count");
    building.IsInLimbo = true;
    BuildingIndex::Synchronize(&building);
    Verify(!check(601) && check(602), "limbo removes an unscored building exactly once");
    building.IsInLimbo = false;
    building.Strength = 0;
    BuildingIndex::Synchronize(&building);
    Verify(check(602), "zero-strength unscored building stays absent");
    building.House = nullptr;
    building.Class = nullptr;
    BuildingTypeClass regular("P5ACTIVE");
    char active[] = "1,601,2,0,P5ACTIVE";
    strtok(active,",");
    event.Read_INI();
    event.Data.Value = country;
    player.BQuantity.Increment(regular.Fetch_Heap_ID());
    Verify(!check(601) && check(602), "unplaced production does not count as a building");
    player.ABQuantity.Increment(regular.Fetch_Heap_ID());
    Verify(check(601) && !check(602), "active building satisfies 601");
    player.ABQuantity.Decrement(regular.Fetch_Heap_ID());
    player.BQuantity.Decrement(regular.Fetch_Heap_ID());
    unit.House = nullptr;
    unit.Class = nullptr;
}
