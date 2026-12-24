// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace D3=GameExtensions::Battle::Delivery;
    UnitTypeClass before3("B_B3_FROM"),after3("B_B3_TO");
    before3.MaxStrength=80;
    after3.MaxStrength=120;
    Actor passenger3;
    passenger3.Class=&before3;
    passenger3.House=&source;
    passenger3.IsActive=true;
    passenger3.IsInLimbo=true;
    passenger3.Strength=40;
    const auto ref3=B::Ref(&passenger3);
    CHECK(ref3.registration);
    const D3::Match plan3{ref3,before3.Fetch_Heap_ID(),source.Fetch_ID(),after3.Fetch_Heap_ID()};
    CHECK(!D3::Mobile(YR_TECHNO_BUILDING,0) && !D3::Mobile(YR_TECHNO_UNIT,-1));
    passenger3.House=&player;
    CHECK(!D3::Commit(plan3) && passenger3.Class==&before3);
    passenger3.House=&source;
    D3::Launch(first,17,20,false);
    CHECK(passenger3.Class==&before3);
    D3::Launch(first,17,21,false);
    CHECK(passenger3.Class==&after3 && passenger3.Strength==60 && passenger3.IsInLimbo);
    CHECK(!D3::Commit(plan3));
}
