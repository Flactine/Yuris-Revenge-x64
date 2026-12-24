// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct Shape14 {
        int BuildCat=5;
        bool IsWall{},IsFirestormWall{},ToOverlay{},Naval{};
        char PowersUpBuilding[1]{};
        int Fetch_Heap_ID() const { return 77; }
    } kind14;
    int owner14{},other14{};
    struct Site14 {
        Shape14* Class;
        int* House;
        bool IsActive=true,IsInLimbo=false,ActuallyPlacedOnMap=true,IsAllowedToSell=true,IsGoingToBlow=false;
        int Strength=1,MissionQueue=MISSION_NONE,calls=0;
        int Fetch_ID() const { return 51; }
        bool IsBeingWarpedOut() const { return false; }
        bool IsMindControlled() const { return false; }
        bool Can_Demolish() const { return true; }
        void Sell_Back(int v) { calls+=v; MissionQueue=MISSION_DECONSTRUCTION; }
    } defense{&kind14,&owner14};
    CHECK(Sale14::Submit(defense,other14,51,77)==YR_SIM_EXPIRED);
    CHECK(Sale14::Submit(defense,owner14,50,77)==YR_SIM_EXPIRED);
    CHECK(Sale14::Submit(defense,owner14,51,78)==YR_SIM_EXPIRED);
    defense.IsInLimbo=true;
    CHECK(Sale14::Submit(defense,owner14,51,77)==YR_SIM_REJECTED);
    defense.IsInLimbo=false;
    kind14.IsWall=true;
    CHECK(Sale14::Submit(defense,owner14,51,77)==YR_SIM_REJECTED);
    kind14.IsWall=false;
    CHECK(!defense.calls && Sale14::Submit(defense,owner14,51,77)==1);
    CHECK(Sale14::Submit(defense,owner14,51,77)==YR_SIM_REJECTED && defense.calls==1);
    YR_BSaleV1 sale{};
    sale.base.struct_size=sizeof(sale);
    sale.base.action=YR_B_AI_SELL;
    YR_BProductionStateV1 state14{sizeof(state14)};
    CHECK(B::Operations()->production(0,&sale.base,&state14)==YR_SIM_DENIED);
}
