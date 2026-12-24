// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto* const previousAim=left.TarCom;
    const int previousScale=left.DamageMultiplier;
    left.TarCom=&right;
    left.DamageMultiplier=385;
    probe->pulse(53003,0,nullptr);
    CHECK(B::UnitRule(YR_B_RULE_PURSUIT,actor,nullptr,0,0,1)==1);
    right.IsInLimbo=true;
    probe->pulse(53003,1,nullptr);
    CHECK(B::UnitRule(YR_B_RULE_PURSUIT,actor,nullptr,0,0,1)==1);
    right.IsInLimbo=false;
    left.TarCom=previousAim;
    CHECK(B::UnitRule(YR_B_RULE_PURSUIT,actor,nullptr,0,0,1)==1);
    left.DamageMultiplier=previousScale;
    probe->pulse(0,0,nullptr);
    std::puts("B3 projectile link, stale generation, limbo and multiplier OK");
}
