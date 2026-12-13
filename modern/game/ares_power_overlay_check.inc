// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ares_power_overlay.h"

namespace YR::Tests {
struct PowerOverlayCheck {
    struct Header final : ShapeSet {
        explicit Header(short count) { Flags = 0; Width = Height = 20; Count = count; }
    };

    static void Run(void (*check)(bool, const char *), HouseClass &player, RulesClass &rules)
    {
        auto *oldWrench = BuildingTypeClass::WrenchShapes;
        auto *oldPower = BuildingTypeClass::PowerOffShapes;
        const bool allowed = rules.TogglePowerAllowed, enemies = rules.EnemyWrench;
        Header wrench(7), power(3), empty(0);
        BuildingTypeClass::WrenchShapes = &wrench;
        BuildingTypeClass::PowerOffShapes = &power;
        HouseClass owner(player.Class), opponent(player.Class);
        BuildingTypeClass type("TPOVERLAY");
        BuildingClass site(&type, &owner);
        auto *b = &site;
        b->IsOn = false;
        b->IsRepairing = true;
        b->Cloak = UNCLOAKED;
        auto markers = [&] { return PowerOverlay::Select(*b, &owner, false, rules); };
        rules.TogglePowerAllowed = false;
        check(!markers().power && markers().wrench == &wrench,
            "disabled TogglePower leaves the owner's repair wrench alone");
        rules.TogglePowerAllowed = true;
        rules.EnemyWrench = true;
        int submitted = 0;
        const Point2D center(100, 80);
        markers().Draw(center, 7, 4, [&](ShapeSet const *shape, int frame, Point2D pos) {
            if (shape == &wrench && frame == 5 && pos == Point2D(93, 73)) submitted |= 1;
            if (shape == &power && frame == 2 && pos == Point2D(118, 98)) submitted |= 2;
        });
        check(submitted == 3, "power and repair markers use separate frame counts and diagonal offsets");
        auto visible = PowerOverlay::Select(*b, &opponent, false, rules);
        check(visible.wrench && !visible.power, "an enemy seeing a wrench cannot see the switch state");
        b->Cloak = CLOAKED;
        check(!PowerOverlay::Select(*b, &opponent, false, rules).wrench,
            "a cloaked enemy building never exposes its repair marker");
        rules.EnemyWrench = false;
        visible = PowerOverlay::Select(*b, nullptr, true, rules);
        check(visible.power && visible.wrench, "an observer can see both markers without a local house");
        b->BeingWarpedOut = true;
        check(!markers().power && !markers().wrench, "temporal displacement suppresses both markers");
        b->BeingWarpedOut = false;
        b->IsOn = true;
        b->IsPoweredOn = false;
        check(!markers().power, "an automatic power outage does not indicate a manual switch");
        b->IsOn = false;
        BuildingTypeClass::PowerOffShapes = nullptr;
        bool centered = false;
        markers().Draw(center, 0, 0, [&](ShapeSet const *shape, int frame, Point2D pos) {
            centered = shape == &wrench && frame == 0 && pos == center;
        });
        check(centered, "missing power artwork leaves the wrench centered even at minimum animation speed");
        BuildingTypeClass::PowerOffShapes = &power;
        BuildingTypeClass::WrenchShapes = &empty;
        centered = false;
        markers().Draw(center, 4, 4, [&](ShapeSet const *shape, int frame, Point2D pos) {
            centered = shape == &power && frame == 0 && pos == center;
        });
        check(centered && !markers().wrench, "zero-frame wrench leaves the animated power marker centered");
        b->IsRepairing = false;
        BuildingTypeClass::WrenchShapes = oldWrench;
        BuildingTypeClass::PowerOffShapes = oldPower;
        rules.TogglePowerAllowed = allowed;
        rules.EnemyWrench = enemies;
    }
};
}
