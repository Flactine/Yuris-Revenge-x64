// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_exit.h"
#include "dialog_data.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr DWORD gameFault = 0xE1230042;
bool reporterFaults = false;
int exitState = 0;
int destroyCalls = 0;
HWND mainWindow = nullptr;
HWND activeMenu = nullptr;
bool exitSelected = false;
bool quickExit = false;
constexpr WORD exitCommand = 1006;

void Emit(const char* message)
{
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), message,
        static_cast<DWORD>(std::strlen(message)), &written, nullptr);
}

void Report(EXCEPTION_POINTERS* exception)
{
    Emit(exception && exception->ExceptionRecord->ExceptionCode == gameFault ? "reported\n" : "wrong fault\n");
    if (reporterFaults) RaiseException(gameFault + 1, 0, 0, nullptr);
}

int Faulting_Game(int, char**)
{
    __try {
        RaiseException(gameFault, 0, 0, nullptr);
    } __finally {
        Emit("unwound\n");
    }
    return EXIT_FAILURE;
}

int Return_Status(int status, char**)
{
    return status;
}

bool Check_Disabled_Filter()
{
    bool disabled = false;
    using GameExit::Parse_Exception_Option;
    if (Parse_Exception_Option(nullptr, disabled)
        || Parse_Exception_Option("-ExceptionHandler", disabled)
        || Parse_Exception_Option("-ExceptionHandler=", disabled)
        || Parse_Exception_Option("-ExceptionHandler=off", disabled) || disabled
        || !Parse_Exception_Option("-ExceptionHandler=0", disabled) || !disabled
        || Parse_Exception_Option("-ExceptionHandler=1x", disabled) || !disabled
        || !Parse_Exception_Option("-ExceptionHandler=YES", disabled) || disabled
        || !Parse_Exception_Option("-ExceptionHandler=No", disabled) || !disabled
        || !Parse_Exception_Option("-ExceptionHandler=1", disabled) || disabled
        || !Parse_Exception_Option("-EXCEPTIONHANDLER=FALSE", disabled) || !disabled
        || !Parse_Exception_Option("-ExceptionHandler=true", disabled) || disabled
        || !Parse_Exception_Option("-ExceptionHandler=false", disabled) || !disabled) return false;
    __try {
        GameExit::Run(Faulting_Game, 0, nullptr, disabled ? nullptr : Report);
    } __except (GetExceptionCode() == gameFault ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return true;
    }
    return false;
}

LONG WINAPI Worker_Exception(EXCEPTION_POINTERS* exception)
{
    GameExit::Abort(exception, Report);
}

DWORD WINAPI Run_Worker(void*)
{
    return Faulting_Game(0, nullptr);
}

int Run_Fault_Child(const char* mode)
{
    std::atexit([] { Emit("normal cleanup\n"); });
    reporterFaults = std::strcmp(mode, "reporter-fault") == 0;
    if (std::strcmp(mode, "worker-fault") == 0) {
        SetUnhandledExceptionFilter(Worker_Exception);
        const auto worker = CreateThread(nullptr, 0, Run_Worker, nullptr, 0, nullptr);
        if (!worker) return 2;
        WaitForSingleObject(worker, INFINITE);
        CloseHandle(worker);
    } else {
        GameExit::Run(Faulting_Game, 0, nullptr, Report);
    }
    Emit("returned from fault\n");
    return 3;
}

