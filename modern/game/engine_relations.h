// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_relations.h"

namespace YR::Common::Relations::Engine {
inline bool Join(TeamClass& team, FootClass& member, bool forced = false) {
    return team.Class && team.Class->TaskForce && team.AddMember(&member, forced);
}
inline bool Leave(FootClass& member) {
    return member.Team && member.Team->Remove(&member);
}
}
