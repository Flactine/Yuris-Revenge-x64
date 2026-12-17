// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class TechnoClass;
class FootClass;

namespace GameExtensions::TeamMasks {
// Phobos numbered masks only. Diplomacy, targeting capability and explicit
// AITargetTypes lists are handled separately by the acquisition code.
bool Match(TechnoClass& candidate, int mask, FootClass& leader);
}
