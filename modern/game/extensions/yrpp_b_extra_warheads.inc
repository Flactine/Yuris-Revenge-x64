// SPDX-License-Identifier: GPL-3.0-or-later
// One impact-local copy. No borrowed DLL configuration survives a child
// detonation or a nested callback. Draws and live qualification stay ordered.
bool RunExtraWarheads(const YR_BEventV1& impact,double (*draw)()) noexcept {
    if (!Enabled(YR_B_EXTRA_WARHEADS)) return false;
    auto event=impact;event.stage=YR_B_EXTRA_WARHEADS;event.kind=0;event.original=event.current=0;
    const auto reply=Decide(event);
    if (reply.value!=1 || !reply.extra_warheads) return false;
    const auto plan=*reply.extra_warheads;
    if (plan.struct_size<sizeof(plan) || !plan.rows || plan.rows>YR_B_MAX_ACTIONS ||
        plan.weight_rows>YR_B_MAX_ACTIONS || plan.rolls>YR_B_MAX_ACTIONS || !plan.entries ||
        (plan.weight_rows && !plan.weights) || (plan.rolls && !plan.roll_chances)) return false;
    YR_BExtraRowV1 rows[YR_B_MAX_ACTIONS];
    uint32_t weights[YR_B_MAX_ACTIONS*YR_B_MAX_ACTIONS];
    double chances[YR_B_MAX_ACTIONS];
    std::copy_n(plan.entries,plan.rows,rows);
    if (plan.weight_rows) std::copy_n(plan.weights,plan.weight_rows*plan.rows,weights);
    if (plan.rolls) std::copy_n(plan.roll_chances,plan.rolls,chances);
    bool random=plan.weight_rows!=0;
    for (unsigned i=0;i<plan.rows;++i) {
        if (rows[i].warhead<0 || rows[i].damage==INT_MIN || unsigned(rows[i].full)>1 ||
            !std::isfinite(rows[i].chance) || (rows[i].chance<0 && rows[i].chance!=-1) || rows[i].chance>1) return false;
        random|=rows[i].chance>=0;
    }
    for (unsigned i=0;i<plan.rolls;++i)
        if (!std::isfinite(chances[i]) || chances[i]<0 || chances[i]>1) return false;
    for (unsigned i=0;i<plan.weight_rows*plan.rows;++i) if (weights[i]>INT_MAX) return false;
    if (random && !draw) return false;
    bool applied=false;
    const auto fire=[&](unsigned index) {
        if (index>=plan.rows) return;
        auto check=event;check.kind=1;check.original=check.current=1;
        if (check.actor.registration && !Live(&check.actor)) check.actor={};
        check.data.trigger_plan.distance=int(index);
        auto* target=Live(&check.target);
        if (check.target.registration && !target) return;
        if (target) check.data.trigger_plan.victim_owner=HouseKey(target->House);
        if (!Reduce(check,0,1)) return;
        const auto& row=rows[index];
        YR_BPayloadV1 action{sizeof(action),uint32_t(row.full ? YR_B_FULL_WARHEAD : YR_B_SPLASH)};
        action.index=row.warhead;action.damage=row.damage;action.distance=row.full ? plan.projectile : 0;
        action.source=Live(&impact.actor) ? impact.actor : YR_TechnoRefV1{};action.target=impact.target;action.owner=impact.owner;action.position=impact.position;
        int32_t result{};
        if (ApplyPayload(&action,&result,&impact,int(index))>0) applied=true;
    };
    if (plan.weight_rows) {
        const unsigned rolls=plan.rolls ? plan.rolls : 1;
        for (unsigned i=0;i<rolls;++i) {
            const double dice=draw();
            if (plan.rolls && dice>chances[i]) continue;
            const auto* weight=weights+(std::min)(i,plan.weight_rows-1)*plan.rows;
            // Match the reference's float cumulative fractions and strict <.
            float sum=0,cumulative=0;
            for (unsigned j=0;j<plan.rows;++j) sum+=float(weight[j]);
            unsigned chosen=plan.rows;
            if (sum>0) for (unsigned j=0;j<plan.rows;++j) {
                cumulative+=float(weight[j]);if (dice<double(cumulative/sum)) {chosen=j;break;}
            }
            if (chosen==plan.rows) continue;
            if (rows[chosen].chance>=0 && draw()>rows[chosen].chance) continue;
            fire(chosen);
        }
    } else for (unsigned i=0;i<plan.rows;++i) {
        if (rows[i].chance>=0 && draw()>rows[i].chance) continue;
        fire(i);
    }
    return applied;
}
