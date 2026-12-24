// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/map_actions.h"
#include "game/extensions/map_rules.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "tag.h"
#include "trigger.h"
#include "trigtype.h"
#include "taction.h"

static void CheckMapActions(HouseClass& player)
{
    namespace A = GameExtensions::MapActions;
    Verify(A::Available(), "Phobos map actions service negotiated");
    const auto mode = Session.Type;
    const bool redeploy = Session.Options.MCVRedeploy;
    Session.Type = GAME_NORMAL;
    {
        CCINIClass base,overlay;
        auto* previous=RuleINI;
        RuleINI=&base;
        Session.Options.MCVRedeploy=true;
        GameExtensions::MapRules::ConfigureRedeploy(&overlay,false);
        Verify(!Session.Options.MCVRedeploy,"A012 campaign redeploy defaults off independently of lobby settings");
        base.Put_String("Basic","MCVRedeploys","yes");
        GameExtensions::MapRules::ConfigureRedeploy(&overlay,false);
        Verify(Session.Options.MCVRedeploy,"A012 campaign inherits an explicit Basic setting");
        overlay.Put_String("Basic","MCVRedeploys","no");
        GameExtensions::MapRules::ConfigureRedeploy(&overlay,false);
        Verify(!Session.Options.MCVRedeploy,"A012 explicit map no overrides campaign rules");
        Session.Type=GAME_SKIRMISH;
        Session.Options.MCVRedeploy=true;
        GameExtensions::MapRules::ConfigureRedeploy(&overlay,false);
        Verify(Session.Options.MCVRedeploy,"A012 skirmish retains its lobby setting");
        Session.Type=GAME_NORMAL;
        RuleINI=previous;
        GameExtensions::MapRules::ConfigureRedeploy(&overlay,true);
        Verify(Session.Options.MCVRedeploy,"A012 restored 510 toggle survives contrary map settings");
        Session.Options.MCVRedeploy=redeploy;
    }
    char data[] = "4,510,0,0,-1,0,0,0,A,511,-10,P5YARD,0,0,0,0,H,512,0,0,1,0,0,0,A,611,4,P5%1.map,0,0,0,0,A";
    char original[256]{}, encoded[256]{};
    strcpy_s(original, data + 2);
    strtok(data, ",");
    TActionClass toggle, pack, attach, next;
    for (auto* op : {&toggle, &pack, &attach, &next}) {
        op->Read_INI();
        if (*encoded) strcat_s(encoded, ",");
        op->Build_INI_Entry(encoded);
    }
    Verify(!strcmp(encoded, original), "510/511/512/611 preserve adjacent FA2 parameters and -10 type");
    const auto run = [&](TActionClass& op, TriggerClass* trigger = nullptr) {
        return op(&player, nullptr, trigger, Cell(0,0));
    };
    {
        const auto point = Scen->Get_Waypoint_Cell(7);
        const int length = Map.Array.Length();
        CellClass tile;
        tile.CellID = Cell(7,7);
        const int slot = tile.CellID.X + tile.CellID.Y * MAP_CELL_H;
        if (length <= slot) Map.Array.Resize(slot + 1);
        auto* saved = length <= slot ? nullptr : Map.Array[slot];
        Map.Array[slot] = &tile;
        Scen->Set_Waypoint(7, tile.CellID);
        UnitTypeClass mobile("P5MCV");
        BuildingTypeClass type("P5YARD");
        type.IsConstructionYard = true;
        type.UndeploysInto = &mobile;
        type.MaxStrength = 100;
        BuildingClass yard;
        yard.Class = &type;
        yard.House = &player;
        yard.Strength = 100;
        yard.IsActive = yard.HasBuildupData = true;
        yard.IsInLimbo = false;
        yard.Set_Mission(MISSION_GUARD);
        player.Buildings.Add(&yard);
        pack.TriggerRect.X = player.Class->House;
        Session.Options.MCVRedeploy = false;
        const auto before = GameExtensions::MapRules::SyncWord();
        Verify(run(pack) && yard.CurrentMission == MISSION_GUARD && !yard.ArchiveTarget &&
            run(toggle) && Session.Options.MCVRedeploy, "510 enables a previously blocked yard");
        Verify(before != GameExtensions::MapRules::SyncWord(), "510 changes the live simulation checksum");
        const bool control=player.IsPlayerControl;
        player.IsPlayerControl=true;
        yard.ArchiveTarget=&tile;
        Verify(yard.Can_Be_Undeployed(),"D102 live campaign setting also enables a player-issued pack order");
        Session.Options.MCVRedeploy=false;
        Verify(!yard.Can_Be_Undeployed(),"D102 same yard refuses new player orders after disabling the setting");
        Session.Options.MCVRedeploy=true;
        yard.ArchiveTarget=nullptr;
        player.IsPlayerControl=control;
        pack.EffectLocation = WAYPT_COUNT;
        Verify(run(pack) && !yard.ArchiveTarget, "511 rejects an invalid waypoint");
        pack.EffectLocation = 7;
        yard.BeforeRaid = 1;
        Verify(run(pack) && !yard.ArchiveTarget && yard.CurrentMission == MISSION_GUARD,
            "511 preserves Ares sale guard and restores destination");
        yard.BeforeRaid = -1;
        Verify(run(pack) && yard.CurrentMission == MISSION_DECONSTRUCTION && yard.Status == A::PackInitial &&
            yard.ArchiveTarget == &tile && yard.Can_Be_Undeployed(), "511 issues a real scripted campaign yard order");
        yard.Set_Mission(MISSION_GUARD);
        Verify(!yard.Can_Be_Undeployed(), "interrupting 511 clears its authority over manual orders");
        pack.TechnoID = TStringID<24>("<All>");
        Verify(run(pack) && yard.Status == A::PackInitial, "511 wildcard packs an eligible yard");
        toggle.TriggerRect.X = 0;
        const auto credits = player.Credits;
        Verify(run(toggle) && !Session.Options.MCVRedeploy, "510 disables future yard orders");
        Verify(before == GameExtensions::MapRules::SyncWord(), "510 restoring the option restores its checksum");
        yard.Do_MISSION_DECONSTRUCTION();
        Verify(yard.Status == A::PackHolding && yard.Can_Be_Undeployed() && yard.ArchiveTarget == &tile,
            "accepted 511 survives option change without becoming a sale");
        yard.Do_MISSION_DECONSTRUCTION();
        Verify(yard.Status == A::PackDuring && yard.BState == BSTATE_CONSTRUCTION && yard.Can_Be_Undeployed() &&
            yard.ArchiveTarget == &tile && player.Credits == credits, "511 starts native pack animation without crediting a refund");
        player.Buildings.Delete(&yard);
        yard.ArchiveTarget = nullptr;
        yard.IsInLimbo = true;
        yard.House = nullptr;
        yard.Class = nullptr;
        Scen->Set_Waypoint(7, point);
        Map.Array[slot] = saved;
        if (length <= slot) Map.Array.Resize(length);
    }
    {
        TriggerTypeClass definition("P5FOLLOW"), unrelated("P5OTHER");
        TriggerClass trigger(&definition), head(&unrelated);
        TagClass tag;
        tag.Trigger = &head;
        head.LinkedTo = &trigger;
        UnitClass engine, car, prior, old;
        engine.Tag = &tag;
        prior.FollowingMe = &car;
        engine.FollowingMe = &old;
        car.IsFollowing = old.IsFollowing = true;
        attach.TriggerRect.X = Units.Count();
        Verify(!run(attach, &trigger) && engine.FollowingMe == &old, "512 invalid index leaves followers intact");
        attach.TriggerRect.X = Units.ID(&car);
        Verify(run(attach, &trigger) && engine.FollowingMe == &car && car.IsFollowing &&
            !old.IsFollowing && !prior.FollowingMe, "512 finds a linked trigger and transfers both follower links");
        engine.Tag = nullptr;
        car.Tag = &tag;
        attach.TriggerRect.X = Units.ID(&engine);
        Verify(!run(attach, &trigger) && engine.FollowingMe == &car && !car.FollowingMe,
            "512 rejects a circular train without detaching the old car");
        car.Tag = nullptr;
        engine.FollowingMe = nullptr;
        head.LinkedTo = nullptr;
        tag.Trigger = nullptr;
    }
    {
        char first[_MAX_PATH], second[_MAX_PATH];
        memcpy(first, Scen->NextScenarioName, sizeof(first));
        memcpy(second, Scen->AltNextScenarioName, sizeof(second));
        Verify(run(next) && !strcmp(Scen->NextScenarioName,"P5%1.map") &&
            !strcmp(Scen->AltNextScenarioName,"P5%1.map"), "611 sets both campaign branches with literal percent");
        char longRoute[] = "1,611,4,1234567890123456789012345678.map,0,0,0,0,A";
        strtok(longRoute, ",");
        TActionClass invalid;
        invalid.Read_INI();
        Verify(run(invalid) && !strcmp(Scen->NextScenarioName,"P5%1.map"), "611 rejects overlong routes without truncation");
        strcpy_s(next.Text, "0");
        Verify(run(next) && !strcmp(Scen->NextScenarioName,"P5%1.map"), "611 zero leaves routing unchanged");
        Session.Type = GAME_SKIRMISH;
        strcpy_s(next.Text, "ignored.map");
        Verify(run(next) && !strcmp(Scen->NextScenarioName,"P5%1.map"), "611 ignores skirmish");
        memcpy(Scen->NextScenarioName, first, sizeof(first));
        memcpy(Scen->AltNextScenarioName, second, sizeof(second));
    }
    Session.Type = mode;
    Session.Options.MCVRedeploy = redeploy;
}
