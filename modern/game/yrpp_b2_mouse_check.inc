// SPDX-License-Identifier: GPL-3.0-or-later
// Included in battle main, after including mouse_worker.h at file scope.
{
    struct IdlePoll {
        std::atomic<unsigned> calls{0};
        HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    } idle;
    CHECK(idle.ready);
    auto callback = +[](void* context) {
        auto& state = *static_cast<IdlePoll*>(context);
        if (!state.calls.fetch_add(1, std::memory_order_relaxed)) SetEvent(state.ready);
    };
    std::atomic<bool> focus{false};
    MouseWorker worker(focus);
    CHECK(worker.PollInterval()==16 && worker.Start(callback,&idle));
    CHECK(WaitForSingleObject(idle.ready,2000)==WAIT_OBJECT_0);
    auto measure = [&](bool active) {
        focus.store(active, std::memory_order_relaxed);
        const auto first = idle.calls.load();
        const auto start = GetTickCount64();
        Sleep(160);
        const auto elapsed = GetTickCount64()-start;
        const auto count = idle.calls.load()-first;
        std::printf("Mouse idle wait=%lu ms, %u polls in %llu ms\n",worker.PollInterval(),count,elapsed);
        // Actual scheduling depends on the machine's timer granularity.
        return worker.PollInterval()==(active ? 1u : 16u);
    };
    CHECK(measure(true));
    CHECK(measure(false));
    CHECK(worker.Stop(2000) && worker.Stop(0));
    idle.calls.store(0);
    focus.store(true);
    CHECK(worker.Start(callback,&idle) && WaitForSingleObject(idle.ready,2000)==WAIT_OBJECT_0);
    CHECK(worker.PollInterval()==1 && worker.Stop(2000) && idle.calls.load()>0);
    CloseHandle(idle.ready);
}
