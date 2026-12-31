// SPDX-License-Identifier: GPL-3.0-or-later
#include "exception_dialog.h"

#include <cwchar>
#include <objbase.h>
#include <shellapi.h>

namespace ExceptionReport::Fatal {
namespace {

// Use only system controls. The game window, its render device, fonts, CSF
// lookup and message loop may all be unavailable after an exception.
#pragma pack(push, 2)
struct Template {
    DLGTEMPLATE dialog{WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_CENTER | DS_SETFONT | DS_MODALFRAME,
        WS_EX_TOPMOST | WS_EX_APPWINDOW, 0, 0, 0, 332, 94};
    WORD menu{}, windowClass{}, title{}, points{9};
    wchar_t face[9]{L"Segoe UI"};
};
#pragma pack(pop)

struct Window {
    Snapshot* snapshot{};
    HANDLE ready{}, writer{};
    HWND dialog{}, icon{}, body{}, left{}, right{};
    ULONGLONG started{};
    bool finished{};
};

// Dialog units scale with Windows' selected UI font and DPI. Size the body
// after wrapping so that even a long game path is visible and selectable.
void Page(Window& window, const wchar_t* message, const wchar_t* left, const wchar_t* right, bool success)
{
    const HWND dialog = window.dialog;
    SetWindowTextW(window.body, message);
    SendMessageW(window.body, EM_SETSEL, 0, 0);
    SendMessageW(window.body, EM_SCROLLCARET, 0, 0);
    SendMessageW(window.icon, STM_SETICON, reinterpret_cast<WPARAM>(
        LoadIcon(nullptr, success ? IDI_INFORMATION : IDI_ERROR)), 0);
    const bool initial = !window.finished;
    SetWindowLongPtrW(window.left, GWLP_ID, initial ? IDYES : IDOK);
    SetWindowLongPtrW(window.right, GWLP_ID, initial ? IDNO : OpenDebug);
    SetWindowTextW(window.left, left);
    SetWindowTextW(window.right, right ? right : L"");
    EnableWindow(window.left, TRUE);
    EnableWindow(window.right, right != nullptr);
    ShowWindow(window.right, right ? SW_SHOWNA : SW_HIDE);

    RECT padding{12, 12, 66, 16}, frame{}, client{};
    MapDialogRect(dialog, &padding);
    GetWindowRect(dialog, &frame);
    GetClientRect(dialog, &client);
    const int gap = padding.left / 2;
    const int buttonWidth = padding.right;
    const int rightWidth = initial ? buttonWidth : buttonWidth + buttonWidth / 2;
    const auto dc = GetDC(window.body);
    const auto oldFont = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0)));
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, oldFont);
    ReleaseDC(window.body, dc);
    const int lines = static_cast<int>(SendMessageW(window.body, EM_GETLINECOUNT, 0, 0));
    const int bodyHeight = (lines > 2 ? lines : 2) * metrics.tmHeight + gap;
    const int row = padding.top * 2 + bodyHeight;
    const int height = frame.bottom - frame.top - client.bottom + row + padding.bottom + padding.top;
    const int buttonEnd = client.right - padding.left;
    SetWindowPos(dialog, HWND_TOPMOST, frame.left, frame.top + (frame.bottom - frame.top - height) / 2,
        frame.right - frame.left, height, SWP_NOACTIVATE);
    SetWindowPos(window.body, nullptr, 0, 0, client.right - 5 * padding.left, bodyHeight,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    MoveWindow(window.left, buttonEnd - buttonWidth - (right ? rightWidth + gap : 0), row, buttonWidth, padding.bottom, TRUE);
    MoveWindow(window.right, buttonEnd - rightWidth, row, rightWidth, padding.bottom, TRUE);
    SendMessageW(window.left, BM_SETSTYLE, initial ? BS_PUSHBUTTON : BS_DEFPUSHBUTTON, TRUE);
    SendMessageW(window.right, BM_SETSTYLE, initial ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON, TRUE);
    SendMessageW(dialog, DM_SETDEFID, initial ? IDNO : IDOK, 0);
    SetFocus(initial ? window.right : window.left);
    if (host.pageReady) host.pageReady(dialog, *window.snapshot);
}

