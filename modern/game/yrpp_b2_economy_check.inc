// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Economy = GameExtensions::Battle::Economy;
    CHECK(Economy::Query(YR_B_ECON_REPAIR,703,1,1)==1);
    CHECK(!Economy::Query(YR_B_ECON_REPAIR,702,1,1));
    CHECK(!Economy::Query(YR_B_ECON_REPAIR,704,1,1));
    CHECK(Economy::Repair(1000,125,50,.25,125)==100);
    CHECK(Economy::RepairQuote(703,1,1000,125,50,.25,125)==83);
    CHECK(Economy::RepairQuote(703,2,1000,125,50,.25,125)==100);
    CHECK(Economy::RepairQuote(702,1,1000,125,50,.25,125)==100);
    CHECK(Economy::Repair(1,20,50,.25,1)==1 && Economy::Repair(100,10,0,.25,9)==9);
    CHECK(Economy::Query(YR_B_ECON_RESCAN,703,1) && Economy::Query(YR_B_ECON_REFINERY,703,1));
    CHECK(Economy::Nearer(9,10) && !Economy::Nearer(10,10) && !Economy::Nearer(11,10) &&
          !Economy::Nearer(-1,10) && Economy::Radius(40,512,256)==4 &&
          Economy::Radius(3,INT32_MAX,256)==3 && Economy::Radius(30,0,256)==0);
    CHECK(Economy::Query(YR_B_ECON_STORAGE,703,1,3)==2 && Economy::Query(YR_B_ECON_STORAGE,704,1,3)==3);
    int slot=3;
    float amount=1.25f;
    CHECK(!Economy::Convert(slot,amount,4,100,50) && !Economy::Convert(slot,amount,2,100,0) &&
          !Economy::Convert(slot,amount,1,-1,50) && slot==3 && amount==1.25f);
    CHECK(Economy::Convert(slot,amount,2,100,50) && slot==2 && amount==2.5f);
    CHECK(Economy::Convert(slot,amount,3,50,100) && amount==1.25f);
    amount=FLT_MAX;
    CHECK(!Economy::Convert(slot,amount,0,INT32_MAX,1) && slot==3 && amount==FLT_MAX);
}
