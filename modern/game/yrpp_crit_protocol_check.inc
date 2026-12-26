// SPDX-License-Identifier: GPL-3.0-or-later
// Dedicated critical protocol regressions for the standalone B dispatcher.
namespace {
struct CritClient {
    BlastDraws* blast{};
    double probability{},seen{};
    bool known{},publishNonpositive{};
    unsigned calls{};
    YR_BPayloadV1 context{};
};
int32_t __cdecl CritClientCall(void* user,const YR_BEventV1* e,YR_BReplyV1* reply) {
    auto& c=*static_cast<CritClient*>(user);++c.calls;
    if (e->data.trigger_plan.flags&YR_B_CRIT_BEGIN) {
        if (!(c.probability>0.) && !c.publishNonpositive) return YR_B_PASS;
        c.context={sizeof(c.context),YR_B_CRIT_CONTEXT};c.context.vx=c.probability;
        reply->actions=&c.context;reply->count=1;return YR_B_SET;
    }
    c.known=CapturedCriticalChance(*c.blast,c.seen);return YR_B_PASS;
}
void CheckCriticalProtocol() {
    auto* api=Service();
    const auto admission=Modules::criticalRuleAdmission;
    Modules::criticalRuleAdmission=[](uint64_t key) noexcept {return key==4101 || key==4102;};
    for (int order=0;order<2;++order) {
        CritClient zero,positive,legacy;BlastDraws blast;
        zero.blast=positive.blast=legacy.blast=&blast;positive.probability=.8;
        Connecting(true);
        const auto old=api->subscribe(YR_B_TRIGGER_PLAN,-1,4103,CritClientCall,&legacy);
        const auto a=api->subscribe(YR_B_TRIGGER_PLAN,order,4101,CritClientCall,&zero);
        const auto b=api->subscribe(YR_B_TRIGGER_PLAN,1-order,4102,CritClientCall,&positive);
        Connecting(false);
        CHECK(old && a && b && !SetCriticalRule(old,0,1));
        CHECK(SetCriticalRule(a,0,1) && SetCriticalRule(b,0,5));
        CHECK(CriticalModes(0)==5 && ActiveCriticalModes()==5);
        const auto configured=SimulationManifest();
        EnableSimulation(true);
        auto e=Event(YR_B_TRIGGER_PLAN);e.kind=YR_B_BEFORE_HIT;e.data.trigger_plan.flags=YR_B_CRIT_BEGIN;
        const auto begin=ChooseTrigger(e,nullptr,&blast);
        CHECK(begin.count==1 && begin.actions && begin.actions->action==YR_B_CRIT_CONTEXT && !legacy.calls);
        // CommitBatch's context marker sets the aggregate availability. The
        // dispatcher itself already copied the probability into its own slot.
        blast.critEnabled=true;e.data.trigger_plan.flags=0;
        ChooseTrigger(e,nullptr,&blast);
        CHECK(!zero.known && positive.known && positive.seen==.8 && legacy.calls==1);
        CHECK(!CapturedCriticalChance(blast,positive.seen)); // outside callback
        CHECK(!SetCriticalRule(a,65536,1) && !SetCriticalRule(a,0,8));
        EnableSimulation(false);
        CHECK(api->unsubscribe(a));
        CHECK(CriticalModes(0)==5 && ActiveCriticalModes()==5 && SimulationManifest()!=configured);
        positive.known=true;ChooseTrigger(e,nullptr,&blast);CHECK(positive.known); // simulation is stopped, no callback
        EnableSimulation(true);
        ChooseTrigger(e,nullptr,&blast);
        // When the removed listener preceded B, B moved to another channel
        // slot. Its opaque handle prevents borrowing somebody else's sample.
        if (!order) CHECK(!positive.known);
        EnableSimulation(false);
        CHECK(SetCriticalRule(b,0,2) && CriticalModes(0)==2 && ActiveCriticalModes()==2);
        CHECK(SetCriticalRule(b,-1,0) && !CriticalModes(0) && !ActiveCriticalModes());
        CHECK(api->unsubscribe(b) && !SetCriticalRule(b,0,1));
        Disconnect();CHECK(!ActiveCriticalModes() && !SimulationManifest());
    }
    for (const double initial : {0.,-.5}) {
        CritClient client;BlastDraws blast;client.blast=&blast;
        client.probability=initial;client.publishNonpositive=true;
        Connecting(true);
        const auto handle=api->subscribe(YR_B_TRIGGER_PLAN,0,4101,CritClientCall,&client);
        Connecting(false);CHECK(handle && SetCriticalRule(handle,0,1));EnableSimulation(true);
        auto e=Event(YR_B_TRIGGER_PLAN);e.kind=YR_B_BEFORE_HIT;e.data.trigger_plan.flags=YR_B_CRIT_BEGIN;
        const auto begin=ChooseTrigger(e,nullptr,&blast);
        CHECK(begin.count==1 && begin.actions && begin.actions->vx==initial && !blast.critEnabled);
        // No positive aggregate flag and no random callback are required to
        // retrieve this listener's frozen, disabled chance.
        client.probability=1.;e.data.trigger_plan.flags=0;ChooseTrigger(e,nullptr,&blast);
        CHECK(client.known && client.seen==initial && !blast.critEnabled);
        EnableSimulation(false);CHECK(api->unsubscribe(handle));Disconnect();
    }
    Modules::criticalRuleAdmission=admission;
    std::puts("critical listener chance isolation, declaration, compaction and teardown OK");
}
}
