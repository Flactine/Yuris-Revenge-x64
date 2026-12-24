// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace S11=GameExtensions::Battle::Settled;
    CHECK(S11::Delta(INT_MAX,INT_MIN)==INT_MAX && S11::Delta(INT_MIN,INT_MAX)==INT_MIN);
    CHECK(S11::Delta(0,0)==0 && S11::Delta(205,201)==4 && S11::Delta(5,10)==-5);
    CHECK(!GameExtensions::Battle::Advice::Policy(YR_B_ECON_GRIND,nullptr,774,0));
    CHECK(GameExtensions::Battle::Advice::Policy(YR_B_ECON_GRIND,nullptr,775,0));
    CHECK(!S11::Audio(1,1,0,nullptr,nullptr,nullptr));
    CHECK(S11::Audio(2,778,900,nullptr,nullptr,nullptr)==-1);
    CHECK(S11::Audio(2,2,4,nullptr,nullptr,nullptr)==2);
    CHECK(S11::Audio(2,2,5,nullptr,nullptr,nullptr)==4);
    auto payout=B::Event(YR_B_SETTLED,55);
    payout.kind=YR_B_SETTLED_GRIND;
    CHECK(B::Reduce(payout)==55);
    payout.kind=YR_B_SETTLED_ORE;
    CHECK(B::Reduce(payout)==55);
    payout.kind=YR_B_SETTLED_SHIELD;
    CHECK(B::Reduce(payout)==55);
}
