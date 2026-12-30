// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckObjectTurn()
{
    {
        YR::ECS::HiddenActorTurn riders;
        for (int id:{3,1,4,2}) riders.Add(id);
        int trace=0;
        riders.Run([&](int id) {
            trace=10*trace+id;
            if (id==1) {
                riders.Run([&](int) { trace=-1; return true; });
                riders.Remove(1);
                riders.Add(1);
                riders.Remove(2);
                riders.Add(5);
            }
            if (id==3) riders.Remove(3);
            return id!=3;
        });
        Check(trace==1345,"E12 hidden work survives current and future erasure without nested dispatch");
        trace=0;
        riders.Run([&](int id) {
            trace=10*trace+id;
            riders.Clear();
            riders.Add(9);
            return true;
        });
        Check(trace==1,"E12 callback cannot consume a replacement rider or dispatch into a new world");
        riders.Run([&](int id) { trace=10*trace+id; return true; });
        Check(trace==19 && riders.Empty(),"E12 a replacement hidden roster runs only on its next pass");
    }
    using Jobs=YR::ECS::ActorJobs;
    Jobs jobs;
    UnitTypeClass model("E12_A"), other("E12_B");
    jobs.Bind(&model,true,true,false,false,true);
    const auto active=jobs.Select(&model);
    const auto empty=jobs.Select(&other);
    Check(active.Has(Jobs::Death) && active.Has(Jobs::Parts) && !active.Has(Jobs::Gift) &&
        active.SpawnWork(-1,-1) && !empty.SpawnWork(-1,-1) && empty.SpawnWork(0,-1) && empty.SpawnWork(-1,0),
        "E12 type membership is sparse while members and inherited leaders are instance roles");
    jobs.Bind(&model,false,false,true,true,false);
    const auto changed=jobs.Select(&model);
    Check(!changed.Has(Jobs::Death) && !changed.Has(Jobs::Parts) && changed.Has(Jobs::Deck) &&
        changed.Has(Jobs::Gift) && !changed.Has(Jobs::Spawn),"E12 rebinding replaces the entire type selection");
    auto previous=active;
    jobs.Refresh(previous,&model);
    Check(previous.mask==changed.mask && previous.revision==changed.revision,
        "E12 a provider rebind at the same address invalidates a borrowed selection");
    jobs.Refresh(previous,&other);
    Check(!previous.mask && previous.type==&other,"E12 a callback conversion reselects the replacement type");
    jobs.Bind(&model,true,false,false,false,false,{17,4});
    const auto timed=jobs.Select(&model);
    Check(!timed.clock.Waiting(-1,3,5) && !timed.clock.Waiting(17,-2,5) &&
        timed.clock.Waiting(17,3,6) && !timed.clock.Waiting(17,3,7) &&
        !empty.clock.Waiting(17,3,6),"E12 pure deadlines sleep only after initialization and wake on the exact edge");
    jobs.Bind(&model,true,false,false,false,false,{17,0});
    Check(jobs.Select(&model).clock.Waiting(17,3,100) && !jobs.Select(&model).clock.Waiting(17,-2,100),
        "E12 owner-change-only rules wake on the pending marker");
    jobs.Bind(&model,false,false,false,false,false);
    Check(jobs.Empty(),"E12 last disabled capability frees the sparse entry");
    jobs.Bind(&other,false,true,false,false,false);
    jobs.Remove(&other);
    Check(!jobs.Select(&other).mask,"E12 retired type cannot lend jobs to a replacement at its address");
    jobs.Bind(&model,true,true,true,true,true);
    jobs.Clear();
    Check(jobs.Empty() && !jobs.Select(&model).mask,"E12 rules teardown discards the work selection");

    struct Actor final : UnitClass {
        int key{},calls{};
        LogicClass* nested{};
        LogicClass* layer{};
        Actor* erase{};
        Actor* insert{};
        bool clear{};
        int Sort_Y() const override { return key; }
        void AI() override {
            if (++calls!=1) return;
            if (nested) nested->Update_Objects();
            if (erase) layer->Remove(erase);
            if (clear) layer->Init();
            if (insert) layer->Submit(insert,true);
        }
        ~Actor() override { IsSubmittedToLayer=false; }
    };
    {
        LogicClass outer,inner;
        Actor prior,now,last,nested;
        now.nested=&inner;
        nested.nested=&outer;
        nested.layer=&outer;
        nested.erase=&prior;
        outer.Submit(&prior);
        outer.Submit(&now);
        outer.Submit(&last);
        inner.Submit(&nested);
        outer.Update_Objects();
        Check(prior.calls==1 && now.calls==1 && last.calls==1 && nested.calls==1 && outer.Count()==2,
            "E12 a nested layer repairs the outer cursor and cannot recursively tick the same layer");
        outer.Remove(&now);
        outer.Remove(&last);
        inner.Remove(&nested);
    }
    {
        LogicClass layer;
        Actor now,last,early;
        now.key=10;
        last.key=20;
        early.key=1;
        now.layer=&layer;
        now.insert=&early;
        layer.Submit(&now);
        layer.Submit(&last);
        layer.Update_Objects();
        Check(now.calls==1 && last.calls==1 && !early.calls && layer[0]==&early,
            "E12 sorted insertion behind the cursor cannot replay the current object");
        layer.Update_Objects();
        Check(now.calls==2 && last.calls==2 && early.calls==1,"E12 sorted insertion joins the following pass");
        layer.Remove(&now);
        layer.Remove(&last);
        layer.Remove(&early);
    }
    {
        LogicClass layer;
        Actor a,b,c;
        a.layer=&layer;
        a.clear=true;
        a.insert=&c;
        layer.Submit(&a);
        layer.Submit(&b);
        layer.Update_Objects();
        Check(a.calls==1 && !b.calls && !c.calls && layer.Count()==1 && layer[0]==&c,
            "E12 scenario reset cancels the old cursor before a replacement layer is populated");
        layer.Update_Objects();
        Check(c.calls==1,"E12 replacement roster receives its own first turn");
        layer.Remove(&c);
    }
    {
        LogicClass layer;
        Actor a,b;
        layer.Submit(&a);
        layer.Submit(&b);
        YR::ECS::ObjectTurn turn(layer);
        Check(turn.Take(layer)==&a && turn.Live(),"E12 pass borrows the first live object");
        layer.Remove(&a);
        layer.Submit(&a);
        Check(!turn.Live() && turn.Take(layer)==&b && !turn.Take(layer),
            "E12 removal revokes the live pre-AI borrow even after re-entry at the same address");
        layer.Remove(&a);
        layer.Remove(&b);
    }
}
