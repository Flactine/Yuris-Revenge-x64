// SPDX-License-Identifier: GPL-3.0-or-later
#include "window_data.h"
#include "unicode_text.h"

#include <cstdio>
#include <stdexcept>

namespace {

constexpr UINT testMessage = WM_APP + 1;
constexpr LRESULT resultFromOriginal = 41;
WNDPROC savedProc = nullptr;

void Require(bool condition, const char* text)
{
    if (!condition) throw std::runtime_error(text);
}

LRESULT CALLBACK Original_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == testMessage)
        return WindowData::Read_Pointer<int*>(window, GWLP_USERDATA) == reinterpret_cast<int*>(lparam)
            ? resultFromOriginal : -1;
    return DefWindowProc(window, message, wparam, lparam);
}

LRESULT CALLBACK Subclass_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == testMessage)
        return CallWindowProc(savedProc, window, message, wparam, lparam) + 1;
    return CallWindowProc(savedProc, window, message, wparam, lparam);
}

LRESULT CALLBACK Other_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return CallWindowProc(Subclass_Proc, window, message, wparam, lparam);
}

class Window {
public:
    Window(DWORD style, HWND parent, HINSTANCE instance)
        : handle(CreateWindowEx(0, TEXT("YRWindowDataCheck"), nullptr, style, 0, 0, 20, 20,
                                parent, nullptr, instance, nullptr))
    {
        Require(handle != nullptr, "create the hidden test window");
    }

    ~Window() { DestroyWindow(handle); }

    HWND handle;
};

