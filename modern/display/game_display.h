// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_cursor_view.h"
#include "window_presentation.h"
#include "screenshot_frame.h"
#include "render_budget.h"
#include <windows.h>
#include <cstddef>
#include <cstdint>

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace YR::Display {

// Display state and GPU APIs belong to the process entry/window thread.
HRESULT Start_Game_Display(HWND window, int width, int height, RenderMode mode = RenderMode::Auto,
    WindowPresentation::FrameReader reader = nullptr);
bool Game_Display_Owner() noexcept;
void Bind_Preparation_Lifetime() noexcept;
// Foreign callers request asynchronous shutdown through the existing timer;
// the window thread must keep pumping until it has retired the display.
void Stop_Game_Display() noexcept;
void Refresh_Game_Color_Output(HWND window, bool modeChange);
void Configure_Battle_Renderer(unsigned width,unsigned height);
// Zero declines capture. No device/context reference or implicit synchronization.
std::uint64_t Game_Sprite_Capture_Device(bool independent) noexcept;
bool Get_Game_D3D11_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) noexcept;
// Damage and cursor requests may be published from other threads.
void Request_Game_Present() noexcept;
void Request_Game_Present(RECT area) noexcept;
void Request_Cursor_Present() noexcept;
void Set_Loading_Presentation(bool active) noexcept;
// Only valid under the window mouse mutex. Do not retain its borrowed pointers.
CursorView Get_Game_Cursor(POINT* logicalPoint = nullptr) noexcept;
void Present_Game_Window(HWND window);
// Explicit screenshot request: final client-size BGRA8, including HUD, excluding cursor.
// A miss leaves the caller free to use the unchanged surface capture path.
bool Capture_Game_Screenshot(HWND window, const ScreenshotConsumer& consume);
bool Handle_Game_Present_Timer(HWND window, WPARAM timer);

// Consumed by the first synchronous frame borrow only. Timer, nested and
// unrelated paints must never wait for the polling thread.
inline thread_local bool allowBattleBorrowRetry = false;

// Bridge only the synchronous local Render -> frame borrow gap. Transfer the
// existing recursive mutex acquisition, never a surface or cursor pointer.
// Nested paints cannot take the outer render's handoff.
class BattleMouseHandoff {
    inline static thread_local BattleMouseHandoff* current{};
    HANDLE held{};
public:
    explicit BattleMouseHandoff(bool local) noexcept {
        if (local && !current) current=this;
    }
    BattleMouseHandoff(const BattleMouseHandoff&)=delete;
    BattleMouseHandoff& operator=(const BattleMouseHandoff&)=delete;
    static bool Offer(HANDLE mutex) noexcept {
        if (!current || current->held || !mutex) return false;
        current->held=mutex;
        return true;
    }
    static void Borrowed(HANDLE mutex) noexcept {
        if (current && mutex && current->held==mutex) {
            current->held=nullptr;
            ReleaseMutex(mutex);
        }
    }
    ~BattleMouseHandoff() {
        if (current==this) {
            current=nullptr;
            if (held) ReleaseMutex(held); // no paint, focus loss or interrupted frame
        }
    }
};

// Non-owning identity only. Serials are local to their respective queues.
// The window thread resolves this against the actual owner before acting.
struct BattlePresentTicket {
    enum class Stage : std::uint8_t { None, Geometry, Raster, Flip };
    Stage stage{};
    std::uint64_t generation{}, serial{};
    explicit operator bool() const noexcept { return serial != 0; }
    bool operator==(const BattlePresentTicket&) const = default;
};

// Main-thread boundary that actually collected a raster. Ownership and
// completion still use the ticket, independently of this diagnostic tag.
enum class BattleBarrier : std::uint8_t {
    Other, CpuAccess, Simulation, Observer, Commands, Pacing, Unlock, Handoff, Input, Scene, Primary, Count
};

// One exact ticket, normally drained immediately after logic. A busy
// offscreen raster may move once into the match owner's next-input barrier.
// Neither the renderer nor the worker stores a pointer to a stack object.
class BattlePresentTail {
    friend class BattlePresentScope;
    BattlePresentTicket work{};
    bool received{};
public:
    BattlePresentTail() = default;
    BattlePresentTail(const BattlePresentTail&) = delete;
    BattlePresentTail& operator=(const BattlePresentTail&) = delete;
    explicit operator bool() const noexcept { return bool(work); }
    bool CanContinue() const noexcept;
    // Only for interruptible camera preparation by the window thread.
    bool HasPreparationTime() const noexcept;
    // Offer this exact raster to the next main screen once. A skipped
    // render leaves this tail responsible for its original ticket.
    bool DeferToRecording() const noexcept;
    bool PassTo(BattlePresentTail& next) noexcept;
    void Finish(BattleBarrier at = BattleBarrier::Other) noexcept;
    ~BattlePresentTail() { if (work) Finish(); }
};
// Owner-only. No surface, mutex or D3D access is granted by a recording ticket.
BattlePresentTicket Take_Battle_Recording(bool eligible) noexcept;
bool Battle_Recording_Busy(BattlePresentTicket previous) noexcept;
void Finish_Battle_Recording(BattlePresentTicket previous, std::size_t queued, bool sidebar) noexcept;
void Finish_Battle_Present() noexcept;
// Owner only, before taking the scene mutex for an urgent CPU access.
// Does not paint, call DXGI Present or invoke game callbacks.
void Cancel_Battle_Raster() noexcept;

// The main window thread owns both the input message pump and presentation.
class BattlePresentScope {
    HWND window{};
    std::uint64_t generation{};
public:
    // Only the outer match owner can present the exact continuation.
    // Nested window pumps cannot open another scope around a busy raster.
    explicit BattlePresentScope(bool enabled, BattlePresentTail* previous = nullptr) noexcept;
    BattlePresentScope(const BattlePresentScope&) = delete;
    BattlePresentScope& operator=(const BattlePresentScope&) = delete;
    ~BattlePresentScope();
    bool Local() const noexcept { return window!=nullptr; }
    void Present(BattlePresentTail* tail = nullptr) const;
};
void Prepare_Game_Dialog_Window();
bool Route_Game_Dialog_Mouse(MSG& msg);
bool Get_Dialog_Cursor(HWND control, POINT& point);

} // namespace YR::Display
