// SPDX-License-Identifier: GPL-3.0-or-later
// Included after the production harness and game/ecs/team_schedule.h.
static void CheckTeamSchedule(HouseClass& owner)
{
    using Pass = YR::ECS::TeamPass;
    std::vector<TeamClass*> original;
    for (int i=0;i<Teams.Count();++i) original.push_back(Teams[i]);

    struct NativeRoster {
        HouseClass& owner;
        std::vector<std::unique_ptr<TeamClass>> owned;
        TeamClass* Add() {
            auto team=std::make_unique<TeamClass>(nullptr,&owner);
            auto* result=team.get();
            owned.push_back(std::move(team));
            return result;
        }
        int Label(const TeamClass& team) const {
            for (unsigned i=0;i<owned.size();++i)
                if (owned[i].get()==&team) return int(i);
            return -1; // Existing production fixtures must never be updated.
        }
        void Erase(unsigned i) { owned[i].reset(); }
    };

    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add();
        std::vector<int> seen;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            seen.push_back(label);
            if (label==0) roster.Add();
        });
        Check(seen==std::vector<int>({0,1,2}),
            "team pass preserves native order and defers a newly appended team");
        seen.clear();
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label>=0) seen.push_back(label);
        });
        Check(seen==std::vector<int>({0,1,2,3}),
            "team pass admits a deferred team at the next entry boundary");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add(); roster.Add();
        std::vector<int> seen;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            seen.push_back(label);
            if (label==1) roster.Erase(1);
        });
        Check(seen==std::vector<int>({0,1,2,3}),
            "team pass does not skip the successor when its current native team deletes itself");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add(); roster.Add();
        std::vector<int> seen;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            seen.push_back(label);
            if (label==2) roster.Erase(0);
        });
        Check(seen==std::vector<int>({0,1,2,3}),
            "team pass adjusts its next slot after deleting a previously visited native team");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add(); roster.Add();
        std::vector<int> seen;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            seen.push_back(label);
            if (label==0) {
                roster.Erase(2);
                roster.Add();
            }
        });
        Check(seen==std::vector<int>({0,1,3}),
            "team pass never reads a deleted pending team or replaces it with a later append");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add();
        std::vector<int> seen;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            seen.push_back(label);
            if (label==0) {
                roster.Add();
                roster.Erase(3); // Outside this pass's original prefix.
            }
        });
        Check(seen==std::vector<int>({0,1,2}),
            "deleting an appended native team does not shorten the original team pass");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add();
        std::vector<int> seen;
        bool rebuilt=false;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            seen.push_back(label);
            if (label==0 && !rebuilt) {
                // Explicit lifetime replacement guarantees address reuse without
                // changing the engine allocator or asking it to recycle a slot.
                auto* storage=roster.owned[0].get();
                const YR::ECS::TeamTurn prior(*storage);
                storage->~TeamClass();
                ::new (static_cast<void*>(storage)) TeamClass(nullptr,&owner);
                const YR::ECS::TeamTurn current(*storage);
                Check(!prior.Live() && current.Stable(),
                    "E9 same-address team reconstruction cannot revive the retired command scope");
                rebuilt=true;
            }
        });
        Check(rebuilt && seen==std::vector<int>({0,1,2}),
            "team pass defers a new native registration even at the current team's old address");
        seen.clear();
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label>=0) seen.push_back(label);
        });
        Check(seen==std::vector<int>({1,2,0}),
            "team pass observes native append order after same-address reconstruction");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add();
        std::vector<int> outer,inner;
        bool nested=false;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            outer.push_back(label);
            if (label!=0 || nested) return;
            nested=true;
            Pass::Run(Teams,[&](TeamClass& other) {
                const int inside=roster.Label(other);
                if (inside<0) return;
                inner.push_back(inside);
                if (inside==0) {
                    roster.Erase(1);
                    roster.Add();
                }
            });
        });
        Check(nested && outer==std::vector<int>({0,2}) && inner==std::vector<int>({0,2}),
            "nested native team passes both drop a pending deletion and defer a later append");
    }
    {
        NativeRoster roster{owner};
        roster.Add(); roster.Add(); roster.Add(); roster.Add();
        std::vector<int> outer,inner;
        Pass::Run(Teams,[&](TeamClass& team) {
            const int label=roster.Label(team);
            if (label<0) return;
            outer.push_back(label);
            if (label!=1) return;
            Pass::Run(Teams,[&](TeamClass& other) {
                const int inside=roster.Label(other);
                if (inside<0) return;
                inner.push_back(inside);
                if (inside==2) {
                    roster.Erase(0); // before both active cursors
                    roster.Erase(1); // the outer callback's current team
                }
            });
            // The outer reference has expired. Do not touch team here.
        });
        Check(outer==std::vector<int>({0,1,2,3}) && inner==std::vector<int>({0,1,2,3}),
            "nested native deletion repairs every active cursor without revisiting a survivor");
    }

    // Local rosters run only after all native passes and fixtures are gone.
    // Their explicit Erased calls must never share a window with real Teams.
    struct Item { int label; };
    struct LocalRoster {
        std::vector<Item*> slots;
        int reads{};
        int Count() const { return int(slots.size()); }
        Item* operator[](int i) { ++reads; return slots[i]; }
        void Erase(int i) {
            slots.erase(slots.begin()+i);
            YR::ECS::TeamPass::Erased(*this, i);
        }
    };
    {
        Item items[259];
        for (int i=0;i<259;++i) items[i].label=i;
        LocalRoster roster;
        for (int i=0;i<257;++i) roster.slots.push_back(&items[i]);
        std::vector<int> seen;
        bool immediate=true;
        Pass::Run(roster,[&](Item& item) {
            immediate=immediate && roster.reads==int(seen.size())+1;
            seen.push_back(item.label);
            if (item.label==0) {
                roster.slots[1]=&items[258]; // A prefetched pointer would see 1.
                roster.slots.push_back(&items[257]);
            }
        });
        bool ordered=seen.size()==257;
        for (int i=0;i<int(seen.size());++i)
            ordered=ordered && seen[i]==(i==1 ? 258 : i);
        Check(immediate && roster.reads==257 && ordered,
            "team pass reads each of 257 slots only when visited and retains its entry limit");
    }
    {
        Item items[]={{0},{1},{2},{3},{4}};
        LocalRoster roster;
        for (auto& item:items) roster.slots.push_back(&item);
        std::vector<int> outer,inner;
        Pass::Run(roster,[&](Item& item) {
            outer.push_back(item.label);
            if (item.label!=1) return;
            Pass::Run(roster,[&](Item& other) {
                inner.push_back(other.label);
                if (other.label==2) {
                    roster.Erase(0);
                    roster.Erase(0);
                }
            });
        });
        Check(outer==std::vector<int>({0,1,2,3,4}) && inner==std::vector<int>({0,1,2,3,4}),
            "local team pass deletion updates nested windows using explicit erase notifications");
    }
    {
        LocalRoster roster;
        int called=0;
        Pass::Run(roster,[&](Item&) { ++called; });
        Check(!called && !roster.reads,"empty team pass performs no slot reads or callbacks");
    }
    bool restored=Teams.Count()==int(original.size());
    for (int i=0;restored && i<Teams.Count();++i) restored=Teams[i]==original[i];
    Check(restored,"team schedule checks preserve the existing native team roster and its order");
}

