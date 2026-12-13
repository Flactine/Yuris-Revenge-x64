// SPDX-License-Identifier: GPL-3.0-or-later
// Relink against the game with tools/test-exception-report-game.ps1.
#define INCLUDE_COM
#include "always.h"
#include "globals.h"
#include "scenario.h"
#include "session.h"
#include "game_exit.h"
#include "mouse_worker.h"
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

int Exception_Handler(int code, EXCEPTION_POINTERS* exception);

namespace {
volatile unsigned char* inaccessible = nullptr;

void Report_Game(EXCEPTION_POINTERS* exception)
{
    Exception_Handler(exception->ExceptionRecord->ExceptionCode, exception);
}

__declspec(noinline) int Faulting_Game(int, char**)
{
    return *inaccessible;
}

LONG WINAPI Worker_Exception(EXCEPTION_POINTERS* exception)
{
    GameExit::Abort(exception, Report_Game);
}

int Exhaust_Stack(int depth);
int (*volatile stackStep)(int) = Exhaust_Stack;
__declspec(noinline) int Exhaust_Stack(int depth)
{
    volatile unsigned char page[1024];
    page[depth & 1023] = static_cast<unsigned char>(depth);
    return stackStep(depth + 1) + page[depth & 1023];
}
int Stack_Fault(int, char**) { return Exhaust_Stack(0); }

int Child(bool worker, bool overflow, bool damagedScenario)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    MainThread = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentThreadId()));
    ScenarioActive = true;
    Frame = 4321;
    Seed = 12345;
    Session.Type = GAME_SKIRMISH;
    // The snapshot uses only the scenario's fixed filename field. This fixture
    // starts no map, resources, window, game loop or ordinary scenario lifetime.
    Scen = new (new unsigned char[sizeof(ScenarioClass)]{}) ScenarioClass(NoInitClass());
    std::strcpy(Scen->ScenarioName, "REPORT-CHECK.MAP");
    inaccessible = static_cast<unsigned char*>(VirtualAlloc(nullptr, 4096,
        MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_NOACCESS));
    if (!inaccessible || reinterpret_cast<ULONG_PTR>(inaccessible) <= 0xffffffffu) return 2;
    if (damagedScenario) Scen = reinterpret_cast<ScenarioClass*>(const_cast<unsigned char*>(inaccessible));
    if (worker) {
        SetUnhandledExceptionFilter(Worker_Exception);
        MouseWorker thread;
        if (!thread.Start([](void* overflow) {
            if (overflow) Stack_Fault(0, nullptr);
            else Faulting_Game(0, nullptr);
        }, overflow ? reinterpret_cast<void*>(1) : nullptr)) return 3;
        WaitForSingleObject(GetCurrentProcess(), INFINITE);
    } else GameExit::Run(overflow ? Stack_Fault : Faulting_Game, 0, nullptr, Report_Game);
    return 4;
}

std::string Read(const wchar_t* path)
{
    const auto file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    const auto size = GetFileSize(file, nullptr);
    std::string text;
    if (size && size < 100000) {
        text.resize(size);
        DWORD read = 0;
        if (!ReadFile(file, text.data(), size, &read, nullptr) || read != size) text.clear();
    }
    CloseHandle(file);
    return text;
}

bool Parent(const wchar_t* root, const wchar_t* mode)
{
    const bool worker = std::wcscmp(mode, L"worker") == 0 || std::wcscmp(mode, L"worker-overflow") == 0;
    const bool overflow = std::wcscmp(mode, L"overflow") == 0 || std::wcscmp(mode, L"worker-overflow") == 0;
    const bool damagedScenario = std::wcscmp(mode, L"damaged-scenario") == 0;
    wchar_t directory[MAX_PATH], executable[MAX_PATH], latest[MAX_PATH], search[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, executable, MAX_PATH)) return false;
    if (swprintf_s(directory, L"%s\\%s", root, mode) < 0 ||
        !CreateDirectoryW(directory, nullptr)) return false;
    std::wstring command = L"\"" + std::wstring(executable) + L"\" --" + mode;
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, directory, &startup, &process)) return false;
    CloseHandle(process.hThread);
    const bool finished = WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0;
    if (!finished) TerminateProcess(process.hProcess, 5);
    DWORD exitCode = 0;
    const auto expectedCode = overflow ? EXCEPTION_STACK_OVERFLOW : EXCEPTION_ACCESS_VIOLATION;
    const bool correctExit = finished && GetExitCodeProcess(process.hProcess, &exitCode) && exitCode == expectedCode;
    CloseHandle(process.hProcess);
    swprintf_s(latest, L"%s\\except.txt", directory);
    const auto text = Read(latest);
    swprintf_s(search, L"%s\\Reports\\*.txt", directory);
    WIN32_FIND_DATAW found{};
    const auto find = FindFirstFileW(search, &found);
    std::string archive;
    bool singleArchive = false;
    if (find != INVALID_HANDLE_VALUE) {
        wchar_t path[MAX_PATH];
        swprintf_s(path, L"%s\\Reports\\%s", directory, found.cFileName);
        archive = Read(path);
        singleArchive = !FindNextFileW(find, &found) && GetLastError() == ERROR_NO_MORE_FILES;
        FindClose(find);
    }
    const bool passed = correctExit && singleArchive && text == archive && text.starts_with("\xef\xbb\xbf") &&
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str() + 3, -1, nullptr, 0) &&
        text.find(overflow ? "调用栈空间耗尽" : "程序尝试读取无效或不可访问的内存") != std::string::npos &&
        text.find(damagedScenario ? "地图            未取得" : "REPORT-CHECK.MAP") != std::string::npos && text.find("4321") != std::string::npos &&
        text.find("12345") != std::string::npos && text.find(worker ? "其他线程" : "游戏主线程") != std::string::npos &&
        text.find(overflow ? "EXCEPTION_STACK_OVERFLOW" : "C0000005 (EXCEPTION_ACCESS_VIOLATION)") != std::string::npos &&
        text.find("【文件保存结果】") != std::string::npos && text.find("Release Build:") == std::string::npos;
    std::printf("%s production %ls report, original exit code %08lX\n", passed ? "PASS" : "FAIL", mode, exitCode);
    return passed;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2) return Child(std::wcscmp(argv[1], L"--worker") == 0 || std::wcscmp(argv[1], L"--worker-overflow") == 0,
        std::wcscmp(argv[1], L"--overflow") == 0 || std::wcscmp(argv[1], L"--worker-overflow") == 0,
        std::wcscmp(argv[1], L"--damaged-scenario") == 0);
    wchar_t current[MAX_PATH], root[MAX_PATH];
    if (!GetCurrentDirectoryW(MAX_PATH, current) ||
        swprintf_s(root, L"%s\\game-report-%lu", current, GetCurrentProcessId()) < 0 || !CreateDirectoryW(root, nullptr)) return 2;
    if (!Parent(root, L"main") || !Parent(root, L"worker") || !Parent(root, L"overflow") ||
        !Parent(root, L"worker-overflow") || !Parent(root, L"damaged-scenario")) return 1;
    char output[MAX_PATH * 3]{};
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, root, -1, output, sizeof(output), nullptr, nullptr);
    SetConsoleOutputCP(CP_UTF8);
    std::printf("Reports retained at %s\n", output);
    return 0;
}
