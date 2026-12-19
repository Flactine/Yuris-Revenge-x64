// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_cursor_view.h"
#include <windows.h>

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace YR::Display {

HRESULT Start_Game_Display(HWND window, int width, int height);
void Stop_Game_Display() noexcept;
bool Get_Game_D3D11_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) noexcept;
void Request_Game_Present() noexcept;
void Request_Game_Present(RECT area) noexcept;
void Request_Cursor_Present() noexcept;
// Only valid inside the locked Read_Window_Frame callback.
CursorView Get_Game_Cursor() noexcept;
void Present_Game_Window(HWND window);
bool Handle_Game_Present_Timer(HWND window, WPARAM timer);

// Consumed by the first synchronous frame borrow only. Timer, nested and
// unrelated paints must never wait for the polling thread.
inline thread_local bool allowBattleBorrowRetry = false;

// The main window thread owns both the input message pump and presentation.
class BattlePresentScope {
    HWND window{};
public:
    explicit BattlePresentScope(bool enabled) noexcept;
    BattlePresentScope(const BattlePresentScope&) = delete;
    BattlePresentScope& operator=(const BattlePresentScope&) = delete;
    ~BattlePresentScope();
    void Present() const;
};
void Prepare_Game_Dialog_Window();
bool Route_Game_Dialog_Mouse(MSG& msg);
bool Get_Dialog_Cursor(HWND control, POINT& point);

} // namespace YR::Display
