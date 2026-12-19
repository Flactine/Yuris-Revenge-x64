// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battlefield_camera.h"
#include "ares_csf.h"
#include "_command.h"
#include "command.h"
#include "extensions/service_lookup.h"
#include "extensions/tactical_zoom.h"

namespace YR::Display {
class ZoomCommand final : public CommandClass {
    ZoomKey action;
    const char *name, *label, *description;
    const wchar_t *english, *chinese;
public:
    ZoomCommand(ZoomKey key, const char* id, const char* title, const char* desc,
        const wchar_t* en, const wchar_t* zh)
        : action(key), name(id), label(title), description(desc), english(en), chinese(zh) {}
    const char* Get_Unique_Name() const override { return name; }
    const wchar_t* Get_Category() const override {
        return AresCSF::CommandText("TXT_INTERFACE", L"Interface", L"\u754c\u9762");
    }
    const wchar_t* Get_Display_Name() const override { return AresCSF::CommandText(label, english, chinese); }
    const wchar_t* Get_Description() const override { return AresCSF::CommandText(description, english, chinese); }
    void Execute(int) const override { Battlefield_Zoom_Command(action); }
};
inline void RegisterZoomCommands()
{
    // No default bindings. The player can reuse existing command names in keyboard.ini.
    AllCommands.Add(new ZoomCommand(ZoomKey::In, "Tactical Zoom In", "TXT_TACTICAL_ZOOM_IN",
        "TXT_TACTICAL_ZOOM_IN_DESC", L"Tactical Zoom In", L"\u653e\u5927\u6218\u672f\u89c6\u89d2"));
    AllCommands.Add(new ZoomCommand(ZoomKey::Out, "Tactical Zoom Out", "TXT_TACTICAL_ZOOM_OUT",
        "TXT_TACTICAL_ZOOM_OUT_DESC", L"Tactical Zoom Out", L"\u7f29\u5c0f\u6218\u672f\u89c6\u89d2"));
    AllCommands.Add(new ZoomCommand(ZoomKey::Reset, "Tactical Zoom Reset", "TXT_TACTICAL_ZOOM_RESET",
        "TXT_TACTICAL_ZOOM_RESET_DESC", L"Tactical Zoom Reset", L"\u6062\u590d\u539f\u59cb\u89c6\u89d2"));
    const auto* cuts = GameExtensions::Lookup<YR_CameraActionV1>(YR_CAMERA_ACTION_SERVICE, 1);
    if (cuts && cuts->cut)
        AllCommands.Add(new ZoomCommand(ZoomKey::Fit, "Tactical Zoom Fit Map", "TXT_TACTICAL_ZOOM_FIT",
            "TXT_TACTICAL_ZOOM_FIT_DESC", L"Tactical Zoom Fit Map", L"\u663e\u793a\u6574\u5f20\u5730\u56fe"));
}
}
