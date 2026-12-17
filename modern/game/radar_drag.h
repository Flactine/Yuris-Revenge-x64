// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "gadget.h"

namespace YR::Spawn {
struct RadarDrag {
    unsigned button = 0;

    // Capture the physical button only after mapping and cell validation.
    constexpr void Start(unsigned physical, unsigned mapped)
    {
        if (mapped & GadgetClass::RIGHTPRESS)
            button = physical & GadgetClass::RIGHTPRESS ? GadgetClass::RIGHTHELD : GadgetClass::LEFTHELD;
    }

    constexpr void Input(unsigned physical)
    {
        if (physical & (GadgetClass::RIGHTPRESS | GadgetClass::LEFTPRESS |
            GadgetClass::RIGHTRELEASE | GadgetClass::LEFTRELEASE |
            (button == GadgetClass::RIGHTHELD ? GadgetClass::RIGHTUP : GadgetClass::LEFTUP)))
            button = 0;
    }

    constexpr bool Moving(unsigned physical) const
    {
        return button && (physical & (GadgetClass::RIGHTHELD | GadgetClass::LEFTHELD)) == button;
    }
};

inline RadarDrag radarDrag;

static_assert([] {
    using G = GadgetClass;
    RadarDrag drag;
    drag.Start(G::RIGHTPRESS, G::LEFTPRESS);
    if (drag.Moving(G::RIGHTHELD)) return false; // A unit order.
    drag.Start(G::RIGHTPRESS, G::RIGHTPRESS);
    drag.Input(G::LEFTUP | G::RIGHTHELD);
    if (!drag.Moving(G::RIGHTHELD) || drag.Moving(G::RIGHTHELD | G::LEFTHELD)) return false;
    drag.Input(G::RIGHTRELEASE);
    if (drag.Moving(G::RIGHTHELD)) return false;
    drag.Start(G::LEFTPRESS, G::RIGHTPRESS);
    drag.Input(G::RIGHTUP | G::LEFTHELD);
    if (!drag.Moving(G::LEFTHELD)) return false;
    drag.Input(G::LEFTUP);
    return !drag.Moving(G::LEFTHELD);
}());
}
