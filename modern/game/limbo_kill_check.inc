// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/limbo_kill.h"
#include "game/extensions/phase3_rule_prefix.h"
#include <algorithm>
#include <cstddef>

static void CheckLimboKillPlan()
{
    YR_SuperRulesV1 provider{sizeof(provider),1,
        +[](const YR_RuleSourceV1*,YR_SuperDeliveryDataV1*,uint32_t)->int32_t { return 1; },
        +[](const YR_RuleSourceV1*,YR_LimboKillDataV1*,uint32_t)->int32_t { return 1; }};
    uint32_t registered=sizeof(provider);
    auto query=[&] {
        return GameExtensions::RulePrefix::Query<YR_SuperRulesV1>([&](uint32_t bytes)->const void* {
            return bytes<=registered ? &provider : nullptr;
        });
    };
    Verify(query().limbo_kill==provider.limbo_kill,"full super ABI exposes optional kill callback");
    provider.struct_size=uint32_t(offsetof(YR_SuperRulesV1,limbo_kill));
    registered=provider.struct_size;
    Verify(query().delivery==provider.delivery && !query().limbo_kill,
        "old super ABI preserves delivery and disables kill");
    ++provider.struct_size; ++registered;
    Verify(query().delivery && !query().limbo_kill,"partial optional pointer is never copied");
    provider.struct_size=sizeof(provider);
    Verify(!query().delivery && !query().limbo_kill,"registered size must cover the advertised prefix");
    registered=sizeof(provider); provider.semantics=2;
    Verify(!query().limbo_kill,"incompatible super semantics disable kill");
    provider.semantics=1; registered=0;
    Verify(!query().delivery && !query().limbo_kill,"missing provider disables only optional linkage");
    struct House { int team, remaining=5, removed=0; } owner{1},ally{1},enemy{2},neutral{3};
    House* houses[]={&owner,&ally,&enemy,&neutral};
    YR_LimboKillDataV1 rule{};
    rule.present=1; rule.count=3; rule.affects_house=1;
    rule.groups[0]=7; rule.groups[1]=8; rule.groups[2]=9;
    rule.amounts[0]=2; rule.amounts[1]=0; rule.amounts[2]=0;
    int visits=0,calls=0;
    auto apply=[&] {
        GameExtensions::LimboKillPlan::Apply(rule,owner,[&](auto fn) {
            ++visits;
            for (auto* house:houses) fn(*house);
        },[](const House& a,const House& b) { return a.team==b.team; },[&](const House& h) { return &h==&neutral; },
        [&](House& house,int group,int amount) {
            Verify(group==7 && amount>0,"kill forwards only positive configured group limits");
            ++calls;
            const int removed=(std::min)(amount,house.remaining);
            house.remaining-=removed; house.removed+=removed;
            return removed;
        });
    };
    apply();
    Verify(calls==1 && !visits && owner.remaining==3 && ally.remaining==5,
        "owner-only revocation neither visits house slots nor shares quota");
    rule.affects_house=2; apply();
    Verify(calls==2 && visits==1 && ally.remaining==3 && owner.remaining==3 && enemy.remaining==5,
        "allies excludes the firing owner");
    rule.affects_house=4; rule.amounts[0]=INT32_MAX; apply();
    Verify(calls==4 && enemy.remaining==0 && neutral.remaining==0 && owner.remaining==3,
        "legacy enemies includes nonallied neutral houses and defaults remove all");
    apply();
    Verify(enemy.removed==5 && neutral.removed==5,"empty groups cannot be revoked twice");
    ally.team=2; rule.affects_house=2; apply();
    Verify(ally.remaining==3,"house relations are evaluated at launch, not cached");
    rule.affects_house=1; rule.amounts[0]=-1; apply();
    Verify(owner.remaining==0 && owner.removed==5,"negative counts preserve legacy unlimited selection");
    neutral.remaining=enemy.remaining=3;
    rule.affects_house=8; apply();
    Verify(neutral.remaining==0 && enemy.remaining==3,"explicit neutral excludes ordinary enemies");
    const int previous=calls;
    rule.affects_house=0; apply();
    rule.affects_house=7; rule.count=YR_LIMBO_KILL_MAX_GROUPS+1; apply();
    rule.count=3; rule.present=0; apply();
    Verify(calls==previous,"none, invalid provider count and absent rule do not revoke");
}
