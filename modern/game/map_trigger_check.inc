// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/map_rules.h"
#include "taction.h"
#include "tevent.h"
#include "trigtype.h"
#include "trigger.h"
#include "crc.h"

static void CheckMapTriggers(HouseClass& player)
{
    namespace Variables = GameExtensions::MapRules;
    const bool changed = Scen->IsGlobalChanged;
    const auto random = Scen->RandomNumber;
    CCINIClass input, output;
    TriggerTypeClass definition("P5TEST");
    char row[256]{};
    sprintf_s(row,"%s,<none>,Compare,0,1,1,1,0",player.Class->Name());
    input.Put_String("Triggers",definition.Name(),row);
    const char* condition = "1,524,2,1234,512";
    const char* operations = "2,504,0,1234,2,512,0,1,A,501,0,1234,1,-2,0,0,A";
    input.Put_String("Events",definition.Name(),condition);
    input.Put_String("Actions",definition.Name(),operations);
    Verify(definition.Read_INI(input) && definition.House == player.Class && definition.FirstEvent &&
        definition.FirstAction && definition.FirstAction->Next &&
        definition.Attaches_To() == ATTACH_GENERAL, "Phobos CCINI trigger attaches to the logic list");
    Verify(definition.Write_INI(output) &&
        output.Get_String("Events",definition.Name(),"",row,sizeof(row)) && !strcmp(row,condition) &&
        output.Get_String("Actions",definition.Name(),"",row,sizeof(row)) && !strcmp(row,operations),
        "FA2 event code 2 and ordered numeric actions retain all parameters");
    const auto digest = [](const auto& entry) {
        CRCEngine crc;
        entry.Compute_CRC(crc);
        return crc();
    };
    auto* operation = definition.FirstAction;
    auto* event = definition.FirstEvent;
    const auto before = digest(*operation);
    operation->TriggerRect.Height = 0;
    Verify(digest(*operation) != before,"source variable scope affects the action checksum");
    operation->TriggerRect.Height = 1;
    const auto expected = digest(*event);
    event->String[2] = '3';
    Verify(digest(*event) != expected,"comparison operand affects the event checksum");
    event->String[2] = '2';

    TriggerClass trigger(&definition);
    int value{};
    Verify(trigger.Should_Spring(TEVENT_TIME,nullptr,false,true) &&
        !trigger.Is_Event_Tripped(0) && trigger.Spring(nullptr,Cell(0,0)) &&
        Variables::Get(false,1234,value) && value == 2 &&
        !trigger.Should_Spring(TEVENT_TIME,nullptr,false,true),
        "persistent trigger reevaluates local > global after subtracting a global then adding -2");

    TEventClass first, second;
    char events[] = "2,502,2,1234,2,508,2,512,3";
    strtok(events,",");
    first.Read_INI();
    second.Read_INI();
    CDTimerClass<FrameTimerClass> timer(0);
    bool repeat = true;
    Verify(first(TEVENT_ANY,&player,nullptr,timer,repeat,nullptr) &&
        second(TEVENT_TIME,&player,nullptr,timer,repeat,nullptr),
        "adjacent comparisons consume exactly four tokens and accept unrelated notifications");

    TActionClass restore;
    char actions[] = "1,502,0,1234,7,7,0,0,A";
    strtok(actions,",");
    restore.Read_INI();
    Verify(restore(&player,nullptr,nullptr,Cell(0,0)) &&
        Variables::Get(false,1234,value) && value == 7 && Variables::Get(true,512,value) && value == 3 &&
        trigger.Should_Spring(TEVENT_RANDOM_TIME,nullptr,false,true),
        "fixed-range random action restores only its target and rearms the comparison");
    Scen->RandomNumber = random;
    Scen->IsGlobalChanged = changed;
}
