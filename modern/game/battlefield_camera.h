// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>

class Surface;

namespace YR::Display {

struct BattleCamera {
    int left{}, screenWidth{}, screenHeight{}, width{}, height{}, percent{100};
    bool fixed{};
    bool operator==(const BattleCamera&) const = default;
    constexpr bool Native() const noexcept { return !fixed && percent == 100; }
    // Local half-open target inside the logical battlefield. Match the
    // original fixed view's integer truncation and right/bottom odd pixel.
    struct Target {
        int x, y, w, h;
        constexpr bool Contains(int px, int py) const noexcept {
            return px >= x && py >= y && px < x+w && py < y+h;
        }
    };
    constexpr Target Destination() const noexcept {
        if (!fixed) return {0, 0, screenWidth, screenHeight};
        int w = screenWidth, h = int(std::int64_t(w) * height / width);
        if (h > screenHeight) {
            h = screenHeight;
            w = int(std::int64_t(h) * width / height);
        }
        return {(screenWidth-w)/2, (screenHeight-h)/2, (std::max)(1,w), (std::max)(1,h)};
    }
    static constexpr int Bar = 32;

    static constexpr BattleCamera Make(int x, int w, int h, int zoom) noexcept
    {
        return {x, w, h, (w * 100 + zoom / 2) / zoom, (h * 100 + zoom / 2) / zoom, zoom};
    }

    constexpr int Pitch() const noexcept { return (std::max)(width, screenWidth); }
    // Same playable bounds as Map_Margins, including the vertical margin.
    constexpr int FitMapPercent(int columns, int rows) const noexcept
    {
        if (columns <= 0 || rows <= 0 || screenWidth <= 0 || screenHeight <= 0) return 0;
        const auto fit = (std::min)(100LL * screenWidth / (60LL * columns),
            100LL * screenHeight / (30LL * rows + 135));
        return int(std::clamp(fit, 1LL, 200LL));
    }
    constexpr int Rows() const noexcept { return (std::max)(height, screenHeight) + Bar; }
    constexpr bool Fits(int sidebar) const noexcept
    {
        // Bound all plane sizes before allocating, including the unused HUD margin.
        return width > 0 && height > 0 && Pitch() + sidebar <= 8192 && Rows() <= 8192 &&
            std::int64_t(Pitch() + sidebar) * Rows() <= 16 * 1024 * 1024;
    }
    constexpr int MinimumZoom(int sidebar) const noexcept
    {
        if (Make(left, screenWidth, screenHeight, 50).Fits(sidebar)) return 50;
        return Make(left, screenWidth, screenHeight, 75).Fits(sidebar) ? 75 : 100;
    }
    constexpr bool Contains(int x, int y) const noexcept
    {
        return x >= left && x < left + screenWidth && y >= 0 && y < screenHeight;
    }

