// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "window_viewport.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>

namespace WindowPresentation {

struct FrameView {
    const std::uint16_t* pixels{};
    int width{};
    int height{};
    std::size_t pitch{};
};

using FrameConsumer = std::function<void(const FrameView&)>;
// A source invokes the consumer synchronously at most once, with a read-only
// top-down RGB565 view. It releases the view and its locks before returning.
using FrameSource = std::function<bool(const FrameConsumer&)>;
// Only the process-lifetime reader is registered. Its frame and the consumer
// are synchronous loans, never retained by the window or the render worker.
using FrameReader = bool (*)(const FrameConsumer&);
enum class FrameIntent { Repaint, Immediate, Deferred };
enum class DispatchResult { Unattached, NoReader, Busy, Dispatched };

class FrameMutex {
public:
    explicit FrameMutex(HANDLE mutex, DWORD timeout = 0) : mutex_(mutex)
    {
        // The mutex is absent until mouse polling starts.
        if (mutex_) result_ = WaitForSingleObject(mutex_, timeout);
    }

    bool Busy() const { return result_ == WAIT_TIMEOUT; }
    bool Retry(DWORD timeout)
    {
        if (Busy()) result_ = WaitForSingleObject(mutex_, timeout);
        return bool(*this);
    }

    ~FrameMutex()
    {
        if (mutex_ && *this) ReleaseMutex(mutex_);
    }

    FrameMutex(const FrameMutex&) = delete;
    FrameMutex& operator=(const FrameMutex&) = delete;
    explicit operator bool() const { return result_ == WAIT_OBJECT_0 || result_ == WAIT_ABANDONED; }

private:
    const HANDLE mutex_;
    DWORD result_{WAIT_OBJECT_0};
};

template<class Surface, class Region>
bool Read_Surface_Frame(const Surface& surface, const Region& unchanged, const FrameConsumer& consume)
{
    if (surface.Is_Locked()) return false;
    const auto* pixels = static_cast<const std::uint16_t*>(surface.Lock());
    if (!pixels) return false;

    bool unlocked = false;
    {
        struct UnlockScope {
            const Surface& surface;
            const Region& unchanged;
            bool& unlocked;
            ~UnlockScope() { unlocked = surface.Unlock_Region(&unchanged); }
        } unlock{surface, unchanged, unlocked};

        const int width = surface.Get_Width();
        const int height = surface.Get_Height();
        const int pitch = surface.Stride();
        if (width <= 0 || height <= 0 || pitch <= 0
            || surface.Bytes_Per_Pixel() != sizeof(*pixels)
            || pitch % alignof(std::uint16_t) != 0
            || static_cast<std::size_t>(pitch) < static_cast<std::size_t>(width) * sizeof(*pixels)) return false;

        consume({pixels, width, height, static_cast<std::size_t>(pitch)});
    }
    return unlocked;
}

class Host {
public:
    // Construct the host on the HWND's thread; it attaches/detaches the callback. It returns the logical
    // size of a successfully presented frame, or an empty size on failure.
    using Present = SIZE (*)(void* context, HWND window, SIZE client, const FrameSource& source, FrameIntent intent);

    using SizeChanged = void (*)() noexcept;
    bool Attach(HWND window, SIZE logical, Present present, void* context, FrameReader reader = nullptr,
        SizeChanged sizeChanged = nullptr)
    {
        if (ownerThread_ != GetCurrentThreadId() || !window || logical.cx <= 0 || logical.cy <= 0 || !present
            || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId()) return false;
        RECT client{};
        if (!IsIconic(window) && !GetClientRect(window, &client)) return false;
        {
            const std::lock_guard lock(mutex_);
            if (endpoint_.window) return false;
            endpoint_ = {window, logical, present, context, ++attachment_, reader, sizeChanged,
                {client.right, client.bottom}};
        }
        InvalidateRect(window, nullptr, FALSE);
        return true;
    }

    void Detach(HWND window)
    {
        if (ownerThread_ != GetCurrentThreadId() || !window || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId()) return;
        const std::lock_guard lock(mutex_);
        if (endpoint_.window == window) endpoint_ = {};
    }

    bool Is_Attached(HWND window) const
    {
        return Read_Endpoint(window).window != nullptr;
    }

    void Allow_Upscale(HWND window, bool allow)
    {
        const std::lock_guard lock(mutex_);
        if (endpoint_.window == window) endpoint_.allowUpscale = allow;
    }

    void On_Size(HWND window, WPARAM reason)
    {
        if (!window || ownerThread_ != GetCurrentThreadId()) return;
        RECT client{};
        if (reason != SIZE_MINIMIZED && !GetClientRect(window, &client)) return;
        if (Observe_Client(window, {client.right, client.bottom}) && reason != SIZE_MINIMIZED)
            InvalidateRect(window, nullptr, FALSE);
    }

