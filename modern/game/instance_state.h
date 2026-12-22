// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace YR::Spawn {
// A second game using the same directory can read the common preferences
// but must not overwrite the owner's settings, client results or log.
inline bool secondaryInstance=false;
}
