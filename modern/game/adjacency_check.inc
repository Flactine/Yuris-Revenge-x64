// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/adjacency_api.h"
#include "game/extensions/rule_views.h"
#include "game/spawn_playback.h"
#include "game/yrpp_module_protocol.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/build_range.h"
#include "side.h"
#include "game/extensions/range_policy.h"
#include "game/extensions/production_lines.h"

static void CheckAdjacency(HouseClass& h)
{
    using namespace GameExtensions;
    namespace R=GameExtensions::BuildRange;
    const auto* api=Lookup<PhobosAdjacencyV1>(PH_ADJACENCY_SERVICE,1);
    Verify(api && api->flags,"placement service available without a range policy");
    const auto mode=Session.Type;
    const auto live=GameActive;
    const auto record=Session.Record;
    auto* prior=RuleINI;
    Session.Type=GAME_SKIRMISH;
    Session.Record=false;
    GameActive=false;
    CCINIClass ini, map;
    RuleINI=&ini;
    const auto oldSide=h.Class->Side;
    SideClass faction("P6FACTION");
    h.Class->Side=SideType(Sides.Count()-1);
    BuildingTypeClass target("P6TARGET"), base("P6BASE"), block("P6BLOCK");
    target.Size=base.Size=block.Size=BSIZE_11;
    target.Adjacent=1;
    base.Adjacent=4;
    block.Adjacent=0;
    base.IsBase=block.IsBase=true;
    ConfigureScenarioDisplay(nullptr);
    Verify(R::Proximity(h,target,10,8)==R::Decision::Native,"no override retains native placement");

    const Cell shape[]={Cell(0,0),REFRESH_EOL};
    const int length=Map.Array.Length(), pos=8*MAP_CELL_H+8;
    if (length<MAP_CELL_TOTAL) {
        Map.Array.Resize(MAP_CELL_TOTAL);
        for (int i=length;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    CellClass left, right;
    left.CellID=Cell(8,8);
    right.CellID=Cell(12,8);
    auto* wasLeft=Map.Array[pos];
    auto* wasRight=Map.Array[pos+4];
    Map.Array[pos]=&left;
    Map.Array[pos+4]=&right;
    BuildingClass provider(&base,&h), denied(&block,&h);
    provider.IsInLimbo=denied.IsInLimbo=false;
    provider.IsActive=denied.IsActive=true;
    provider.CurrentMission=denied.CurrentMission=MISSION_GUARD;
    left.OccupierPtr=&provider;
    auto allowed=[&](int x) {
        return Map.Passes_Proximity_Check(&target,HousesType(h.HeapID),shape,Cell(x,8));
    };
    auto configure=[&](CCINIClass* overlay) {
        GameActive=false;
        ConfigureScenarioDisplay(overlay);
        GameActive=true;
    };
    R::Coverage preview;
    {
        // One valid horizontal origin, one isolated cell and a veto.
        R::Coverage c;
        c.w=5; c.h=1; c.cells.resize(5);
        c.cells[0].allow=c.cells[2].allow=c.cells[3].allow=1;
        c.cells[4].deny=1;
        std::vector<unsigned char> tiles{2,2,3,2,2};
        const Cell two[]{Cell(0,0),Cell(1,0),REFRESH_EOL};
        c.classify(two,tiles);
        Verify(tiles==std::vector<unsigned char>({1,1,3,2,2}),
            "X042 whole legal foundations extend green, occupied red and isolated yellow stay distinct");
        c.w=2; c.h=2; c.cells.resize(4); tiles={2,3,2,2};
        const Cell corner[]{Cell(0,0),Cell(0,1),Cell(1,1),REFRESH_EOL};
        c.classify(corner,tiles);
        Verify(tiles==std::vector<unsigned char>({1,3,1,1}),"X042 an occupied hole does not block an irregular footprint");
    }
    auto visible=[&](int x) {
        R::Project(preview,h,target,7,6,10,5);
        if (!preview.contains(x,8)) return false;
        const auto v=preview.at(x,8);
        return v.allow && !v.deny;
    };
    ini.Put_String(target.Name(),"Adjacent.Allowed","P6BASE");
    ini.Put_String(base.Name(),"NoBuildAreaOnBuildup","yes");
    configure(nullptr);
    Verify(visible(10) && !visible(11),"X041 projected footprint changes grid style only at the range boundary");
    Verify(allowed(10) && !allowed(11) && !allowed(8),"target Adjacent governs distance and skips footprint");
    provider.CurrentMission=MISSION_CONSTRUCTION;
    Verify(!allowed(10) && !visible(10),"buildup suppression applies in normal target radius mode");
    provider.CurrentMission=MISSION_GUARD;
    provider.DeliveryNoBase=true;
    Verify(!allowed(10),"delivery without base rights cannot grant range");
    provider.DeliveryNoBase=false;
    {
        const bool buildOff=Session.Options.BuildOffAlly;
        GameActive=false;
        HouseTypeClass peerType("P6ALLY");
        HouseClass peer(&peerType);
        provider.House=&peer;
        base.EligibleForAllyBuilding=true;
        Session.Options.BuildOffAlly=true;
        GameActive=true;
        Verify(!allowed(10),"enemy cannot grant range even when whitelisted");
        peer.Add_Starting_Allies(1u<<h.HeapID);
        Verify(allowed(10) && visible(10),"whitelisted allied provider grants range with BuildOffAlly");
        Session.Options.BuildOffAlly=false;
        Verify(!allowed(10),"disabling BuildOffAlly removes allied range");
        provider.House=&h;
        base.EligibleForAllyBuilding=false;
        Session.Options.BuildOffAlly=buildOff;
        GameActive=false;
    }
    GameActive=true;
    right.OccupierPtr=&denied;
    Verify(!allowed(11),"unlisted building rejected without provider radius mode");
    char text[]="[P6TARGET]\nAdjacent.Allowed=\nAdjacent.Disallowed=P6BLOCK\n";
    BufferStraw input(text,int(sizeof(text)-1));
    Verify(map.Load(input,false) && map.Is_Present(target.Name(),"Adjacent.Allowed"),
        "explicit empty placement list survives map parsing");
    configure(&map);
    Verify(allowed(10) && !allowed(11),"soft deny skips one provider without blocking another");
    map.Put_String(target.Name(),"Adjacent.Disallowed.Prohibit","yes");
    configure(&map);
    Verify(!allowed(10),"late strict veto overrides an earlier eligible building");
    map.Put_String(target.Name(),"Adjacent.Disallowed.ProhibitDistance","2");
    configure(&map);
    Verify(!allowed(9),"strict veto may extend beyond normal placement range");
    map.Put_String(target.Name(),"Adjacent.Disallowed.ProhibitDistance","1");
    configure(&map);
    Verify(allowed(9) && !allowed(10) && visible(9) && !visible(10),"positive override measures from footprint edge");
    Session.Record=true;
    Verify(R::Proximity(h,target,10,8)==R::Decision::Native,"recording retires offline proximity override");
    Session.Record=false;
    if (Lookup<YR_RangePolicyV1>(YR_RANGE_POLICY_SERVICE,1)) {
        map.Put_String(faction.Name(),"Construction.AdjacentProvider","yes");
        right.OccupierPtr=nullptr;
        configure(&map);
        Verify((R::Policy(&h,&target)&YR_PROVIDER_RADIUS) && allowed(13) && !allowed(14) && visible(13) && !visible(14),
            "companion provider radius remains independent of target radius");
        if (const auto* cfg=YR::Spawn::Current(); cfg && cfg->recordReplay) {
            namespace Replay=YR::Spawn::Replay;
            using namespace GameExtensions::RuleViews;
            ini.Put_String("General","BuildingProductionQueue","yes");
            ini.Put_String(target.Name(),"Cameo.AlwaysExist","yes");
            ini.Put_String("AudioVisual","PlacementPreview","yes");
            RA2MDINI.Put_String("Phobos","ShowPlacementPreview","yes");
            configure(&map);
            Verify(PreviewArt(&target) && allowed(13) && !allowed(14) && visible(13),
                "YRRP recording binds Phobos preview and companion provider boundary");
            Verify(QueueBuildings() && Type(&target) && Type(&target)->cameo_always,
                "YRRP recording binds global queue and per-building cameo options");
            const auto bound=ModuleProtocol::Loaded();
            auto& request=*const_cast<YR::Spawn::Config*>(cfg);
            request.recordReplay=false;
            request.replayFile[0]='x';
            Replay::playback=Replay::Playback::Offline;
            configure(&map);
            Verify(!OfflineSession() && PreviewArt(&target) && allowed(13) && !allowed(14) &&
                visible(13) && bound==ModuleProtocol::Loaded(),
                "YRRP playback preserves placement rules and module digest without local input");
            RA2MDINI.Put_String("Phobos","ShowPlacementPreview","no");
            configure(&map);
            Verify(!PreviewArt(&target) && allowed(13) && bound==ModuleProtocol::Loaded(),
                "YRRP player preview preference stays outside simulation rules");
            Verify(QueueBuildings() && Type(&target) && Type(&target)->cameo_always,
                "YRRP playback retains global queue and per-building cameo options");
            CCINIClass changed;
            changed.Put_String(faction.Name(),"Construction.AdjacentProvider","no");
            configure(&changed);
            Verify(!(R::Policy(&h,&target)&YR_PROVIDER_RADIUS) && bound!=ModuleProtocol::Loaded(),
                "changed map rules invalidate recorded configuration");
            Replay::playback=Replay::Playback::LegacyOffline;
            configure(&map);
            Verify(!RulesActive() && !PreviewArt(&target) && !R::Policy(&h,&target),
                "revision 4 recordings retain shared rules only");
            Replay::playback=Replay::Playback::Multiplayer;
            configure(&map);
            Verify(!RulesActive() && !R::Policy(&h,&target),"network playback cannot opt into local rules");
            Replay::playback=Replay::Playback::Inactive;
            request.replayFile[0]=0;
            request.recordReplay=true;
        }
        map.Put_String(target.Name(),"Construction.UnlimitedPlacement","yes");
        configure(&map);
        Verify(allowed(16) && !visible(16),"companion unlimited placement retains precedence and hides projection");
    }
    left.OccupierPtr=right.OccupierPtr=nullptr;
    GameActive=false;
    // A non-base building may still supply ExtraBaseNormal by anchor cell.
    base.IsBase=false;
    provider.Strength=20;
    provider.ObjectClass::Set_Coord(Coord(Cell(8,8),0));
    left.OccupierPtr=&provider;
    ini.Put_String("General","CheckExtraBaseNormal","yes");
    ini.Put_String(base.Name(),"ExtraBaseNormal","yes");
    ini.Put_String(target.Name(),"Adjacent.AllowedExtra","P6BASE");
    configure(nullptr);
    Verify(R::TrackBuildings() && !R::TrackUnits() && allowed(10) && !allowed(11),
        "extra building uses its anchor even with BaseNormal disabled");
    provider.CurrentMission=MISSION_CONSTRUCTION;
    Verify(!allowed(10),"no buildup rule also blocks the extra building path");
    provider.CurrentMission=MISSION_GUARD;
    provider.DeliveryNoBase=true;
    Verify(!allowed(10),"extra range cannot bypass delivery restriction");
    provider.DeliveryNoBase=false;
    provider.Deactivated=true;
    Verify(!allowed(10),"deactivated building loses extra range");
    provider.Deactivated=false;
    ini.Put_String(base.Name(),"ExtraBaseNormal","no");
    configure(nullptr);
    Verify(!R::TrackBuildings() && !allowed(10),"changing scenario retires extra building registration");
    left.OccupierPtr=nullptr;
    GameActive=false;
    UnitTypeClass beacon("P6BEACON"), other("P6OTHER");
    UnitClass mobile;
    mobile.Class=&beacon;
    mobile.House=&h;
    mobile.IsActive=true;
    mobile.IsInLimbo=false;
    mobile.Strength=20;
    mobile.Set_Coord(Coord(Cell(8,8),0));
    ini.Put_String(beacon.Name(),"ExtraBaseNormal","yes");
    ini.Put_String(other.Name(),"ExtraBaseNormal","yes");
    ini.Put_String(target.Name(),"Adjacent.AllowedExtra","P6BEACON,P6OTHER");
    ini.Put_String(target.Name(),"Adjacent.DisallowedExtra","P6OTHER");
    configure(nullptr);
    Verify(R::TrackUnits() && allowed(10) && !allowed(11),"pre-existing mobile provider registered at scenario start");
    mobile.Set_Coord(Coord(Cell(14,8),0));
    Verify(!allowed(10) && allowed(12),"mobile range follows current cell");
    mobile.IsInTransport=true;
    Verify(!allowed(12),"transported provider cannot supply range");
    mobile.IsInTransport=false;
    mobile.Class=&other;
    Lines::Register(mobile);
    Verify(!allowed(12),"mobile deny list overrides mobile allow list");
    mobile.Class=&beacon;
    Lines::Register(mobile);
    Verify(allowed(12),"re-registering a changed mobile type restores eligibility");
    Lines::Remove(mobile);
    Verify(!allowed(12),"mobile removal immediately retires range");
    GameActive=false;
    mobile.IsInLimbo=true;
    mobile.Class=nullptr;
    mobile.House=nullptr;
    provider.IsInLimbo=denied.IsInLimbo=true;
    Map.Array[pos]=wasLeft;
    Map.Array[pos+4]=wasRight;
    if (length<MAP_CELL_TOTAL) Map.Array.Resize(length);
    ClearScenarioDisplay();
    Verify(!R::TrackUnits() && !R::TrackBuildings() && !api->flags(target.HeapID) && R::Proximity(h,target,10,8)==R::Decision::Native,
        "scenario reset retires filters and tracked units");
    GameActive=live;
    h.Class->Side=oldSide;
    Session.Type=mode;
    Session.Record=record;
    RuleINI=prior;
}