    bool Map_Client_Point(HWND window, POINT point, MappedPoint& result) const
    {
        const auto endpoint = Read_Endpoint(window);
        if (!endpoint.window) return false;
        RECT client{};
        if (IsIconic(window) || !GetClientRect(window, &client) || IsRectEmpty(&client)) {
            result = {};
            return true; // Attached: never fall through to raw physical clicks.
        }
        const RECT viewport = Fit_Viewport({client.right, client.bottom}, endpoint.logical, endpoint.allowUpscale);
        result = Map_Viewport_Point(viewport, endpoint.logical, point);
        // Releases and polling still get clamped coordinates. New presses
        // and hover must wait for the actual, successfully displayed fit.
        if (endpoint.pending || endpoint.client.cx != client.right || endpoint.client.cy != client.bottom)
            result.inside = false;
        return true;
    }

    // Hover targets must not snap to the nearest edge when the pointer is in a black bar.
    bool Map_Hover_Point(HWND window, POINT& point) const
    {
        POINT client = point;
        if (!ScreenToClient(window, &client)) return false;
        MappedPoint mapped{};
        if (Map_Client_Point(window, client, mapped)) {
            if (!mapped.inside) return false;
            point = mapped.logical;
        } else {
            if (Is_Attached(window)) return false;
            point = client;
        }
        return true;
    }

    bool Map_Screen_Point(HWND window, POINT& point) const
    {
        POINT client = point;
        MappedPoint mapped{};
        if (!ScreenToClient(window, &client) || !Map_Client_Point(window, client, mapped)) return false;
        point = mapped.logical;
        return true;
    }

    // An engine frame does not require a window invalidation or message pump.
    // Both entries share one exclusion gate and one viewport publication rule.
    DispatchResult Submit(HWND window, FrameIntent intent)
    {
        return Dispatch(window, intent, nullptr);
    }

    bool On_Paint(HWND window, const FrameSource& source = {})
    {
        const auto result = Dispatch(window, FrameIntent::Repaint, source ? &source : nullptr);
        return result != DispatchResult::Unattached && result != DispatchResult::NoReader;
    }

private:
    DispatchResult Dispatch(HWND window, FrameIntent intent, const FrameSource* overrideSource)
    {
        if (ownerThread_ != GetCurrentThreadId()) return DispatchResult::Unattached;
        auto endpoint = Read_Endpoint(window);
        if (!endpoint.window || GetWindowThreadProcessId(window, nullptr) != ownerThread_)
            return DispatchResult::Unattached;
        if (!overrideSource && !endpoint.reader) return DispatchResult::NoReader;
        // Always acknowledge a real WM_PAINT, even when nested inside Present.
        // A rejected engine submission must not swallow a pending window update.
        if (intent == FrameIntent::Repaint) ValidateRect(window, nullptr);
        if (painting_ || IsIconic(window)) return DispatchResult::Busy;
        RECT client{};
        if (!GetClientRect(window, &client) || IsRectEmpty(&client)) return DispatchResult::Busy;

        // A native host can defer WM_SIZE. Observe the actual client too,
        // before acquiring pixels or assigning a presentation identity.
        if (endpoint.client.cx != client.right || endpoint.client.cy != client.bottom) {
            if (!Observe_Client(window, {client.right, client.bottom})) return DispatchResult::Unattached;
            endpoint = Read_Endpoint(window);
            if (!endpoint.window) return DispatchResult::Unattached;
        }
        const PaintScope paint(painting_);
        if (intent != FrameIntent::Repaint) ValidateRect(window, nullptr);
        const FrameSource reader(endpoint.reader);
        const SIZE logical = endpoint.present(endpoint.context, window, {client.right, client.bottom},
            overrideSource ? *overrideSource : reader, intent);
        if (logical.cx > 0 && logical.cy > 0) {
            const std::lock_guard lock(mutex_);
            if (endpoint_.attachment == endpoint.attachment && endpoint_.viewport == endpoint.viewport) {
                endpoint_.logical = logical;
                endpoint_.pending = false;
            }
        }
        return DispatchResult::Dispatched;
    }

    struct Endpoint {
        HWND window{};
        SIZE logical{};
        Present present{};
        void* context{};
        std::uint64_t attachment{};
        FrameReader reader{};
        SizeChanged sizeChanged{};
        SIZE client{};
        std::uint64_t viewport{};
        bool pending{};
        bool allowUpscale = true;
    };

    class PaintScope {
    public:
        explicit PaintScope(bool& active) : active_(active) { active_ = true; }
        ~PaintScope() { active_ = false; }
    private:
        bool& active_;
    };

    Endpoint Read_Endpoint(HWND window) const
    {
        const std::lock_guard lock(mutex_);
        return endpoint_.window == window ? endpoint_ : Endpoint{};
    }

    bool Observe_Client(HWND window, SIZE client)
    {
        SizeChanged notify{};
        {
            const std::lock_guard lock(mutex_);
            if (endpoint_.window != window) return false;
            if (endpoint_.client.cx == client.cx && endpoint_.client.cy == client.cy) return true;
            endpoint_.client = client;
            endpoint_.pending = true;
            ++endpoint_.viewport; // A -> B -> A, including minimize/restore.
            notify = endpoint_.sizeChanged;
        }
        // WM_SIZE may re-enter from a DXGI call. Never join a worker here.
        if (notify) notify();
        return true;
    }

    const DWORD ownerThread_ = GetCurrentThreadId();
    mutable std::mutex mutex_;
    Endpoint endpoint_;
    std::uint64_t attachment_{};
    bool painting_{};
};

inline Host GameWindow;

} // namespace WindowPresentation
