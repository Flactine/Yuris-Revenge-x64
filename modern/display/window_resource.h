// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <memory>
#include <utility>

namespace YR::Display {
// An owner thread keeps exclusive possession of a single-threaded resource.
// The handle is normally detached synchronously by that owner. Destruction
// elsewhere can only retire it; never run the resource destructor there.
// One small record per live presenter, allocated at initialization only.
template<class T>
class WindowResource final {
    struct Slot {
        std::unique_ptr<T> value;
        std::shared_ptr<Slot> next;
        std::atomic<bool> retired{};
    };
    struct Registry {
        std::shared_ptr<Slot> head;
        bool closing{};

        void Collect() noexcept
        {
            // Only during initialization. Unlink before destroying anything:
            // DXGI cleanup can itself pump messages and create new presenters.
            std::shared_ptr<Slot> pending;
            auto* link = &head;
            while (*link) {
                auto& current = *link;
                if (current->retired.load(std::memory_order_acquire)) {
                    auto item = std::move(current);
                    current = std::move(item->next);
                    item->next = std::move(pending);
                    pending = std::move(item);
                } else link = &current->next;
            }
            Release(std::move(pending));
        }
        static void Release(std::shared_ptr<Slot> list) noexcept
        {
            while (list) {
                auto item = std::move(list);
                list = std::move(item->next);
                // A handle can outlive the window thread. It then owns only
                // the empty record, never the D3D device or context.
                item->value.reset();
            }
        }
        ~Registry() { closing = true; Release(std::move(head)); }
    };
    static Registry& Local() noexcept
    {
        static thread_local Registry registry;
        return registry;
    }
    std::shared_ptr<Slot> slot;
public:
    WindowResource() = default;
    WindowResource(const WindowResource&) = delete;
    WindowResource& operator=(const WindowResource&) = delete;
    ~WindowResource()
    {
        if (slot) slot->retired.store(true, std::memory_order_release);
    }
    // All methods below are exclusive to the creating thread.
    static void Collect() noexcept { Local().Collect(); }
    bool Adopt(std::unique_ptr<T>& value) noexcept
    {
        auto& registry = Local();
        if (!value || slot || registry.closing) return false;
        try { slot = std::make_shared<Slot>(); }
        catch (...) { return false; }
        slot->value = std::move(value);
        slot->next = std::move(registry.head);
        registry.head = slot;
        return true;
    }
    explicit operator bool() const noexcept { return slot && slot->value; }
    T* operator->() const noexcept { return slot->value.get(); }
    std::unique_ptr<T> Detach() noexcept
    {
        if (!slot) return {};
        auto item = std::move(slot);
        item->retired.store(true, std::memory_order_release);
        return std::move(item->value);
    }
};
} // namespace YR::Display
