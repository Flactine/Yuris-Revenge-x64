// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_command.h"
#include "index.h"
#include "keyboard.h"
#include "command.h"
#include "ares_csf.h"
#include "performance_hud.h"

namespace YR::PerfHud {
class Command final : public CommandClass {
public:
    char const* Get_Unique_Name() const override { return "FPSCounter"; }
    wchar_t const* Get_Category() const override {
        return AresCSF::CommandText("TXT_DEVELOPMENT", L"Development", L"\u5f00\u53d1");
    }
    wchar_t const* Get_Display_Name() const override {
        return AresCSF::CommandText("TXT_FPS_COUNTER", L"FPS Counter", L"FPS \u8ba1\u6570\u5668");
    }
    wchar_t const* Get_Description() const override {
        return AresCSF::CommandText("TXT_FPS_COUNTER_X64_DESC",
            L"Cycle FPS and average, 1% Low, CPU/RAM/GPU load, then hide.",
            L"\u4f9d\u6b21\u663e\u793a\u5e27\u7387\u548c\u5e73\u5747\u5e27\u7387\u3001"
            L"1% Low\u3001CPU/\u5185\u5b58/GPU \u5360\u7528\uff0c\u518d\u6309\u9690\u85cf\u3002");
    }
    void Execute(int) const override { Cycle(); }
};
// Resolve after the regular commands. Explicit zero unbinds and collisions
// must not take a key away from an existing command.
inline void Bind(const Command* command, int key = KN_GRAVE)
{
    if (command && key && !HotkeyCommands.Is_Present(key)) HotkeyCommands.Add_Index(key, command);
}
} // namespace YR::PerfHud
