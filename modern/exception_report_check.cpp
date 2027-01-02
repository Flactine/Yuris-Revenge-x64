// SPDX-License-Identifier: GPL-3.0-or-later
#include "exception_report.h"
#include "crash_index.h"

#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

extern "C" __declspec(dllexport) __declspec(noinline) unsigned char Crash_On_Read(const volatile unsigned char* address)
{
    return *address;
}

namespace {

char exceptionText[65536];
ULONG_PTR exceptionAddress = 0;
DWORD64 instructionPointer = 0;

int Capture_Exception(EXCEPTION_POINTERS* exception)
{
    exceptionAddress = reinterpret_cast<ULONG_PTR>(exception->ExceptionRecord->ExceptionAddress);
    instructionPointer = exception->ContextRecord->Rip;
    ExceptionReport::Format(exceptionText, sizeof(exceptionText), exception);
    return EXCEPTION_EXECUTE_HANDLER;
}

bool Catch_Access_Violation(void* page)
{
    __try {
        Crash_On_Read(static_cast<const volatile unsigned char*>(page));
    } __except (Capture_Exception(GetExceptionInformation())) {
        return true;
    }
    return false;
}

bool Check_Index()
{
    using namespace CrashIndex;
    struct Sample {
        Header header;
        Function fn;
        Line line;
        File file;
        char text[12];
    } sample{{Version, {0x53445352, {}, 2}, 1, 1, 1, 12}, {20, 10, 0}, {22, 3, 0, 91}, {4}, "Run\0foo.cpp"};
    const auto id = sample.header.pdb;
    auto wrong = id;
    ++wrong.age;
    const auto site = Lookup(&sample.header, sizeof(sample), id, 23);
    if (!site.function || !site.file || std::strcmp(site.function, "Run") || std::strcmp(site.file, "foo.cpp") ||
        site.displacement != 3 || site.line != 91 || Lookup(&sample.header, sizeof(sample), wrong, 23).function ||
        Lookup(&sample.header, sizeof(sample), id, 25).file || Lookup(&sample.header, sizeof(sample), id, 30).function ||
        Lookup(&sample.header, sizeof(sample) - 1, id, 23).file) return false;
    sample.fn.name = 12;
    return !Lookup(&sample.header, sizeof(sample), id, 23).function;
}

bool Check_Live_Exception()
{
    void* page = VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_NOACCESS);
    if (!page) return false;
    const auto accessAddress = reinterpret_cast<ULONG_PTR>(page);
    const bool caught = Catch_Access_Violation(page);
    VirtualFree(page, 0, MEM_RELEASE);
    if (!caught || accessAddress <= 0xFFFFFFFFull || exceptionAddress <= 0xFFFFFFFFull) return false;

    char expectedException[64];
    char expectedAccess[64];
    char expectedRip[64];
    std::snprintf(expectedException, sizeof(expectedException), "Exception address: %016llX", exceptionAddress);
    std::snprintf(expectedAccess, sizeof(expectedAccess), "Access address: %016llX (read)", accessAddress);
    std::snprintf(expectedRip, sizeof(expectedRip), "RIP=%016llX", instructionPointer);
    return std::strstr(exceptionText, "尤里的复仇 x64 异常退出报告") == exceptionText
        && std::strstr(exceptionText, "程序尝试读取无效或不可访问的内存")
        && std::strstr(exceptionText, "原因判断        尚未确定")
        && std::strstr(exceptionText, "【如何反馈】") < std::strstr(exceptionText, "【技术详情】")
        && std::strstr(exceptionText, "C0000005 (EXCEPTION_ACCESS_VIOLATION)")
        && std::strstr(exceptionText, expectedException)
        && std::strstr(exceptionText, expectedAccess)
        && std::strstr(exceptionText, expectedRip)
        && std::strstr(exceptionText, "Instruction bytes:")
        && std::strstr(exceptionText, "yr_exception_report_check.exe+0x")
        && std::strstr(exceptionText, "源码提交")
#ifdef YR_CHECK_CRASH_INDEX
        && std::strstr(exceptionText, "故障指令位于")
        && std::strstr(exceptionText, "exception_report_check.cpp 第")
#endif
        && std::strstr(exceptionText, "Crash_On_Read+0x")
        && std::strstr(exceptionText, "#01 ")
        && std::strstr(exceptionText, "【诊断完整性】")
        && !std::strstr(exceptionText, "Release Build:");
}

