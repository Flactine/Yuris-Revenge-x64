// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace S = GameExtensions::Battle::Schedule;
    struct Owner {
        bool IsStarted=true,IsDefeated=false,human=false,controlled=false;
        bool Is_Human_Player() const { return human; }
        bool Is_Player_Control() const { return controlled; }
    } owner;
    CHECK(S::Eligible(&owner,true) && !S::Eligible(&owner,false));
    owner.controlled=true; CHECK(!S::Eligible(&owner,true));
    owner.controlled=false; owner.human=true; CHECK(!S::Eligible(&owner,true));
    owner.human=false; owner.IsDefeated=true; CHECK(!S::Eligible(&owner,true));
    struct Tickets { int clears{}; void Clear(){ ++clears; } } tickets;
    int best=0;
    bool special=true;
    CHECK(S::Admit(tickets,best,special,0) && special && !tickets.clears);
    CHECK(S::Admit(tickets,best,special,3) && !special && tickets.clears==1);
    special=true;
    CHECK(!S::Admit(tickets,best,special,2) && S::Admit(tickets,best,special,3) &&
        special && best==3 && tickets.clears==1);
    auto e=B::Event(YR_B_SCHEDULE);
    e.instance=771;
    e.kind=YR_B_SCHED_PRIORITY;
    e.type_index=32767; CHECK(B::Reduce(e,0,32767)==32767);
    e.type_index=32768; CHECK(!B::Reduce(e,0,32767));
    e.kind=YR_B_SCHED_PICKED; CHECK(!B::Reduce(e,0,2));
    e.kind=YR_B_SCHED_CREATED; CHECK(!B::Reduce(e,0,2));
    e.kind=YR_B_SCHED_ENDED; CHECK(!B::Reduce(e,0,2));
    e.kind=YR_B_SCHED_UPDATE;
    e.data.schedule.total=3; CHECK(!B::Reduce(e,0,2));
    e.data.schedule.total=2; CHECK(B::Reduce(e,0,2)==2);
    struct Group;
    struct Recruit { Group* Team; Recruit* next; bool IsAutocreateRecruitable{}; };
    struct Group {
        Recruit* Member{};
        int Total{};
        bool IsHasBeen{},IsMoving{},IsFullStrength{},IsForcedActive{},IsLeaveMap{},IsAltered{};
        void Remove(Recruit* first) { Member=first->next; first->Team=nullptr; --Total; }
    } group;
    Recruit last{&group,nullptr},first{&group,&last};
    group.Member=&first; group.Total=2;
    group.IsFullStrength=true; CHECK(!S::Apply(group,2,group.Member));
    group.IsFullStrength=false; CHECK(S::Apply(group,1,group.Member) && group.Total==2);
    CHECK(S::Apply(group,2,group.Member) && group.Total==1 && group.Member==&last &&
          first.IsAutocreateRecruitable && !group.IsHasBeen);
    CHECK(!S::Apply(group,2,&first) && group.Total==1);
    CHECK(S::Apply(group,2,group.Member) && !group.Member && group.IsHasBeen && group.IsAltered);
    group={};
    CHECK(S::Apply(group,2,group.Member) && group.IsHasBeen && group.IsAltered);
}
