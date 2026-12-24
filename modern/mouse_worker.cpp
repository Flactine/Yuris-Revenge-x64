// SPDX-License-Identifier: GPL-3.0-or-later
#include "mouse_worker.h"
#include "game_exit.h"

MouseWorker::~MouseWorker()
{
    if (!Stop(INFINITE)) GameExit::Terminate(ERROR_INVALID_HANDLE);
}

bool MouseWorker::Start(Poll callback, void* parameter)
{
    if (thread) return true;

    stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stopEvent) return false;

    poll = callback;
    context = parameter;
    thread = CreateThread(nullptr, 0, Run, this, 0, nullptr);
    if (thread) {
        SetThreadPriority(thread, THREAD_PRIORITY_TIME_CRITICAL);
        return true;
    }

    CloseHandle(stopEvent);
    stopEvent = nullptr;
    return false;
}

bool MouseWorker::Stop(DWORD timeout)
{
    if (!thread) return true;
    if (!SetEvent(stopEvent) || WaitForSingleObject(thread, timeout) != WAIT_OBJECT_0) return false;

    CloseHandle(thread);
    CloseHandle(stopEvent);
    thread = nullptr;
    stopEvent = nullptr;
    poll = nullptr;
    context = nullptr;
    return true;
}

DWORD WINAPI MouseWorker::Run(void* parameter)
{
    GameExit::Prepare_Thread();
    auto& worker = *static_cast<MouseWorker*>(parameter);
    DWORD delay = 0;
    while (WaitForSingleObject(worker.stopEvent, delay) == WAIT_TIMEOUT) {
        worker.poll(worker.context);
        delay = worker.PollInterval();
    }
    return 0;
}
