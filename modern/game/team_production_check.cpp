// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_production.h"
#include <cstdio>

namespace {
struct Owner {};
struct Type { int HeapID; };
struct Row { int Quantity; Type const * Class; };
struct Force { int ClassCount; Row Members[6]; };
struct TeamType { Force * TaskForce; bool IsReinforcable; };
struct Foot {
    Type * Class;
    Owner * House;
    bool Free;
    int Checks = 0;
    bool Is_Recruitable(Owner const * owner) { ++Checks; return Free && House == owner; }
};
struct Team {
    Owner * House;
    TeamType * Class;
    int CreationFrame;
    int Quantity[6]{};
    bool IsFullStrength = false, IsForcedActive = false, IsHasBeen = false;
};
template<class T>
struct List : std::vector<T *> {
    using std::vector<T *>::vector;
    int Count() const { return int(this->size()); }
};

bool Check()
{
    using Pass = TeamProduction::RecruitPass;
    Pass pass;
    int searches = 0;
    auto miss = [&] { ++searches; return 0; };
    pass.Try(Pass::Soldiers,miss);
    pass.Try(Pass::Planes,miss);
    pass.Try(Pass::Soldiers,miss);
    pass.Try(Pass::Planes,miss);
    pass.Try(Pass::ExactType,miss);
    pass.Try(Pass::ExactType,miss);
    if (searches != 4) return false;
    pass.Try(Pass::ExactType,[] { return 1; });
    pass.Try(Pass::Planes,miss);
    pass.Try(Pass::Soldiers,miss);
    if (searches != 6) return false;

    Type a{0}, b{1}, c{2};
    Owner home, away;
    Force force{4, {{1,&a},{2,&b},{3,&a},{1,&c}}};
    Force single{1, {{2,&c}}};
    TeamType mix{&force,false}, reinforce{&single,true};
    // Two admitted members split across rows. Forced passengers do not
    // change these counters even if their type matches another row.
    Team one{&home,&mix,15,{1,0,1,0}}, two{&home,&reinforce,7}, foreign{&away,&mix,1};
    two.IsHasBeen = true;
    List<Team> teams{&one, nullptr, &two, &foreign};
    TeamProduction::Demand demand;
    std::vector<int> choices;
    auto collect = [&](Owner * owner) {
        demand.Reset();
        TeamProduction::Collect(teams, owner, [&](Type const * type, int n, int frame) {
            demand.Add(type->HeapID,n,frame,4);
        });
    };
    auto earliest = [&](int skip = -1) {
        return demand.Candidates(choices,[=](int id) { return skip != id; });
    };
    collect(&home);
    if (earliest() != 2 || choices != std::vector<int>{2}) return false; // 2,2,3
    if (earliest(2) != 0 || choices != std::vector<int>{0,1}) return false;
    Foot recruit{&c,&home,true}, occupied{&a,&home,false}, captured{&b,&away,true};
    List<Foot> feet{&recruit,&occupied,&captured};
    demand.Cover(feet,&home);
    if (earliest() != 2 || choices != std::vector<int>{0,1,2} || captured.Checks) return false;
    // Existing decisions are discarded even on a new owner in the same frame.
    captured.House = &home;
    two.IsFullStrength = true;
    collect(&home);
    demand.Cover(feet,&home);
    if (earliest() != 0 || choices != std::vector<int>{0,1}) return false; // 2,1,0
    occupied.Free = true;
    one.IsForcedActive = true;
    collect(&home);
    demand.Cover(feet,&home);
    if (earliest() != -1 || !choices.empty() || occupied.Checks != 2) return false;
    collect(&away);
    if (earliest() != 0 || choices != std::vector<int>{0,1,2}) return false;
    teams.clear();
    collect(&away);
    if (earliest() != -1 || !choices.empty()) return false;
    demand.Add(2,1,11,3);
    feet = {&recruit,&recruit};
    recruit.Checks = 0;
    demand.Cover(feet,&home);
    return recruit.Checks == 1 && earliest() == -1 && choices.empty();
}
} // namespace

int main()
{
    if (!Check()) return 1;
    std::puts("Team production preserves duplicate rows, recruitment, queue order and scope.");
}
