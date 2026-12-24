// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <atomic>

class MouseWorker {
public:
    using Poll = void (*)(void*);

    MouseWorker() = default;
    // The focus flag must outlive the worker, including its final Stop.
    explicit MouseWorker(const std::atomic<bool>& focused) noexcept : focus(&focused) {}
    ~MouseWorker();
    MouseWorker(const MouseWorker&) = delete;
    MouseWorker& operator=(const MouseWorker&) = delete;

    bool Start(Poll callback, void* context);
    bool Stop(DWORD timeout);
    DWORD PollInterval() const noexcept {
        return focus && focus->load(std::memory_order_relaxed) ? 1u : 16u;
    }

private:
    static DWORD WINAPI Run(void* parameter);

    HANDLE thread = nullptr;
    HANDLE stopEvent = nullptr;
    Poll poll = nullptr;
    void* context = nullptr;
    const std::atomic<bool>* focus = nullptr;
};
