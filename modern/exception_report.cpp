// SPDX-License-Identifier: GPL-3.0-or-later
#include "exception_report.h"
#include "crash_index.h"
#if __has_include("yr_crash_revision.h")
#include "yr_crash_revision.h"
#else
#define YR_CRASH_REVISION "unversioned"
#endif
#include "exception_dialog.h"
#include "windows_file.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <dbghelp.h>

namespace {

wchar_t gameDirectory[MAX_PATH]{};

struct Report {
    char* next;
    std::size_t remaining;
    bool truncated = false;

    void Append(const char* format, ...)
    {
        if (remaining <= 1) { truncated = true; return; }

        va_list args;
        va_start(args, format);
        const int count = std::vsnprintf(next, remaining, format, args);
        va_end(args);
        if (count < 0) {
            *next = '\0';
            return;
        }

        const auto length = static_cast<std::size_t>(count);
        const auto used = length < remaining ? length : remaining - 1;
        truncated |= length >= remaining;
        next += used;
        remaining -= used;
    }

    void Finish(char* begin, std::size_t capacity)
    {
        if (!truncated) return;
        constexpr char marker[] = "\r\n[报告已截断，部分技术信息未保存]\r\n";
        const auto markerLength = sizeof(marker) - 1;
        auto used = static_cast<std::size_t>(next - begin);
        const bool fits = capacity > markerLength;
        if (fits && used > capacity - 1 - markerLength) used = capacity - 1 - markerLength;
        // Cut before an incomplete UTF-8 code point, including tiny buffers.
        auto edge = used;
        while (edge && (static_cast<unsigned char>(begin[edge - 1]) & 0xc0) == 0x80) --edge;
        if (edge) {
            const auto lead = static_cast<unsigned char>(begin[edge - 1]);
            const unsigned need = lead >= 0xf0 ? 4 : lead >= 0xe0 ? 3 : lead >= 0xc0 ? 2 : 1;
            if (used - edge + 1 < need) used = edge - 1;
        }
        if (fits) { std::memcpy(begin + used, marker, markerLength); used += markerLength; }
        begin[used] = '\0';
    }
};

void Utf8(const wchar_t* value, char* output, int capacity)
{
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, output, capacity, nullptr, nullptr))
        output[0] = '\0';
}

const wchar_t* Leaf(const wchar_t* path)
{
    const auto* back = std::wcsrchr(path, L'\\');
    const auto* last = std::wcsrchr(back ? back + 1 : path, L'/');
    return last ? last + 1 : back ? back + 1 : path;
}

const char* Explanation(const EXCEPTION_RECORD* record)
{
    if (!record) return "未取得异常记录，无法判断故障类型。";
    switch (record->ExceptionCode) {
    case EXCEPTION_ACCESS_VIOLATION:
        if (record->NumberParameters >= 2) {
            switch (record->ExceptionInformation[0]) {
            case 0: return "程序尝试读取无效或不可访问的内存。";
            case 1: return "程序尝试写入无效或不可写的内存。";
            case 8: return "程序尝试执行不可执行的内存。";
            }
        }
        return "发生内存访问异常，访问方向未取得。";
    case EXCEPTION_STACK_OVERFLOW: return "线程的调用栈空间耗尽。仅凭此信息无法确认是否发生递归。";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "计算时发生除以零异常。";
    case EXCEPTION_IN_PAGE_ERROR: return "系统无法调入程序所访问的内存页。底层状态码见技术详情。";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "程序执行了处理器无法识别或不允许执行的指令。";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "系统报告数组访问越界。";
    case EXCEPTION_BREAKPOINT: return "程序触发了断点异常。";
    default: return "程序发生未处理异常。异常代码见技术详情。";
    }
}

const char* Session_Name(int session)
{
    switch (session) {
    case 0: return "战役";
    case 3: return "局域网";
    case 4: return "互联网";
    case 5: return "遭遇战";
    default: return "其他或未识别";
    }
}

void Append_Identity(Report& report)
{
    wchar_t path[MAX_PATH]{};
    char name[MAX_PATH * 3]{};
    if (GetModuleFileNameW(nullptr, path, MAX_PATH)) {
        const auto* slash = std::wcsrchr(path, L'\\');
        Utf8(slash ? slash + 1 : path, name, sizeof(name));
    }
    report.Append("程序            %s（原生 x64）\r\n", *name ? name : "文件名未取得");
    report.Append("源码提交        %s\r\n", YR_CRASH_REVISION);
    const auto base = reinterpret_cast<ULONG_PTR>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(base), &dos, sizeof(dos), nullptr) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 || dos.e_lfanew > 1024 * 1024 ||
        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(base + dos.e_lfanew), &nt, sizeof(nt), nullptr) ||
        nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        report.Append("程序标识        未取得，反馈时请保留本次使用的程序文件。\r\n");
        return;
    }
    report.Append("程序标识        PE %08lX / 映像大小 %08lX\r\n",
        nt.FileHeader.TimeDateStamp, nt.OptionalHeader.SizeOfImage);
    CrashIndex::Identity cv{};
    if (CrashIndex::Identify(reinterpret_cast<HMODULE>(base), cv)) {
        const auto& g = cv.guid;
        report.Append("符号匹配标识    %08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X / %lu\r\n",
            g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
            g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7], cv.age);
        return;
    }
    report.Append("符号匹配标识    程序未嵌入可读取的 PDB 标识。\r\n");
}

