// SPDX-License-Identifier: GPL-3.0-or-later
// The native test owns a live cell at (10,10) and an unbuilt defense node.
{
    const auto mode=Session.Type;
    Session.Type=GAME_SKIRMISH;
    YR_BProductionV1 q{sizeof(q),YR_B_AI_PREPARED,ai,YR_TECHNO_BUILDING,ordinal};
    YR_BProductionStateV1 s{sizeof(s)};
    const auto readNode=[&]() { return B::Operations()->production(0,&q,&s); };
    CHECK(readNode()==1 && s.current_id==site.HeapID && s.result==1 && s.attempts==3);
    nodes[ordinal].DeferredUntil=Frame+45;
    nodes[ordinal].Roster=computer.Buildings.Count();
    CHECK(readNode()==1 && !s.result && nodes[ordinal].DeferredUntil==Frame+45);
    nodes[ordinal].DeferredUntil=0;
    nodes[ordinal].Roster=0;
    const auto overlay=tile.Overlay;
    auto* priorOverlay=site.ToOverlay;
    const bool wasWall=site.IsWall;
    {
        OverlayTypeClass wallImage;
        site.IsWall=true;
        site.ToOverlay=&wallImage;
        tile.Overlay=OVERLAY_NONE;
        CHECK(readNode()==1 && s.result);
        tile.Overlay=wallImage.HeapID;
        CHECK(readNode()==1 && !s.result);
        site.IsWall=wasWall;
        site.ToOverlay=priorOverlay;
        tile.Overlay=overlay;
    }
    q.index=nodes.Count();
    CHECK(readNode()==YR_SIM_BAD_ARGUMENT);
    q.index=ordinal;
    ++q.owner.generation;
    CHECK(readNode()==YR_SIM_EXPIRED);
    q.owner=ai;
    site.BuildCat=0;
    CHECK(readNode()==1 && !s.result);
    Cell proposed(10,10);
    CHECK(!B::ProposeSite(computer,site,proposed) && proposed==Cell(10,10));
    Session.Type=GAME_NORMAL;
    CHECK(!B::ProposeSite(computer,site,proposed));
    CHECK(probe->struct_size>=sizeof(*probe) && probe->land_site && probe->land_site()==1);
    const auto landReply=B::Decide(B::Event(YR_B_LAND_SITE));
    CHECK(landReply.value==1 && landReply.dx==INT32_MAX && landReply.dy==10);
    site.BuildCat=5;
    Session.Type=mode;
}
