// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoTypeClass;
namespace GameExtensions::Battle {
// Internal immutable view. -1 is absent. Add/remove must use the same
// scenario values. Never consult a live listener while changing counts.
struct KeepDefaults {
    int buildings=-1,defenses=-1,infantry=-1,vehicles=-1,aircraft=-1;
    bool Applies(const TechnoTypeClass&,bool native) const noexcept;
};
}
