// SPDX-License-Identifier: GPL-3.0-or-later
// Relink against the game with tools/test-exception-report-game.ps1.
#define INCLUDE_COM
#include "always.h"
#include "globals.h"
#include "scenario.h"
#include "session.h"
#include "game_exit.h"
#include "mouse_worker.h"
#include <dbghelp.h>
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

int Child(bool worker, bool overflow, bool damagedScenario, bool textOnly)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetEnvironmentVariableW(L"YR_X64_CRASH_DUMP", textOnly ? L"0" : nullptr);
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
    if (textOnly) inaccessible = nullptr;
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

// Parse the actual exception stream. A nonempty dump of the reporting thread
// would be useless for debugging and could otherwise pass the file checks.
bool Check_Dump(const std::wstring& path, const std::string& text, DWORD code, DWORD mainId, bool worker)
{
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const auto size = GetFileSize(file, nullptr);
    const auto mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    CloseHandle(file);
    if (!mapping) return false;
    auto* bytes = static_cast<const unsigned char*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
    CloseHandle(mapping);
    if (!bytes) return false;
    const auto valid = [&] {
        if (size < sizeof(MINIDUMP_HEADER)) return false;
        const auto& header = *reinterpret_cast<const MINIDUMP_HEADER*>(bytes);
        if (header.Signature != MINIDUMP_SIGNATURE || (header.Flags & MiniDumpWithFullMemory) ||
            header.StreamDirectoryRva > size || header.NumberOfStreams >
            (size - header.StreamDirectoryRva) / sizeof(MINIDUMP_DIRECTORY)) return false;
        const auto* streams = reinterpret_cast<const MINIDUMP_DIRECTORY*>(bytes + header.StreamDirectoryRva);
        for (ULONG i = 0; i < header.NumberOfStreams; ++i) {
            if (streams[i].StreamType != ExceptionStream) continue;
            const auto location = streams[i].Location;
            if (location.DataSize < sizeof(MINIDUMP_EXCEPTION_STREAM) || size < sizeof(MINIDUMP_EXCEPTION_STREAM) ||
                location.Rva > size - sizeof(MINIDUMP_EXCEPTION_STREAM)) return false;
            const auto& ex = *reinterpret_cast<const MINIDUMP_EXCEPTION_STREAM*>(bytes + location.Rva);
            if (ex.ExceptionRecord.ExceptionCode != code || (ex.ThreadId == mainId) == worker ||
                ex.ThreadContext.DataSize < sizeof(CONTEXT) || size < sizeof(CONTEXT) ||
                ex.ThreadContext.Rva > size - sizeof(CONTEXT)) return false;
            CONTEXT ctx{};
            std::memcpy(&ctx, bytes + ex.ThreadContext.Rva, sizeof(ctx));
            char expected[64];
            std::snprintf(expected, sizeof(expected), "RIP=%016llX", ctx.Rip);
            return ctx.Rip && ctx.Rip == ex.ExceptionRecord.ExceptionAddress && text.find(expected) != std::string::npos &&
                text.find(" / " + std::to_string(ex.ThreadId) + "\r\n") != std::string::npos;
        }
        return false;
    }();
    UnmapViewOfFile(bytes);
    return valid;
}

