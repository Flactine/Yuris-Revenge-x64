// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/yard_ui.h"
#include "game/extensions/extension_ui.h"
#include "bsurface.h"
#include "building.h"
#include "taction.h"
#include "side.h"
#include "session.h"

static void CheckYardUI(HouseClass& player)
{
    using namespace GameExtensions;
    // The local-only action must complete even if the peer DLL is absent.
    TActionClass action;
    action.Action = TActionType(YR_YARD_MAP_ACTION);
    action.TriggerRect.X = 1;
    action.Data.Value = 0;
    SideClass allied("GDI"), soviet("Nod");
    const auto original = Scen->PlayerSideIndex;
    Scen->PlayerSideIndex = 0;
    Verify(action(&player,nullptr,nullptr,Cell(0,0)), "yard action completes independently of the renderer");
    if (!Yard::Available()) {
        Verify(YardSkin(0) == 0, "Phobos alone uses home skin");
        Scen->PlayerSideIndex = original;
        return;
    }
    CCINIClass map;
    map.Put_String("General","Sidebar.YardSkinPrimaryOnly","yes");
    map.Put_String("General","Sidebar.YardSkinDuration","2000");
    map.Put_String("AI","BuildConst","GACNST,NACNST");
    ConfigureScenarioDisplay(&map);
    Verify(YardSkin(0) == 1 && Scen->PlayerSideIndex == 0, "opening map action selects visual side without changing player");
    Yard::BeginFrame(GetTickCount()+1000,1080);
    const auto edge = Yard::Boundary(0,1);
    Verify(Yard::Source(1) == 0 && Yard::Source(0) == -1 && edge >= 540 && edge <= 660 && Yard::Boundary(1,0) < 0, "one moving boundary shared by HUD components");
    Yard::BeginFrame(GetTickCount()+2100,1080);
    Verify(Yard::Boundary(0,1) < 0 && YardSkin(0) == 1, "completed transition remains on target skin");
    action.TriggerRect.X = -1;
    Verify(action(&player,nullptr,nullptr,Cell(0,0)) && YardSkin(1) == 0, "map action -1 restores player skin");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    BuildingTypeClass type("NACNST");
    type.ToBuild = RTTI_BUILDINGTYPE;
    BuildingClass yard;
    yard.Class = &type;
    yard.IsActive = true;
    yard.IsInLimbo = false;
    Yard::Building(yard,true);
    Verify(YardSkin(-1) == 0, "unowned yard ignored");
    yard.House = &player;
    Yard::Building(yard,false);
    Verify(YardSkin(-1) == 0, "primary-only ignores ordinary selection");
    Yard::Building(yard,true);
    Verify(YardSkin(-1) == 1, "primary-only accepts local promotion");
    yard.IsInLimbo = true;
    yard.House = nullptr;
    yard.Class = nullptr;
    ClearScenarioDisplay();
    Verify(YardSkin(7) == 7, "scenario clear discards skin");
    Scen->PlayerSideIndex = original;
}

static void CheckYardRows()
{
    uint16_t a[8]{11,12,13,14,15,16,17,18}, b[8]{21,22,23,24,25,26,27,28}, output[12]{};
    BSurface old(2,4,2,a), next(2,4,2,b), result(2,6,2,output);
    GameExtensions::Yard::Blit(result,next,&old,3,0,1,2,4);
    Verify(output[0] == 0 && output[2] == 21 && output[5] == 24 && output[6] == 15 &&
        output[9] == 18 && output[10] == 0, "skin split uses source rows and stays within the panel");
    GameExtensions::Yard::Blit(result,next,&old,-1,0,1,2,4);
    Verify(output[6] == 25 && output[9] == 28, "completed skin draws all destination rows");
}
