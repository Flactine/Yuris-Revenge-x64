// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace YR::Display {
struct SidebarFlash {
    static constexpr unsigned MaxSupers = 32;
    bool cameos{true}, supers{}, debug{};
    int period{1000}, pulses{2}, boost{30};
    int x{}, y{}, width{60}, height{48};
    bool calibrated{};
    static constexpr bool ValidSlot(int slot) noexcept { return unsigned(slot) < MaxSupers; }
    bool Anchor(int slot, int screenWidth, int screenHeight, int& left, int& top) const noexcept {
        if (!ValidSlot(slot) || screenWidth <= 0 || screenHeight <= 0) return false;
        const auto px = int64_t(x) + int64_t(slot) * width;
        const auto py = int64_t(screenHeight) - height - y;
        if (px <= -width || px >= screenWidth || py <= -height || py >= screenHeight ||
            px + width > INT32_MAX || py + height > INT32_MAX) return false;
        left = int(px);
        top = int(py);
        return true;
    }
    void Normalize() noexcept {
        period = std::clamp(period,200,5000);
        pulses = std::clamp(pulses,1,6);
        boost = std::clamp(boost,0,100);
        width = std::clamp(width,16,120);
        height = std::clamp(height,16,120);
    }
};

// Animation state belongs to a UI slot, never a saved game object. An unseen
// slot, a changed ID or a change of tab starts a new observation.
struct SidebarPulse {
    uint64_t key{};
    uint32_t pass{}, start{};
    bool seen{}, ready{}, running{};
    double Sample(const SidebarFlash& config, uint32_t now, uint32_t serial, uint64_t id,
                  bool charged, bool building, bool edgeOnly) noexcept {
        const bool same = seen && key == id && serial - pass <= 1;
        if (!same) running = false;
        if (charged && (!same || !ready) && (same || !edgeOnly)) {
            start = now;
            running = true;
        }
        key = id;
        pass = serial;
        seen = true;
        ready = charged;
        const uint32_t elapsed = now - start;
        if ((!charged && !edgeOnly) || (!building && elapsed >= unsigned(config.period * config.pulses)))
            running = false;
        if (!running) return 1.0;
        const double phase = double(elapsed % config.period) / config.period;
        return 1.0 + config.boost * 0.005 * (1.0 + std::cos(6.283185307179586 * phase));
    }
};

// Only an actively pulsing clipped icon is visited. One lookup per channel
// avoids three floating point multiplications per pixel.
inline void BrightenSidebar565(uint16_t* data, int pitch, int w, int h, double factor) noexcept {
    if (!data || pitch < w || w <= 0 || h <= 0 || factor <= 1.0) return;
    uint16_t rb[32], g[64];
    for (int i = 0; i < 64; ++i) {
        const int value = int(i * factor + 0.5);
        if (i < 32) rb[i] = uint16_t((std::min)(31,value));
        g[i] = uint16_t((std::min)(63,value) << 5);
    }
    for (int y = 0; y < h; ++y) {
        auto* row = data + pitch * y;
        for (int x = 0; x < w; ++x) {
            const uint16_t color = row[x];
            row[x] = uint16_t((rb[color >> 11] << 11) | g[(color >> 5) & 63] | rb[color & 31]);
        }
    }
}

struct ModularSidebar {
    bool enabled{}, overlay{}, edgePan{}, radarOnly{}, keepRadar{}, cycle{}, autoHide{}, support{};
    bool radarFit{true}, shellFit{}, six{};
    bool progress{};
    int progressX{}, progressY{};
    int columns{2}, rows{};
    enum Mode { FullHeight, Rows, Ratio } mode{};
    double ratio{1.0};
    int showDelay{120}, hideDelay{240};
    void Normalize() noexcept {
        if (columns < 1 || columns > 7) columns = 2;
        if (rows < 0 || rows > 40) rows = 0;
        if (!(ratio > 0 && ratio <= 1)) ratio = 1;
        overlay &= enabled;
        shellFit &= overlay && (columns == 3 || columns == 4);
        radarFit &= overlay && !shellFit && (columns == 3 || columns == 4);
        six &= overlay && columns >= 3;
        autoHide &= overlay && columns >= 3 && mode != FullHeight;
        if (showDelay < 0) showDelay = 120;
        if (hideDelay < 0) hideDelay = 240;
    }
    int RowLimit(int available) const noexcept {
        if (!enabled || available < 1) return available;
        if (mode == Rows) return std::clamp(rows,1,available);
        if (mode == Ratio) return (std::max)(1,int(ratio * available));
        return available;
    }
};

