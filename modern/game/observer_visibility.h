// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class TechnoClass;

namespace YR::View {
// Presentation only. Never substitute these for a house's sensor coverage.
bool SharesCloak(const TechnoClass& object);
bool VisibleToPointer(const TechnoClass& object);
void DetachForCloak(TechnoClass& object);
bool DetachingForCloak(const TechnoClass& object);
unsigned short ColorAddTint(int index);
unsigned short ProtectionTint(const TechnoClass& object);
unsigned short AirstrikeTint(const TechnoClass& object);
}
