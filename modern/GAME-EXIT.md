# x64 game exit

In the original executable, `Main_Game` saves ESP, EBP, and the address of
the instruction at `0048CDA8`. The three storage locations are referenced
only by those stores and the two following diagnostic prints. The original
exception filter returns to the Windows exception dispatcher, and the
handler in `WinMain` continues into the exit path.

The x64 build runs the game through a Windows structured exception boundary
in `modern/game_exit.cpp`. `Main_Game` returns a successful status when
the menu loop finishes and a failure status when `Init_Game` fails.
On these paths, startup releases mouse capture, stops audio, destroys the
main window synchronously, revokes the map registration and runs the
existing resource cleanup while OLE is active. The registered exit
callback uses the same cleanup and can run after it has already completed.

A fatal game or worker exception writes `Debug\except.txt` and a unique
UTF-8 report in the same directory. If neither can be written, the reporter
tries `%LOCALAPPDATA%\YR-x64\Debug`. The first fault owns reporting.
The game loop stops at an existing exit checkpoint if another thread faults.
After symbol lookup (up to five seconds), a dedicated thread presents a native
English or Chinese dialog. Only **Yes** creates a timestamped
`Debug\snapshot-YYYYMMDDhhmmssfff` folder with a local minidump, the report
and the current process's log if available. The dialog waits up to ten
seconds for the writer. **Open Debug folder** opens the game's `Debug`
directory. Set `YR_X64_CRASH_DUMP=0` for unattended text-only reporting.
The game terminates with the original exception code, without unwinding
faulted frames or invoking game shutdown callbacks. A fault inside report
generation still exits with the first exception code.
Startup filter installation, the protected game entry and the mouse worker
request a 32 KiB emergency stack before running protected code. This allows the bounded text reporter to run
after a real stack overflow, without attempting to resume the faulted game.
The request is best effort and happens at thread entry, outside frame and poll loops.
See [the report format and regressions](EXCEPTION-REPORT.md).
The x64 host enables exception reporting by default. Pass
`-ExceptionHandler=false` to leave exceptions to the debugger or Windows.
The option accepts `true`, `yes`, `1`, `false`, `no` and `0` without regard to
case. The last valid value wins. Startup sets `NoExceptionHandler` before
installing the process filter and uses the same setting at game entry.
This local option has no effect on the simulation or module negotiation.
[Windows SEH](https://learn.microsoft.com/en-us/cpp/cpp/structured-exception-handling-c-cpp?view=msvc-170)
[TerminateProcess](https://learn.microsoft.com/en-us/windows/desktop/api/processthreadsapi/nf-processthreadsapi-terminateprocess)

`yr_game_exit_check` exercises the production exception boundary with
successful and failed returns, a disabled filter, and isolated child
processes that fault in the game, worker, and reporter. It also creates and
closes a Windows message window.

```powershell
cmake --preset v145-x64
cmake --build --preset v145-x64
ctest --preset v145-x64 -R yr_game_exit_check
```