// A real persistent map trigger. Action 5 may delete the team which raised
// the event, along with its not-yet-dispatched sibling. Action 146 counts
// firings even when the trigger stays attached and does not retire a team.
static void CheckTeamDeparture()
{
    using namespace YR::ECS;
    Check(!LogicTags.Count(),"E9 departure fixture starts without foreign map triggers");
    if (LogicTags.Count()) return;
    HouseTypeClass country("E9EXITOWN");
    HouseClass owner(&country);
    ScriptTypeClass program("E9EXITSC");
    program.MissionCount=1;
    program.MissionList[0]=TeamMissionClass(TMISSION_GUARD,10);
    TeamTypeClass group("E9EXITTM");
    group.Script=&program;
    CCINIClass ini;
    char row[128]{};
    sprintf_s(row,"%d,Exit,E9EXITTR",int(PERSISTENT));
    ini.Put_String("Tags","E9EXITAG",row);
    ini.Put_String("Triggers","E9EXITTR","E9EXITOWN,<none>,Exit,0,1,1,1,0");
    sprintf_s(row,"1,%d,1,E9EXITTM",int(TEVENT_LEAVES_MAP));
    ini.Put_String("Events","E9EXITTR",row);
    sprintf_s(row,"2,5,1,E9EXITTM,0,0,0,0,A,146,11,%d,0,0,0,0,7",int(country.House));
    ini.Put_String("Actions","E9EXITTR",row);
    TagTypeClass definition("E9EXITAG");
    const bool loaded=definition.Read_INI(ini) && definition.FirstTrigger &&
        definition.FirstTrigger->Read_INI(ini) && definition.FirstTrigger->FirstEvent &&
        definition.FirstTrigger->FirstEvent->Team==&group;
    auto* destroy=loaded ? definition.FirstTrigger->FirstAction : nullptr;
    if (destroy && destroy->Action!=5) destroy=destroy->Next;
    Check(destroy && destroy->Team==&group,"E9 native LEAVES_MAP condition and destroy-team action resolve the same type");
    if (!destroy || destroy->Team!=&group) return;
    definition.FirstTrigger->House=&country;
    TagClass tag(&definition);
    auto* runtime=tag.Trigger;
    runtime->IsEnabled=true;
    LogicTags.Add(&tag);
    const int squads=Teams.Count(),scripts=Scripts.Count();
    const bool active=GameActive;
    GameActive=true;
    for (bool recount:{true,false}) for (bool retire:{true,false}) {
        destroy->Team=retire ? &group : nullptr;
        const int power=owner.AuxiliaryPower;
        auto* squad=new TeamClass(&group,&owner);
        squad->IsLeaveMap=squad->IsHasBeen=squad->IsMoving=squad->IsFullStrength=true;
        squad->IsUnderStrength=false;
        squad->IsAltered=recount;
        if (retire) new TeamClass(&group,&owner);
        int visited=0;
        TeamPass::Run(Teams,[&](TeamClass& item) {
            if (item.Class!=&group) return;
            if (++visited==1) item.AI();
        });
        Check(visited==1 && Teams.Count()==squads && Scripts.Count()==scripts && !group.Number &&
            owner.AuxiliaryPower==power+7 && LogicTags.Count()==1 && LogicTags[0]==&tag,
            recount ? (retire ? "E9 strength recount tolerates trigger deletion of the exiting and pending teams" :
                "E9 strength recount fires a persistent departure tag only once") :
            (retire ? "E9 direct empty-team exit tolerates trigger deletion of current and pending teams" :
                "E9 direct empty-team exit does not repeat a persistent departure tag"));
        if (group.Number) group.Destroy_All_Of();
    }
    GameActive=active;
    LogicTags.Delete(&tag);
    tag.Unlink(runtime);
    delete runtime;

    // Erasing tags while dispatching them must adjust the correct list,
    // even when the active team pass has a different direction or size.
    TagClass a,b,c,d;
    LogicTags.Add(&a); LogicTags.Add(&b); LogicTags.Add(&c);
    std::vector<TagClass*> forward,reverse;
    TagPass::RunWhile<false>(LogicTags,[&](TagClass& current) {
        forward.push_back(&current);
        if (&current==&a) {
            TagPass::RunWhile<true>(LogicTags,[&](TagClass& other) {
                reverse.push_back(&other);
                if (&other==&c) {
                    Logic.Detach(&b);
                    Logic.Detach(&c);
                    LogicTags.Add(&d);
                }
                return true;
            });
        }
        return true;
    });
    Check(forward==std::vector<TagClass*>({&a}) && reverse==std::vector<TagClass*>({&c,&a}) &&
        LogicTags.Count()==2 && LogicTags[0]==&a && LogicTags[1]==&d,
        "E9 map-tag detach updates both departure directions and defers appended tags");
    LogicTags.Delete(&a); LogicTags.Delete(&d);
}