bool Check_Fallback()
{
    EXCEPTION_RECORD record{};
    record.ExceptionCode = EXCEPTION_IN_PAGE_ERROR;
    record.ExceptionAddress = reinterpret_cast<void*>(0x0000123456789ABCull);
    record.NumberParameters = 3;
    record.ExceptionInformation[0] = 8;
    record.ExceptionInformation[1] = 0x0000112233445566ull;
    record.ExceptionInformation[2] = 0xC0000185;
    CONTEXT context{};
    context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    context.Rip = reinterpret_cast<ULONG_PTR>(record.ExceptionAddress);
    context.R15 = 0xFACE00FF12345678ull;
    const EXCEPTION_POINTERS exception{&record, &context};
    char report[65536];
    ExceptionReport::Format(report, sizeof(report), &exception);
    if (!std::strstr(report, "Exception address: 0000123456789ABC")
        || !std::strstr(report, "Access address: 0000112233445566 (execute)")
        || !std::strstr(report, "In-page status: C0000185")
        || !std::strstr(report, "R15=FACE00FF12345678")
        || !std::strstr(report, "Instruction bytes unavailable.")
        || !std::strstr(report, "#00 0000123456789ABC\r\n")) return false;

    record.ExceptionCode = EXCEPTION_STACK_OVERFLOW;
    ExceptionReport::Format(report, sizeof(report), &exception);
    if (!std::strstr(report, "EXCEPTION_STACK_OVERFLOW")
        || !std::strstr(report, "调用栈空间耗尽")
        || !std::strstr(report, "RIP=0000123456789ABC")
        || std::strstr(report, "Stack trace:")) return false;

    ExceptionReport::Format(report, sizeof(report), nullptr);
    if (!std::strstr(report, "Exception record unavailable")
        || !std::strstr(report, "register context unavailable")) return false;

    record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    for (const auto operation : {ULONG_PTR(0), ULONG_PTR(1), ULONG_PTR(8), ULONG_PTR(99)}) {
        record.ExceptionInformation[0] = operation;
        ExceptionReport::Format(report, sizeof(report), &exception);
        const auto* explanation = operation == 0 ? "读取无效" : operation == 1 ? "写入无效" :
            operation == 8 ? "执行不可执行" : "访问方向未取得";
        if (!std::strstr(report, explanation)) return false;
    }
    for (const auto address : {ULONG_PTR(0), ULONG_PTR(0x20), ULONG_PTR(0x10000)}) {
        record.ExceptionInformation[0] = 0;
        record.ExceptionInformation[1] = address;
        ExceptionReport::Format(report, sizeof(report), &exception);
        if ((std::strstr(report, "可能涉及空指针") != nullptr) != (address < 0x10000)) return false;
    }
    record.ExceptionCode = 0xE1239876;
    ExceptionReport::Format(report, sizeof(report), &exception);
    if (!std::strstr(report, "发生未处理异常") || !std::strstr(report, "E1239876")) return false;
    return true;
}

bool Valid_Utf8(const char* text)
{
    return !*text || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0) != 0;
}

bool Check_Encoding_And_Limits()
{
    // Every byte boundary includes cuts inside Chinese code points and the
    // truncation marker. No game objects or symbol helpers are needed here.
    for (std::size_t capacity = 0; capacity < 2048; ++capacity) {
        char buffer[2049];
        std::memset(buffer, '!', sizeof(buffer));
        ExceptionReport::Format(buffer, capacity, nullptr);
        if (buffer[capacity] != '!' || (capacity && (!std::memchr(buffer, '\0', capacity) || !Valid_Utf8(buffer)))) return false;
    }
    char buffer[65536];
    ExceptionReport::GameContext game;
    game.available = game.inMatch = true;
    game.frame = 1234;
    game.session = 5;
    game.seed = 12345;
    game.mainThread = GetCurrentThreadId();
    std::wcscpy(game.map, L"private-folder\\测试地图.map");
    ExceptionReport::Format(buffer, sizeof(buffer), nullptr, &game);
    return Valid_Utf8(buffer) && !std::strstr(buffer, "private-folder") &&
        std::strstr(buffer, "测试地图.map") && std::strstr(buffer, "12345") &&
        std::strstr(buffer, "游戏主线程") && std::strstr(buffer, "1234");
}

