// SPDX-License-Identifier: GPL-3.0-or-later
#include "_command.h"
#include "game/common_scenario.h"
#include "queue.h"
#include "_xmouse.h"
#include "command.h"
#include "index.h"
#include "shapeset.h"
#include "convert.h"
#include "_convert.h"
#include "palette.h"
#include <cstring>
#include <cwchar>

void Init_Commands();

namespace YR::Tests::PowerCommand {
struct Cursor final : Mouse {
    int frame = -1;
    Point2D hotspot{};
    void Set_Cursor(Point2D const &point, ShapeSet const *, int index) override { hotspot = point; frame = index; }
    bool Is_Hidden() const override { return false; }
    void Hide_Mouse() override {}
    void Show_Mouse() override {}
    void Release_Mouse() override {}
    void Capture_Mouse() override {}
    bool Is_Captured() const override { return false; }
    void Conditional_Hide_Mouse(Rect) override {}
    void Conditional_Show_Mouse() override {}
    int Get_Mouse_State() const override { return 0; }
    int Get_Mouse_X() const override { return 0; }
    int Get_Mouse_Y() const override { return 0; }
    Point2D Get_Mouse_Point() const override { return {}; }
    void Set_Mouse_Point(int, int) override {}
    void Draw_Mouse(Surface *, bool) override {}
    void Erase_Mouse(Surface *, bool) override {}
    void Convert_Coordinate(int &, int &) const override {}
};

struct MouseAccess : MouseClass {
    static void Click(ObjectClass *site, ActionType action)
    {
        auto release = &MouseAccess::Mouse_Left_Release;
        (Map.*release)(COORD_NONE, CELL_NONE, site, action, false);
    }
    static void Hover(ActionType action, bool shadow = false, ObjectClass* object = nullptr)
    {
        auto hover = &MouseAccess::Mouse_Left_Up;
        (Map.*hover)(CELL_NONE, shadow, object, action, false);
    }
};

void Run(void (*check)(bool, const char *), HouseClass &owner)
{
    Common::Engine::Transition start(Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    struct Shapes final : ShapeSet {
        Shapes() { Flags = 0; Width = 40; Height = 36; Count = 512; }
    } shapes;
    Cursor mouse;
    auto *savedCursor = MouseCursor;
    auto *savedShapes = MouseClass::MouseShapes;
    auto *savedPlayer = PlayerPtr;
    const auto savedBuildings = owner.CurBuildings;
    const auto savedAllowed = Rule->TogglePowerAllowed;
    const auto savedObserver = Session.MultiplayerObserver;
    const auto savedTarget = Map.IsTargettingMode;
    const auto savedRepair = Map.IsRepairMode;
    MouseCursor = &mouse;
    MouseClass::MouseShapes = &shapes;
    PlayerPtr = &owner;
    owner.CurBuildings = 1;
    Rule->TogglePowerAllowed = false;
    Session.MultiplayerObserver = false;
    Init_Commands();
    CommandClass const *command = nullptr;
    for (int i = 0; i < AllCommands.Count(); ++i) {
        if (!std::strcmp(AllCommands[i]->Get_Unique_Name(), "TogglePower")) command = AllCommands[i];
    }
    check(command && !std::wcscmp(command->Get_Display_Name(), L"Toggle Power") && *command->Get_Description(),
        "TogglePower command is registered without rules opt-in or additional CSF files");
    if (command) {
        Map.IsRepairMode = true;
        command->Execute(0);
        check(Map.IsRepairMode && !Map.IsPowerMode, "disabled toggle preserves the current interface mode");
        Rule->TogglePowerAllowed = true;
        Session.MultiplayerObserver = true;
        command->Execute(0);
        check(Map.IsRepairMode && !Map.IsPowerMode, "observers cannot enter power mode");
        Session.MultiplayerObserver = false;
        Map.IsTargettingMode = SUPER_IRON_CURTAIN;
        command->Execute(0);
        check(Map.IsPowerMode && !Map.IsRepairMode && Map.IsTargettingMode == SUPER_NONE,
            "enabled hotkey replaces repair mode with power mode");
        HouseClass local(owner.Class);
        PlayerPtr = &local;
        BuildingTypeClass type("TPCLICK");
        type.MaxStrength = 100;
        type.Drain = 10;
        BuildingClass site(&type, &local);
        site.IsDown = true;
        site.IsInLimbo = false;
        site.CurrentMission = MISSION_GUARD;
        const auto action = Map.What_Action(CELL_NONE, &site, true);
        check(action == ACTION_TOGGLE_POWER && Map.What_Action(CELL_NONE, nullptr, true) == ACTION_NO_TOGGLE_POWER,
            "power mode distinguishes an owned consumer from empty ground");
        type.IsCanTogglePower = false;
        MouseAccess::Click(&site, action);
        check(!OutList.Count, "click rechecks the target instead of trusting an old hover result");
        type.IsCanTogglePower = true;
        MouseAccess::Click(&site, action);
        check(OutList.Count == 1 && OutList.First().Type == EventClass::TOGGLE_POWER && site.IsOn,
            "power click queues exactly one synchronized event without local mutation");
        if (OutList.Count) OutList.First().Execute();
        OutList.Init();
        MouseAccess::Click(&site, Map.What_Action(CELL_NONE, &site, false));
        check(!site.IsOn && OutList.Count == 1 && OutList.First().Type == EventClass::TOGGLE_POWER,
            "next power click queues restoration after the shutdown executes");
        OutList.Init();
        site.IsDown = false;
        site.IsInLimbo = true;
        PlayerPtr = &owner;
        CCINIClass ini;
        AresNamedCursor::ReadAll(*Rule, ini);
        auto &yes = Rule->MouseCursors[AresNamedCursor::TogglePower];
        auto &no = Rule->MouseCursors[AresNamedCursor::NoTogglePower];
        const auto savedYes = yes, savedNo = no;
        MouseAccess::Hover(ACTION_TOGGLE_POWER);
        check(mouse.frame == 339 && mouse.hotspot.X == 20 && mouse.hotspot.Y == 18,
            "toggle cursor defaults to the YR Power frame");
        MouseAccess::Hover(ACTION_NO_TOGGLE_POWER);
        check(mouse.frame == 384, "forbidden power cursor defaults to Disallowed");
        ini.Put_String("MouseCursors", "TogglePower", "17,2,4,-1,-1,Left,Bottom");
        ini.Put_String("MouseCursors", "NoTogglePower", "39");
        AresNamedCursor::ReadAll(*Rule, ini);
        MouseAccess::Hover(ACTION_TOGGLE_POWER);
        check(mouse.frame == 17 && !mouse.hotspot.X && mouse.hotspot.Y == 36,
            "toggle cursor honors custom artwork and hotspot");
        MouseAccess::Hover(ACTION_NO_TOGGLE_POWER, true);
        check(mouse.frame == 39, "shrouded terrain uses the configured forbidden power cursor");
        yes.Shape.Frame = 512;
        MouseAccess::Hover(ACTION_TOGGLE_POWER);
        check(mouse.frame == 339, "out-of-range power artwork falls back to stock Power");
        yes = savedYes;
        no = savedNo;
        command->Execute(0);
        check(!Map.IsPowerMode && mouse.frame == 0, "repeated hotkey cancels power mode and resets the cursor");
        const int repair = AresNamedCursor::Find(*Rule, "Repair");
        const int engineer = AresNamedCursor::Find(*Rule, "EngineerRepair");
        DSurface cursorSurface(1, 1);
        PaletteClass cursorPalette(RGBClass(0, 0, 0));
        ConvertClass cursorColors(cursorPalette, cursorPalette, cursorSurface, 1, false);
        auto* savedDrawer = MouseDrawer;
        MouseDrawer = &cursorColors;
        const auto savedWaypointColor = Map.WaypointColor;
        Map.WaypointColor = RGBClass(1, 1, 1);
        check(repair == 33 && engineer == 34 && AresNamedCursor::At(repair).Frame == 170 &&
            AresNamedCursor::At(engineer).Frame == 150, "repair cursor defaults distinguish plain wrench from engineer reticle");
        Map.IsRepairMode = true;
        MouseAccess::Hover(ACTION_REPAIR, false, &site);
        check(mouse.frame == 170, "sidebar repair mode uses the plain wrench rather than engineer reticle");
        Map.IsRepairMode = false;
        MouseAccess::Hover(ACTION_GREPAIR, false, &site);
        check(mouse.frame == 150, "engineer building repair uses the engineer reticle rather than plain wrench");
        check(AresNamedCursor::At(AresNamedCursor::UnitRepair).Frame == 170 &&
            AresNamedCursor::At(AresNamedCursor::RepairTrench).Frame == 170,
            "unit and trench repair aliases retain the plain repair wrench");
        const auto savedRepairCursor = Rule->MouseCursors[repair], savedEngineerCursor = Rule->MouseCursors[engineer];
        CCINIClass repairs;
        repairs.Put_String("MouseCursors", "Repair", "201,2,4,-1,-1,Center,Middle");
        repairs.Put_String("MouseCursors", "EngineerRepair", "211,2,4,-1,-1,Center,Middle");
        AresNamedCursor::ReadAll(*Rule, repairs);
        Map.IsRepairMode = true;
        MouseAccess::Hover(ACTION_REPAIR, false, &site);
        check(mouse.frame == 201, "Repair override applies only to sidebar repair mode");
        Map.IsRepairMode = false;
        MouseAccess::Hover(ACTION_GREPAIR, false, &site);
        check(mouse.frame == 211, "EngineerRepair override applies only to engineer building repair");
        Rule->MouseCursors[repair] = savedRepairCursor;
        Rule->MouseCursors[engineer] = savedEngineerCursor;
        Map.Set_Default_Mouse(MOUSE_NORMAL, false);
        Map.WaypointColor = savedWaypointColor;
        MouseDrawer = savedDrawer;
    }
    HotkeyCommands.Clear();
    for (int i = 0; i < AllCommands.Count(); ++i) delete AllCommands[i];
    AllCommands.Clear();
    Map.IsRepairMode = savedRepair;
    Map.IsTargettingMode = savedTarget;
    Session.MultiplayerObserver = savedObserver;
    Rule->TogglePowerAllowed = savedAllowed;
    owner.CurBuildings = savedBuildings;
    PlayerPtr = savedPlayer;
    MouseClass::MouseShapes = savedShapes;
    MouseCursor = savedCursor;
    Common::Engine::Retire();
}
}
