// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckTriggerPass()
{
    // Isolate dispatch without touching unrelated production fixtures.
    struct Restore {
        std::vector<TagClass*> logic, map;
        int frame=Frame;
        bool active=GameActive, debug=Debug_Map;
        bool crate=Scen->IsCrateBeenPickedUp, globals=Scen->IsGlobalChanged,
            ambient=Scen->IsAmbientLightChanged;
        Restore() {
            for (int i=0;i<LogicTags.Count();++i) logic.push_back(LogicTags[i]);
            for (int i=0;i<MapTags.Count();++i) map.push_back(MapTags[i]);
            LogicTags.Reset_Active(); MapTags.Reset_Active();
            GameActive=true; Debug_Map=false;
            Frame=120;
            Scen->IsCrateBeenPickedUp=Scen->IsGlobalChanged=Scen->IsAmbientLightChanged=false;
        }
        ~Restore() {
            LogicTags.Reset_Active(); MapTags.Reset_Active();
            for (auto* tag:logic) LogicTags.Add(tag);
            for (auto* tag:map) MapTags.Add(tag);
            Frame=frame;
            GameActive=active; Debug_Map=debug;
            Scen->IsCrateBeenPickedUp=crate; Scen->IsGlobalChanged=globals;
            Scen->IsAmbientLightChanged=ambient;
        }
    } restore;
    const int pending=ObjectsToDelete.Count(), tags=Tags.Count(), triggers=Triggers.Count();
    HouseTypeClass country("E12PASSOWN");
    HouseClass owner(&country);
    CCINIClass ini;
    auto load=[&](TagTypeClass& definition,const char* id,const char* trigger,int persistence,int power) {
        char row[160]{};
        sprintf_s(row,"%d,Pass,%s",persistence,trigger);
        ini.Put_String("Tags",id,row);
        ini.Put_String("Triggers",trigger,"E12PASSOWN,<none>,Pass,0,1,1,1,0");
        sprintf_s(row,"1,%d,0,0",int(TEVENT_GAME_TIME));
        ini.Put_String("Events",trigger,row);
        sprintf_s(row,"1,146,11,%d,0,0,0,0,%d",int(country.House),power);
        ini.Put_String("Actions",trigger,row);
        const bool ok=definition.Read_INI(ini) && definition.FirstTrigger &&
            definition.FirstTrigger->Read_INI(ini) && definition.FirstTrigger->FirstEvent &&
            definition.FirstTrigger->FirstEvent->Event==TEVENT_GAME_TIME &&
            definition.FirstTrigger->FirstAction;
        if (ok) definition.FirstTrigger->House=&country;
        return ok;
    };
    TagTypeClass onceType("E12PASSONE"), repeatType("E12PASSREP");
    const bool loaded=load(onceType,"E12PASSONE","E12PASSTR1",int(VOLATILE),7) &&
        load(repeatType,"E12PASSREP","E12PASSTR2",int(PERSISTENT),11);
    Check(loaded,"E12 trigger pass loads native volatile and persistent power actions");
    const auto release=[](TagClass& tag) {
        auto* runtime=tag.Trigger;
        ObjectsToDelete.Delete(&tag);
        if (runtime) {
            ObjectsToDelete.Delete(runtime);
            tag.Unlink(runtime);
            delete runtime;
        }
    };
    if (loaded) {
        TagClass once(&onceType), repeat(&repeatType);
        auto* onceTrigger=once.Trigger;
        auto* repeatTrigger=repeat.Trigger;
        onceTrigger->Enable(); repeatTrigger->Enable();
        LogicTags.Add(&once); LogicTags.Add(&repeat);
        const int power=owner.AuxiliaryPower;
        YR::ECS::LogicSignals::Run();
        Check(owner.AuxiliaryPower==power+18 && LogicTags.Count()==1 && LogicTags[0]==&repeat,
            "E12 volatile current tag detaches without skipping its persistent successor");
        ++Frame;
        YR::ECS::LogicSignals::Run();
        Check(owner.AuxiliaryPower==power+29 && LogicTags.Count()==1 && LogicTags[0]==&repeat,
            "E12 next frame repeats only the remaining persistent map trigger");
        Logic.Detach(&repeat);
        // Spring queues both volatile objects. Unlink before stack tag
        // destruction so its destructor cannot enqueue either trigger again.
        release(once);
        release(repeat);
    }
    if (loaded) {
        TagClass once(&onceType), repeat(&repeatType);
        once.Trigger->Enable(); repeat.Trigger->Enable();
        owner.HouseTags.Add(&once); owner.HouseTags.Add(&repeat);
        BuildingTypeClass type("E12PASSBLD");
        BuildingClass site(&type, &owner);
        const auto oldPlayer=PlayerPtr;
        PlayerPtr=nullptr;
        const int power=owner.AuxiliaryPower;
        owner.Attacked(&site);
        PlayerPtr=oldPlayer;
        Check(owner.AuxiliaryPower==power+18 && owner.HouseTags.Count()==1 &&
            owner.HouseTags[0]==&repeat, "E12 base attack reaches the tag after a one-shot action");
        owner.Detach(&once,true);
        owner.Detach(&repeat,true);
        release(once);
        release(repeat);
    }
    if (loaded) {
        TagTypeClass missing("E12PASSNEW"), cellOnly("E12PASSCELL");
        const bool prepared=load(missing,"E12PASSNEW","E12PASSTR3",int(PERSISTENT),13) &&
            load(cellOnly,"E12PASSCELL","E12PASSTR4",int(PERSISTENT),17);
        Check(prepared,"E12 binding fixture loads a new clock and a cell-only tag");
        if (prepared) {
            auto* extra=missing.FirstTrigger->FirstEvent;
            extra->Event=TEVENT_RANDOM_TIME;
            extra->Data.Value=8;
            cellOnly.FirstTrigger->FirstEvent->Event=TEVENT_CROSS_VERTICAL;
            repeatType.FirstTrigger->FirstEvent->Event=TEVENT_ANY;
            TagClass prior(&onceType), first(&repeatType), duplicate(&repeatType);
            DynamicVectorClass<TagTypeClass*> definitions;
            for (auto* def:{&repeatType,&cellOnly,&onceType,&missing}) definitions.Add(def);
            const int count=Tags.Count();
            const auto savedRandom=Scen->RandomNumber;
            YR::ECS::LogicSignals::Bind(definitions);
            auto* added=Tags.Count()==count+1 ? Tags[count] : nullptr;
            Check(added && added->Class==&missing && LogicTags.Count()==3 &&
                LogicTags[0]==&first && LogicTags[1]==&prior && LogicTags[2]==added,
                "E12 map registration uses the first existing instance and definition order");
            Check(MapTags.Count()==1 && MapTags[0]==&first && owner.HouseTags.Count()==1 &&
                owner.HouseTags[0]==&first, "E12 one runtime tag supplies all requested map and house roles");
            const auto boundRandom=Scen->RandomNumber.Diagnostic_State_Hash();
            Scen->RandomNumber=savedRandom;
            TagClass reference(&missing);
            Check(boundRandom!=savedRandom.Diagnostic_State_Hash() &&
                boundRandom==Scen->RandomNumber.Diagnostic_State_Hash(),
                "E12 only a missing routed tag consumes its native timer draw");
            Scen->RandomNumber=savedRandom;
            release(reference);
            LogicTags.Reset_Active();
            MapTags.Reset_Active();
            owner.HouseTags.Reset_Active();
            release(prior); release(first); release(duplicate);
            if (added) { release(*added); delete added; }
            repeatType.FirstTrigger->FirstEvent->Event=TEVENT_GAME_TIME;
        }
    }
    {
        TagClass a(nullptr),b(nullptr),c(nullptr);
        for (auto* tag:{&a,&b,&c}) { LogicTags.Add(tag); MapTags.Add(tag); }
        std::vector<TagClass*> logicSeen,mapSeen;
        YR::ECS::TagPass::Run(LogicTags,[&](TagClass& tag) {
            logicSeen.push_back(&tag);
            if (&tag==&a) YR::ECS::TagPass::Run(MapTags,[&](TagClass& nested) {
                mapSeen.push_back(&nested);
                if (&nested==&a) { Logic.Detach(&a); Map.Detach(&a); Map.Detach(&b); }
            });
        });
        Check(logicSeen==std::vector<TagClass*>({&a,&b,&c}) &&
            mapSeen==std::vector<TagClass*>({&a,&c}),
            "E12 nested map removal repairs its own cursor and the suspended logic cursor independently");
        for (auto* tag:{&a,&b,&c}) { Logic.Detach(tag); Map.Detach(tag); }
        for (auto* tag:{&a,&b,&c}) { LogicTags.Add(tag); MapTags.Add(tag); }
        logicSeen.clear(); mapSeen.clear();
        YR::ECS::TagPass::Run(MapTags,[&](TagClass& tag) {
            mapSeen.push_back(&tag);
            if (&tag==&a) YR::ECS::TagPass::Run(LogicTags,[&](TagClass& nested) {
                logicSeen.push_back(&nested);
                if (&nested==&a) { Map.Detach(&a); Logic.Detach(&a); Logic.Detach(&b); }
            });
        });
        Check(mapSeen==std::vector<TagClass*>({&a,&b,&c}) &&
            logicSeen==std::vector<TagClass*>({&a,&c}),
            "E12 nested logic removal cannot advance the independent map queue past its successor");
        for (auto* tag:{&a,&b,&c}) { Logic.Detach(tag); Map.Detach(tag); }
        for (auto* tag:{&a,&b,&a,&c,&a}) { LogicTags.Add(tag); MapTags.Add(tag); }
        logicSeen.clear(); mapSeen.clear();
        YR::ECS::TagPass::Run(LogicTags,[&](TagClass& tag) {
            logicSeen.push_back(&tag);
            if (&tag==&a) YR::ECS::TagPass::Run<true>(MapTags,[&](TagClass& nested) {
                mapSeen.push_back(&nested);
                if (&nested==&a) Detach_This_From_All(&a,true);
            });
        });
        Check(logicSeen==std::vector<TagClass*>({&a,&b,&c}) &&
            mapSeen==std::vector<TagClass*>({&a,&c,&b}) && LogicTags.Count()==2 &&
            MapTags.Count()==2, "E12 nested tag retirement removes all duplicate logic and map slots in order");
        for (auto* tag:{&a,&b,&c}) { Logic.Detach(tag); Map.Detach(tag); }
    }
    {
        HouseClass other(&country);
        TagClass a,b,c,d;
        for (auto* tag:{&a,&b,&c}) owner.HouseTags.Add(tag);
        for (auto* tag:{&a,&c,&d}) other.HouseTags.Add(tag);
        std::vector<TagClass*> seen, nested;
        YR::ECS::TagPass::Run(owner.HouseTags, [&](TagClass& current) {
            seen.push_back(&current);
            if (&current==&a) YR::ECS::TagPass::Run<true>(other.HouseTags, [&](TagClass& inner) {
                nested.push_back(&inner);
                if (&inner==&d) {
                    other.Detach(&a,true); // earlier in the reverse pass
                    owner.Detach(&b,true); // future in the suspended forward pass
                    owner.HouseTags.Add(&d);
                }
            });
        });
        Check(seen==std::vector<TagClass*>({&a,&c}) && nested==std::vector<TagClass*>({&d,&c}),
            "E12 nested house dispatch repairs only the affected lists and defers new tags");
        seen.clear(); nested.clear();
        YR::ECS::TagPass::Run(owner.HouseTags, [&](TagClass& current) {
            seen.push_back(&current);
            if (&current==&a) YR::ECS::TagPass::Run(other.HouseTags, [&](TagClass& inner) {
                nested.push_back(&inner);
                other.HouseTags.Reset_Active();
            });
        });
        Check(seen==std::vector<TagClass*>({&a,&c,&d}) && nested==std::vector<TagClass*>({&c}),
            "E12 clearing a nested house leaves its caller's tag range intact");
        seen.clear();
        YR::ECS::TagPass::Run(owner.HouseTags, [&](TagClass& current) {
            seen.push_back(&current);
            if (&current==&a && seen.size()==1) {
                owner.HouseTags.Add_Head(&b);
                owner.HouseTags.Set_Active(3);
                owner.HouseTags.Add(&d);
            }
        });
        Check(seen==std::vector<TagClass*>({&a,&c}) && owner.HouseTags.Count()==4,
            "E12 prepending and replacing a truncated house suffix cannot replay or admit a new tag");
        owner.HouseTags.Reset_Active();
    }
    Check(LogicTags.Count()==0 && MapTags.Count()==0 && ObjectsToDelete.Count()==pending &&
        Tags.Count()==tags && Triggers.Count()==triggers,
        "E12 trigger pass fixtures retire runtime objects without stale queues or deferred double deletion");
}
