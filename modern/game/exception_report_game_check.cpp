// SPDX-License-Identifier: GPL-3.0-or-later
// Relink against the game with tools/test-exception-report-game.ps1.
#define INCLUDE_COM
#include "always.h"
#include "globals.h"
#include "scenario.h"
#include "session.h"
#include "stringtable.h"
#include "debug_log.h"
#include "exception_report.h"
#include "exception_dialog.h"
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

const wchar_t* childMode{};
bool Mode(const wchar_t* name) { return !std::wcscmp(childMode, name); }
wchar_t gameRoot[MAX_PATH]{};
HANDLE checkpoint{}, entered{};

bool Mark(const wchar_t* event)
{
    wchar_t file[MAX_PATH];
    swprintf_s(file, L"%s\\%s", gameRoot, event);
    const auto handle = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    CloseHandle(handle);
    return true;
}

bool Open_Folder(const wchar_t* folder)
{
    return std::wstring(folder) == std::wstring(gameRoot) + L"\\Debug" && Mark(L"opened") && !Mode(L"open-failed");
}

std::wstring Control_Text(HWND dialog, int id)
{
    wchar_t value[1024]{};
    GetWindowTextW(id ? GetDlgItem(dialog, id) : dialog, value, ARRAYSIZE(value));
    return value;
}