// No disk access, allocations or DbgHelp on the failing thread. A fault
// in optional symbol metadata must not suppress the primary crash report.
CrashIndex::Site Embedded(HMODULE module, DWORD64 address)
{
    __try {
        return CrashIndex::Resolve(module, DWORD(address - reinterpret_cast<ULONG_PTR>(module)));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

unsigned Append_Location(Report& report, const CrashIndex::Site& site)
{
    report.Append(" %s+0x%lX", site.function, site.displacement);
    if (!site.file) return 1;
    report.Append(" [%s 第 %lu 行]", site.file, site.line);
    return 3;
}

// A module-relative location can be compared across ASLR sessions of one
// build, even when DbgHelp is unavailable or the player has no symbols.
void Append_Site(Report& report, const EXCEPTION_RECORD& record)
{
    MEMORY_BASIC_INFORMATION region{};
    if (!record.ExceptionAddress ||
        !VirtualQuery(record.ExceptionAddress, &region, sizeof(region)) || region.Type != MEM_IMAGE) return;
    wchar_t path[MAX_PATH]{};
    const auto size = GetModuleFileNameW(static_cast<HMODULE>(region.AllocationBase), path, MAX_PATH);
    if (!size || size >= MAX_PATH) return;
    char name[MAX_PATH * 3]{};
    Utf8(Leaf(path), name, sizeof(name));
    const auto offset = reinterpret_cast<ULONG_PTR>(record.ExceptionAddress) -
                        reinterpret_cast<ULONG_PTR>(region.AllocationBase);
    if (*name) report.Append("故障位置        %08lX / %s+0x%llX\r\n", record.ExceptionCode, name, offset);
    const auto site = Embedded(static_cast<HMODULE>(region.AllocationBase),
                               reinterpret_cast<ULONG_PTR>(record.ExceptionAddress));
    if (site.function) {
        report.Append("故障指令位于   ");
        Append_Location(report, site);
        report.Append("\r\n");
    }
}

void Append_Summary(Report& report, const EXCEPTION_RECORD* record, const ExceptionReport::GameContext* game)
{
    SYSTEMTIME time{};
    GetLocalTime(&time);
    report.Append("尤里的复仇 x64 异常退出报告\r\n\r\n"
        "【先看这里】\r\n"
        "已确认的现象    %s\r\n"
        "原因判断        尚未确定。发生异常的位置不一定是最初造成错误的位置。\r\n"
        "记录时间        %04u-%02u-%02u %02u:%02u:%02u.%03u（本机时间）\r\n"
        "进程 / 线程     %lu / %lu\r\n",
        Explanation(record), time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
        time.wMilliseconds, GetCurrentProcessId(), GetCurrentThreadId());
    if (record && record->ExceptionCode != EXCEPTION_STACK_OVERFLOW) Append_Site(report, *record);
    if (record && record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
        record->NumberParameters >= 2 && record->ExceptionInformation[1] < 0x10000) {
        report.Append("低地址访问      0x%llX，可能涉及空指针或其成员，需结合出错指令确认。\r\n",
            record->ExceptionInformation[1]);
    }
    if (game && game->available) {
        report.Append("游戏状态        %s\r\n", game->inMatch ? "已进入对局，具体操作未记录。" : "未处于活动对局，可能在启动、菜单或退出阶段。");
        if (game->inMatch) {
            char map[MAX_PATH * 3]{};
            Utf8(Leaf(game->map), map, sizeof(map));
            report.Append("地图            %s\r\n游戏帧          %d\r\n随机种子        %u\r\n对局类型        %s（%d）\r\n",
                *map ? map : "未取得", game->frame, game->seed, Session_Name(game->session), game->session);
        }
        if (game->mainThread) report.Append("出错线程        %s\r\n", game->mainThread == GetCurrentThreadId() ? "游戏主线程" : "其他线程");
    } else report.Append("游戏状态        未提供游戏状态，不能从异常代码推断当时的操作。\r\n");
    if (!record || record->ExceptionCode != EXCEPTION_STACK_OVERFLOW) Append_Identity(report);
    else report.Append("程序标识        栈空间耗尽，跳过模块及符号查询。\r\n");
    report.Append("\r\n【如何反馈】\r\n"
        "请提供本报告全文，并描述崩溃前的操作、是否可以复现及使用的地图或 MOD。\r\n"
        "请查看 Debug\\except.txt。游戏目录不可写时请查看 %%LOCALAPPDATA%%\\YR-x64\\Debug。\r\n"
        "如果报告缺少函数名或源码行，需要开发者使用与本程序匹配的 PDB 调试符号继续定位。\r\n"
        "下面的十六进制地址和寄存器供开发者排查，普通玩家无需逐项解读。\r\n"
        "\r\n【技术详情】\r\n");
}

const char* Exception_Name(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_BREAKPOINT: return "EXCEPTION_BREAKPOINT";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DENORMAL_OPERAND: return "EXCEPTION_FLT_DENORMAL_OPERAND";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_FLT_INEXACT_RESULT: return "EXCEPTION_FLT_INEXACT_RESULT";
    case EXCEPTION_FLT_INVALID_OPERATION: return "EXCEPTION_FLT_INVALID_OPERATION";
    case EXCEPTION_FLT_OVERFLOW: return "EXCEPTION_FLT_OVERFLOW";
    case EXCEPTION_FLT_STACK_CHECK: return "EXCEPTION_FLT_STACK_CHECK";
    case EXCEPTION_FLT_UNDERFLOW: return "EXCEPTION_FLT_UNDERFLOW";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_INT_OVERFLOW: return "EXCEPTION_INT_OVERFLOW";
    case EXCEPTION_INVALID_DISPOSITION: return "EXCEPTION_INVALID_DISPOSITION";
    case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
    case EXCEPTION_PRIV_INSTRUCTION: return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_SINGLE_STEP: return "EXCEPTION_SINGLE_STEP";
    case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW";
    default: return "Unknown exception";
    }
}

void Append_Exception(Report& report, const EXCEPTION_RECORD& record)
{
    report.Append("Error code: %08lX (%s)\r\nException address: %016llX\r\n",
        record.ExceptionCode, Exception_Name(record.ExceptionCode),
        reinterpret_cast<ULONG_PTR>(record.ExceptionAddress));

    const bool inPageError = record.ExceptionCode == EXCEPTION_IN_PAGE_ERROR;
    if ((record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || inPageError)
        && record.NumberParameters >= 2) {
        const auto operation = record.ExceptionInformation[0];
        const char* access = "unknown";
        switch (operation) {
        case 0: access = "read"; break;
        case 1: access = "write"; break;
        case 8: access = "execute"; break;
        }
        report.Append("Access address: %016llX (%s)\r\n", record.ExceptionInformation[1], access);
    }
    if (inPageError && record.NumberParameters >= 3) {
        report.Append("In-page status: %08lX\r\n", static_cast<DWORD>(record.ExceptionInformation[2]));
    }
}

template<typename Function>
Function Find_Procedure(HMODULE library, const char* name)
{
    return reinterpret_cast<Function>(GetProcAddress(library, name));
}

// DbgHelp keeps process-wide state. A second report can still print raw context.
std::atomic_flag symbolFunctionsBusy{};

class Symbols {
public:
    Symbols()
    {
        acquired = !symbolFunctionsBusy.test_and_set(std::memory_order_acquire);
        if (!acquired) return;

        library = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!library) return;

        const auto initialize = Find_Procedure<decltype(&SymInitializeW)>(library, "SymInitializeW");
        cleanup = Find_Procedure<decltype(&SymCleanup)>(library, "SymCleanup");
        const auto getOptions = Find_Procedure<decltype(&SymGetOptions)>(library, "SymGetOptions");
        setOptions = Find_Procedure<decltype(&SymSetOptions)>(library, "SymSetOptions");
        fromAddress = Find_Procedure<decltype(&SymFromAddrW)>(library, "SymFromAddrW");
        fromLine = Find_Procedure<decltype(&SymGetLineFromAddrW64)>(library, "SymGetLineFromAddrW64");
        walk = Find_Procedure<decltype(&StackWalk64)>(library, "StackWalk64");
        functionTable = Find_Procedure<decltype(&SymFunctionTableAccess64)>(library, "SymFunctionTableAccess64");
        moduleBase = Find_Procedure<decltype(&SymGetModuleBase64)>(library, "SymGetModuleBase64");
        if (!initialize || !cleanup || !getOptions || !setOptions) return;

        const auto currentProcess = GetCurrentProcess();
        if (!DuplicateHandle(currentProcess, currentProcess, currentProcess, &process,
                             0, FALSE, DUPLICATE_SAME_ACCESS)) return;

        wchar_t executable[MAX_PATH];
        const auto length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
        auto* slash = length > 0 && length < MAX_PATH ? std::wcsrchr(executable, L'\\') : nullptr;
        if (slash) slash[1] = '\0';
        previousOptions = getOptions();
        setOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_LOAD_LINES |
                   SYMOPT_NO_PROMPTS | SYMOPT_IGNORE_NT_SYMPATH);
        optionsChanged = true;
        ready = initialize(process, slash ? executable : L".", TRUE) != FALSE;
    }

    ~Symbols()
    {
        if (ready) cleanup(process);
        if (optionsChanged) setOptions(previousOptions);
        if (process) CloseHandle(process);
        if (library) FreeLibrary(library);
        if (acquired) symbolFunctionsBusy.clear(std::memory_order_release);
    }

    Symbols(const Symbols&) = delete;
    Symbols& operator=(const Symbols&) = delete;

    bool Find(DWORD64 address, PSYMBOL_INFOW symbol, DWORD64& displacement) const
    {
        return ready && fromAddress && fromAddress(process, address, &displacement, symbol);
    }

    bool Walk(HANDLE thread, STACKFRAME64& frame, CONTEXT& context) const
    {
        return ready && walk && functionTable && moduleBase
            && thread && walk(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context,
                    nullptr, functionTable, moduleBase, nullptr);
    }

    bool Line(DWORD64 address, IMAGEHLP_LINEW64& line) const
    {
        DWORD displacement = 0;
        return ready && fromLine && fromLine(process, address, &displacement, &line);
    }

    bool Ready() const { return ready; }