std::string Read_Text(const wchar_t* path)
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

bool Check_Files()
{
    wchar_t root[MAX_PATH], archiveDirectory[MAX_PATH], latest[MAX_PATH];
    if (swprintf_s(root, L"异常报告测试-%lu", GetCurrentProcessId()) < 0 || !CreateDirectoryW(root, nullptr)) return false;
    swprintf_s(archiveDirectory, L"%s\\Debug", root);
    swprintf_s(latest, L"%s\\Debug\\except.txt", root);
    auto first = ExceptionReport::Save(exceptionText, root);
    auto original = Read_Text(first.archive);
    const auto second = ExceptionReport::Save("第二份报告\r\n", root);
    const auto recent = Read_Text(latest);
    bool ok = !first.archiveError && !first.latestError && !second.archiveError && !second.latestError &&
        std::wcscmp(first.archive, second.archive) != 0 && original == Read_Text(first.archive) &&
        original.starts_with("\xef\xbb\xbf") && Valid_Utf8(original.c_str() + 3) &&
        original.find("异常报告测试-")==std::string::npos &&
        recent.starts_with("\xef\xbb\xbf第二份报告") && std::strstr(original.c_str(), "【文件保存结果】") &&
        original.find("Debug\\except.txt") != std::string::npos && original.find("Reports\\") == std::string::npos;
    DeleteFileW(first.archive);
    DeleteFileW(second.archive);
    // A long path can still fit the latest report even when it cannot fit
    // the timestamped archive. Keep its readable failure status.
    wchar_t full[MAX_PATH]{};
    const auto length = GetFullPathNameW(root, MAX_PATH, full, nullptr);
    if (!length || length >= 224) return false;
    std::wstring longRoot = std::wstring(full) + L"\\" + std::wstring(224 - length, L'x');
    if (!CreateDirectoryW(longRoot.c_str(), nullptr)) return false;
    const auto fallback = ExceptionReport::Save(exceptionText, longRoot.c_str());
    ok &= fallback.archiveError == ERROR_FILENAME_EXCED_RANGE && !fallback.latestError &&
        Read_Text(fallback.latest).find("正文未完整写入") != std::string::npos;
    DeleteFileW(fallback.latest);
    RemoveDirectoryW((longRoot + L"\\Debug").c_str());
    RemoveDirectoryW(longRoot.c_str());
    const auto lock = CreateFileW(latest, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock == INVALID_HANDLE_VALUE) ok = false;
    const auto locked = ExceptionReport::Save(exceptionText, root);
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    ok &= !locked.archiveError && locked.latestError == ERROR_SHARING_VIOLATION &&
        Read_Text(locked.archive).find("最近报告        正文未完整写入") != std::string::npos;
    DeleteFileW(locked.archive);
    DeleteFileW(latest);
    RemoveDirectoryW(archiveDirectory);
    const auto blocker = CreateFileW(archiveDirectory, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (blocker == INVALID_HANDLE_VALUE) ok = false;
    else CloseHandle(blocker);
    const auto blocked = ExceptionReport::Save(exceptionText, root);
    ok &= blocked.archiveError == ERROR_DIRECTORY && blocked.latestError == ERROR_DIRECTORY;
    DeleteFileW(archiveDirectory);
    RemoveDirectoryW(root);
    const auto missing = ExceptionReport::Save(exceptionText, L"不存在的报告父目录\\不存在的目录");
    return ok && missing.archiveError && missing.latestError;
}

} // namespace

int main(int argc, char** argv)
{
    if (!Check_Live_Exception()) {
        std::fprintf(stderr, "Live exception report failed validation.\n%s", exceptionText);
        return 1;
    }
    if (!Check_Fallback()) {
        std::fputs("Exception report fallback failed validation.\n", stderr);
        return 1;
    }
    if (!Check_Index() || !Check_Encoding_And_Limits() || !Check_Files()) {
        std::fputs("UTF-8, bounds, archive or write-failure regression failed.\n", stderr);
        return 1;
    }
    if (argc == 2 && std::strcmp(argv[1], "--sample") == 0) {
        const auto saved = ExceptionReport::Save(exceptionText);
        if (saved.archiveError || saved.latestError) return 1;
    }
    SetConsoleOutputCP(CP_UTF8);
    std::puts(exceptionText);
    return 0;
}