// This runs on the real dialog thread. Exercise the same IDs and messages as
// keyboard/mouse input, without showing a window or launching Explorer.
void Drive(HWND dialog, const ExceptionReport::Fatal::Snapshot& snapshot)
{
    using namespace ExceptionReport::Fatal;
    const bool zh = StringTable::IsLoaded ? StringTable::Language == CSF_CHINESE :
        PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
    const auto text = Control_Text(dialog, Body);
    int action = IDCANCEL;
    bool ok = Control_Text(dialog, 0) == (zh ? L"致命错误" : L"Fatal Error") &&
        std::wstring(snapshot.debug) == std::wstring(gameRoot) + L"\\Debug";
    const auto body = GetDlgItem(dialog, Body);
    RECT bodyArea{}, buttonArea{};
    GetWindowRect(body, &bodyArea);
    GetWindowRect(GetDlgItem(dialog, GetDlgItem(dialog, IDYES) ? IDYES : IDOK), &buttonArea);
    const auto last = SendMessageW(body, EM_POSFROMCHAR, text.size() - 1, 0);
    ok &= !text.empty() && last != -1 && HIWORD(last) < bodyArea.bottom - bodyArea.top &&
        bodyArea.bottom < buttonArea.top && !SendMessageW(body, EM_GETFIRSTVISIBLELINE, 0, 0);
    if (GetDlgItem(dialog, IDYES)) {
        ok &= Control_Text(dialog, IDYES) == (zh ? L"是" : L"Yes") &&
            Control_Text(dialog, IDNO) == (zh ? L"否" : L"No") &&
            (zh ? text == L"游戏遇到了致命错误，为了保证电脑内存的安全，已终止运行，是否生成转储文件以供作者排查？"
                : text.find(L"Would you like to create a crash dump") != std::wstring::npos);
        WIN32_FIND_DATAW found{};
        const auto search = FindFirstFileW((std::wstring(snapshot.debug) + L"\\snapshot-*").c_str(), &found);
        if (search != INVALID_HANDLE_VALUE) { FindClose(search); ok = false; }
        if (checkpoint) {
            SetEvent(checkpoint);
            ok &= WaitForSingleObject(entered, 2000) == WAIT_OBJECT_0;
        }
        if (ok) ok = Mark(L"asked");
        if (Mode(L"close")) { PostMessageW(dialog, WM_CLOSE, 0, 0); return; }
        if (Mode(L"escape")) { PostMessageW(dialog, WM_KEYDOWN, VK_ESCAPE, 0); return; }
        if (Mode(L"replaced-log")) {
            const auto other = CreateFileW(snapshot.log, GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
                FILE_ATTRIBUTE_NORMAL, nullptr);
            constexpr char line[] = "[YR x64 2026-12-31 10:00:00] pid=0\nUnrelated session\n";
            DWORD written{};
            ok &= other != INVALID_HANDLE_VALUE &&
                WriteFile(other, line, sizeof(line)-1, &written, nullptr) && written == sizeof(line)-1;
            if (other != INVALID_HANDLE_VALUE) CloseHandle(other);
        }
        action = Mode(L"decline") ? IDNO : IDYES;
        if (Mode(L"collision")) {
            wchar_t previous[MAX_PATH];
            const auto& t = snapshot.prompted;
            swprintf_s(previous, L"%s\\snapshot-%04u%02u%02u%02u%02u%02u%03u", snapshot.debug,
                t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
            ok &= CreateDirectoryW(previous, nullptr) != 0;
            Sleep(35); // A later confirmation must still use the question's timestamp.
        }
    } else {
        ok &= Control_Text(dialog, IDOK) == (zh ? L"确定" : L"OK");
        if (Mode(L"fallback")) {
            ok &= text.find(L"转储文件保存失败") != std::wstring::npos && !IsWindowEnabled(GetDlgItem(dialog, OpenDebug));
        } else if (Mode(L"open-failed") && !IsWindowEnabled(GetDlgItem(dialog, OpenDebug))) {
            ok &= text.find(L"Could not open") != std::wstring::npos && text.find(snapshot.debug) != std::wstring::npos;
            if (ok) ok = Mark(L"open-error");
            PostMessageW(dialog, WM_COMMAND, ok ? IDOK : IDCANCEL, 0);
            return;
        } else {
            const auto& t = snapshot.prompted;
            wchar_t expected[MAX_PATH];
            swprintf_s(expected,L"%s\\snapshot-%04u%02u%02u%02u%02u%02u%03u%s",snapshot.debug,
                t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,Mode(L"collision") ? L"1" : L"");
            ok &= !std::wcscmp(snapshot.folder, expected) && text.find(expected) != std::wstring::npos &&
                text.find(zh ? L"请将此文件夹完整发送给作者" : L"Please send the entire folder") != std::wstring::npos &&
                Control_Text(dialog, OpenDebug) == (zh ? L"打开 Debug 文件夹" : L"Open Debug folder");
            if (Mode(L"no-log")) ok &= text.find(L"did not produce a debug.log") != std::wstring::npos;
            if (Mode(L"lost-log") || Mode(L"replaced-log")) ok &= text.find(L"Could not copy") != std::wstring::npos;
        }
        if (ok) ok = Mark(L"answered");
        action = Mode(L"main") || Mode(L"open-failed") ? OpenDebug : IDOK;
    }
    if (!ok) Mark(L"failed");
    if (ok) PostMessageW(GetDlgItem(dialog, action), BM_CLICK, 0, 0);
    else PostMessageW(dialog, WM_CLOSE, 0, 0);
}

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
    if (!GetCurrentDirectoryW(MAX_PATH, gameRoot)) return 2;
    ExceptionReport::RememberGameDirectory();
    ExceptionReport::Fatal::host = {Drive, Open_Folder};
    StringTable::IsLoaded = !Mode(L"early");
    StringTable::Language = Mode(L"main") || Mode(L"decline") || Mode(L"fallback") || Mode(L"overflow") || Mode(L"long-path")
        ? CSF_CHINESE : CSF_US;
    if (!Mode(L"fallback") && !Mode(L"no-log")) {
        YR::Spawn::secondaryInstance = worker;
        if (!YR::DebugLog::Start()) return 2;
        YR::DebugLog::Message("current test session");
        if (Mode(L"lost-log") && !DeleteFileW(YR::DebugLog::path)) return 2;
    }
    if (Mode(L"relocated") && (!CreateDirectoryW(L"other", nullptr) || !SetCurrentDirectoryW(L"other"))) return 2;
    static YR::DebugLog::Section active;
    if (Mode(L"active-log") && !active.Open(nullptr)) return 2;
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
        checkpoint = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        entered = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!checkpoint || !entered) return 3;
        MouseWorker thread;
        if (!thread.Start([](void* overflow) {
            if (overflow) Stack_Fault(0, nullptr);
            else Faulting_Game(0, nullptr);
        }, overflow ? reinterpret_cast<void*>(1) : nullptr)) return 3;
        if (WaitForSingleObject(checkpoint, 12000) != WAIT_OBJECT_0) return 3;
        SetEvent(entered);
        // Once the worker has faulted, neither main loop may proceed while
        // the user is deciding whether to save.
        if (overflow) GameExit::Is_Application_Exit_Queued();
        else GameExit::Quick_Exit_Requested();
        return 5;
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