private:
    HMODULE library = nullptr;
    HANDLE process = nullptr;
    decltype(&SymCleanup) cleanup = nullptr;
    decltype(&SymSetOptions) setOptions = nullptr;
    decltype(&SymFromAddrW) fromAddress = nullptr;
    decltype(&SymGetLineFromAddrW64) fromLine = nullptr;
    decltype(&StackWalk64) walk = nullptr;
    decltype(&SymFunctionTableAccess64) functionTable = nullptr;
    decltype(&SymGetModuleBase64) moduleBase = nullptr;
    DWORD previousOptions = 0;
    bool acquired = false;
    bool optionsChanged = false;
    bool ready = false;
};

unsigned Append_Frame(Report& report, const Symbols& symbols, unsigned index, DWORD64 address)
{
    report.Append("  #%02u %016llX", index, address);
    unsigned resolved = 0;

    HMODULE module = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(address), &module)) {
        wchar_t modulePath[MAX_PATH]{};
        const auto length = GetModuleFileNameW(module, modulePath, MAX_PATH);
        const auto offset = address - reinterpret_cast<ULONG_PTR>(module);
        if (length > 0 && length < MAX_PATH) {
            const auto* slash = std::wcsrchr(modulePath, L'\\');
            char name[MAX_PATH * 3]{};
            Utf8(slash ? slash + 1 : modulePath, name, sizeof(name));
            report.Append(" %s+0x%llX", *name ? name : "[模块名无法转换]", offset);
        } else {
            report.Append(" module %016llX+0x%llX", reinterpret_cast<ULONG_PTR>(module), offset);
        }
    }

    // Keep the raw PC/RVA above. Caller frames hold the return address
    // after CALL; the previous byte belongs to the call instruction itself.
    const DWORD64 lookup = index && module && address > reinterpret_cast<ULONG_PTR>(module)
        ? address - 1 : address;
    const auto site = module ? Embedded(module, lookup) : CrashIndex::Site{};
    if (site.file) {
        resolved = Append_Location(report, site);
        report.Append("\r\n");
        return resolved;
    }
    constexpr ULONG symbolCapacity = 256;
    alignas(SYMBOL_INFOW) unsigned char storage[sizeof(SYMBOL_INFOW) + symbolCapacity * sizeof(wchar_t)] = {};
    auto* symbol = reinterpret_cast<PSYMBOL_INFOW>(storage);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFOW);
    symbol->MaxNameLen = symbolCapacity;
    DWORD64 displacement = 0;
    // With export-only symbols, DbgHelp may return the nearest preceding export.
    if (symbols.Find(lookup, symbol, displacement)
        && (displacement == 0 || displacement < symbol->Size)) {
        char name[symbolCapacity * 3]{};
        Utf8(symbol->Name, name, sizeof(name));
        report.Append(" %s+0x%llX", *name ? name : "[函数名无法转换]", displacement);
        resolved = 1;
    } else if (site.function) {
        resolved = Append_Location(report, site);
    }
    IMAGEHLP_LINEW64 line{};
    line.SizeOfStruct = sizeof(line);
    if (symbols.Line(lookup, line) && line.FileName && line.LineNumber) {
        char file[MAX_PATH * 3]{};
        Utf8(Leaf(line.FileName), file, sizeof(file));
        if (*file) { report.Append(" [%s 第 %lu 行]", file, line.LineNumber); resolved |= 2; }
    }
    report.Append("\r\n");
    return resolved;
}