bool Parent(const wchar_t* root, const wchar_t* mode)
{
    const bool textOnly = std::wcscmp(mode, L"text-only") == 0;
    const bool fallback = std::wcscmp(mode, L"fallback") == 0;
    const bool worker = std::wcscmp(mode, L"worker") == 0 || std::wcscmp(mode, L"worker-overflow") == 0;
    const bool overflow = std::wcscmp(mode, L"overflow") == 0 || std::wcscmp(mode, L"worker-overflow") == 0;
    const bool damagedScenario = std::wcscmp(mode, L"damaged-scenario") == 0;
    wchar_t directory[MAX_PATH], executable[MAX_PATH], latest[MAX_PATH], search[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, executable, MAX_PATH)) return false;
    if (swprintf_s(directory, L"%s\\%s", root, mode) < 0 ||
        !CreateDirectoryW(directory, nullptr)) return false;
    if (fallback) {
        const auto blocker = CreateFileW((std::wstring(directory) + L"\\Reports").c_str(), GENERIC_WRITE, 0,
            nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (blocker == INVALID_HANDLE_VALUE) return false;
        CloseHandle(blocker);
        if (!CreateDirectoryW((std::wstring(directory) + L"\\except.txt").c_str(), nullptr)) return false;
    }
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
    if (fallback) wcscat_s(directory, L"\\YR-x64");
    swprintf_s(latest, L"%s\\except.txt", directory);
    const auto text = Read(latest);
    swprintf_s(search, L"%s\\Reports\\*.txt", directory);
    WIN32_FIND_DATAW found{};
    const auto find = FindFirstFileW(search, &found);
    std::string archive;
    bool singleArchive = false;
    bool dumpOk = false;
    if (find != INVALID_HANDLE_VALUE) {
        wchar_t path[MAX_PATH];
        swprintf_s(path, L"%s\\Reports\\%s", directory, found.cFileName);
        archive = Read(path);
        const auto stem = std::wstring(path, std::wcslen(path) - 4);
        dumpOk = GetFileAttributesW((stem + L".tmp").c_str()) == INVALID_FILE_ATTRIBUTES &&
            (textOnly ? (GetFileAttributesW((stem + L".dmp").c_str()) == INVALID_FILE_ATTRIBUTES &&
                text.find("已按设置关闭") != std::string::npos && text.find("可能涉及空指针") != std::string::npos)
                : Check_Dump(stem + L".dmp", text, expectedCode, process.dwThreadId, worker));
        singleArchive = !FindNextFileW(find, &found) && GetLastError() == ERROR_NO_MORE_FILES;
        FindClose(find);
    }
    const bool passed = correctExit && singleArchive && dumpOk && text == archive && text.starts_with("\xef\xbb\xbf") &&
        (overflow || (text.find("Stack trace:") != std::string::npos &&
            text.find("C0000005 / exception_report_game_check.exe+0x") != std::string::npos)) &&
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
    if (argc == 2 && !std::wcscmp(argv[1], L"--fallback")) {
        wchar_t local[MAX_PATH];
        const auto length = GetCurrentDirectoryW(MAX_PATH, local);
        if (!length || length >= MAX_PATH || !SetEnvironmentVariableW(L"LOCALAPPDATA", local)) return 2;
    }
    if (argc == 2) return Child(std::wcscmp(argv[1], L"--worker") == 0 || std::wcscmp(argv[1], L"--worker-overflow") == 0,
        std::wcscmp(argv[1], L"--overflow") == 0 || std::wcscmp(argv[1], L"--worker-overflow") == 0,
        std::wcscmp(argv[1], L"--damaged-scenario") == 0, std::wcscmp(argv[1], L"--text-only") == 0);
    wchar_t current[MAX_PATH], root[MAX_PATH];
    if (!GetCurrentDirectoryW(MAX_PATH, current) ||
        swprintf_s(root, L"%s\\game-report-%lu", current, GetCurrentProcessId()) < 0 || !CreateDirectoryW(root, nullptr)) return 2;
    if (!Parent(root, L"main") || !Parent(root, L"worker") || !Parent(root, L"overflow") ||
        !Parent(root, L"worker-overflow") || !Parent(root, L"damaged-scenario") ||
        !Parent(root, L"text-only") || !Parent(root, L"fallback")) return 1;
    char output[MAX_PATH * 3]{};
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, root, -1, output, sizeof(output), nullptr, nullptr);
    SetConsoleOutputCP(CP_UTF8);
    std::printf("Reports retained at %s\n", output);
    return 0;
}