void Result(Window& window, DWORD error)
{
    window.finished = true;
    const auto& snapshot = *window.snapshot;
    const bool zh = snapshot.chinese;
    wchar_t message[MAX_PATH + 480]{};
    if (error == ERROR_TIMEOUT || error == ERROR_BUSY) {
        wcscpy_s(message, zh ? L"诊断程序忙或保存超时，无法确认转储是否完整。请查看 Debug 文件夹中的文本报告。"
                             : L"The diagnostic worker is busy or the save timed out. The dump may be incomplete. See the text report in Debug.");
    } else if (error) {
        swprintf_s(message, zh ? L"转储文件保存失败（错误码 0x%08lX）。请检查 Debug 文件夹的写入权限和磁盘空间。"
                               : L"The crash dump could not be saved (error 0x%08lX). Check disk space and write access to the Debug folder.", error);
    } else {
        swprintf_s(message, zh ? L"转储文件已保存至%s，请将此文件夹完整发送给作者"
                               : L"The crash dump was saved to %s. Please send the entire folder to the author.", snapshot.folder);
        if (snapshot.reportError) wcscat_s(message, zh ? L"\r\n未能复制本次 except.txt。" : L"\r\nCould not copy this session's except.txt.");
        if (snapshot.logError) wcscat_s(message, zh ? L"\r\n未能复制本次 debug.log。" : L"\r\nCould not copy this session's debug.log.");
        else if (!*snapshot.log) wcscat_s(message, zh ? L"\r\n本次未生成 debug.log。" : L"\r\nThis session did not produce a debug.log.");
    }
    Page(window, message, zh ? L"确定" : L"OK", error ? nullptr : (zh ? L"打开 Debug 文件夹" : L"Open Debug folder"), !error);
}

DWORD WINAPI Write(void* parameter)
{
    __try {
        return SaveSnapshot(*static_cast<Snapshot*>(parameter));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ERROR_UNHANDLED_EXCEPTION;
    }
}

void StartWrite(Window& window)
{
    EnableWindow(window.left, FALSE);
    EnableWindow(window.right, FALSE);
    SetWindowTextW(window.body, window.snapshot->chinese ? L"正在保存转储文件…" : L"Saving the crash dump…");
    window.started = GetTickCount64();
    if (!SetTimer(window.dialog, 1, 60, nullptr)) return Result(window, ERROR_NOT_ENOUGH_MEMORY);
    window.writer = CreateThread(nullptr, 0, Write, window.snapshot, 0, nullptr);
    if (!window.writer) {
        const DWORD error = GetLastError();
        KillTimer(window.dialog, 1);
        Result(window, error);
    }
}

bool OpenFolder(const wchar_t* directory)
{
    if (host.openFolder) return host.openFolder(directory);
    // Complete the shell handoff before the original fault terminates us.
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    SHELLEXECUTEINFOW open{sizeof(open)};
    open.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    open.lpVerb = L"open";
    open.lpFile = directory;
    open.nShow = SW_SHOWNORMAL;
    const bool opened = ShellExecuteExW(&open) != FALSE;
    if (SUCCEEDED(initialized)) CoUninitialize();
    return opened;
}

