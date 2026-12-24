// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace S=GameExtensions::Battle::Special;
    UnitTypeClass ruleType("B_B3_RULE");
    Actor unit;
    unit.Class=&ruleType;
    unit.House=&player;
    unit.IsActive=true;
    unit.IsInLimbo=false;
    unit.Strength=100;
    unit.Set_Coord(origin);
    CHECK(S::Organic(unit,&computer,30,true)==2 && S::Organic(unit,&computer,30,false)==1);
    CHECK(S::KillWarhead(unit,&computer,true,&wh)==&wh);
    CHECK(S::Landing(unit,MISSION_GUARD)==(player.IsHuman ? MISSION_GUARD : MissionType(0)));
    CHECK(S::RuleValue(unit,4,0,0,1,&actor)==1);
    CHECK(!S::RuleValue(unit,4,1,0,1,&actor,nullptr,0,1));
    CHECK(!S::RuleValue(unit,5,1,0,1,&actor) && !S::RuleValue(unit,6,1,0,1));
    CHECK(!S::Allowed(unit,&actor,airGun,1,true) && S::Allowed(unit,&actor,airGun,0,true));
    CHECK(S::Capture::Source(&actor,&unit)==-1);
    {
        S::Capture outer(&actor,&unit,51);
        { S::Capture inner(&unit,&actor,52);
          CHECK(S::Capture::Source(&unit,&actor)==52 && S::Capture::Source(&actor,&unit)==-1); }
        CHECK(S::Capture::Source(&actor,&unit)==51);
    }
    CHECK(S::Capture::Source(&actor,&unit)==-1);
    unit.IsInLimbo=true;
    CHECK(S::RuleValue(unit,6,1,0,1)==1);
}
