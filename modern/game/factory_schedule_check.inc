// SPDX-License-Identifier: GPL-3.0-or-later

static void CheckFactorySchedule()
{
    using Schedule = YR::ECS::FactorySchedule;
    using Slot = Schedule::Slot;
    const auto sleep = [](Slot&) { return Schedule::Sleep; };
    {
        namespace F=YR::ECS::FactoryTurn;
        FactoryClass a,b;
        F::Lane lane(&a);
        F::Rate rate(&a);
        F::Invoice invoice(&a);
        F::Advance charge(&a),blocked(&a),other(&b);
        F::Delivery delivery(&a),repeatDelivery(&a);
        F::Refund refund(&a),repeatRefund(&a);
        ProductionIndex::ClockChanged(a);
        Check(!rate.Live() && lane.Live() && charge.Live() && !blocked.Live() && invoice.Live() &&
            delivery.Live() && !repeatDelivery.Live() && refund.Live() && !repeatRefund.Live(),
            "E12 clock change revokes a rate query while invoice, delivery and refund stay distinct");
        ProductionIndex::ProductChanged(a);
        F::Advance replacement(&a);
        Check(!charge.Live() && !invoice.Live() && !delivery.Live() && !refund.Live() && lane.Live() &&
            other.Live() && replacement.Live(),"E12 order replacement invalidates only the previous product callbacks");
        ProductionIndex::Remove(a);
        ProductionIndex::Register(a);
        Check(!lane.Live() && !replacement.Live() && other.Live(),
            "E12 factory removal revokes its current registration even after immediate reuse");
    }
    {
        Schedule schedule;
        Slot slot{};
        slot.order=1;
        schedule.Set(slot,7,0);
        const auto tick=[](Slot&) {};
        const int n=schedule.Run(7,tick,[&](Slot& sampled) {
            schedule.Set(sampled,7,Schedule::AwaitRuleOrPlacement);
            return 0;
        });
        Check(n==1 && schedule.HasWaiters() && !schedule.Run(8,tick,sleep),
            "E12 a callback that parks its own slot supersedes the sampled deadline");
        schedule.RulesChanged(8);
        const int next=schedule.Run(8,tick,[&](Slot& sampled) {
            schedule.Remove(sampled);
            sampled=Slot{};
            sampled.order=2;
            schedule.Set(sampled,8,4);
            return Schedule::Sleep;
        });
        Check(next==1 && !schedule.Run(11,tick,sleep) && schedule.Run(12,tick,sleep)==1,
            "E12 deadline sampling cannot cancel a new registration at the same address");
        slot.order=3;
        schedule.Set(slot,12,0);
        const int old=schedule.Run(12,tick,[&](Slot&) {
            schedule.Clear();
            slot=Slot{};
            slot.order=1;
            schedule.Set(slot,1,0);
            return Schedule::Sleep;
        });
        Check(old==1 && schedule.Run(1,tick,sleep)==1,
            "E12 a deadline callback that resets the world leaves the new roster untouched");
    }
    {
        Schedule schedule;
        Slot older{}, middle{}, newer{};
        older.order=1; middle.order=2; newer.order=3;
        schedule.Set(newer,0,3);
        schedule.Set(older,0,9);
        schedule.Set(middle,0,1);
        std::vector<std::uint64_t> seen;
        const auto tick=[&](Slot& slot) { seen.push_back(slot.order); };
        const int count=schedule.Run(20,tick,sleep);
        Check(count==3 && seen==std::vector<std::uint64_t>{1,2,3} &&
            schedule.Run(20,tick,sleep)==0,
            "E10 overdue factories retain registration order without catch-up ticks");
    }
    {
        Schedule schedule;
        Slot earlier{}, current{}, later{}, cancelled{}, tail{};
        earlier.order=1; current.order=2; later.order=3; cancelled.order=4; tail.order=5;
        schedule.Set(current,10,0);
        schedule.Set(cancelled,10,0);
        schedule.Set(tail,10,0);
        std::vector<std::uint64_t> seen;
        int nextCalls=0;
        const auto tick=[&](Slot& slot) {
            seen.push_back(slot.order);
            if (slot.order==2) {
                schedule.Set(earlier,10,0);
                schedule.Set(later,10,0);
                schedule.Remove(current);
                schedule.Remove(cancelled);
            }
        };
        const auto next=[&](Slot&) { ++nextCalls; return Schedule::Sleep; };
        const int first=schedule.Run(10,tick,next);
        const bool firstOrder=seen==std::vector<std::uint64_t>{2,3,5};
        const int again=schedule.Run(10,tick,next);
        const int following=schedule.Run(11,tick,next);
        Check(first==3 && firstOrder && !again && following==1 && nextCalls==3 &&
            seen==std::vector<std::uint64_t>{2,3,5,1},
            "E10 callback insertion observes lane order and cancellation revokes current and pending work");
    }
    {
        Schedule schedule;
        Slot reused{}, other{};
        reused.order=1; other.order=2;
        schedule.Set(reused,4,0);
        schedule.Set(other,4,0);
        std::vector<std::uint64_t> seen;
        int nextCalls=0;
        const int count=schedule.Run(4,[&](Slot& slot) {
            seen.push_back(slot.order);
            if (slot.order==1) {
                schedule.Remove(reused);
                reused=Slot{};
                reused.order=3;
                schedule.Set(reused,4,0);
            }
        },[&](Slot&) { ++nextCalls; return Schedule::Sleep; });
        Check(count==3 && nextCalls==2 && seen==std::vector<std::uint64_t>{1,2,3},
            "E10 destruction and same-address registration never reuse the retired callback borrow");
    }
    {
        Schedule schedule;
        Slot slot{};
        slot.order=1;
        schedule.Set(slot,0,0);
        int calls=0;
        const auto tick=[&](Slot&) { ++calls; };
        const auto immediate=[](Slot&) { return 0; };
        const int first=schedule.Run(0,tick,immediate);
        const int same=schedule.Run(0,tick,immediate);
        const int jumped=schedule.Run(100,tick,immediate);
        Check(first==1 && !same && jumped==1 && calls==2 && slot.due==101 &&
            !schedule.Run(100,tick,immediate),
            "E10 zero-delay continuation waits for the next frame and time jumps charge once");
        schedule.Remove(slot);
    }
    {
        Schedule schedule;
        Slot first{}, second{}, dormant{};
        first.order=1; second.order=2; dormant.order=3;
        schedule.Set(second,0,Schedule::AwaitRuleOrPlacement);
        schedule.Set(first,0,Schedule::AwaitRuleOrPlacement);
        schedule.Set(first,0,Schedule::AwaitRuleOrPlacement);
        schedule.Set(dormant,0,Schedule::Sleep);
        std::vector<std::uint64_t> seen;
        const auto tick=[&](Slot& slot) { seen.push_back(slot.order); };
        const bool parked=schedule.HasWaiters() && !schedule.Run(50,tick,sleep);
        schedule.Set(second,50,0); // Placement wakes one order; the other remains parked.
        const int placed=schedule.Run(50,tick,sleep);
        const bool oneWaiter=schedule.HasWaiters();
        schedule.RulesChanged(51);
        schedule.RulesChanged(51);
        const int changed=schedule.Run(51,tick,sleep);
        Check(parked && placed==1 && oneWaiter && changed==1 && !schedule.HasWaiters() &&
            seen==std::vector<std::uint64_t>{2,1},
            "E10 placement wakes one waiter and rule changes wake each remaining waiter once");
    }
    {
        Schedule schedule;
        std::array<Slot,2> slots{};
        slots[0].order=1; slots[1].order=2;
        schedule.Set(slots[0],0,0);
        schedule.Set(slots[1],0,Schedule::AwaitRuleOrPlacement);
        int nestedCalls=0, nextCalls=0;
        const int count=schedule.Run(0,[&](Slot&) {
            nestedCalls+=schedule.Run(0,[](Slot&) {},sleep);
            schedule.Clear();
            // Rebuild before returning from the old world's final callback.
            slots={};
            slots[0].order=1; slots[1].order=2;
            schedule.Set(slots[1],0,0);
            schedule.Set(slots[0],0,0);
        },[&](Slot&) { ++nextCalls; return Schedule::Sleep; });
        const int restored=schedule.Run(0,[](Slot&) {},sleep);
        Check(count==1 && !nestedCalls && !nextCalls && !schedule.HasWaiters() && restored==2,
            "E10 nested runs are inert and world reset revokes work and permits fresh registrations");
    }
    {
        // The reference selects runnable registrations by a plain linear search;
        // it deliberately has no heap positions, borrowed slot or timer normalization.
        struct Reference {
            std::uint64_t order{};
            std::int64_t due{};
            int state{}; // 0 asleep, 1 timed, 2 awaiting a rule/placement change
        };
        Schedule schedule;
        std::array<Slot,12> slots{};
        std::array<Reference,12> reference{};
        std::uint64_t registration=0;
        std::uint32_t seed=0x4e3130u;
        const auto random=[&]() {
            seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
            return seed;
        };
        const auto reset=[&]() {
            schedule.Clear();
            slots={}; reference={};
            for (std::size_t i=0;i<slots.size();++i)
                slots[i].order=reference[i].order=++registration;
        };
        const auto setReference=[](Reference& item,int frame,int delay) {
            item.state=delay==Schedule::Sleep ? 0 : delay==Schedule::AwaitRuleOrPlacement ? 2 : 1;
            if (item.state==1) item.due=std::int64_t(frame)+delay;
        };
        const auto nextDelay=[](std::uint64_t order,int frame) {
            const int choice=int((order+std::uint64_t(frame))%11);
            return choice==0 ? Schedule::Sleep : choice==1 ? Schedule::AwaitRuleOrPlacement : choice%4;
        };
        reset();
        int frame=0;
        bool equivalent=true;
        for (int step=0;step<700 && equivalent;++step) {
            const auto index=random()%slots.size();
            const auto operation=random()%12;
            if (operation<6 || operation==7) {
                const int delay=operation==7 ? Schedule::AwaitRuleOrPlacement : int(random()%7);
                schedule.Set(slots[index],frame,delay);
                setReference(reference[index],frame,delay);
            } else if (operation==6) {
                schedule.Remove(slots[index]);
                reference[index].state=0;
            } else if (operation==8) {
                schedule.RulesChanged(frame);
                for (auto& item:reference) if (item.state==2) setReference(item,frame,0);
            } else if (operation==9) {
                reset();
            } else {
                frame+=int(random()%9);
                std::vector<std::uint64_t> actual,expected;
                const int count=schedule.Run(frame,[&](Slot& slot) { actual.push_back(slot.order); },
                    [&](Slot& slot) { return nextDelay(slot.order,frame); });
                while (true) {
                    Reference* selected=nullptr;
                    for (auto& item:reference)
                        if (item.state==1 && item.due<=frame && (!selected || item.order<selected->order))
                            selected=&item;
                    if (!selected) break;
                    expected.push_back(selected->order);
                    const int delay=nextDelay(selected->order,frame);
                    setReference(*selected,frame,delay==0 ? 1 : delay);
                }
                equivalent=count==int(expected.size()) && actual==expected;
            }
            bool waiters=false;
            for (const auto& item:reference) waiters=waiters || item.state==2;
            equivalent=equivalent && schedule.HasWaiters()==waiters;
        }
        Check(equivalent,"E10 deterministic mixed scheduling agrees with a registration-order reference");
        schedule.Clear();
    }
}
