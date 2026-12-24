// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace R13=GameExtensions::Battle::Rally;
    CHECK(R13::Deploy(0,false,0,37) && !R13::Deploy(1,false,0,37));
    CHECK(R13::Deploy(2,true,39,37) && !R13::Deploy(2,true,37,37));
    CHECK(R13::Index(YR_B_ECON_CENTER,nullptr,0)==-1);
    CHECK(R13::Index(YR_B_ECON_SUCCESSOR,nullptr,4)==-1);
    CHECK(!R13::Keep(nullptr,nullptr));
    CHECK(R13::Close(nullptr,nullptr,1,9,8,774,true));
    CHECK(!R13::Close(nullptr,nullptr,1,9,8,775,false));
    CHECK(!R13::Close(nullptr,nullptr,1,9,8,0,true));
    CHECK(!R13::Close(nullptr,nullptr,1,9,8,3073,true));
    CHECK(!GameExtensions::Battle::Advice::Policy(YR_B_ECON_INHERIT,nullptr,774,0));
}
