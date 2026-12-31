// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_exit.h"

#include <intrin.h>
#include <atomic>
#include <cstring>

namespace {

// The main window procedure and the match loop both run on the game thread.
enum class MatchCloseState { Disabled, Listening, Pending, ConfirmingMenu, ConfirmingWindow, ExitQueued };
MatchCloseState matchClose = MatchCloseState::Disabled;
// Independent of matchClose: a spawner launch can receive WM_CLOSE during
// loading, in a nested dialog, or while playing a movie before the match.
bool quickRequested = false;
std::atomic<DWORD> fatalThread{};

// A worker fault must not leave the simulation running while the question
// is on screen. Park at existing exit checkpoints, never suspend a thread
// asynchronously while it might own a game or loader lock.
void Stop_On_Fatal()
{
    const auto owner = fatalThread.load(std::memory_order_relaxed);
    if (owner && owner != GetCurrentThreadId()) WaitForSingleObject(GetCurrentProcess(), INFINITE);
}

} // namespace

bool GameExit::Parse_Exception_Option(const char* argument, bool& disabled) noexcept
{
    constexpr char prefix[] = "-ExceptionHandler=";
    if (!argument || _strnicmp(argument, prefix, sizeof(prefix) - 1)) return false;
    const char* value = argument + sizeof(prefix) - 1;
    if (!_stricmp(value, "no") || !_stricmp(value, "false") || !std::strcmp(value, "0"))
        disabled = true;
    else if (!_stricmp(value, "yes") || !_stricmp(value, "true") || !std::strcmp(value, "1"))
        disabled = false;
    else
        return false;
    return true;
}

void GameExit::Prepare_Thread()
{
    // Once per protected thread, not per frame. Keep enough emergency stack
    // for the bounded text writer if ordinary game code exhausts its stack.
    ULONG bytes = 32 * 1024;
    SetThreadStackGuarantee(&bytes);
}

int GameExit::Run(GameEntry entry, int argc, char** argv, ExceptionReporter report)
{
    if (!report) return entry(argc, argv);
    Prepare_Thread();

    __try {
        return entry(argc, argv);
    } __except ((Abort(GetExceptionInformation(), report), EXCEPTION_EXECUTE_HANDLER)) {
        __assume(0);
    }
}

[[noreturn]] void GameExit::Abort(EXCEPTION_POINTERS* exception, ExceptionReporter report)
{
    const auto code = exception && exception->ExceptionRecord
        ? exception->ExceptionRecord->ExceptionCode : ERROR_UNHANDLED_EXCEPTION;
    DWORD owner = 0;
    if (!fatalThread.compare_exchange_strong(owner, GetCurrentThreadId())) {
        Stop_On_Fatal();
        Terminate(code);
    }

    __try {
        report(exception);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // The original exception code remains available if report generation faults.
    }
    // Terminate from the filter before unwinding through the faulted game state.
    Terminate(code);
}

[[noreturn]] void GameExit::Terminate(UINT code)
{
    TerminateProcess(GetCurrentProcess(), code);
    __fastfail(FAST_FAIL_FATAL_APP_EXIT);
}

bool GameExit::Handle_Close_Request(HWND window, HWND mainWindow, UINT message, WPARAM command,
                                   int readyToQuit, HWND (*activeMenu)(), bool matchActive, bool quickExit)
{
    if (!mainWindow || window != mainWindow) return false;
    if (message != WM_CLOSE && (message != WM_SYSCOMMAND || (command & 0xFFF0) != SC_CLOSE))
        return false;

    // The menu handles WM_CLOSE as its Exit command. Its loop owns confirmation.
    if (!readyToQuit) {
        if (quickExit) {
            // A window message may re-enter game code. Only latch the request.
            quickRequested = true;
        } else if (const auto menu = activeMenu()) {
            PostMessageW(menu, WM_CLOSE, 0, 0);
        } else if (matchActive && matchClose == MatchCloseState::Listening) {
            matchClose = MatchCloseState::Pending;
        }
    }
    return true;
}

void GameExit::Set_Match_Close_Enabled(bool enabled)
{
    matchClose = enabled ? MatchCloseState::Listening : MatchCloseState::Disabled;
}

bool GameExit::Has_Match_Close_Request()
{
    return matchClose == MatchCloseState::Pending;
}

bool GameExit::Is_Application_Exit_Queued()
{
    Stop_On_Fatal();
    return quickRequested || matchClose == MatchCloseState::ExitQueued;
}

bool GameExit::Quick_Exit_Requested()
{
    Stop_On_Fatal();
    return quickRequested;
}

bool GameExit::Begin_Window_Close_Confirmation()
{
    if (matchClose != MatchCloseState::Pending) return false;
    matchClose = MatchCloseState::ConfirmingWindow;
    return true;
}

void GameExit::Begin_Match_Exit_Confirmation()
{
    if (matchClose == MatchCloseState::Listening || matchClose == MatchCloseState::Pending) {
        matchClose = MatchCloseState::ConfirmingMenu;
    }
}

void GameExit::Note_Match_Exit_Queued()
{
    if (matchClose == MatchCloseState::ConfirmingWindow) matchClose = MatchCloseState::ExitQueued;
}

void GameExit::End_Match_Exit_Confirmation()
{
    if (matchClose == MatchCloseState::ConfirmingMenu || matchClose == MatchCloseState::ConfirmingWindow) {
        matchClose = MatchCloseState::Listening;
    }
}

bool GameExit::Close_Window(HWND window, int& readyToQuit)
{
    readyToQuit = 1;
    const bool closed = !window || DestroyWindow(window);
    quickRequested = false;
    readyToQuit = 2;
    return closed;
}
