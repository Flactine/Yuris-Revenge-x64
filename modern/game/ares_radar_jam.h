// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class HouseClass;
class TechnoClass;

namespace AresRadarJam {
void Synchronize(TechnoClass const &object);
void Remove(TechnoClass const *object);
bool Jammed(TechnoClass const *receiver);
void Forget(HouseClass const *owner);
void Clear();
void Rebuild();
}
