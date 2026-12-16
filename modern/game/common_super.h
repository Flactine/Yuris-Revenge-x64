// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class SuperClass;
class Cell;

namespace YR::Common::SuperWeapons {
enum class Result { Rejected, Selected, Deferred, Activated, Ended };
bool Held(SuperClass const &);
bool Available(SuperClass const &);
bool Ready(SuperClass const &);
bool Target(SuperClass const &, Cell const &, bool ai);
}
