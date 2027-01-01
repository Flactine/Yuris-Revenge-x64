// SPDX-License-Identifier: GPL-3.0-or-later
#include "gadget.h"
#include "_keyboar.h"
#include "gscreen.h"
#include "xmouse.h"
#include "game/radar_drag.h"

extern GadgetClass* DAT_008B3E94;
void __fastcall Set_Key_State(int key, bool release);

template<class Publish>
bool Check_Viewport_Gadget(HWND window, const Publish& publish)
{
    using namespace YR::Display;
    struct Pointer final : Mouse {
        Point2D point{20, 20};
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
        void Set_Mouse_Point(int x, int y) override { point = Point2D(x, y); }
        void Draw_Mouse(Surface*, bool) override {}
        void Erase_Mouse(Surface*, bool) override {}
        void Convert_Coordinate(int& x, int& y) const override { x = point.X; y = point.Y; }
    } pointer;
    struct Button final : GadgetClass {
        unsigned presses{}, releases{};
        BattlefieldCameo product{};
        bool allowed{}, restored{};
        Button() : GadgetClass(10, 10, 40, 40, LEFTPRESS | LEFTRELEASE, true) {}
        int Draw_Me(int) override { return 0; }
        void OnMouseEnter() override {}
        void OnMouseLeave() override {}
        int Action(unsigned flags, KeyNumType& key, int modifier) override {
            if (flags & LEFTPRESS) {
                ++presses;
                if (product.tab>=0) {
                    allowed=Battlefield_Cameo_Allowed(3,product,true);
                    {
                        // A different owner can process keys inside this action.
                        NativeHudPress nested(false);
                        if (!Battlefield_Cameo_Allowed(3,product,true)) return 0;
                    }
                    restored=allowed==Battlefield_Cameo_Allowed(3,product,true);
                }
            }
            if (flags & LEFTRELEASE) ++releases;
            return GadgetClass::Action(flags, key, modifier);
        }
        static GadgetClass*& Last() { return LastList; }
        static GadgetClass*& Focus() { return Focused; }
        static GadgetClass*& Stuck() { return StuckOn; }
    } button;
    KeyboardClass keys;
    struct Restore {
        KeyboardClass* keyboard;
        Mouse* mouse;
        GadgetClass *last, *focus, *stuck, *hover, *buttons;
        YR::Spawn::RadarDrag radar;
        bool locked, leftDown;
        BattleCapture capture;
        ~Restore() {
            // No surviving static may refer to the stack gadget or mouse,
            // including when an assertion returns before the release.
            Button::Last() = last;
            Button::Focus() = focus;
            Button::Stuck() = stuck;
            DAT_008B3E94 = hover;
            GScreenClass::Buttons = buttons;
            YR::Spawn::radarDrag = radar;
            Set_Key_State(VK_LBUTTON, !leftDown);
            UserInputLocked = locked;
            Keyboard = keyboard;
            MouseCursor = mouse;
            battleCapture = capture;
        }
    } restore{Keyboard, MouseCursor, Button::Last(), Button::Focus(), Button::Stuck(),
        DAT_008B3E94, GScreenClass::Buttons, YR::Spawn::radarDrag, UserInputLocked,
        Keyboard && Keyboard->Down(KN_LMOUSE), battleCapture};
    Keyboard = &keys;
    MouseCursor = &pointer;
    UserInputLocked = false;
    Button::Last() = Button::Focus() = Button::Stuck() = DAT_008B3E94 = nullptr;
    GScreenClass::Buttons = &button;
    YR::Spawn::radarDrag = {};
    VIEW_CHECK(MainWindow == window && GameActive && ScenarioActive && TacticalActive &&
        !SpecialDialog && battleCapture.InputReady());
    const auto message = [&](UINT kind) -> bool {
        VIEW_CHECK(keys.Message_Handler(window, kind, 0, MAKELPARAM(20, 20)));
        VIEW_CHECK(keys.Has_Queued_Input());
        button.Input(); // Real keyboard dequeue, gadget hit and sticky dispatch.
        VIEW_CHECK(!keys.Has_Queued_Input());
        return true;
    };
    VIEW_CHECK(message(WM_LBUTTONDOWN));
    VIEW_CHECK(button.presses == 1 && !button.releases && Button::Stuck() == &button);
    YR::Spawn::radarDrag.Start(GadgetClass::LEFTPRESS, GadgetClass::RIGHTPRESS);
    VIEW_CHECK(YR::Spawn::radarDrag.button == GadgetClass::LEFTHELD);
    const auto oldPress = battleCapture.Input();
    battleCapture.ChangeViewport();
    battleCapture.Presented(battleCapture.Viewport(), true);
    VIEW_CHECK(battleCapture.InputReady() && !battleCapture.Accepts(oldPress));
    VIEW_CHECK(message(WM_LBUTTONUP));
    VIEW_CHECK(button.presses == 1 && !button.releases && !Button::Stuck() && !YR::Spawn::radarDrag.button);
    VIEW_CHECK(message(WM_LBUTTONDOWN));
    VIEW_CHECK(button.presses == 2 && !button.releases && Button::Stuck() == &button);
    VIEW_CHECK(message(WM_LBUTTONUP));
    VIEW_CHECK(button.presses == 2 && button.releases == 1 && !Button::Stuck() && !YR::Spawn::radarDrag.button);
    // A list may request an ordinary repaint by nulling LastList. A
    // keyboard event in that redraw must not revoke a live radar drag.
    VIEW_CHECK(message(WM_LBUTTONDOWN));
    YR::Spawn::radarDrag.Start(GadgetClass::LEFTPRESS, GadgetClass::RIGHTPRESS);
    button.Flag_List_To_Redraw();
    VIEW_CHECK(keys.Put(KN_C));
    button.Input();
    VIEW_CHECK(YR::Spawn::radarDrag.button == GadgetClass::LEFTHELD);
    VIEW_CHECK(message(WM_LBUTTONUP) && !YR::Spawn::radarDrag.button);
    std::puts("PASS sticky gadget cancels after a viewport change; ordinary redraw keeps radar drag and fresh clicks active.");
    const BattlefieldCameo old{1,2,6,515,0}, replacement{1,2,6,516,0};
    const auto down=[&] {
        button.allowed=button.restored=false;
        return keys.Message_Handler(window,WM_LBUTTONDOWN,0,MAKELPARAM(20,20)) && keys.Has_Queued_Input();
    };
    button.product=old;
    VIEW_CHECK(publish(old) && down() && publish(old));
    button.Input();
    VIEW_CHECK(button.restored && button.allowed && message(WM_LBUTTONUP));
    VIEW_CHECK(down() && publish(replacement,false) && publish(old));
    button.Input();
    VIEW_CHECK(button.restored && button.allowed && message(WM_LBUTTONUP));
    VIEW_CHECK(down() && publish(replacement));
    button.product=replacement;
    button.Input();
    VIEW_CHECK(button.restored && !button.allowed && message(WM_LBUTTONUP));
    VIEW_CHECK(message(WM_LBUTTONDOWN) && button.allowed && message(WM_LBUTTONUP));
    VIEW_CHECK(down() && publish(old) && publish(replacement));
    button.Input();
    VIEW_CHECK(button.restored && !button.allowed && message(WM_LBUTTONUP));
    const auto released = button.releases;
    VIEW_CHECK(message(WM_LBUTTONDOWN) && Button::Stuck() == &button);
    Windows_Procedure(window, WM_CANCELMODE, 0, 0);
    VIEW_CHECK(message(WM_LBUTTONUP) && button.releases == released && !Button::Stuck() &&
        !YR::Spawn::radarDrag.button);
    VIEW_CHECK(message(WM_LBUTTONDOWN) && message(WM_LBUTTONUP) && button.releases == released + 1);
    restore.capture=battleCapture;
    std::puts("PASS queued cameo press: unchanged clock, replacement, fresh click, ABA and nested gadget dispatch.");
    return true;
}
