// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the production handlers with hidden Win32 controls.
#include "../../../src/ownrdraw.cpp"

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

void Check_Combo(HWND parent, int id, int width, int y, int count)
{
    HWND combo = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST
        | CBS_HASSTRINGS | CBS_OWNERDRAWFIXED | WS_VSCROLL,
        100, y, width, 240, parent, reinterpret_cast<HMENU>(INT_PTR(id)), ProgramInstance, nullptr);
    Require(combo != nullptr, "create combo");
    OwnerDraw::SetUserData2(combo, 0);
    auto native = reinterpret_cast<WNDPROC>(SetWindowLongPtr(combo, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(OwnerDraw::DefaultHandler)));
    OwnerDraw::DialogProcs.add(combo, native);
    WNDPROC handler = OwnerDraw::ComboBoxHandler;
    OwnerDraw::SubclassProcs.add(combo, handler);
    SendMessage(combo, OD_SUBCLASSED, 0, 0);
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
    // Skirmish's player, faction, color, start position and team columns.
    for (const auto [id, width] : {std::pair{1291, 154}, {1697, 120}, {1698, 44}, {1699, 40}, {1901, 40}}) {
        for (int y : {60, 242}) {
            Check_Combo(parent, id, width, y, 3);
            Check_Combo(parent, id, width, y, 16);
        }
    }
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
    std::puts("PASS co-op briefing scroll and DX11 bounds, multiplayer save button drawing and help, briefing and hotkey scrolling, five skirmish columns, text/arrow toggles, open state, selection, scrolling, outside clicks, "
        "disabled controls, screen-switch capture loss, replacement capture, scrollbar handoff, cancellation, "
        "creation failure/retry and popup/owner destruction through the real modal dispatcher (20 hidden Win32 controls), "
        "and first-frame publication before the nested map-selection wait");
}
