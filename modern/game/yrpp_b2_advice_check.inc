// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace A9=GameExtensions::Battle::Advice;
    CHECK(!A9::Policy(YR_B_ECON_DEFEND,nullptr,774,0));
    CHECK(A9::Policy(YR_B_ECON_DEFEND,nullptr,775,0)==1);
    CHECK(A9::Policy(YR_B_ECON_STATION,nullptr,774,1)==1 &&
        !A9::Policy(YR_B_ECON_STATION,nullptr,774,0));
    CHECK(!A9::Policy(YR_B_ECON_CAPTURE_SELL,nullptr,774,0) &&
        !A9::Policy(YR_B_ECON_ANGER,nullptr,774,0));
    CHECK(A9::Policy(YR_B_ECON_AUTO_REPAIR,nullptr,775,0)==-1 &&
        A9::Policy(YR_B_ECON_AUTO_REPAIR,nullptr,774,0)==0 &&
        A9::Policy(YR_B_ECON_AUTO_REPAIR,nullptr,774,1)==1);
    CHECK(A9::Policy(YR_B_ECON_HUNT,nullptr)==1 && !A9::Policy(YR_B_ECON_HUNT,nullptr,774,0));
    int calls=0;
    auto submit=[&](unsigned key,unsigned modifiers) {
        ++calls; return calls==2 && key==YR_B_INPUT_REPAIR && modifiers==0;
    };
    CHECK(!A9::Toggle(-1,submit) && !A9::Toggle(2,submit) && !calls);
    CHECK(!A9::Toggle(0,submit) && A9::Toggle(1,submit) && calls==2);
    CHECK(A9::RepairState(nullptr)==-1);
}