bool Absent(const std::wstring& pattern)
{
    WIN32_FIND_DATAW found{};
    const auto file = FindFirstFileW(pattern.c_str(), &found);
    if (file == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
    FindClose(file);
    return false;
}

bool Check_Snapshot(const std::wstring& debug, const std::string& text, DWORD code, const PROCESS_INFORMATION& process,
                    bool worker, bool noLog, bool collision)
{
    WIN32_FIND_DATAW found{};
    const auto find = FindFirstFileW((debug + L"\\snapshot-*").c_str(), &found);
    if (find == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    int snapshots = 0, untouched = 0;
    do {
        const auto name = std::wstring(found.cFileName);
        const auto folder = debug + L"\\" + name;
        const bool original = collision && name.size() == 26;
        ok &= (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            name.size() == ((collision && !original) ? 27 : 26) &&
            name.find_first_not_of(L"0123456789", 9) == std::wstring::npos;
        if (original) {
            ++untouched;
            ok &= Absent(folder + L"\\*.dmp") && Absent(folder + L"\\*.log") && Absent(folder + L"\\*.txt");
            continue;
        }
        ++snapshots;
        ok &= Absent(folder + L"\\*.tmp") && Check_Dump(folder + L"\\crash.dmp", text, code, process.dwThreadId, worker) &&
            Read((folder + L"\\except.txt").c_str()) == text;
        if (noLog) ok &= Absent(folder + L"\\debug.log");
        else {
            const auto source = debug + (worker ? L"\\debug." + std::to_wstring(process.dwProcessId) + L".log" : L"\\debug.log");
            const auto current = Read(source.c_str());
            ok &= current.find("current test session") != std::string::npos && Read((folder + L"\\debug.log").c_str()) == current;
        }
    } while (FindNextFileW(find, &found));
    FindClose(find);
    return ok && snapshots == 1 && untouched == (collision ? 1 : 0);
}

bool Parent(const wchar_t* root, const wchar_t* mode)
{
    childMode = mode;
    const bool textOnly = std::wcscmp(mode, L"text-only") == 0;
    const bool fallback = std::wcscmp(mode, L"fallback") == 0;
    const bool worker = std::wcscmp(mode, L"worker") == 0 || std::wcscmp(mode, L"worker-overflow") == 0;
    const bool overflow = std::wcscmp(mode, L"overflow") == 0 || std::wcscmp(mode, L"worker-overflow") == 0;
    const bool damagedScenario = std::wcscmp(mode, L"damaged-scenario") == 0;
    wchar_t directory[MAX_PATH], executable[MAX_PATH], latest[MAX_PATH], search[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, executable, MAX_PATH)) return false;
    if (swprintf_s(directory, L"%s\\%s", root, mode) < 0 ||
        !CreateDirectoryW(directory, nullptr)) return false;
    if (Mode(L"long-path")) {
        const auto length = std::wcslen(directory);
        if (length >= 202) return false;
        const auto extended = std::wstring(directory) + L"\\中文 " + std::wstring(202 - length, L'图');
        if (!CreateDirectoryW(extended.c_str(), nullptr)) return false;
        wcscpy_s(directory, extended.c_str());
    }
    const std::wstring run(directory);
    if (fallback) {
        const auto blocker = CreateFileW((run + L"\\Debug").c_str(), GENERIC_WRITE, 0,
            nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (blocker == INVALID_HANDLE_VALUE) return false;
        CloseHandle(blocker);
    } else if (Mode(L"no-log")) {
        if (!CreateDirectoryW((run + L"\\Debug").c_str(), nullptr)) return false;
        const auto old = CreateFileW((run + L"\\Debug\\debug.log").c_str(), GENERIC_WRITE, 0, nullptr,
            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (old == INVALID_HANDLE_VALUE) return false;
        DWORD bytes{};
        WriteFile(old, "previous", 8, &bytes, nullptr);
        CloseHandle(old);
        if (bytes != 8) return false;
    }
    std::wstring command = L"\"" + std::wstring(executable) + L"\" --" + mode;
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, directory, &startup, &process)) return false;
    CloseHandle(process.hThread);
    const bool finished = WaitForSingleObject(process.hProcess, 24000) == WAIT_OBJECT_0;
    if (!finished) TerminateProcess(process.hProcess, 5);
    DWORD exitCode = 0;
    const auto expectedCode = overflow ? EXCEPTION_STACK_OVERFLOW : EXCEPTION_ACCESS_VIOLATION;
    const bool correctExit = finished && GetExitCodeProcess(process.hProcess, &exitCode) && exitCode == expectedCode;
    CloseHandle(process.hProcess);
    if (fallback) wcscat_s(directory, L"\\YR-x64");
    const auto debug = std::wstring(directory) + L"\\Debug";
    swprintf_s(latest, L"%s\\except.txt", debug.c_str());
    const auto text = Read(latest);
    swprintf_s(search, L"%s\\Crash-*.txt", debug.c_str());
    WIN32_FIND_DATAW found{};
    const auto find = FindFirstFileW(search, &found);
    std::string archive;
    bool singleArchive = false;
    if (find != INVALID_HANDLE_VALUE) {
        wchar_t path[MAX_PATH];
        swprintf_s(path, L"%s\\%s", debug.c_str(), found.cFileName);
        archive = Read(path);
        singleArchive = !FindNextFileW(find, &found) && GetLastError() == ERROR_NO_MORE_FILES;
        FindClose(find);
    }
    const bool decline = Mode(L"decline") || Mode(L"close") || Mode(L"escape");
    const bool dialogOk = Absent(run + L"\\failed") && Absent(run + L"\\asked") == textOnly &&
        Absent(run + L"\\answered") == (decline || textOnly) &&
        Absent(run + L"\\opened") == !(Mode(L"main") || Mode(L"open-failed")) &&
        Absent(run + L"\\open-error") == !Mode(L"open-failed");
    const bool dumpOk = Absent(run + L"\\Reports") && Absent(run + L"\\except.txt") &&
        Absent(debug + L"\\*.dmp") && Absent(debug + L"\\*.tmp") &&
        (!textOnly || (text.find("已按设置关闭") != std::string::npos && text.find("可能涉及空指针") != std::string::npos)) &&
        (!Mode(L"no-log") || Read((debug + L"\\debug.log").c_str()) == "previous") &&
        (textOnly || decline || fallback ? Absent(debug + L"\\snapshot-*") :
            Check_Snapshot(debug, text, expectedCode, process, worker,
                Mode(L"no-log") || Mode(L"lost-log") || Mode(L"replaced-log"), Mode(L"collision")));
    const bool passed = correctExit && dialogOk && singleArchive && dumpOk && text == archive && text.starts_with("\xef\xbb\xbf") &&
        (overflow || (text.find("Stack trace:") != std::string::npos &&
            text.find("C0000005 / exception_report_game_check.exe+0x") != std::string::npos)) &&
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str() + 3, -1, nullptr, 0) &&
        text.find(overflow ? "调用栈空间耗尽" : "程序尝试读取无效或不可访问的内存") != std::string::npos &&
        text.find(damagedScenario ? "地图            未取得" : "REPORT-CHECK.MAP") != std::string::npos && text.find("4321") != std::string::npos &&
        text.find("12345") != std::string::npos && text.find(worker ? "其他线程" : "游戏主线程") != std::string::npos &&
        text.find(overflow ? "EXCEPTION_STACK_OVERFLOW" : "C0000005 (EXCEPTION_ACCESS_VIOLATION)") != std::string::npos &&
        text.find("【文件保存结果】") != std::string::npos && text.find("Release Build:") == std::string::npos;
    std::printf("%s production %ls report, original exit code %08lX\n", passed ? "PASS" : "FAIL", mode, exitCode);
    if (!passed) std::printf("exit %d dialog %d single archive %d dump %d text %zu archive %zu\n",
        correctExit, dialogOk, singleArchive, dumpOk, text.size(), archive.size());
    return passed;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2) childMode = argv[1] + 2;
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
    bool ok = true;
    for (const auto mode : {L"main", L"worker", L"overflow", L"worker-overflow", L"damaged-scenario",
            L"text-only", L"fallback", L"decline", L"close", L"no-log", L"lost-log", L"collision",
            L"relocated", L"open-failed", L"early", L"long-path", L"escape", L"replaced-log", L"active-log"})
        ok &= Parent(root, mode);
    char output[MAX_PATH * 3]{};
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, root, -1, output, sizeof(output), nullptr, nullptr);
    SetConsoleOutputCP(CP_UTF8);
    std::printf("Test artifacts retained at %s\n", output);
    return ok ? 0 : 1;
}
