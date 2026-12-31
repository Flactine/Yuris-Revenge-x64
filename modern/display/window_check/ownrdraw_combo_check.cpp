// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the production handlers with hidden Win32 controls.
#include "../../../src/ownrdraw.cpp"
#include "game/ui_tutorial_paint.h"
#include "game/ui_tutorial.h"
#include "../window_presentation.h"

#include <stdexcept>

extern bool g_PlayingNetGame;

namespace {
void Require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

unsigned changes;
HWND changedControl;
WORD changedId;
HWND firstFrameWindow;
unsigned firstFramePaints;
bool firstFrameReady;
LRESULT CALLBACK Parent(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (window == firstFrameWindow && message == WM_PAINT) {
        ++firstFramePaints;
        ValidateRect(window, nullptr);
        return 0;
    }
    if (message == WM_COMMAND && HIWORD(wparam) == CBN_SELCHANGE) {
        ++changes;
        changedControl = reinterpret_cast<HWND>(lparam);
        changedId = LOWORD(wparam);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

bool First_Frame_Callback()
{
    firstFrameReady = firstFramePaints != 0;
    return true;
}

void Check_First_Frame(HWND parent)
{
    // Native exposure of an off-screen child is not a substitute for drawing
    // the shared game frame before entering a nested map-selection wait.
    firstFrameWindow = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        "ComboCheckParent", "", WS_POPUP, -32000, -32000, 32, 32,
        parent, nullptr, ProgramInstance, nullptr);
    Require(firstFrameWindow != nullptr, "create off-screen dialog");
    OwnerDraw::SetUserData2(firstFrameWindow, 0);
    g_Dialogs[0] = {firstFrameWindow, 107};
    g_DialogCount = 1;
    ++_dialog_count;
    const bool previousNet = g_PlayingNetGame;
    g_PlayingNetGame = true;
    KeyboardClass keyboard;
    Keyboard = &keyboard;
    WS_Wait_Dialog(firstFrameWindow, First_Frame_Callback, false, false, true);
    Keyboard = nullptr;
    g_PlayingNetGame = previousNet;
    Require(firstFrameReady && !IsWindow(firstFrameWindow),
        "nested map-selection wait must paint its first frame before its first callback");
    OwnerDraw::Dialogs.remove(firstFrameWindow);
    firstFrameWindow = nullptr;
}

void Commands(HWND parent)
{
    MSG posted{};
    while (PeekMessage(&posted, parent, WM_COMMAND, WM_COMMAND, PM_REMOVE)) DispatchMessage(&posted);
}

void Click(HWND combo, int x, int y, bool sends = true, UINT message = WM_LBUTTONDOWN)
{
    // A real mouse press goes to the capture owner even over the combo.
    HWND target = GetCapture();
    if (target && target == Find_Data(combo)->ComboBox.dropdown) {
        POINT point{x, y};
        MapWindowPoints(combo, target, &point, 1);
        SendMessage(target, message, MK_LBUTTON, MAKELPARAM(point.x, point.y));
        SendMessage(target, WM_LBUTTONUP, 0, MAKELPARAM(point.x, point.y));
        return;
    }
    SendMessage(combo, message, MK_LBUTTON, MAKELPARAM(x, y));
    SendMessage(combo, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    MSG posted{};
    const bool queued = PeekMessage(&posted, combo, CB_SHOWDROPDOWN, CB_SHOWDROPDOWN, PM_REMOVE);
    if (queued != sends) {
        RECT client{}; GetClientRect(combo, &client);
        std::fprintf(stderr, "click id=%d (%d,%d) queued=%d expected=%d style=%08lx client=%ldx%ld handler=%p data=%p\n",
            GetDlgCtrlID(combo), x, y, queued, sends, GetWindowLong(combo, GWL_STYLE), client.right, client.bottom,
            reinterpret_cast<void*>(GetWindowLongPtr(combo, GWLP_WNDPROC)), Find_Data(combo));
    }
    Require(queued == sends, "only valid enabled clicks post a toggle");
    if (queued) DispatchMessage(&posted);
}

HWND Open_Drop(HWND combo)
{
    Require(SendMessage(combo, CB_GETDROPPEDSTATE, 0, 0) == FALSE, "initially closed");
    Click(combo, 1, 1);
    HWND drop = Find_Data(combo)->ComboBox.dropdown;
    RECT bounds{};
    Require(IsWindow(drop) && GetClientRect(drop, &bounds) && !IsRectEmpty(&bounds), "create visible rows");
    Require(SendMessage(combo, CB_GETDROPPEDSTATE, 0, 0) == TRUE, "report custom open state");
    Require(OwnerDraw::ComboDropActiveDropHwnd == drop
        && OwnerDraw::ComboDropActiveParentHwnd == GetParent(combo), "publish dropdown occlusion");
    Require(SendMessage(drop, 0x4ea, 0, 0) == reinterpret_cast<LRESULT>(combo), "dropdown master");
    Require(GetCapture() == drop, "dropdown captures input");
    return drop;
}

void Closed(HWND combo, HWND drop, HWND scrollbar)
{
    Require(!IsWindow(drop) && !Find_Data(drop), "retire dropdown and its record");
    Require(!scrollbar || (!IsWindow(scrollbar) && !Find_Data(scrollbar)), "retire sibling scrollbar");
    if (OwnerDraw::ComboDropActiveDropHwnd || OwnerDraw::ComboDropActiveParentHwnd || DAT_00AC48D0 || GetCapture() == drop)
        std::fprintf(stderr, "close id=%d drop=%p scroll=%p active=%p parent=%p master=%p capture=%p\n",
            GetDlgCtrlID(combo), drop, scrollbar, OwnerDraw::ComboDropActiveDropHwnd,
            OwnerDraw::ComboDropActiveParentHwnd, DAT_00AC48D0, GetCapture());
    Require(!OwnerDraw::ComboDropActiveDropHwnd && !OwnerDraw::ComboDropActiveParentHwnd
        && !DAT_00AC48D0 && GetCapture() != drop, "clear capture and popup references");
    Require(SendMessage(combo, CB_GETDROPPEDSTATE, 0, 0) == FALSE, "report custom closed state");
}

HWND Make_Combo(HWND parent, int id, int width, int y, int height, DWORD extraStyle)
{
    HWND combo = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST
        | CBS_HASSTRINGS | CBS_OWNERDRAWFIXED | extraStyle,
        100, y, width, height, parent, reinterpret_cast<HMENU>(INT_PTR(id)), ProgramInstance, nullptr);
    Require(combo != nullptr, "create combo");
    OwnerDraw::SetUserData2(combo, 0);
    auto native = reinterpret_cast<WNDPROC>(SetWindowLongPtr(combo, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(OwnerDraw::DefaultHandler)));
    OwnerDraw::DialogProcs.add(combo, native);
    WNDPROC handler = OwnerDraw::ComboBoxHandler;
    OwnerDraw::SubclassProcs.add(combo, handler);
    SendMessage(combo, OD_SUBCLASSED, 0, 0);
    return combo;
}

void Check_AI_Slots(HWND parent)
{
    // Desktop coordinates can exceed the entire logical 800x600 lobby.
    // A dropdown anchored at y=80 used to get just 30 pixels at this offset.
    const int levels[] = {-1, 2, 1, 0};
    const wchar_t* labels[] = {L"None", L"Easy", L"Medium", L"Hard"};
    for (int offset : {490, 760, -160}) {
        Require(SetWindowPos(parent, nullptr, 137, offset, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE),
            "move hidden skirmish window");
        int y = 80;
        for (int id : {1291, 1294, 1302, 1306, 1307, 1308, 1309}) {
            const bool nearBottom = offset == 760 && id == 1309;
            HWND combo = Make_Combo(parent, id, 154, nearBottom ? 550 : y, 120, 0);
            for (int i = 0; i < 4; ++i) {
                Require(SendMessage(combo, 0x4c2, 0, reinterpret_cast<LPARAM>(labels[i])) == i, "add AI option");
                SendMessage(combo, CB_SETITEMDATA, i, levels[i]);
            }
            SendMessage(combo, CB_SETCURSEL, 0, 0);
            const int row = int(SendMessage(combo, CB_GETITEMHEIGHT, 0, 0));
            for (int i : {1, 2, 3, 0}) {
                HWND drop = Open_Drop(combo);
                RECT popup{};
                GetClientRect(drop, &popup);
                Require(row > 0 && popup.bottom == 4 * row, "all four AI choices must be visible");
                RECT field{};
                GetWindowRect(combo, &field);
                GetWindowRect(drop, &popup);
                YR::Tutorial::Target option{YR::Tutorial::Kind::Dialog,0,id,i};
                auto item=YR::Tutorial::Locate(parent,parent,option,OwnerDraw::Active_Combo_Popup);
                POINT at{popup.left,popup.top+i*row};
                ScreenToClient(parent,&at);
                Require(item.sampled && item.enabled && item.rect.x==at.x && item.rect.y==at.y &&
                    item.rect.h==row && item.rect.w>0, "tutorial follows the custom popup in both directions");
                Require(popup.left == field.left && (nearBottom ? popup.bottom == field.top - 1 :
                    popup.top == field.bottom + 1), "anchor popup to the side with room");
                const auto point = MAKELPARAM(1, i * row + row / 2);
                SendMessage(drop, WM_MOUSEMOVE, 0, point);
                SendMessage(drop, WM_LBUTTONDOWN, MK_LBUTTON, point);
                Commands(parent);
                Require(SendMessage(combo, CB_GETCURSEL, 0, 0) == i &&
                    SendMessage(combo, CB_GETITEMDATA, i, 0) == levels[i], "select the requested AI level");
                item=YR::Tutorial::Locate(parent,parent,option,OwnerDraw::Active_Combo_Popup);
                Require(!item.rect && item.sampled && item.value==i,"selection survives popup close");
            }
            DestroyWindow(combo);
            y += 26;
        }
    }
    SetWindowPos(parent, nullptr, 137, 91, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Check_Combo(HWND parent, int id, int width, int y, int count)
{
    HWND combo = Make_Combo(parent, id, width, y, 240, WS_VSCROLL);
    for (int i = 0; i < count; ++i) {
        Require(SendMessage(combo, 0x4c2, 0, reinterpret_cast<LPARAM>(L"Choice")) == i, "populate combo");
        SendMessage(combo, CB_SETITEMDATA, i, (1ll << 40) + i);
    }
    SendMessage(combo, CB_SETCURSEL, 0, 0);
    if (id == 1291 && y == 60 && count == 3) {
        WNDCLASSA dropClass{};
        Require(GetClassInfoA(ProgramInstance, "ComboDropWin", &dropClass)
            && UnregisterClassA("ComboDropWin", ProgramInstance), "force popup creation failure");
        const auto cached = OwnerDraw::CachedSurfaceCount;
        Require(!SendMessage(combo, CB_SHOWDROPDOWN, TRUE, 0)
            && !Find_Data(combo)->ComboBox.dropdown && !Find_Data(nullptr)
            && !OwnerDraw::ComboDropActiveDropHwnd && OwnerDraw::CachedSurfaceCount == cached,
            "failed creation leaves no window, null record or backing image");
        Require(RegisterClassA(&dropClass) != 0, "restore popup class for retry");
    }
    if (count > 4) SendMessage(combo, 0x4de, 0, 4);
    RECT client{};
    GetClientRect(combo, &client);
    const auto scroll = [](HWND drop) {
        HWND result = Find_Data(drop)->attachedWindow;
        return reinterpret_cast<UINT_PTR>(result) > 1 ? result : nullptr;
    };

    Click(combo, -1, 1, false);
    Click(combo, 1, -1, false);
    Click(combo, client.right, 1, false);
    EnableWindow(combo, FALSE);
    Click(combo, 1, 1, false);
    EnableWindow(combo, TRUE);

    // Both ends of a field toggle the same custom state.
    HWND drop = Open_Drop(combo), scrollbar = scroll(drop);
    Require((count > 4) == !!scrollbar, "only long lists create a scrollbar");
    Click(combo, client.right - 1, 1);
    Closed(combo, drop, scrollbar);
    Click(combo, client.right - 1, 1, true, WM_LBUTTONDBLCLK);
    drop = Find_Data(combo)->ComboBox.dropdown;
    Require(IsWindow(drop) && SendMessage(combo, CB_GETDROPPEDSTATE, 0, 0), "arrow double click opens");
    scrollbar = scroll(drop);
    Click(combo, 1, 1);
    Closed(combo, drop, scrollbar);

    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    const int height = int(SendMessage(combo, CB_GETITEMHEIGHT, 0, 0));
    if (scrollbar) SendMessage(drop, LB_SETTOPINDEX, count, 0);
    const int selected = int(SendMessage(drop, LB_GETTOPINDEX, 0, 0)) + 1;
    Commands(parent);
    const auto before = changes;
    SendMessage(drop, WM_MOUSEMOVE, 0, MAKELPARAM(1, height + 1));
    SendMessage(drop, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, height + 1));
    Require(SendMessage(combo, CB_GETCURSEL, 0, 0) == selected, "choose hovered row");
    Require(SendMessage(combo, CB_GETITEMDATA, selected, 0) == (1ll << 40) + selected, "preserve item data");
    Commands(parent);
    Require(changes == before + 1 && changedControl == combo && changedId == id, "notify correct parent control");
    Closed(combo, drop, scrollbar);

    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    SendMessage(drop, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(-1, -1));
    Closed(combo, drop, scrollbar);
    Require(SendMessage(combo, CB_GETCURSEL, 0, 0) == selected && changes == before + 1,
        "outside click preserves selection and sends no notification");

    // Alt+Tab and recording overlays can take capture before returning to
    // the game. The real parent dispatcher must stop blocking its siblings.
    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    if (scrollbar) {
        SetCapture(scrollbar);
        Require(IsWindow(drop) && Find_Data(combo)->ComboBox.dropdown == drop,
            "transferring capture to the dropdown scrollbar keeps the list open");
        SendMessage(scrollbar, WM_LBUTTONUP, 0, MAKELPARAM(1, 1));
        Require(IsWindow(drop) && GetCapture() == drop,
            "scrollbar release returns capture without cancelling the dropdown");
    }
    SendMessage(drop, WM_TIMER, 0, 0);
    Require(IsWindow(drop) && GetCapture() == drop, "a stale timer does not release or reclaim capture");
    ReleaseCapture();
    Require(!IsWindow(drop), "capture loss must close the modal dropdown before returning from a screen switch");
    Closed(combo, drop, scrollbar);

    HWND overlay = CreateWindowExA(0, "STATIC", "", WS_CHILD, 0, 0, 10, 10,
        parent, nullptr, ProgramInstance, nullptr);
    Require(overlay != nullptr, "create a replacement capture owner");
    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    if (scrollbar) SetCapture(scrollbar);
    SetCapture(overlay);
    Closed(combo, drop, scrollbar);
    Require(GetCapture() == overlay, "closing a displaced dropdown preserves the new capture owner");
    ReleaseCapture();
    DestroyWindow(overlay);

    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    if (scrollbar) SetCapture(scrollbar);
    SendMessage(drop, WM_CANCELMODE, 0, 0);
    Closed(combo, drop, scrollbar);
    Require(SendMessage(combo, CB_GETCURSEL, 0, 0) == selected && changes == before + 1,
        "screen-switch cancellation does not select a row or notify the parent");

    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    const auto cached = OwnerDraw::CachedSurfaceCount;
    Find_Data(drop)->cachedSurface = new BSurface(1, 1, 2);
    ++OwnerDraw::CachedSurfaceCount;
    DestroyWindow(drop);
    Closed(combo, drop, scrollbar);
    Require(OwnerDraw::CachedSurfaceCount == cached, "free cached dropdown background on direct destruction");
    drop = Open_Drop(combo);
    scrollbar = scroll(drop);
    DestroyWindow(combo);
    Require(!IsWindow(drop) && !IsWindow(scrollbar) && !Find_Data(combo) && !Find_Data(drop)
        && !DAT_00AC48D0, "destroy open owner without stale popup");
}

void Check_Reading(HWND parent, int dialog, int id)
{
    FUN_0060D2C0(parent, dialog);
    HWND label = CreateWindowExA(WS_EX_TRANSPARENT, "Static", "", WS_CHILD | WS_VISIBLE,
        32, 40, 180, 115, parent, reinterpret_cast<HMENU>(INT_PTR(id)), ProgramInstance, nullptr);
    Require(label && OwnerDraw::InitializeCtrl(label, 0), "subclass reading label");
    if (id == YR::Spawn::CoopBriefingLabel) {
        YR::Display::PauseControls area{};
        Require(YR::Display::Pause_Control_Area(parent, dialog, area) && area.left <= 32 &&
            area.top <= 40 && area.right >= 212 && area.bottom >= 155, "DX11 reserves co-op text and scrollbar");
    }
    auto* data = Find_Data(label);
    Require(data && data->Font, "reading font");
    data->Static.textColor = RGB(255,255,255);
    AlternateSurface->Fill_Rect(AlternateSurface->Get_Rect(), 0);
    // The hidden parent has no dialog opening animation. Dispatch paint
    // directly, leaving text updates, wheel routing and arrows on Win32.
    auto paint = [&] { OwnerDraw::StaticHandler(label, WM_PAINT, 0, 0); };
    auto set = [&](const wchar_t* text) {
        SendMessage(label, WM_USER + 178, 0, reinterpret_cast<LPARAM>(text));
        paint();
    };
    set(L"X");
    Require(!data->attachedWindow && !data->scrollBarWidth, "short text keeps the full width");
    std::wstring text(1300, L'\u4e2d');
    text += L"\r\n\r\nX";
    set(text.c_str());
    HWND bar = data->attachedWindow;
    Require(bar && IsWindow(bar) && Find_Data(bar)->ownerWindow == label, "attach reading scrollbar");
    Require(data->Static.overflow > 100 && data->scrollBarWidth > 18, "remeasure wrapped text");
    const int columns = (180 - data->scrollBarWidth) / 9;
    Require(AlternateSurface->Get_Pixel({32 + (columns - 1) * 9, 40}) != 0,
        "paint every character that fits before a wordless line break");
    POINT point{3, 5};
    ClientToScreen(label, &point);
    Require(!OwnerDraw::Scroll_Reading_Text(parent, {point.x-10, point.y}, -120), "ignore wheel outside text");
    Require(OwnerDraw::Scroll_Reading_Text(parent, point, -60) && !data->Static.offset,
        "accumulate partial wheel ticks");
    MSG wheel{parent, WM_MOUSEWHEEL, MAKEWPARAM(0, -60), MAKELPARAM(point.x, point.y)};
    Require(!YR::Display::Route_Game_Dialog_Mouse(wheel) && data->Static.offset == 48,
        "route wheel addressed to a different window and scroll three lines per tick");
    Require(SendMessage(bar, SBM_GETPOS, 0, 0) == 3, "wheel synchronizes native thumb");
    SendMessage(bar, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 6));
    SendMessage(bar, WM_LBUTTONUP, 0, MAKELPARAM(8, 6));
    Require(data->Static.offset == 32, "arrow moves one line");
    OwnerDraw::Scroll_Reading_Text(parent, point, -12000);
    Require(data->Static.offset == data->Static.overflow, "bottom clamps at the last pixel");
    paint();
    Require(AlternateSurface->Get_Pixel({32, 40 + 115 - 16}) != 0, "last line actually painted");
    Require(AlternateSurface->Get_Pixel({32, 39}) == 0 && AlternateSurface->Get_Pixel({32, 155}) == 0,
        "no pixels outside the label");
    set(text.c_str());
    Require(data->attachedWindow == bar && !data->Static.offset && !SendMessage(bar, SBM_GETPOS, 0, 0),
        "a new command resets scroll even with identical text");
    set(L"X");
    Require(!data->attachedWindow && !IsWindow(bar) && !Find_Data(bar), "retire bar for short text");
    set(text.c_str());
    bar = data->attachedWindow;
    DestroyWindow(label);
    Require(bar && !IsWindow(bar) && !Find_Data(bar), "retire reading scrollbar with label");
    Require(!AlternateSurface->Get_Pixel({32, 155}), "partial line does not bleed below the text box");
}

void Check_Reading_Controls(HWND parent)
{
    BitText text;
    BitText::Instance = &text;
    // One bitmapped symbol, independent of installed fonts or the game MIX.
    auto symbols = std::make_unique<unsigned short[]>(65536);
    symbols['X'] = symbols[L'\u4e2d'] = 1;
    char bitmap[9] = {8, -1, -1, -1, -1, -1, -1, -1, -1};
    BitFont::InternalData glyphs{8, 1, 8, 16, 1, 9, symbols.get(), bitmap, 1};
    auto* font = BitFont::Instance;
    struct RestoreData {
        BitFont* font;
        BitFont::InternalData* original;
        ~RestoreData() { font->InternalPTR = original; }
    } restore{font, font->InternalPTR};
    font->InternalPTR = &glyphs;
    font->field_1C = 16;
    font->field_18 = 1;
    BSurface target(800, 600, 2);
    AlternateSurface = &target;
    HWND oldDialog = g_TopWindow;
    const bool wasFocused = GameInFocus;
    GameInFocus = true;
    g_TopWindow = parent;
    constexpr auto compactArea = YR::Spawn::BriefingArea(640, 480, 168, {0, 0, 480, 430});
    static_assert(compactArea.left > 0 && compactArea.right < 472 && compactArea.top > 0 && compactArea.bottom < 448);
    Check_Reading(parent, IDD_OPT_CTRL_SP, YR::Spawn::CoopBriefingLabel);
    Check_Reading(parent, IDD_OPT_CTRL_MP, YR::Spawn::CoopBriefingLabel);
    Check_Reading(parent, 268, 1767);
    Check_Reading(parent, IDD_OPT_KEYBOARD, IDC_KEY_DESCRIPTION);
    g_TopWindow = oldDialog;
    GameInFocus = wasFocused;
    FUN_0060D2C0(parent, 0);
    AlternateSurface = nullptr;
    BitText::Instance = nullptr;
}

void Check_Tutorial_Routing(HWND parent,HWND slider)
{
    using namespace WindowPresentation;
    using namespace YR::Tutorial;
    wchar_t folder[MAX_PATH]{}, path[MAX_PATH]{};
    const auto length=GetTempPathW(MAX_PATH,folder);
    Require(length>0 && length<MAX_PATH && GetTempFileNameW(folder,L"yrt",0,path)!=0,"temporary lesson");
    constexpr char lesson[]="[UITutorial]\r\nEnabled=yes\r\nAutoStart=yes\r\n"
        "[Step1]\r\nTarget=Dialog.3003.1322.Thumb\r\nText=Drag\r\nAdvance=Change\r\n"
        "[Step2]\r\nTarget=Screen\r\nArea=430,460,140,80\r\nText=Center\r\nAdvance=Click\r\n"
        "[Step3]\r\nTarget=Screen\r\nText=Done\r\n";
    HANDLE f=CreateFileW(path,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    DWORD written{};
    const bool saved=f!=INVALID_HANDLE_VALUE && WriteFile(f,lesson,sizeof(lesson)-1,&written,nullptr);
    if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);
    if(saved)YR::Tutorial::Initialize(path);
    DeleteFileW(path);
    Require(saved && written==sizeof(lesson)-1 && route && YR::Display::prepareTutorial,"attach tutorial callbacks");

    const auto oldWindow=g_TopWindow;
    const auto oldId=g_TopWindowID;
    const bool focus=GameInFocus;
    GameInFocus=true;g_TopWindow=parent;g_TopWindowID=3003;
    constexpr SIZE size{640,360};
    Require(GameWindow.Attach(parent,size,
        [](void*,HWND,SIZE,const FrameSource&,FrameIntent)->SIZE{return {};},nullptr),"attach hidden scaled window");
    GameWindow.Allow_Upscale(parent,true);
    const auto viewport=Fit_Viewport({800,600},size,true);
    Require(viewport.top>0,"expect letterboxing on 800x600");
    auto paint=[&]{return YR::Display::prepareTutorial(parent,size,false,false);};
    auto input=[&](UINT message,POINT p,WPARAM key=0){
        MSG msg{};msg.hwnd=parent;msg.message=message;msg.wParam=key;msg.pt=p;
        ClientToScreen(parent,&msg.pt);
        return Intercept(msg);
    };
    Require(paint().mask && Wants(Kind::Dialog) && !input(WM_KEYDOWN,{},VK_ESCAPE),"dialog target leaves Esc alone");
    Find_Data(slider)->TrackBar.value=2;
    Require(paint().mask && Wants(Kind::Screen),"owner-drawn change observed by production adapter");
    const POINT center{400,300};
    Require(!input(WM_LBUTTONDOWN,center) && !input(WM_LBUTTONUP,center),"target receives its real click");
    const auto hud=paint();
    Require(hud.mask && !input(WM_LBUTTONDOWN,{310,5}) && !input(WM_LBUTTONUP,{310,5}),"letterbox ignores clicks");
    auto card=hud.layers[YR::Display::BattleHud::TutorialSlot].bounds;
    POINT button{LONG(viewport.left+MulDiv(card.right-45,viewport.right-viewport.left,size.cx)),
        LONG(viewport.top+MulDiv(card.bottom-22,viewport.bottom-viewport.top,size.cy))};
    Require(input(WM_LBUTTONDOWN,button) && input(WM_LBUTTONUP,button) && !paint().mask,
        "scaled next button eats both events and ends the lesson");
    Require(!input(WM_LBUTTONDOWN,button),"no ghost input after closing tutorial");
    GameWindow.Detach(parent);
    g_TopWindow=oldWindow;g_TopWindowID=oldId;GameInFocus=focus;
    YR::Tutorial::Initialize(nullptr);
    Require(!route && !YR::Display::prepareTutorial,"absent configuration unhooks the lesson");
}

void Check_Menu_Pointer_And_Grip(HWND parent)
{
    const auto previous=::SetCursor(nullptr);
    SendMessage(parent,WM_SETCURSOR,reinterpret_cast<WPARAM>(parent),MAKELPARAM(HTCLIENT,WM_MOUSEMOVE));
    Require(::GetCursor()!=nullptr, "menu must restore a missing cursor without window re-entry");
    const auto cross=LoadCursor(nullptr,IDC_CROSS);
    ::SetCursor(cross);
    SendMessage(parent,WM_SETCURSOR,reinterpret_cast<WPARAM>(parent),MAKELPARAM(HTCLIENT,WM_MOUSEMOVE));
    Require(::GetCursor()==cross, "menu must preserve a control-specific cursor");
    ::SetCursor(previous);

    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES};
    Require(InitCommonControlsEx(&init)!=FALSE,"register slider");
    HWND track=CreateWindowExA(0,TRACKBAR_CLASSA,"",WS_CHILD|WS_VISIBLE,20,20,190,20,parent,
        reinterpret_cast<HMENU>(1322),ProgramInstance,nullptr);
    Require(track!=nullptr,"create slider");
    OwnerDraw::SetUserData2(track,0);
    auto native=reinterpret_cast<WNDPROC>(SetWindowLongPtr(track,GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(OwnerDraw::DefaultHandler)));
    OwnerDraw::DialogProcs.add(track,native);
    WNDPROC handler=OwnerDraw::TrackBarHandler;
    OwnerDraw::SubclassProcs.add(track,handler);
    auto* data=Find_Data(track);
    Require(data!=nullptr,"slider state");
    data->TrackBar.range=6;data->TrackBar.minimum=0;data->TrackBar.step=1;data->TrackBar.dragging=0;
    YR::Tutorial::Target thumb{YR::Tutorial::Kind::Dialog,0,1322,-1,true};
    for(bool numbers:{false,true})for(int value:{0,3,6}){
        data->TrackBar.value=value;data->TrackBar.showNumbers=numbers;
        const auto item=YR::Tutorial::Locate(parent,parent,thumb);
        const YR::Display::TrackBarLayout layout(190,numbers);
        Require(item.sampled && item.value==value && item.rect.x==21+layout.ThumbOffset(value,6) &&
            item.rect.w==layout.GripWidth && item.rect.h==20,"tutorial tracks the game grip");
    }
    Check_Tutorial_Routing(parent,track);
    DestroyWindow(track);
}

void Check()
{
    ProgramInstance = GetModuleHandle(nullptr);
    BitFont font("combo-check-missing.fnt");
    font.field_1C = 16;
    BitFont::Instance = &font;
    OwnerDraw::Initialize();
    // The hidden fixture never paints or loads interface art.
    PCXInitialized = 1;
    RulesClass rules;
    Rule = &rules;
    UI::RegisterComboDropAndNewEditClasses();
    WNDCLASSA klass{};
    klass.lpfnWndProc = Parent;
    klass.hInstance = ProgramInstance;
    klass.lpszClassName = "ComboCheckParent";
    Require(RegisterClassA(&klass) != 0, "register parent");
    HWND parent = CreateWindowExA(WS_EX_NOACTIVATE, klass.lpszClassName, "", WS_POPUP,
        137, 91, 800, 600, nullptr, nullptr, ProgramInstance, nullptr);
    Require(parent != nullptr, "create hidden parent");
    MainWindow = parent;
    OwnerDraw::SetUserData2(parent, 0);
    auto native = reinterpret_cast<WNDPROC>(SetWindowLongPtr(parent, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(OwnerDraw::DefaultHandler)));
    OwnerDraw::DialogProcs.add(parent, native);
    WNDPROC dispatcher = OwnerDraw::SysListViewHandler;
    OwnerDraw::SubclassProcs.add(parent, dispatcher);
    Check_Menu_Pointer_And_Grip(parent);
    // Skirmish's player, faction, color, start position and team columns.
    for (const auto [id, width] : {std::pair{1291, 154}, {1697, 120}, {1698, 44}, {1699, 40}, {1901, 40}}) {
        for (int y : {60, 242}) {
            Check_Combo(parent, id, width, y, 3);
            Check_Combo(parent, id, width, y, 16);
        }
    }
    Check_AI_Slots(parent);
    Check_Reading_Controls(parent);
    const int previous = FUN_0060D320(parent);
    FUN_0060D2C0(parent, IDD_OPT_CTRL_MP);
    HWND save = CreateWindowExA(0, "BUTTON", "", WS_CHILD | BS_OWNERDRAW, 0, 0, 108, 23,
        parent, reinterpret_cast<HMENU>(IDC_SAVE_GAME), ProgramInstance, nullptr);
    Require(save && FUN_00608CD0(parent, save), "multiplayer save uses pause button drawing");
    const auto* help = OwnerDraw::GetTooltipStringLabel(parent, save);
    Require(help && !std::strcmp(help, "STT:IGSingleOptButtonSave"), "multiplayer save help label");
    DestroyWindow(save);
    FUN_0060D2C0(parent, previous);
    BitFont::Instance = &font;
    Check_First_Frame(parent);
    DestroyWindow(parent);
    OwnerDraw::Dialogs.remove(parent);
    MainWindow = nullptr;
    BitFont::Instance = nullptr;
    Rule = nullptr;
}
}

int main()
{
    try { Check(); }
    catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL %s\n", error.what());
        return 1;
    }
    std::puts("PASS menu cursor, grip and custom drop targets, scaled tutorial routing, co-op briefing scroll and DX11 bounds, multiplayer save button drawing and help, briefing and hotkey scrolling, seven AI slots at three desktop offsets, five skirmish columns, text/arrow toggles, open state, selection, scrolling, outside clicks, "
        "disabled controls, screen-switch capture loss, replacement capture, scrollbar handoff, cancellation, "
        "creation failure/retry and popup/owner destruction through the real modal dispatcher (hidden Win32 controls), "
        "and first-frame publication before the nested map-selection wait");
}