// Keeping the unwind state in a separate frame avoids reserving it for stack overflows.
__declspec(noinline) void Append_Stack(Report& report, const CONTEXT& captured, HANDLE thread)
{
    const Symbols symbols;
    CONTEXT context = captured;
    STACKFRAME64 frame{};
    frame.AddrPC = {context.Rip, 0, AddrModeFlat};
    frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
    frame.AddrFrame = {context.Rsp, 0, AddrModeFlat};

    report.Append("Stack trace:\r\n"
        "首帧按异常指令定位，其余帧按返回地址前一字节定位。优化、内联和同码折叠可能影响归属。\r\n");
    unsigned resolved = Append_Frame(report, symbols, 0, captured.Rip);
    unsigned names = resolved & 1;
    unsigned lines = (resolved >> 1) & 1;
    unsigned index = 1;
    auto previousPC = captured.Rip;
    auto previousSP = captured.Rsp;
    for (unsigned step = 0; index < 32 && step < 32 && report.remaining > 1; ++step) {
        if (!symbols.Walk(thread, frame, context) || !frame.AddrPC.Offset) break;
        const auto pc = frame.AddrPC.Offset;
        const auto sp = frame.AddrStack.Offset;
        if (pc == previousPC && sp == previousSP) {
            // The first step can return the captured frame, which is already printed.
            if (step == 0) continue;
            break;
        }
        resolved = Append_Frame(report, symbols, index++, pc);
        names += resolved & 1;
        lines += (resolved >> 1) & 1;
        previousPC = pc;
        previousSP = sp;
    }
    report.Append("\r\n【诊断完整性】\r\n"
        "调用栈          已记录 %u 层，最多 32 层。停止展开不代表已经找到根因。\r\n"
        "函数名          已解析 %u 层。\r\n源码位置        已解析 %u 层。\r\n",
        index, names, lines);
    if (!symbols.Ready()) report.Append("符号服务        DbgHelp 未能初始化，仍保留原始地址和可用的内嵌信息。\r\n");
    if (!lines) report.Append("定位提示        未取得匹配的源码行信息，请保留同一构建的 EXE 和 PDB。\r\n");
}

