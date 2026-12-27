// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_cursor_view.h"
#include "screenshot_frame.h"
#include <windows.h>

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace YR::Display {

HRESULT Start_Game_Display(HWND window, int width, int height);
void Stop_Game_Display() noexcept;
void Refresh_Game_Color_Output(HWND window, bool modeChange);
void Configure_Battle_Renderer(unsigned width,unsigned height);
bool Get_Game_D3D11_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) noexcept;
void Request_Game_Present() noexcept;
void Request_Game_Present(RECT area) noexcept;
void Request_Cursor_Present() noexcept;
void Set_Loading_Presentation(bool active) noexcept;
// Only valid inside the locked Read_Window_Frame callback.
CursorView Get_Game_Cursor() noexcept;
void Present_Game_Window(HWND window);
// Explicit screenshot request: final client-size BGRA8, including HUD, excluding cursor.
// A miss leaves the caller free to use the unchanged surface capture path.
bool Capture_Game_Screenshot(HWND window, const ScreenshotConsumer& consume);
bool Handle_Game_Present_Timer(HWND window, WPARAM timer);

// Consumed by the first synchronous frame borrow only. Timer, nested and
// unrelated paints must never wait for the polling thread.
inline thread_local bool allowBattleBorrowRetry = false;

// Bridge only the synchronous local Render -> WM_PAINT gap. Transfer the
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

// The main window thread owns both the input message pump and presentation.
class BattlePresentScope {
    HWND window{};
public:
    explicit BattlePresentScope(bool enabled) noexcept;
    BattlePresentScope(const BattlePresentScope&) = delete;
    BattlePresentScope& operator=(const BattlePresentScope&) = delete;
    ~BattlePresentScope();
    bool Local() const noexcept { return window!=nullptr; }
    void Present() const;
};
void Prepare_Game_Dialog_Window();
bool Route_Game_Dialog_Mouse(MSG& msg);
bool Get_Dialog_Cursor(HWND control, POINT& point);

} // namespace YR::Display
