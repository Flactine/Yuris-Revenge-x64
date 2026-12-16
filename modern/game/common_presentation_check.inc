// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_draw.h"
#include "game/common_input.h"
#include "game/common_presentation.h"
#include "bsurface.h"

static void CheckCommonPresentation(HouseClass& owner, BuildingTypeClass& type) {
    using namespace YR::Common;
    {
        unsigned short pixels[16]{};
        BSurface surface(4, 4, 2, pixels);
        LocalCanvas canvas(&surface, Rect(0, 0, 4, 4));
        bool denied = false;
        std::thread worker([&] {
            denied = !canvas.Fill(Rect(0, 0, 2, 2), 47) &&
                !canvas.Text(L"worker", Point2D(0, 0), 47, TextPrintType(0));
        });
        worker.join();
        Check(denied && !pixels[0] && !pixels[5], "K1 worker cannot use a borrowed game-thread canvas");
        Check(canvas.Fill(Rect(0, 0, 2, 2), 47) && pixels[0] == 47 && pixels[5] == 47,
            "K1 owning thread retains its canvas after rejected worker draw");
    }
    Check(InitialKeyPress(1) && !InitialKeyPress(0x40000001) &&
        SidebarButton(KN_BUTTON | 102, KN_BUTTON, 101, 2) == 1 &&
        SidebarButton(102, KN_BUTTON, 101, 2) == -1 &&
        SidebarButton(KN_BUTTON | 103, KN_BUTTON, 101, 2) == -1, "K2 key edge and button range");
    Check(RefreshTab(2, 2, 4) && !RefreshTab(1, 2, 4) && !RefreshTab(-1, -1, 4) &&
        !RefreshTab(4, 4, 4), "K2 redraw only a valid active tab");
    ToolTipManager tips(nullptr);
    ToolTip tip;
    tip.ID = 203;
    tip.OnSidebar = true;
    tip.Region.Set(0, 0, 10, 10);
    const bool added = ReplaceTooltip(&tips, tip);
    tip.Region.X = 7;
    ToolTip result;
    Check(added && ReplaceTooltip(&tips, tip) && tips.Get_Count() == 1 &&
        tips.Find(tip.ID, &result) && result.OnSidebar && result.Region.X == 7, "K2 tooltip replacement");
    tip.Region.Width = 0;
    Check(!ReplaceTooltip(&tips, tip) && !tips.Get_Count(), "K2 removed control leaves no tooltip");
    TechnoRef saved;
    {
        CommonSyncChecks::Site site(type, owner);
        saved = Reference(site);
        CurrentObject.Add(&site);
        site.IsSelected = true;
        Check(PrimarySelection() == &site && ResolveSelection(saved) == &site, "K2 select registered site");
        {
            YR::Common::Engine::PresentationScope rendering;
            {
                YR::Common::Engine::InputScope input;
                Check(ResolveSelection(saved) == &site && !CommandsAllowed() &&
                    !YR::Common::Engine::CanSwitch(), "input inside rendering keeps selection read-only");
            }
            Check(!CommandsAllowed() && !YR::Common::Engine::CanSave(),
                "leaving nested input preserves presentation restrictions");
        }
        Check(CommandsAllowed() && ResolveSelection(saved) == &site,
            "render completion restores simulation access without losing selection");
        CurrentObject.Delete(&site);
        site.IsSelected = false;
        Check(!ResolveSelection(saved), "K2 deselected site invalidates pending UI");
    }
    Check(!ResolveSelection(saved) && !PrimarySelection(), "K2 destroyed selection disappears");
    extern Tactical* TacticalMap;
    auto* previous = TacticalMap;
    {
        Tactical camera;
        Point2D before, after;
        const Coord world(256, 256, 0);
        const bool projected = Project(&camera, world, before);
        camera.TacPixelX += 13;
        camera.TacPixelY += 7;
        Check(projected && Project(&camera, world, after) && after == before - Point2D(13, 7) &&
            !Project(nullptr, world, after), "K1 camera movement and missing camera");
    }
    TacticalMap = previous;
    YR::Tests::PowerOverlayCheck::Header icon(3), empty(0);
    Check(LocalFrame(nullptr, 0, 1) == -1 && LocalFrame(&empty, 2, 0) == -1 &&
        LocalFrame(&icon, 5, 6) == 2 && LocalFrame(&icon, 6, 6) == 0, "K3 SHP loop and missing frames");
    Announce(nullptr);
    Announce("EVA_MISSING_TEST_LABEL");
    Check(!PlaySound(-1) && !PlaySound(VocArray.Count()) &&
        !wcscmp(LocalText("TXT_TEST_MISSING", L"fallback", nullptr), L"fallback"), "K3 missing local resources");
}