// Symbol helpers are optional. A secondary fault must not discard the summary
// and captured register data or replace the original game exception.
bool Append_Stack_Protected(Report& report, const CONTEXT& captured, HANDLE thread)
{
    __try { Append_Stack(report, captured, thread); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void Append_Instruction_Bytes(Report& report, DWORD64 address)
{
    unsigned char bytes[32];
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), bytes, sizeof(bytes), nullptr)) {
        report.Append("Instruction bytes unavailable.\r\n");
        return;
    }

    report.Append("Instruction bytes:");
    for (const auto byte : bytes) report.Append(" %02X", static_cast<unsigned int>(byte));
    report.Append("\r\n");
}

void Format_Text(char* destination, std::size_t capacity, const EXCEPTION_POINTERS* exception,
                 const ExceptionReport::GameContext* game, bool deferStack)
{
    if (!destination || capacity == 0) return;
    destination[0] = '\0';
    Report report{destination, capacity};
    const auto* record = exception ? exception->ExceptionRecord : nullptr;
    const auto* context = exception ? exception->ContextRecord : nullptr;

    Append_Summary(report, record, game);

    if (record) Append_Exception(report, *record);
    else report.Append("Exception record unavailable.\r\n");

    if (!context) {
        report.Append("x64 register context unavailable.\r\n");
        report.Append("\r\n【诊断完整性】\r\n未取得寄存器上下文，无法展开调用栈。\r\n");
        report.Finish(destination, capacity);
        return;
    }

    const bool hasControl = (context->ContextFlags & CONTEXT_CONTROL) == CONTEXT_CONTROL;
    const bool hasInteger = (context->ContextFlags & CONTEXT_INTEGER) == CONTEXT_INTEGER;
    report.Append("\r\nx64 register context (flags %08lX):\r\n", context->ContextFlags);
    if (hasControl) {
        report.Append("RIP=%016llX RSP=%016llX EFLAGS=%08lX\r\n",
            context->Rip, context->Rsp, context->EFlags);
    }
    if (hasInteger) {
        report.Append("RAX=%016llX RBX=%016llX RCX=%016llX RDX=%016llX\r\n",
            context->Rax, context->Rbx, context->Rcx, context->Rdx);
        report.Append("RSI=%016llX RDI=%016llX RBP=%016llX\r\n",
            context->Rsi, context->Rdi, context->Rbp);
        report.Append("R8 =%016llX R9 =%016llX R10=%016llX R11=%016llX\r\n",
            context->R8, context->R9, context->R10, context->R11);
        report.Append("R12=%016llX R13=%016llX R14=%016llX R15=%016llX\r\n",
            context->R12, context->R13, context->R14, context->R15);
    }

    if (hasControl && context->Rip && report.remaining > 1
        && (!record || record->ExceptionCode != EXCEPTION_STACK_OVERFLOW)) {
        Append_Instruction_Bytes(report, context->Rip);
        if (!deferStack && !Append_Stack_Protected(report, *context, GetCurrentThread()))
            report.Append("\r\n【诊断完整性】\r\n调用栈解析发生异常，已保留此前记录的基础信息。\r\n");
    }
    else report.Append("\r\n【诊断完整性】\r\n调用栈未展开，可能因为栈空间耗尽或控制寄存器缺失。\r\n");
    report.Finish(destination, capacity);
}

