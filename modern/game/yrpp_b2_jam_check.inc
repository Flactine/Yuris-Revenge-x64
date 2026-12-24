// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace J21=GameExtensions::Battle::Jamming;
    CHECK(J21::Relation(true,3,0)==1 && J21::Relation(false,31,1u<<31)==2);
    CHECK(J21::Relation(false,32,~0u)==4 && J21::Relation(false,3,0)==4);
    CHECK(J21::Affects(769,4,7,2) && !J21::Affects(769,4,7,1));
    CHECK(!J21::Affects(769,4,8,2) && !J21::Affects(769,4,7,4));
    CHECK(J21::Affects(769,4,9,4) && !J21::Affects(769,4,9,2));
    CHECK(J21::Affects(769,3,8,4) && !J21::Affects(770,4,7,2));
    CHECK(J21::Affects(769,4,10,4,true) && J21::Affects(769,4,10,2,true));
    CHECK(!J21::Affects(769,4,10,1,true) && !J21::Affects(769,4,10,4,false));
    CHECK(J21::Affects(770,4,10,4,true) && !J21::Affects(770,4,10,2,true));
}
