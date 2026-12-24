// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace W23=GameExtensions::Battle::Weeds;
    CHECK(W23::Collect(true,false,true,false) && !W23::Collect(true,true,false,true));
    CHECK(!W23::Collect(false,true,true,false) && W23::Collect(false,true,false,true));
    CHECK(W23::Accepted(6,0,10,6)==4 && W23::Accepted(1,0,10,10)==0);
    CHECK(!W23::Accepted(1,4,10,0) && !W23::Accepted(1,-1,10,0) && !W23::Accepted(-1,0,10,0));
    auto saved=player.Weed;
    const int cap=rules.WeedCapacity;
    rules.WeedCapacity=7;
    player.Weed=StorageClass{};
    player.Harvested_Weed(3,0);
    player.Harvested_Weed(6,0);
    player.Harvested_Weed(1,4);
    CHECK(player.Weed.Get_Total_Amount()==7);
    player.Weed=saved;
    rules.WeedCapacity=cap;
}
