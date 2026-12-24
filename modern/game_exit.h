// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

namespace GameExit {

using GameEntry = int (*)(int, char**);
using ExceptionReporter = void (*)(EXCEPTION_POINTERS*);

bool Parse_Exception_Option(const char* argument, bool& disabled) noexcept;
void Prepare_Thread();
int Run(GameEntry entry, int argc, char** argv, ExceptionReporter report);
[[noreturn]] void Abort(EXCEPTION_POINTERS* exception, ExceptionReporter report);
[[noreturn]] void Terminate(UINT code);
bool Handle_Close_Request(HWND window, HWND mainWindow, UINT message, WPARAM command,
                          int readyToQuit, HWND (*activeMenu)(), bool matchActive = false,
                          bool quickExit = false);
bool Quick_Exit_Requested();
void Set_Match_Close_Enabled(bool enabled);
bool Has_Match_Close_Request();
bool Is_Application_Exit_Queued();
bool Begin_Window_Close_Confirmation();
void Begin_Match_Exit_Confirmation();
void Note_Match_Exit_Queued();
void End_Match_Exit_Confirmation();
bool Close_Window(HWND window, int& readyToQuit);

} // namespace GameExit
