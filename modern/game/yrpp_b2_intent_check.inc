// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace I10=GameExtensions::Battle::Intent;
    CHECK(I10::Stance(YR_B_STANCE_STRUCTURE,nullptr,nullptr,nullptr,778,1));
    CHECK(!I10::Stance(YR_B_STANCE_SCAN,nullptr,nullptr,nullptr,778,-1));
    CHECK(!I10::Stance(YR_B_STANCE_RETALIATE,nullptr,nullptr,nullptr,778,4));
    CHECK(!I10::Stance(YR_B_STANCE_STRUCTURE,nullptr,nullptr,nullptr,779,-1));
    CHECK(I10::Stance(YR_B_STANCE_SCAN,nullptr,nullptr,nullptr,779,-1));
    CHECK(I10::Permit(true,false,false,true) && !I10::Permit(false,false,false,true) &&
        !I10::Permit(true,true,false,true) && !I10::Permit(true,false,true,true) &&
        !I10::Permit(true,false,false,false));
    auto click=B::Event(YR_B_CLICK,2);
    click.target={1,2345,123,YR_TECHNO_UNIT};
    I10::Probe probe{nullptr,[](void*,const YR_TechnoRefV1* t) noexcept -> int32_t {
        return t->id==123;
    }};
    CHECK(probe.remaining==64 && !I10::Test(&click.target));
    probe.remaining=1;
    const auto chosen=I10::Choose(click,probe);
    CHECK(chosen.count==1 && chosen.value==1 && chosen.target.registration==2345);
    CHECK(!probe.remaining && !click.data.click.test && !I10::Test(&click.target));
    CHECK(!I10::Choose(click,probe).count);
    probe.remaining=2;
    click.target.id=0;
    CHECK(!I10::Choose(click,probe).count && probe.remaining==1);
    click.target.registration=0;
    CHECK(!I10::Choose(click,probe).count && probe.remaining==1);
}
