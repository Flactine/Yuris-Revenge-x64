// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_hud_frame.h"
#include "dx11_cursor_view.h"
#include "frame_damage.h"
#include "screenshot_frame.h"
#include "window_presentation.h"

namespace YR::Display {

// One owned, top-down output. All borrowed game/HUD/cursor data is consumed
// synchronously. No driver or window calls while holding the mouse mutex.
class CpuFrame {
public:
    HRESULT Compose(const WindowPresentation::FrameView& source, SIZE client,
        const BattlePresentation& layout, const BattleHudView& hud, FrameDamage damage, bool allowUpscale);
    void Overlay_Cursor(const CursorView& cursor);
    void Overlay_Guide(const BattleHudView& hud) {
        if (pixels && hud.mask && hud.layers && hud.logical.cx==logical.cx && hud.logical.cy==logical.cy)
            Draw_Hud(hud);
    }
    ScreenshotFrame View() const noexcept
    {
        return {pixels.get(), UINT(client.cx), UINT(client.cy), std::size_t(client.cx) * 4};
    }
    SIZE Logical() const noexcept { return logical; }
    RECT Dirty() const noexcept { return dirty; }
    void Invalidate() noexcept { retainedNative = false; }

private:
    using Pixel = std::uint32_t;
    struct Column { int logical, source; unsigned weight; };
    std::unique_ptr<Pixel[]> pixels;
    std::unique_ptr<Column[]> columns;
    SIZE client{}, logical{};
    RECT viewport{}, dirty{}, overlayBounds{};
    bool retainedNative{};
    RECT Clip(RECT logicalBounds) const noexcept;
    void Draw_Hud(const BattleHudView& hud);
    void Draw_World(const WindowPresentation::FrameView& frame, const BattlePresentation& layout);
};

class CpuPresenter {
public:
    CpuPresenter();
    ~CpuPresenter();
    // DX9 failure leaves the same frame available for GDI.
    HRESULT Initialize(HWND target);
    void Reset() noexcept;
    bool Active() const noexcept { return window != nullptr; }
    bool Uses_DX9() const noexcept { return device != nullptr; }
    bool Presenting() const noexcept { return presenting; }
    HRESULT Present();
    CpuFrame frame;
private:
#if defined(YR_CPU_PRESENTER_CHECK)
    friend struct CpuPresenterCheck;
#endif
    struct Device;
    std::unique_ptr<Device> device;
    HWND window{};
    bool presenting{};
    ULONGLONG retryAt{};
};

} // namespace YR::Display
