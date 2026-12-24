// SPDX-License-Identifier: GPL-3.0-or-later
{
    const int balance24=player.Credits;
    const auto bonus24=rules.PurifierBonus;
    rules.PurifierBonus=0;
    player.Credits=100;
    YR_BHarvestV1 q24{sizeof(q24),B::Ref(&actor),B::HouseKey(&player),
        tile.CellID.X,tile.CellID.Y,int(ore.HeapID),2,1.5,73,74};
    auto run24=[&]() {
        ++Frame; // The simulation hub dispatches only once per frame.
        probe->harvest(&q24,1);
        { N::Engine::SimulationBatch batch; M::Tick(); }
        const int status=probe->harvest(&q24,0);
        std::printf("B2 cell %d: status=%d levels=%d balance=%d\n",int(Frame),status,int(tile.OverlayData),int(player.Credits));
        return status;
    };
    CHECK(actor.House==&player && q24.actor.registration && tile.OverlayData==3);
    ++q24.owner.id;
    CHECK(run24()==YR_SIM_EXPIRED && tile.OverlayData==3 && player.Credits==100);
    --q24.owner.id;
    q24.ore=int(other.HeapID);
    CHECK(run24()==YR_SIM_EXPIRED && tile.OverlayData==3 && q24.taken==73);
    q24.ore=int(ore.HeapID);
    player.Credits=0x7fffff80;
    CHECK(run24()==YR_SIM_REJECTED && tile.OverlayData==3 && q24.credits==74);
    player.Credits=100;
    CHECK(run24()==YR_SIM_SAMPLED && q24.taken==2 && q24.credits==30);
    CHECK(tile.OverlayData==1 && player.Credits==130);
    tile.OverlayData=3;
    const int purifiers24=player.NumOrePurifiers;
    player.NumOrePurifiers=1;
    rules.PurifierBonus=.5;
    q24.multiplier=1.25;
    q24.levels=1;
    CHECK(run24()==YR_SIM_REJECTED && tile.OverlayData==3 && player.Credits==130);
    q24.levels=2;
    player.Credits=0x7fffff80-16;
    CHECK(run24()==YR_SIM_REJECTED && tile.OverlayData==3 && q24.credits==30);
    player.Credits=130;
    CHECK(run24()==YR_SIM_SAMPLED && q24.taken==1 && q24.credits==17 &&
          tile.OverlayData==2 && player.Credits==147);
    tile.OverlayData=3;
    q24.levels=3;
    CHECK(run24()==YR_SIM_SAMPLED && q24.taken==3 && q24.credits==56 &&
          tile.OverlayData==0 && player.Credits==203);
    tile.OverlayData=3;
    q24.levels=0;
    // The final level runs Recalc_Attributes, unlike partial reductions.
    const int zones24=Map.CellZoneCount;
    auto* list24=Map.CellZones;
    auto* sub24=Map.CellSubzones;
    CellZoneStruct zone24{};
    CellSubzoneStruct subzone24{};
    Map.CellZones=&zone24;
    Map.CellSubzones=&subzone24;
    Map.CellZoneCount=1;
    const auto cliff24=rules.CliffBackImpassability;
    rules.CliffBackImpassability=0;
    const int final24=run24();
    rules.CliffBackImpassability=cliff24;
    Map.CellZoneCount=zones24;
    Map.CellZones=list24;
    Map.CellSubzones=sub24;
    CHECK(final24==YR_SIM_SAMPLED && q24.taken==4 && q24.credits==75 && player.Credits==278);
    CHECK(tile.Overlay==OVERLAY_NONE && !tile.OverlayData);
    tile.Overlay=images[0].HeapID;
    tile.OverlayData=3;
    q24.levels=1;
    q24.multiplier=-.25;
    player.Credits=3;
    CHECK(run24()==YR_SIM_REJECTED && tile.OverlayData==3 && player.Credits==3 && q24.credits==75);
    player.Credits=4;
    CHECK(run24()==YR_SIM_SAMPLED && q24.taken==1 && q24.credits==-4 && !player.Credits);
    CHECK(tile.OverlayData==2);
    tile.OverlayData=3;
    player.NumOrePurifiers=purifiers24;
    player.Credits=balance24;
    rules.PurifierBonus=bonus24;
}