bool Check_Fault_Child(const wchar_t* mode)
{
    wchar_t executable[MAX_PATH] = {};
    const auto length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    std::wstring command = L"\"" + std::wstring(executable) + L"\" " + mode;

    SECURITY_ATTRIBUTES attributes{sizeof(attributes), nullptr, TRUE};
    HANDLE reader = nullptr, writer = nullptr;
    if (!CreatePipe(&reader, &writer, &attributes, 0)) return false;
    const auto input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &attributes, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = writer;
    startup.hStdError = writer;
    PROCESS_INFORMATION child{};
    const bool launched = input != INVALID_HANDLE_VALUE
        && SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)
        && CreateProcessW(executable, command.data(), nullptr, nullptr, TRUE,
            CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child);
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    CloseHandle(writer);
    if (!launched) {
        CloseHandle(reader);
        return false;
    }
    CloseHandle(child.hThread);

    DWORD exitCode = 0;
    const bool finished = WaitForSingleObject(child.hProcess, 5000) == WAIT_OBJECT_0;
    if (!finished) TerminateProcess(child.hProcess, 4);
    const bool codeMatches = finished && GetExitCodeProcess(child.hProcess, &exitCode) && exitCode == gameFault;
    CloseHandle(child.hProcess);

    char output[128] = {};
    DWORD count = 0;
    if (finished) ReadFile(reader, output, sizeof(output) - 1, &count, nullptr);
    CloseHandle(reader);
    if (!codeMatches || std::strcmp(output, "reported\n") != 0) {
        std::fprintf(stderr, "Fault child failed with exit code %08lX and output %s\n", exitCode, output);
        return false;
    }
    return true;
}

LRESULT CALLBACK Exit_Window_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (GameExit::Handle_Close_Request(window, mainWindow, message, wparam, exitState,
        [] { return activeMenu; }, false, quickExit)) return 0;
    if (message == WM_DESTROY && exitState == 1) ++destroyCalls;
    return DefWindowProcW(window, message, wparam, lparam);
}

bool Check_Window_Close()
{
    const auto instance = GetModuleHandleW(nullptr);
    const wchar_t* name = L"YRGameExitCheck";
    WNDCLASSW windowClass{};
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = Exit_Window_Proc;
    windowClass.lpszClassName = name;
    if (!RegisterClassW(&windowClass)) return false;
    const auto window = CreateWindowExW(0, name, L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
        nullptr, instance, nullptr);
    const bool closed = window && GameExit::Close_Window(window, exitState)
        && exitState == 2 && destroyCalls == 1 && !IsWindow(window);
    const bool missing = GameExit::Close_Window(nullptr, exitState) && exitState == 2 && destroyCalls == 1;
    const bool unregistered = UnregisterClassW(name, instance) != FALSE;
    return closed && missing && unregistered;
}

INT_PTR CALLBACK Exit_Menu_Proc(HWND menu, UINT message, WPARAM wparam, LPARAM)
{
    if (DialogData::Handle_Close_Command(menu, message, wparam, exitCommand)) return TRUE;
    if (message == WM_COMMAND && LOWORD(wparam) == exitCommand) {
        exitSelected = true;
        return TRUE;
    }
    return FALSE;
}

HWND Create_Exit_Menu(HWND owner, HINSTANCE instance)
{
    struct alignas(DWORD) {
        DLGTEMPLATE dialog;
        WORD menu, windowClass, title;
    } layout{};
    layout.dialog.style = WS_POPUP;
    layout.dialog.cx = 40;
    layout.dialog.cy = 20;
    return CreateDialogIndirectParamW(instance, &layout.dialog, owner, Exit_Menu_Proc, 0);
}

void Dispatch_Menu_Close(HWND menu)
{
    MSG message;
    while (PeekMessageW(&message, menu, WM_CLOSE, WM_CLOSE, PM_REMOVE)) {
        if (!IsDialogMessageW(menu, &message)) DispatchMessageW(&message);
    }
}

