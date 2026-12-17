// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/ai_ini.h"
#include "game/extensions/tech_routes.h"
static void CheckTechRoutes(HouseClass& player) {
    namespace Routes = GameExtensions::TechRoutes;
    auto* prior = RuleINI;
    CCINIClass rules, map;
    RuleINI = &rules;
    rules.Put_String("AITechRoutes", "1", "P5ROUTE");
    rules.Put_String("P5ROUTE", "Buildings", "<none>");
    map.Put_String("aitechroutes", "2", "P5BAD");
    Routes::Configure(GameExtensions::AIIni::Layers(&map));
    Verify(Routes::Key(" p5route ") == 1 && Routes::ValidKey(1), "route registry canonical lookup");
    Verify(Routes::Key("P5BAD") == 2 && Routes::ValidKey(2), "map registry overlay");
    Verify(!Routes::Matches(player, 2), "invalid route never matches");
    std::vector<uint32_t> words;
    Routes::Capture(words);
    int count = 0;
    Verify(Routes::Validate(words, count) && count == 2, "tech routes save validates");
    Routes::Clear();
    Verify(Routes::Restore(words) && Routes::Key("P5ROUTE") == 1, "tech routes restore registry");
    words.push_back(7);
    Verify(!Routes::Validate(words, count), "tech routes reject trailing save data");
    Routes::Clear();
    RuleINI = prior;
}