class Test_Pointer {
public:
    Test_Pointer()
    {
#ifdef _WIN64
        for (UINT_PTR high = 2; high < 8 && !address; ++high) {
            address = static_cast<int*>(VirtualAlloc(reinterpret_cast<void*>(high << 32),
                sizeof(int), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        }
#else
        address = static_cast<int*>(VirtualAlloc(nullptr, sizeof(int), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
#endif
        Require(address != nullptr, "allocate the window's user-data marker");
    }

    ~Test_Pointer() { VirtualFree(address, 0, MEM_RELEASE); }

    int* address = nullptr;
};

#if defined(_WIN64)
HANDLE WINAPI Denied(LPCWSTR, DWORD, DWORD, DWORD, LPCREATEFILE2_EXTENDED_PARAMETERS)
{
    SetLastError(ERROR_ACCESS_DENIED);
    return INVALID_HANDLE_VALUE;
}

void Check_File_API()
{
    using namespace YR::Win;
    wchar_t dir[MAX_PATH]{}, path[MAX_PATH]{};
    Require(GetTempPathW(MAX_PATH,dir) && GetTempFileNameW(dir,L"yrf",0,path), "file fixture");
    const auto name=YR::Unicode::Utf8(path);
    Require(DeleteFileW(path)!=FALSE,"remove empty fixture");
    Require(OpenWith(Denied,path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)
        ==INVALID_HANDLE_VALUE && GetLastError()==ERROR_ACCESS_DENIED,"preserve errors without retry");
    for (auto api : {Open2{},FileApi()}) {
        const auto open=[&](DWORD access,DWORD share,DWORD creation,DWORD flags) {
            return OpenWith(api,path,access,share,nullptr,creation,flags,nullptr);
        };
        auto file=open(GENERIC_WRITE,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL);
        Require(file!=INVALID_HANDLE_VALUE,"create file");
        DWORD size{};
        Require(WriteFile(file,"abc",3,&size,nullptr) && size==3,"write file");
        Require(open(GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL)==INVALID_HANDLE_VALUE
            && GetLastError()==ERROR_SHARING_VIOLATION,"preserve share mode");
        CloseHandle(file);
        Require(open(GENERIC_WRITE,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL)==INVALID_HANDLE_VALUE
            && GetLastError()==ERROR_FILE_EXISTS,"do not overwrite");
        file=YR::Unicode::Open(name.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        Require(file!=INVALID_HANDLE_VALUE && GetFileSize(file,nullptr)==3,"read raw game file");
        CloseHandle(file);
        file=open(GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN);
        Require(file!=INVALID_HANDLE_VALUE,"read replay file");
        CloseHandle(file);
        Require(DeleteFileW(path)!=FALSE,"remove file");
        file=open(GENERIC_READ|GENERIC_WRITE|DELETE,0,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE);
        Require(file!=INVALID_HANDLE_VALUE && CloseHandle(file) && GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES,
            "delete keyframe on close");
        file=OpenWith(api,dir,FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        Require(file!=INVALID_HANDLE_VALUE,"directory handle");
        CloseHandle(file);
    }
}

void Check_Pixel_Size(HINSTANCE instance, DWORD style)
{
    Window window(style, nullptr, instance);
    const HWND hwnd = window.handle;
    Require(AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(hwnd),
        DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2), "embed the same per-monitor manifest as the game");

    RECT expectedLegacy{0,0,973,621}, actualLegacy=expectedLegacy;
    const WindowData::DpiApi legacy{};
    Require(AdjustWindowRectEx(&expectedLegacy,GetWindowLongW(hwnd,GWL_STYLE),FALSE,
        GetWindowLongW(hwnd,GWL_EXSTYLE)) &&
        legacy.Adjust(hwnd,legacy.Dpi(hwnd),actualLegacy) && EqualRect(&actualLegacy,&expectedLegacy),
        "use system metrics if per-monitor exports are unavailable");
    const SIZE sizes[] = {{800, 600}, {1920, 1080}, {973, 621}};
    for (const SIZE size : sizes) {
        RECT outer{0, 0, size.cx, size.cy};
        const auto flags = GetWindowLongW(hwnd, GWL_STYLE);
        const auto extended = GetWindowLongW(hwnd, GWL_EXSTYLE);
        Require(AdjustWindowRectExForDpi(&outer, flags, FALSE, extended, GetDpiForWindow(hwnd)),
            "compute pending size including current decorations");
        const SIZE pending{outer.right - outer.left, outer.bottom - outer.top};

        // Exercise a pending resize independent of the current window size.
        const UINT scales[] = {96, 120, 144, 192};
        for (const UINT dpi : scales) {
            SIZE scaled = pending;
            RECT expected{0, 0, size.cx, size.cy};
            Require(AdjustWindowRectExForDpi(&expected, flags, FALSE, extended, dpi)
                && WindowData::Scale_Window_Frame(hwnd, dpi, scaled)
                && scaled.cx == expected.right - expected.left && scaled.cy == expected.bottom - expected.top,
                "DPI changes preserve the pending game area, including manual resizes");
        }

        // A small desktop may cap a framed 1080p window at its maximum track size.
        if (pending.cx > GetSystemMetrics(SM_CXMAXTRACK) || pending.cy > GetSystemMetrics(SM_CYMAXTRACK))
            continue;
        RECT client{};
        Require(WindowData::Resize_Centered(hwnd, size.cx, size.cy)
            && GetClientRect(hwnd, &client) && client.right == size.cx && client.bottom == size.cy,
            "the requested client size is in physical pixels");

        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        RECT frame{};
        Require(GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)
            && GetWindowRect(hwnd, &frame), "read centered window bounds");
        const RECT work = monitor.rcWork;
        const LONG dx = work.right - work.left - (frame.right - frame.left);
        const LONG dy = work.bottom - work.top - (frame.bottom - frame.top);
        Require(frame.left == work.left + (dx > 0 ? dx / 2 : 0)
            && frame.top == work.top + (dy > 0 ? dy / 2 : 0),
            "center the full frame after every size change, including menu to match");
    }
}
#endif

void Check_Windows(HINSTANCE instance)
{
    Test_Pointer marker;
    Window parent(WS_POPUP, nullptr, instance);
    Window child(WS_CHILD, parent.handle, instance);
    Window owned(WS_POPUP, parent.handle, instance);
    Require(WindowData::Read_Pointer<HWND>(child.handle, GWLP_HWNDPARENT) == parent.handle,
        "read the parent of a child window");
    Require(WindowData::Read_Pointer<HWND>(owned.handle, GWLP_HWNDPARENT) == parent.handle,
        "read the owner of a popup window");

    WindowData::Write_Pointer(child.handle, GWLP_USERDATA, marker.address);
    Require(WindowData::Read_Pointer<int*>(child.handle, GWLP_USERDATA) == marker.address,
        "round-trip all bits of a window user pointer");
    const auto value = reinterpret_cast<LPARAM>(marker.address);
    savedProc = reinterpret_cast<WNDPROC>(WindowData::Write_Pointer(child.handle, GWLP_WNDPROC, Subclass_Proc));
    Require(savedProc == Original_Proc && SendMessage(child.handle, testMessage, 0, value) == resultFromOriginal + 1,
        "forward through the saved window procedure with full user data");

    Require(WindowData::Write_Pointer(child.handle, GWLP_WNDPROC, Other_Proc)
            == reinterpret_cast<LONG_PTR>(Subclass_Proc), "install another subclass");
    Require(!WindowData::Restore_Window_Proc(child.handle, Subclass_Proc, savedProc)
            && WindowData::Read_Pointer<WNDPROC>(child.handle, GWLP_WNDPROC) == Other_Proc
            && SendMessage(child.handle, testMessage, 0, value) == resultFromOriginal + 1,
        "preserve a later subclass and its ability to forward");
    Require(WindowData::Restore_Window_Proc(child.handle, Other_Proc, Subclass_Proc)
            && WindowData::Restore_Window_Proc(child.handle, Subclass_Proc, savedProc)
            && WindowData::Restore_Window_Proc(child.handle, Subclass_Proc, savedProc)
            && SendMessage(child.handle, testMessage, 0, value) == resultFromOriginal,
        "restore the original procedure and handle repeated cleanup");
    Require(SetWindowLongPtr(child.handle, GWLP_USERDATA, 0) == value
            && !WindowData::Read_Pointer<int*>(child.handle, GWLP_USERDATA),
        "clear the stored pointer before releasing it");
}

} // namespace

int main()
{
    WNDCLASS windowClass{};
    windowClass.hInstance = GetModuleHandle(nullptr);
    windowClass.lpfnWndProc = Original_Proc;
    windowClass.lpszClassName = TEXT("YRWindowDataCheck");
    try {
        Require(RegisterClass(&windowClass) != 0, "register the hidden test window class");
        Check_Windows(windowClass.hInstance);
#if defined(_WIN64)
        Check_File_API();
        Check_Pixel_Size(windowClass.hInstance, WS_SYSMENU | WS_CAPTION | WS_MINIMIZEBOX | WS_THICKFRAME | WS_CLIPCHILDREN);
        Check_Pixel_Size(windowClass.hInstance, WS_POPUP | WS_CLIPCHILDREN);
#endif
        Require(UnregisterClass(windowClass.lpszClassName, windowClass.hInstance) != 0,
            "destroy all test windows");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    std::puts("window data and subclass checks passed");
}