DWORD Write_Bytes(HANDLE file, const char* text, DWORD length)
{
    DWORD written = 0;
    if (!WriteFile(file, text, length, &written, nullptr)) {
        const auto error = GetLastError();
        return error ? error : ERROR_WRITE_FAULT;
    }
    return written == length ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

DWORD Write_Text(HANDLE file, const char* text)
{
    constexpr char bom[] = "\xef\xbb\xbf";
    const auto error = Write_Bytes(file, bom, sizeof(bom) - 1);
    return error ? error : Write_Bytes(file, text, static_cast<DWORD>(std::strlen(text)));
}

// The fatal handler admits exactly one writer per process. Nothing here points
// into the caller's stack after a timeout, even on EXCEPTION_STACK_OVERFLOW.
struct FatalWork {
    EXCEPTION_RECORD record{};
    CONTEXT context{};
    DWORD threadId{};
    bool textOnly{};
    char extra[65536]{};
};

DWORD Write_Dump(ExceptionReport::Fatal::Snapshot& work)
{
    wchar_t pending[MAX_PATH], dump[MAX_PATH];
    if (_snwprintf_s(pending, _TRUNCATE, L"%s\\crash.tmp", work.folder) < 0 ||
        _snwprintf_s(dump, _TRUNCATE, L"%s\\crash.dmp", work.folder) < 0)
        return ERROR_FILENAME_EXCED_RANGE;
    const auto file = YR::Win::OpenFileW(pending, GENERIC_WRITE, 0, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return GetLastError();

    DWORD error = ERROR_BUSY;
    if (!symbolFunctionsBusy.test_and_set(std::memory_order_acquire)) {
        const auto library = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto write = library ? Find_Procedure<decltype(&MiniDumpWriteDump)>(library, "MiniDumpWriteDump") : nullptr;
        if (write) {
            EXCEPTION_POINTERS pointers{&work.record, &work.context};
            MINIDUMP_EXCEPTION_INFORMATION info{work.threadId, &pointers, FALSE};
            // Include thread stacks, not the full heap or a handle inventory.
            const auto flags = static_cast<MINIDUMP_TYPE>(MiniDumpNormal | MiniDumpFilterModulePaths);
            error = write(GetCurrentProcess(), GetCurrentProcessId(), file, flags, &info, nullptr, nullptr)
                ? ERROR_SUCCESS : GetLastError();
        } else error = GetLastError();
        if (library) FreeLibrary(library);
        symbolFunctionsBusy.clear(std::memory_order_release);
    }
    if (!CloseHandle(file) && !error) error = GetLastError();
    if (!error && !MoveFileW(pending, dump)) error = GetLastError();
    if (error) DeleteFileW(pending);
    return error;
}

void Capture_Details(FatalWork& work)
{
    Report extra{work.extra, sizeof(work.extra)};
    if (work.textOnly) {
        extra.Append("\r\n小型转储        已按设置关闭。\r\n");
    } else {
        extra.Append("\r\n小型转储        确认后保存至 Debug\\snapshot-日期时间\\crash.dmp。\r\n"
            "隐私提示        转储可能包含个人信息，请仅私下提供给可信的作者。\r\n");
    }
    if (work.record.ExceptionCode != EXCEPTION_STACK_OVERFLOW &&
        (work.context.ContextFlags & CONTEXT_CONTROL) == CONTEXT_CONTROL && work.context.Rip) {
        const auto thread = OpenThread(THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, work.threadId);
        if (!Append_Stack_Protected(extra, work.context, thread))
            extra.Append("\r\n调用栈解析发生异常，已保留基础信息。\r\n");
        if (thread) CloseHandle(thread);
    }
    extra.Finish(work.extra, sizeof(work.extra));
}

DWORD WINAPI Diagnostic_Thread(void* parameter)
{
    __try {
        Capture_Details(*static_cast<FatalWork*>(parameter));
        return ERROR_SUCCESS;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ERROR_UNHANDLED_EXCEPTION;
    }
}

const char* Fatal_Details(const EXCEPTION_POINTERS& exception, bool textOnly)
{
    static FatalWork work;
    work.record = *exception.ExceptionRecord;
    work.record.ExceptionRecord = nullptr;
    work.context = *exception.ContextRecord;
    work.threadId = GetCurrentThreadId();
    work.textOnly = textOnly;
    const auto thread = CreateThread(nullptr, 0, Diagnostic_Thread, &work, 0, nullptr);
    if (!thread) return "\r\n无法创建诊断线程，已保留基础信息。\r\n";
    DWORD code = ERROR_UNHANDLED_EXCEPTION;
    const auto wait = WaitForSingleObject(thread, 5000);
    if (wait == WAIT_OBJECT_0) GetExitCodeThread(thread, &code);
    CloseHandle(thread);
    if (wait != WAIT_OBJECT_0)
        return "\r\n等待诊断线程超时或失败，已保留基础信息。\r\n";
    return code == ERROR_SUCCESS ? work.extra : "\r\n诊断线程发生异常，已保留基础信息。\r\n";
}

DWORD Ensure_Debug(const wchar_t* debug)
{
    if (!*debug) return ERROR_FILENAME_EXCED_RANGE;
    if (CreateDirectoryW(debug, nullptr)) return ERROR_SUCCESS;
    const auto error = GetLastError();
    if (error != ERROR_ALREADY_EXISTS) return error;
    const auto attributes = GetFileAttributesW(debug);
    if (attributes == INVALID_FILE_ATTRIBUTES) return GetLastError();
    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY)) return ERROR_DIRECTORY;
    return attributes & FILE_ATTRIBUTE_REPARSE_POINT ? ERROR_ACCESS_DENIED : ERROR_SUCCESS;
}

bool Debug_Path(const wchar_t* directory, wchar_t (&debug)[MAX_PATH])
{
    wchar_t root[MAX_PATH]{};
    const auto n = GetFullPathNameW(directory ? directory : L".", MAX_PATH, root, nullptr);
    if (!n || n >= MAX_PATH ||
        _snwprintf_s(debug, _TRUNCATE, L"%s%sDebug", root, root[n-1] == L'\\' ? L"" : L"\\") < 0) {
        *debug = 0;
        return false;
    }
    return true;
}