    // Match the presenter's texel centers, including a drag just outside the view.
    static constexpr int Sample(int p, int source, int display) noexcept
    {
        const auto n = (2LL * p + 1) * source;
        return static_cast<int>((n - (n < 0 ? 2 * display - 1 : 0)) / (2 * display));
    }
    constexpr int X(int x) const noexcept { return Sample(x - left, width, screenWidth); }
    constexpr int Y(int y) const noexcept { return Sample(y, height, screenHeight); }
    constexpr int CenterX(int origin, int x, const BattleCamera& next) const noexcept
    {
        return origin + X(x) - next.X(x) + next.width / 2;
    }
    constexpr int CenterY(int origin, int y, const BattleCamera& next) const noexcept
    {
        return origin + Y(y) - next.Y(y) + next.height / 2;
    }
};

struct BattleZoomRequest {
    int target{100}, wheel{}, x{}, y{};
    std::int64_t widenAt{};
    // Combine a short burst before allocating a larger world. Never extend
    // this deadline on subsequent notches, even if the wheel keeps moving.
    constexpr void Coalesce(int plane, std::int64_t ms) noexcept
    {
        if (target >= plane) widenAt = 0;
        else if (!widenAt) widenAt = ms + 40;
    }
    void Queue(int px, int py, int delta, bool reset, int minimum = 50) noexcept
    {
        x = px;
        y = py;
        if (reset) {
            target = 100;
            wheel = 0;
            return;
        }
        wheel += delta;
        // Clamp each wheel message, before the burst is combined. Overscroll
        // at either limit must not consume the first notch back.
        target = std::clamp(target + 25 * (wheel / 120), minimum, 200);
        wheel %= 120;
        if ((target == minimum && wheel < 0) || (target == 200 && wheel > 0)) wheel = 0;
    }
};

// Source pixels relative to the current tactical surface. Interpolate the
// edges together so even a one-pixel rounding difference stays in bounds.
struct BattleView {
    int x{}, y{}, width{}, height{};
    bool operator==(const BattleView&) const = default;
    constexpr int X(int px, const BattleCamera& plane) const noexcept
    {
        const auto d = plane.Destination();
        return x + BattleCamera::Sample(px - plane.left - d.x, width, d.w);
    }
    constexpr int Y(int py, const BattleCamera& plane) const noexcept
    {
        const auto d = plane.Destination();
        return y + BattleCamera::Sample(py - d.y, height, d.h);
    }
    constexpr BattleView Towards(const BattleView& end, int ms, int duration = Duration) const noexcept
    {
        if (ms >= duration) return end;
        if (ms <= 0) return *this;
        const int weight = ms * ms * (3 * duration - 2 * ms);
        const int total = duration * duration * duration;
        const auto blend = [weight, total](int a, int b) {
            return int((std::int64_t(a) * (total - weight) + std::int64_t(b) * weight + total / 2) / total);
        };
        const int left = blend(x, end.x), top = blend(y, end.y);
        return {left, top, blend(x + width, end.x + end.width) - left,
            blend(y + height, end.y + end.height) - top};
    }
    static constexpr int Duration = 150;
};

// One query owns one numeric mapping, including the published animation crop.
// No game object, surface or extension loans survive capture. Current() is a
// same-query guard; persistent gestures keep using BattleCapture::InputStamp.
struct BattleInputView {
    struct Area {
        int x{}, y{}, width{}, height{};
        bool operator==(const Area&) const = default;
        constexpr bool Contains(int px, int py) const noexcept {
            return width > 0 && height > 0 && px >= x && py >= y &&
                std::int64_t(px) - x < width && std::int64_t(py) - y < height;
        }
    };
    BattleCamera camera{};
    BattleView view{};
    Area nativeArea{}, radar0{}, radar1{}, radar2{}, radar3{}, grid0{}, grid1{}, grid2{};
    Area shownRadar0{}, shownRadar1{}, shownRadar2{}, shownRadar3{}, shownGrid0{}, shownGrid1{}, shownGrid2{};
    int tacticalX{}, tacticalY{}, originX{}, originY{}, frame{};
    int shift{}, gapX{}, gapY{}, drawerLeft{};
    std::uint64_t world{}, viewport{}, pointerGeneration{}, presentedRevision{};
    bool ready{}, active{}, drawer{};
    bool operator==(const BattleInputView&) const = default;
    constexpr bool Valid() const noexcept {
        return ready && (!active || (camera.screenWidth > 0 && camera.screenHeight > 0 &&
            camera.width > 0 && camera.height > 0 && view.width > 0 && view.height > 0));
    }
    constexpr bool Contains(int x, int y) const noexcept {
        if (!Valid() || radar0.Contains(x,y) || radar1.Contains(x,y) || radar2.Contains(x,y) ||
            radar3.Contains(x,y) || grid0.Contains(x,y) || grid1.Contains(x,y) || grid2.Contains(x,y) ||
            shownRadar0.Contains(x,y) || shownRadar1.Contains(x,y) || shownRadar2.Contains(x,y) ||
            shownRadar3.Contains(x,y) || shownGrid0.Contains(x,y) || shownGrid1.Contains(x,y) || shownGrid2.Contains(x,y) ||
            (drawer && x >= drawerLeft)) return false;
        if (!active) return nativeArea.Contains(x,y);
        if (!camera.Contains(x,y)) return false;
        x += shift;
        if (x >= camera.left + camera.screenWidth ||
            (camera.fixed && !camera.Destination().Contains(x-camera.left,y))) return false;
        return (!gapX || unsigned(view.X(x,camera)-gapX/2) < unsigned(camera.width-gapX)) &&
            (!gapY || unsigned(view.Y(y,camera)-gapY/2) < unsigned(camera.height-gapY));
    }
    // Conversion deliberately does not call Contains: drag endpoints can be
    // outside the image. Invalid reads leave the caller's coordinates intact.
    constexpr void To_Render(int& x, int& y) const noexcept {
        if (!Valid() || !active) return;
        x = camera.left + view.X(x+shift,camera);
        y = view.Y(y,camera);
    }
    // Takes screen absolute coordinates, not the result of To_Render.
    constexpr void To_Local(int& x, int& y) const noexcept {
        if (!Valid()) return;
        To_Render(x,y);
        x -= tacticalX;
        y -= tacticalY;
    }
};
BattleInputView Capture_Battlefield_Input_View() noexcept;
bool Battlefield_Input_View_Current(const BattleInputView& view) noexcept;

// Reversing changes only the direction of the clock. Repeated scroll
// messages cannot restart the easing curve or advance it twice per frame.
struct BattleSlide {
    static constexpr int Duration = 220;
    int elapsed{};
    bool opening{};
    std::int64_t last{};
    constexpr bool Active() const noexcept { return opening || elapsed; }
    constexpr void Aim(bool open, std::int64_t now) noexcept
    {
        if (opening == open) return;
        opening = open;
        last = now;
    }
    constexpr int Advance(std::int64_t now, int width) noexcept
    {
        const int step = int(std::clamp<std::int64_t>(now - last, 0, Duration));
        last = now;
        elapsed = std::clamp(elapsed + (opening ? step : -step), 0, Duration);
        constexpr int total = Duration * Duration * Duration;
        const int weight = elapsed * elapsed * (3 * Duration - 2 * elapsed);
        return int((std::int64_t(width) * weight + total / 2) / total);
    }
};

struct PanelReveal {
    int radar, grid;
    static constexpr PanelReveal Crop(int radarHeight, int gridHeight, int progress) noexcept {
        const int visible = int(std::int64_t(radarHeight + gridHeight) *
            std::clamp(progress, 0, 1000) / 1000);
        return {(std::min)(visible, radarHeight), (std::max)(0, visible - radarHeight)};
    }
};

bool Battlefield_Edge_Scroll(bool east, bool apply) noexcept;
BattleView Battlefield_Visible_View() noexcept;
BattleView Battlefield_View() noexcept;
bool Battlefield_Active() noexcept;
bool Battlefield_Fixed() noexcept;
void Toggle_Floating_Radar() noexcept;
bool Select_Overlay_State(int state) noexcept;
void Show_Overlay_Tab() noexcept;
bool Select_Overlay_Category(int page, bool cycle = false) noexcept;
void Change_Build_Grid(bool toggleQuick) noexcept;
bool Scroll_Build_Grid(int x, int y, bool up) noexcept;
// Record after sidebar drawing, inside tactical Begin/Copied. Entry guards
// compare the actually shown numeric controls with the current input layout.
void Record_Battlefield_Controls() noexcept;
// A displayed cell names a product, never an index into a mutable strip.
struct BattlefieldCameo {
    int viewer{-1}, tab{-1}, kind{}, id{}, variant{};
    bool operator==(const BattlefieldCameo&) const = default;
};
void Record_Battlefield_Cameo(int slot, BattlefieldCameo item) noexcept;
bool Battlefield_Cameo_Allowed(int slot, BattlefieldCameo item, bool queued=false) noexcept;
bool Battlefield_Control_Blocked(int x, int y) noexcept;
bool Pick_Grid_Control(int x, int y, bool alt, bool right, bool release) noexcept;
void Cancel_Grid_Control() noexcept;
void Invalidate_Battlefield_View() noexcept;
// A perspective change affects every radar dot. Consume once in the
// tactical radar's normal dirty pass, including when it was hidden.
inline thread_local bool radarViewDirty{};
bool Draw_Floating_Radar(bool changed, int output, int drain);
int Battlefield_Screen_Left() noexcept;
int Battlefield_Screen_Width() noexcept;
int Battlefield_Screen_Height() noexcept;
bool Battlefield_Contains(int x, int y) noexcept;
void Battlefield_To_Render(int& x, int& y) noexcept;
bool Battlefield_Zoom_Input(int x, int y, int wheelDelta, bool reset, bool control = false) noexcept;
enum class ZoomKey { In, Out, Reset, Fit };
void Battlefield_Zoom_Command(ZoomKey key) noexcept;
void Apply_Battlefield_Zoom();
class BattlePresentTail;
void Prepare_Battlefield_View(const BattlePresentTail& previous, bool incremental) noexcept;
void Set_Full_Width_Presentation(bool wide);
void Reset_Battlefield_Zoom(bool resume = false);
int Battlefield_Bar_Offset() noexcept;
Surface* Battle_Hud_Surface() noexcept;
void Publish_Battle_Hud(int x, int y, int width, int height, unsigned slot);

} // namespace YR::Display