struct SidebarVisibility {
    enum State { Open, Radar, Hidden } state{};
    bool waiting{}, automatic{}, keyboard{};
    uint32_t since{};
    void Toggle(const ModularSidebar& options) noexcept {
        waiting = automatic = keyboard = false;
        if (state == Open) state = options.cycle || options.keepRadar ? Radar : Hidden;
        else if (state == Radar && options.cycle) state = Hidden;
        else state = Open;
    }
    void Wake() noexcept {
        *this = {};
        keyboard = true;
    }
    bool Poll(const ModularSidebar& options, uint32_t now, bool inside, bool edge, bool blocked) noexcept {
        if (inside && !blocked) keyboard = false;
        if (blocked || keyboard || !options.autoHide || (state == Open ? inside : !automatic || !edge)) {
            waiting = false;
            return false;
        }
        if (!waiting) { since = now; waiting = true; }
        if (now - since < unsigned(state == Open ? options.hideDelay : options.showDelay)) return false;
        waiting = false;
        automatic = state == Open;
        state = automatic ? (options.keepRadar ? Radar : Hidden) : Open;
        return true;
    }
};

// Read once through the scenario's borrowed config view. No string or
// callback from that view escapes this function.
template<typename Reader>
void ReadSidebarEffects(Reader read, SidebarFlash& flash, ModularSidebar& layout)
{
    const char* section = "Sidebar";
    auto flag = [&](const char* key, bool fallback=false, bool player=false) {
        const std::string_view value = read(player,section,key);
        if (value.empty()) return fallback;
        switch (value.front()) {
            case '1': case 'T': case 't': case 'Y': case 'y': return true;
            case '0': case 'F': case 'f': case 'N': case 'n': return false;
            default: return fallback;
        }
    };
    auto number = [&](const char* key, auto fallback) {
        const std::string_view value = read(false,section,key);
        if (value.empty()) return fallback;
        auto n = fallback;
        const auto result = std::from_chars(value.data(),value.data()+value.size(),n);
        return result.ec == std::errc{} && result.ptr == value.data()+value.size() ? n : fallback;
    };
    flash = {};
    flash.cameos = flag("CameoFlash",true);
    flash.period = number("CameoFlashPeriod",1000);
    flash.pulses = number("CameoFlashPulses",2);
    flash.boost = number("CameoFlashBoost",30);
    flash.supers = flag("SWFlash");
    flash.debug = flag("SWFlashDebug");
    flash.x = number("SWFlashX",0);
    flash.y = number("SWFlashY",0);
    flash.width = number("SWFlashW",60);
    flash.height = number("SWFlashH",48);
    flash.calibrated = flash.x || flash.y || flash.width!=60 || flash.height!=48;
    flash.Normalize();
    layout = {};
    layout.progress = flag("ProducingProgress.Show");
    section = "Kaleidoscope";
    layout.enabled = flag("Sidebar.Modular",false,true);
    if (!layout.enabled) return;
    layout.columns = number("Sidebar.Columns",2);
    layout.overlay = flag("Sidebar.Overlay");
    layout.radarFit = flag("Sidebar.RadarFit",true);
    layout.shellFit = flag("Sidebar.ShellFit",flag("Sidebar.ShellFit",false,true));
    layout.six = flag("Sidebar.SixCategories");
    if (layout.six && layout.progress) {
        const std::string_view offsets = read(false,section,"Sidebar.SixCategories.ProducingProgress.Offset");
        const auto separator = offsets.find(',');
        if (separator != std::string_view::npos) {
            auto parse = [](std::string_view s) {
                while (s.size() && s.front()==' ') s.remove_prefix(1);
                int n{};
                const auto result = std::from_chars(s.data(),s.data()+s.size(),n);
                return result.ec == std::errc{} && n >= -192 && n <= 192 ? n : 0;
            };
            layout.progressX = parse(offsets.substr(0,separator));
            layout.progressY = parse(offsets.substr(separator+1));
        }
    }
    layout.rows = number("Sidebar.Rows",0);
    const double legacy = number("Sidebar.HeightPercent",1.0);
    layout.ratio = number("Sidebar.HeightRatio",legacy > 1 ? legacy / 100 : legacy);
    const std::string_view mode = read(false,section,"Sidebar.HeightMode");
    auto equals = [&](std::string_view name) {
        return mode.size() == name.size() && std::equal(mode.begin(),mode.end(),name.begin(),
            [](char a,char b) { return (a | 32) == b; });
    };
    if (equals("rows")) layout.mode = ModularSidebar::Rows;
    else if (equals("ratio")) layout.mode = ModularSidebar::Ratio;
    layout.edgePan = flag("Sidebar.EdgePan",flag("Sidebar.EdgePan",false,true));
    layout.radarOnly = flag("Sidebar.RadarOnlyWhenNoFactory");
    layout.keepRadar = flag("Sidebar.CollapseKeepRadar");
    layout.cycle = flag("Sidebar.CollapseCycle");
    layout.autoHide = flag("Sidebar.AutoHide");
    layout.support = flag("Sidebar.SupportBars");
    layout.showDelay = number("Sidebar.AutoHide.ShowDelay",120);
    layout.hideDelay = number("Sidebar.AutoHide.HideDelay",240);
    layout.Normalize();
}
}
