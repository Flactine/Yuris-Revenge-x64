// SPDX-License-Identifier: GPL-3.0-or-later
const AnimTypeClass* DrainAnimation(const TechnoTypeClass* source,const AnimTypeClass* fallback) {
    auto* api=BuildingService();
    if (!source || !api) return fallback;
    const int id=api->effect(RuleTypeKey(*source));
    if (id==-2) return nullptr;
    return unsigned(id)<unsigned(AnimTypes.Count()) ? AnimTypes[id] : fallback;
}
static void DrainNotice(TechnoClass& actor,const HouseClass& owner,const YR_NoticeV1& notice,int delta) {
    if (!PlayerPtr || !delta) return;
    using namespace YR::Common::House;
    const auto relation=Between(owner,PlayerPtr);
    const unsigned bit=relation==Relation::Self ? 1 : relation==Relation::Ally ? 2 :
        relation==Relation::Enemy ? 4 : relation==Relation::Neutral ? 8 : 0;
    if (!(notice.audience&bit)) return;
    wchar_t label[32];
    swprintf_s(label,L"%lc$%lld",delta>0 ? L'+' : L'-',delta>0 ? 1LL*delta : -1LL*delta);
    AresBounty::Resource(&actor,label,delta>0 ? 0x00ff00 : 0xff0000,notice.x,notice.y);
}
int DrainCash(HouseClass& source,HouseClass& target,int request) {
    if (!request || &source==&target) return 0;
    auto& payer=request>0 ? target : source;
    auto& payee=request>0 ? source : target;
    const long long room=INT_MAX-1LL*payee.Credits;
    const long long limit=(std::min)(room,1LL*payer.Available_Money());
    if (limit<=0) return 0;
    const int posted=payer.Spend_Money(int((std::min)(limit,request>0 ? 1LL*request : -1LL*request)));
    if (posted<=0) return 0;
    payee.Refund_Money(posted);
    return request>0 ? posted : -posted;
}
void DrainTick(TechnoClass& source,TechnoClass& target) {
    if (!Rule || !source.House || !target.House || source.House==target.House) return;
    const auto* api=BuildingService();
    YR_TransferV1 plan{};
    if (api && source.TClass && target.TClass) {
        if (!api->transfer(RuleTypeKey(*source.TClass),RuleTypeKey(*target.TClass),Frame,
            Rule->DrainMoneyFrameDelay,Rule->DrainMoneyAmount,&plan)) return;
    } else {
        if (Rule->DrainMoneyFrameDelay<=0 || Frame%Rule->DrainMoneyFrameDelay) return;
        plan.request=Rule->DrainMoneyAmount;
    }
    const int actual=DrainCash(*source.House,*target.House,plan.request);
    if (!actual) return;
    if (plan.show) DrainNotice(source,*source.House,plan.source,actual);
    if (plan.target) DrainNotice(target,plan.income ? *target.House : *source.House,plan.destination,-actual);
}