ExceptionReport::SaveResult Save_Text(const char* text, const wchar_t* debug, const EXCEPTION_POINTERS* fatal,
                                      bool textOnly = false, bool* started = nullptr)
{
    ExceptionReport::SaveResult result;
    if (const DWORD error = Ensure_Debug(debug)) {
        result.archiveError = result.latestError = error;
        return result;
    }

    HANDLE archive = INVALID_HANDLE_VALUE;
    {
        SYSTEMTIME time{};
        GetLocalTime(&time);
        // Bound collision recovery. Never enumerate or overwrite past reports.
        for (unsigned attempt = 0; attempt < 8; ++attempt) {
            if (_snwprintf_s(result.archive, MAX_PATH, _TRUNCATE,
                    L"%s\\Crash-%04u%02u%02u-%02u%02u%02u-%03u-%lu-%lu-%u.txt", debug,
                    time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
                    time.wMilliseconds, GetCurrentProcessId(), GetCurrentThreadId(), attempt) < 0) {
                result.archiveError = ERROR_FILENAME_EXCED_RANGE;
                break;
            }
            archive = YR::Win::OpenFileW(result.archive, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            result.archiveError = archive == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
            if (archive != INVALID_HANDLE_VALUE || result.archiveError != ERROR_FILE_EXISTS) break;
        }
    }
    HANDLE recent = INVALID_HANDLE_VALUE;
    if (_snwprintf_s(result.latest, _TRUNCATE, L"%s\\except.txt", debug) < 0) {
        result.latestError = ERROR_FILENAME_EXCED_RANGE;
    } else {
        // Inspect an existing leaf before truncating. A link in Debug must
        // never redirect the latest report to an unrelated file.
        recent = YR::Win::OpenFileW(result.latest, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if (recent == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(recent, &info))
            result.latestError = GetLastError();
        else if (info.nNumberOfLinks != 1 || info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
            result.latestError = ERROR_ACCESS_DENIED;
        else if (!SetEndOfFile(recent)) result.latestError = GetLastError();
        if (result.latestError && recent != INVALID_HANDLE_VALUE) {
            CloseHandle(recent);
            recent = INVALID_HANDLE_VALUE;
        }
    }
    if (!text) text = "报告正文未取得。请提供崩溃前的操作和程序文件。\r\n";
    if (archive != INVALID_HANDLE_VALUE) result.archiveError = Write_Text(archive, text);
    if (recent != INVALID_HANDLE_VALUE) result.latestError = Write_Text(recent, text);
    if (started) *started = !result.archiveError || !result.latestError;

    char path[MAX_PATH * 3]{}, footer[2048]{};
    Utf8(Leaf(result.archive), path, sizeof(path));
    Report storage{footer, sizeof(footer)};
    storage.Append("\r\n【文件保存结果】\r\n");
    if (!result.archiveError) storage.Append("独立报告        正文已写入 Debug\\%s\r\n", path);
    else storage.Append("独立报告        正文未完整写入，Windows 错误号 %lu。请使用其他可用副本。\r\n", result.archiveError);
    if (!result.latestError) storage.Append("最近报告        正文已写入 Debug\\except.txt。\r\n");
    else storage.Append("最近报告        正文未完整写入，Windows 错误号 %lu。请使用独立报告。\r\n", result.latestError);
    storage.Finish(footer, sizeof(footer));
    if (fatal && fatal->ExceptionRecord && fatal->ContextRecord &&
        (!result.archiveError || !result.latestError)) {
        const auto* details = Fatal_Details(*fatal, textOnly);
        const auto size = static_cast<DWORD>(std::strlen(details));
        if (!result.archiveError) result.archiveError = Write_Bytes(archive, details, size);
        if (!result.latestError) result.latestError = Write_Bytes(recent, details, size);
    }
    const auto length = static_cast<DWORD>(std::strlen(footer));
    if (archive != INVALID_HANDLE_VALUE) {
        const auto error = Write_Bytes(archive, footer, length);
        if (!result.archiveError) result.archiveError = error;
        CloseHandle(archive);
    }
    if (recent != INVALID_HANDLE_VALUE) {
        const auto error = Write_Bytes(recent, footer, length);
        if (!result.latestError) result.latestError = error;
        CloseHandle(recent);
    }
    return result;
}

DWORD Copy_Attachment(const wchar_t* source, const wchar_t* directory, const wchar_t* name)
{
    if (!*source) return ERROR_FILE_NOT_FOUND;
    const auto attributes = GetFileAttributesW(source);
    if (attributes == INVALID_FILE_ATTRIBUTES) return GetLastError();
    if (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) return ERROR_ACCESS_DENIED;
    wchar_t destination[MAX_PATH];
    if (_snwprintf_s(destination, _TRUNCATE, L"%s\\%s", directory, name) < 0) return ERROR_FILENAME_EXCED_RANGE;
    return CopyFileW(source, destination, TRUE) ? ERROR_SUCCESS : GetLastError();
}

DWORD Copy_Log(const ExceptionReport::Fatal::Snapshot& snapshot)
{
    // Do not acquire the logger lock after a fault. Pin the file while
    // checking the StartFile header, even if the player waited before Yes.
    const auto file = YR::Win::OpenFileW(snapshot.log, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) return GetLastError();
    char header[96]{}, marker[32]{};
    DWORD count{};
    DWORD error = ERROR_INVALID_DATA;
    std::snprintf(marker, sizeof(marker), "] pid=%lu\n", GetCurrentProcessId());
    constexpr auto dateEnd = sizeof("[YR x64 0000-00-00 00:00:00") - 1;
    if (!ReadFile(file, header, sizeof(header) - 1, &count, nullptr)) error = GetLastError();
    else if (!std::strncmp(header, "[YR x64 ", 8) &&
        !std::strncmp(header + dateEnd, marker, std::strlen(marker)))
        error = Copy_Attachment(snapshot.log, snapshot.folder, L"debug.log");
    CloseHandle(file);
    return error;
}

} // namespace

DWORD ExceptionReport::Fatal::SaveSnapshot(Snapshot& snapshot)
{
    if (const auto error = Ensure_Debug(snapshot.debug)) return error;
    const auto& t = snapshot.prompted;
    // Never merge simultaneous crashes. Only a collision uses an additional
    // digit. This bounded retry needs no scan of the user's previous reports.
    for (unsigned attempt = 0; attempt < 8; ++attempt) {
        wchar_t suffix[2]{};
        if (attempt) suffix[0] = wchar_t(L'0' + attempt);
        if (_snwprintf_s(snapshot.folder, _TRUNCATE, L"%s\\snapshot-%04u%02u%02u%02u%02u%02u%03u%s",
                snapshot.debug, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                t.wMilliseconds, suffix) < 0 ||
                std::wcslen(snapshot.folder) + ARRAYSIZE(L"\\except.txt") > MAX_PATH)
            return ERROR_FILENAME_EXCED_RANGE;
        if (!CreateDirectoryW(snapshot.folder, nullptr)) {
            const auto error = GetLastError();
            if (error == ERROR_ALREADY_EXISTS) continue;
            return error;
        }
        if (const auto error = Write_Dump(snapshot)) {
            RemoveDirectoryW(snapshot.folder); // Only our new, empty directory.
            return error;
        }
        snapshot.reportError = Copy_Attachment(snapshot.report, snapshot.folder, L"except.txt");
        if (*snapshot.log) snapshot.logError = Copy_Log(snapshot);
        return ERROR_SUCCESS;
    }
    return ERROR_ALREADY_EXISTS;
}

void ExceptionReport::Format(char* destination, std::size_t capacity, const EXCEPTION_POINTERS* exception,
                             const GameContext* game)
{
    Format_Text(destination, capacity, exception, game, false);
}

ExceptionReport::SaveResult ExceptionReport::Save(const char* text, const wchar_t* directory)
{
    wchar_t debug[MAX_PATH]{};
    Debug_Path(directory, debug);
    return Save_Text(text, debug, nullptr);
}

void ExceptionReport::RememberGameDirectory()
{
    const DWORD n = GetCurrentDirectoryW(MAX_PATH, gameDirectory);
    if (!n || n >= MAX_PATH) *gameDirectory = 0;
}

void ExceptionReport::SaveFatal(char* buffer, std::size_t capacity, const EXCEPTION_POINTERS* exception,
                                const GameContext& game)
{
    Format_Text(buffer, capacity, exception, &game, true);
    static Fatal::Snapshot snapshot;
    Debug_Path(*gameDirectory ? gameDirectory : L".", snapshot.debug);
    wchar_t option[2]{};
    const bool textOnly = GetEnvironmentVariableW(L"YR_X64_CRASH_DUMP", option, 2) == 1 && option[0] == L'0';
    bool started = false;
    auto saved = Save_Text(buffer, snapshot.debug, exception, textOnly, &started);
    // Retry only if neither text copy could be saved. Never start another
    // diagnostic worker after a timeout or a partial footer write.
    if (!started) {
        wchar_t path[MAX_PATH]{}, fallback[MAX_PATH]{};
        const auto length = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
        constexpr wchar_t suffix[] = L"\\YR-x64";
        if (length >= 3 && length <= MAX_PATH - ARRAYSIZE(suffix) && path[1] == L':' && path[2] == L'\\') {
            wcscat_s(path, suffix);
            if ((CreateDirectoryW(path, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) &&
                Debug_Path(path, fallback)) saved = Save_Text(buffer, fallback, exception, textOnly);
        }
    }
    if (textOnly || !exception || !exception->ExceptionRecord || !exception->ContextRecord) return;

    // Prefer the process-specific copy. Another instance can replace the
    // identical except.txt between the question and the user's response.
    if (!saved.archiveError) wcscpy_s(snapshot.report, saved.archive);
    else if (!saved.latestError) wcscpy_s(snapshot.report, saved.latest);
    wcscpy_s(snapshot.log, game.log);
    snapshot.chinese = game.chinese;
    snapshot.record = *exception->ExceptionRecord;
    snapshot.record.ExceptionRecord = nullptr;
    snapshot.context = *exception->ContextRecord;
    snapshot.threadId = GetCurrentThreadId();
    Fatal::Prompt(snapshot);
}
