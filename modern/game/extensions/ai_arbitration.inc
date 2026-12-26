// Four bounded candidate lanes per house. Pending requests never carry
// pointers or execute another subsystem's callback. Winners are committed
// by the producer only after rechecking its live order and destination.
bool Budget(HouseClass& h,int source,int cost,int startup,bool recovery,bool antiAir,int key) {
    if (config.mode!=2 || !Active(&h) || source<2 || source>5 || cost<0 || startup<0) return false;
    FrameBudget();
    auto& state=h.AIJobs;
    auto& current=state.offers[source-2];
    const int ttl=(std::max)(2,2*config.probe);
    if (!current.id || current.key!=key || unsigned(Frame)-unsigned(current.seen)>unsigned(ttl)) {
        if (state.next==UINT64_MAX) return false;
        current={++state.next,key,Frame};
    }
    current.seen=Frame;current.cost=cost;current.startup=startup;
    current.recovery=int(recovery);current.air=int(antiAir);
    if (submits<=0 || pairs<=0) return false;
    --pairs;
    if (config.arbitrate) {
        Index();
        if (current.checked && unsigned(Frame)-unsigned(current.checked)<unsigned(config.probe)) return false;
        current.checked=Frame;
        int64_t unpaid=0;
        // Independent and native assignments share this reverse index. Only
        // this owner's active commitments are priced. Queued and finished
        // products have no unpaid active balance.
        const auto bucket=commitments.find(h.Fetch_ID());
        if (bucket!=commitments.end()) for (const auto& [id,f]:bucket->second) {
            if (f->Get_House()!=&h || !f->Get_Object()) continue;
            unpaid+=(std::max)(0,f->Outstanding());
        }
        if (!h.Planner.order || state.expansionType!=h.Planner.order) {
            state.expansionTask=0;state.expansionType=0;state.vehicleCost=state.startup=0;
        }
        const int64_t promised=int64_t(state.startup)+(h.Planner.stage<0 ? state.vehicleCost:0);
        const PH_TaskWalletV1 wallet{h.Available_Money(),int(h.CountResourceGatherers<=0),unpaid,promised};
        int best=-1,rank=-1,oldest=-1;
        for (int i=0;i<4;++i) {
            auto& candidate=state.offers[i];
            if (!candidate.id) continue;
            if (unsigned(Frame)-unsigned(candidate.seen)>unsigned(ttl)) {candidate={};continue;}
            const int age=int((std::min)(unsigned(INT_MAX),unsigned(Frame)-unsigned(candidate.started)));
            const PH_TaskOfferV1 offer{i==3 ? 3:i+2,candidate.recovery,candidate.air,
                int(h.AIAttacker && Frame-state.incident_frame<180),candidate.cost,candidate.startup,age,0};
            const int score=Service()->arbitrate(&config,&wallet,&offer);
            if (score>=0 && (score>rank || (score==rank && age>oldest))) {
                best=i;rank=score;oldest=age;
            }
        }
        if (best!=source-2) return false;
    } else if (int64_t(cost)+startup>h.Available_Money()) return false;
    --submits;return true;
}
void Receipt(HouseClass& h,int source,bool accepted) {
    auto& offer=h.AIJobs.offers[source-2];
    if (!offer.id) return;
    if (!accepted) ++submits;
    if (accepted && source==2) {
        h.AIJobs.expansionTask=offer.id;h.AIJobs.startup=offer.startup;
        h.AIJobs.vehicleCost=offer.cost;h.AIJobs.expansionType=h.Planner.order;
    }
    if (accepted && source==4) {
        h.AIJobs.repairTask=offer.id;h.AIJobs.repairTarget=offer.key;
    }
    Trace(nullptr,accepted ? 12:13,source,offer.key);
    offer={};
}
bool PermitRepair(BuildingClass& b) {
    if (config.mode!=2 || !config.arbitrate || !Active(b.House)) return true;
    return Budget(*b.House,4,(std::max)(0,b.Class->Repair_Cost()),0,false,false,b.Fetch_ID());
}
void RepairResult(BuildingClass& b,bool accepted) {
    if (config.mode==2 && config.arbitrate && Active(b.House)) Receipt(*b.House,4,accepted);
}