bool Check_Titlebar_Close()
{
    const auto instance = GetModuleHandleW(nullptr);
    const wchar_t* name = L"YRGameCloseRequestCheck";
    WNDCLASSW windowClass{};
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = Exit_Window_Proc;
    windowClass.lpszClassName = name;
    if (!RegisterClassW(&windowClass)) return false;

    mainWindow = CreateWindowExW(0, name, L"", WS_OVERLAPPEDWINDOW, 0, 0, 160, 100,
        nullptr, nullptr, instance, nullptr);
    bool passed = false;
    if (mainWindow) {
        exitState = destroyCalls = 0;
        bool ok = !GameExit::Handle_Close_Request(mainWindow, mainWindow, WM_SYSCOMMAND,
            SC_MINIMIZE, exitState, [] { return activeMenu; });
        SendMessageW(mainWindow, WM_CLOSE, 0, 0);
        ok &= IsWindow(mainWindow) && !exitSelected;

        activeMenu = Create_Exit_Menu(mainWindow, instance);
        ok &= activeMenu != nullptr;
        if (activeMenu) {
            ok &= !GameExit::Handle_Close_Request(activeMenu, mainWindow, WM_CLOSE, 0,
                exitState, [] { return activeMenu; });
            SendMessageW(mainWindow, WM_SYSCOMMAND, SC_CLOSE | 2, 0);
            ok &= IsWindow(mainWindow) && IsWindow(activeMenu) && !exitSelected && exitState == 0;
            Dispatch_Menu_Close(activeMenu);
            ok &= exitSelected && IsWindow(mainWindow) && destroyCalls == 0;
            DestroyWindow(activeMenu);
            activeMenu = nullptr;
        }

        // The confirmation was cancelled. A freshly opened menu can request exit again.
        activeMenu = Create_Exit_Menu(mainWindow, instance);
        ok &= activeMenu != nullptr;
        if (activeMenu) {
            exitSelected = false;
            SendMessageW(mainWindow, WM_CLOSE, 0, 0);
            Dispatch_Menu_Close(activeMenu);
            ok &= exitSelected && IsWindow(mainWindow) && exitState == 0;
            exitState = 1;
            exitSelected = false;
            SendMessageW(mainWindow, WM_CLOSE, 0, 0);
            Dispatch_Menu_Close(activeMenu);
            ok &= IsWindow(mainWindow) && !exitSelected && destroyCalls == 0;
            DestroyWindow(activeMenu);
            activeMenu = nullptr;
        }

        // Quick exit is also valid before the match starts. Neither the
        // menu callback nor the window procedure itself should close a window.
        exitState = 0;
        quickExit = true;
        ok &= !GameExit::Handle_Close_Request(mainWindow, mainWindow, WM_SYSCOMMAND,
            SC_MINIMIZE, 0, [] { return activeMenu; }, false, quickExit);
        ok &= !GameExit::Quick_Exit_Requested();
        SendMessageW(mainWindow, WM_SYSCOMMAND, SC_CLOSE | 2, 0);
        ok &= GameExit::Quick_Exit_Requested() && GameExit::Is_Application_Exit_Queued();
        GameExit::Set_Match_Close_Enabled(true);
        SendMessageW(mainWindow, WM_CLOSE, 0, 0);
        ok &= GameExit::Quick_Exit_Requested() && !GameExit::Begin_Window_Close_Confirmation()
            && IsWindow(mainWindow) && !destroyCalls;
        GameExit::Set_Match_Close_Enabled(false);
        const bool closed = GameExit::Close_Window(mainWindow, exitState);
        passed = ok && !GameExit::Quick_Exit_Requested() && closed && exitState == 2 && destroyCalls == 1 && !IsWindow(mainWindow);
        mainWindow = nullptr;
    }

    const bool unregistered = UnregisterClassW(name, instance) != FALSE;
    return passed && unregistered;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2) return Run_Fault_Child(argv[1]);

    if (GameExit::Run(Return_Status, EXIT_SUCCESS, nullptr, Report) != EXIT_SUCCESS
        || GameExit::Run(Return_Status, EXIT_FAILURE, nullptr, Report) != EXIT_FAILURE
        || !Check_Disabled_Filter() || !Check_Window_Close()) {
        std::fputs("Controlled return or window shutdown failed validation.\n", stderr);
        return 1;
    }
    if (!Check_Fault_Child(L"game-fault") || !Check_Fault_Child(L"reporter-fault")
        || !Check_Fault_Child(L"worker-fault")) return 1;
    if (!Check_Titlebar_Close()) {
        std::fputs("Title bar close did not follow the deferred menu and cleanup path.\n", stderr);
        return 1;
    }

    std::puts("Game exit checks passed.");
    return 0;
}