INT_PTR CALLBACK Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_INITDIALOG) {
        window = reinterpret_cast<Window*>(lparam);
        SetWindowLongPtrW(dialog, DWLP_USER, lparam);
        window->dialog = dialog;
        const bool zh = window->snapshot->chinese;
        SetWindowTextW(dialog, zh ? L"致命错误" : L"Fatal Error");
        const auto font = SendMessageW(dialog, WM_GETFONT, 0, 0);
        const auto control = [&](LPCWSTR type, DWORD style, int id, RECT rect) {
            MapDialogRect(dialog, &rect);
            const auto child = CreateWindowExW(0, type, L"", WS_CHILD | WS_VISIBLE | style,
                rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, dialog,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
            if (child) SendMessageW(child, WM_SETFONT, font, FALSE);
            return child;
        };
        window->icon = control(L"STATIC", SS_ICON, 0, {12, 12, 40, 40});
        window->body = control(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, Body, {48, 12, 320, 66});
        window->left = control(L"BUTTON", WS_TABSTOP | BS_PUSHBUTTON, IDYES, {});
        window->right = control(L"BUTTON", WS_TABSTOP | BS_DEFPUSHBUTTON, IDNO, {});
        if (!window->icon || !window->body || !window->left || !window->right) {
            DestroyWindow(dialog);
            return FALSE;
        }
        GetLocalTime(&window->snapshot->prompted);
        Page(*window,
            zh ? L"游戏遇到了致命错误，为了保证电脑内存的安全，已终止运行，是否生成转储文件以供作者排查？"
               : L"The game encountered a fatal error and has stopped to protect your computer's memory. Would you like to create a crash dump to help the author investigate?",
            zh ? L"是" : L"Yes", zh ? L"否" : L"No", false);
        return FALSE;
    }
    if (!window) return FALSE;
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == 1 && window->writer) {
        const auto wait = WaitForSingleObject(window->writer, 0);
        if (wait == WAIT_TIMEOUT && GetTickCount64() - window->started < 10000) return TRUE;
        DWORD error = ERROR_TIMEOUT;
        if (wait == WAIT_OBJECT_0 && !GetExitCodeThread(window->writer, &error)) error = GetLastError();
        if (wait == WAIT_FAILED) error = GetLastError();
        KillTimer(dialog, 1);
        CloseHandle(window->writer);
        window->writer = nullptr;
        Result(*window, error);
        return TRUE;
    }
    if (message == WM_CLOSE || message == WM_COMMAND) {
        if (window->writer) return TRUE;
        const int action = message == WM_CLOSE ? IDCANCEL : LOWORD(wparam);
        if (action == IDCANCEL || action == (window->finished ? IDOK : IDNO)) DestroyWindow(dialog);
        else if (action == IDYES && !window->finished) StartWrite(*window);
        else if (action == OpenDebug && window->finished && IsWindowEnabled(window->right)) {
            if (OpenFolder(window->snapshot->debug)) DestroyWindow(dialog);
            else {
                wchar_t messageText[MAX_PATH + 128];
                const bool zh = window->snapshot->chinese;
                swprintf_s(messageText, zh ? L"无法打开 Debug 文件夹。请手动打开：\r\n%s"
                                           : L"Could not open the Debug folder. Open this path manually:\r\n%s", window->snapshot->debug);
                Page(*window, messageText, zh ? L"确定" : L"OK", nullptr, false);
            }
        } else return FALSE;
        return TRUE;
    }
    return FALSE;
}

DWORD WINAPI Show(void* parameter)
{
    __try {
        auto& window = *static_cast<Window*>(parameter);
        alignas(4) static constexpr Template layout{};
        const auto dialog = CreateDialogIndirectParamW(GetModuleHandleW(nullptr), &layout.dialog, nullptr,
            Procedure, reinterpret_cast<LPARAM>(&window));
        if (!dialog || !IsWindow(dialog)) return ERROR_INVALID_WINDOW_HANDLE;
        if (!host.pageReady) {
            ClipCursor(nullptr);
            SetWindowPos(dialog, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            SetForegroundWindow(dialog);
            SetFocus(window.right);
        }
        SetEvent(window.ready);
        MSG msg{};
        while (IsWindow(dialog) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (!IsDialogMessageW(dialog, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return ERROR_SUCCESS;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ERROR_UNHANDLED_EXCEPTION;
    }
}

} // namespace

void Prompt(Snapshot& snapshot)
{
    static Window window;
    window.snapshot = &snapshot;
    window.ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!window.ready) return;
    const auto thread = CreateThread(nullptr, 0, Show, &window, 0, nullptr);
    if (thread) {
        HANDLE wait[]{thread, window.ready};
        // A damaged loader or desktop must not trap an invisible game. Only
        // wait for the player once the dialog is ready on the separate stack.
        if (WaitForMultipleObjects(2, wait, FALSE, 5000) == WAIT_OBJECT_0 + 1)
            WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
    CloseHandle(window.ready);
}

} // namespace ExceptionReport::Fatal
