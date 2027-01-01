// SPDX-License-Identifier: GPL-3.0-or-later
// Requires xmouse.h and the planner globals declared by unit_hud_check.cpp.
struct PointerTestMouse final : Mouse {
    Point2D point;
    void Set_Cursor(const Point2D&, const ShapeSet*, int) override {}
    bool Is_Hidden() const override { return true; }
    void Hide_Mouse() override {}
    void Show_Mouse() override {}
    void Release_Mouse() override {}
    void Capture_Mouse() override {}
    bool Is_Captured() const override { return false; }
    void Conditional_Hide_Mouse(Rect) override {}
    void Conditional_Show_Mouse() override {}
    int Get_Mouse_State() const override { return 0; }
    int Get_Mouse_X() const override { return point.X; }
    int Get_Mouse_Y() const override { return point.Y; }
    Point2D Get_Mouse_Point() const override { return point; }
    void Set_Mouse_Point(int x, int y) override { point = Point2D(x,y); }
    void Draw_Mouse(Surface*, bool) override {}
    void Erase_Mouse(Surface*, bool) override {}
    void Convert_Coordinate(int& x, int& y) const override { x = point.X; y = point.Y; }
};

void Check_Pointer_Gesture(Tactical& camera, Point2D absolute)
{
    PointerTestMouse pointer;
    struct Restore {
        Mouse* mouse = MouseCursor;
        PlanningNodeClass* selected = DAT_00AC4C38;
        PlanningNodeClass* hover = DAT_00AC4CCC;
        PlanningNodeClass* focus = DAT_00AC4BF0;
        decltype(PlanningMouseDown) down = PlanningMouseDown;
        bool right = DAT_00AC4CB0, mode = PlanningNodeClass::PlanningModeActive;
        bool dirty = PlanningNodeClass::HoverDirty, locked = UserInputLocked;
        ~Restore() {
            MouseCursor = mouse;
            DAT_00AC4C38 = selected; DAT_00AC4CCC = hover; DAT_00AC4BF0 = focus;
            PlanningMouseDown = down; DAT_00AC4CB0 = right;
            PlanningNodeClass::PlanningModeActive = mode;
            PlanningNodeClass::HoverDirty = dirty; UserInputLocked = locked;
        }
    } restore;
    // The planner consumes the valid left press before native capture and
    // orders. An unlisted, empty real node needs no unit or map resources.
    Require(TacticalMap == &camera && !CurrentObject.Count() && !PlanningNodeClass::Unknown1.Count(),
        "gesture fixture has no selected units or live planning graph");
    Require(Capture_Battlefield_Input_View().Contains(absolute.X,absolute.Y),
        "gesture fixture starts over the confirmed tactical image");
    PlanningNodeClass node(981);
    MouseCursor = &pointer; pointer.point = absolute;
    UserInputLocked = false;
    PlanningNodeClass::PlanningModeActive = true;
    DAT_00AC4CCC = DAT_00AC4BF0 = nullptr;
    DAT_00AC4C38 = &node;
    DAT_00AC4CB0 = true;
    const auto send = [&](UINT kind, Point2D at) {
        UINT message = kind;
        WPARAM buttons = kind == WM_LBUTTONDOWN ? MK_LBUTTON : kind == WM_RBUTTONDOWN ? MK_RBUTTON : 0;
        LPARAM position = MAKELPARAM(at.X,at.Y);
        pointer.point = at;
        Map.Message_Handler(nullptr,message,buttons,position);
    };
    const auto untouched = [&]() {
        Require(DAT_00AC4C38 == &node && DAT_00AC4CB0,
            "an unowned release must preserve selected planning node and existing right-press state");
    };
    send(WM_LBUTTONUP,absolute);
    untouched();
    send(WM_RBUTTONUP,absolute);
    untouched();
    for (auto outside : {Point2D(TacticalRect.X-1,absolute.Y), Point2D(-1,-1)}) {
        Require(!Capture_Battlefield_Input_View().Contains(outside.X,outside.Y),
            "gesture negative control is outside the published battlefield");
        send(WM_LBUTTONDOWN,outside);
        send(WM_LBUTTONUP,outside);
        send(WM_LBUTTONUP,absolute);
        untouched();
        send(WM_RBUTTONDOWN,outside);
        send(WM_RBUTTONUP,outside);
        send(WM_RBUTTONUP,absolute);
        untouched();
    }
    // Positive control: this down is accepted by Planning_Left_Press without
    // SetCapture. An unrelated right release cannot steal its matching up.
    send(WM_LBUTTONDOWN,absolute);
    untouched();
    send(WM_RBUTTONUP,absolute);
    untouched();
    send(WM_LBUTTONUP,absolute);
    Require(!DAT_00AC4C38 && DAT_00AC4CB0,
        "accepted planning left gesture still completes after an unrelated right release");
    // Prove the native right-up helper really would clear the sentinel. Its
    // direct positive control avoids ordinary right-down's Win32 capture.
    FUN_0063AB00(absolute-TacticalRect.Top_Left());
    Require(!DAT_00AC4CB0, "native planning right-release control clears its state");
    DAT_00AC4C38 = &node;
    DAT_00AC4CB0 = true;
    send(WM_LBUTTONDOWN,absolute);
    untouched();
    battleCapture.ChangeViewport();
    battleCapture.Presented(battleCapture.Output(),true);
    // Even if the new viewport has already finished, the original down
    // cannot own it. The abort path clears both transient planner flags.
    send(WM_LBUTTONUP,absolute);
    Require(!DAT_00AC4C38 && !DAT_00AC4CB0, "a completed resize still retires an old planner press");
    std::puts("PASS real scroll gesture ownership: orphan releases, invalid downs, cross-button release, planner pair and resize.");
}
