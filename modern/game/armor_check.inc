// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "warhead.h"
#include "weapon.h"
#include "combat.h"

static void Check_Armor_Types()
{
    RulesClass rules;
    auto *previous = Rule;
    Rule = &rules;
    CCINIClass ini;
    ini.Put_String("ArmorTypes", "Layer", "PaPeR");
    ini.Put_String("ArmorTypes", "Paper", "steel");
    ini.Put_String("ArmorTypes", "Magic", "11%");
    ini.Put_String("ArmorTypes", "Ice", "Flak");
    ini.Put_String("ArmorTypes", "Steel", "0%");
    ini.Put_String("ArmorTypes", "Loop", "Loop");
    ini.Put_String("ArmorTypes", "Missing", "NoSuchArmor");
    ini.Put_String("ArmorTypes", "Fiber", "0.125");
    rules.ArmorTypes.Read(ini);
    const auto paper = Armor_From_Name("pAPer"), layer = Armor_From_Name("layer");
    const auto ice = Armor_From_Name("ice"), magic = Armor_From_Name("MAGIC");
    VehicleOrder unit("ARMORUNIT");
    ini.Put_String(unit.Name(), "Armor", "pApEr");
    Check(paper >= ARMOR_COUNT && ice != paper && Armor_From_Name("STEEL") == ARMOR_STEEL &&
        Armor_From_Name("unknown") == ARMOR_NONE && unit.TechnoTypeClass::Read_INI(ini) &&
        unit.Armor == paper && ini.Put_ArmorType("COPY", "Armor", unit.Armor) &&
        ini.Get_ArmorType("COPY", "Armor", ARMOR_NONE) == paper,
        "ArmorTypes preserves builtin IDs, resolves mixed case on objects and writes custom names");
    {
        WarheadTypeClass wh("ARMORRC");
        ini.Put_String(wh.Name(), "Verses", "1%,2%,0.01,0.02,1.01%,1.99%,0.99%,2.01%");
        ini.Put_String(wh.Name(), "Versus.ice", "2%");
        unsigned saved, current;
        _controlfp_s(&saved, 0, 0);
        _controlfp_s(&current, _RC_CHOP, _MCW_RC);
        const bool loaded = wh.Read_INI(ini);
        _controlfp_s(&current, saved, _MCW_RC);
        constexpr auto retaliate = AresArmor::Force | AresArmor::Retaliate;
        Check(loaded && wh.Versus_Flags(ARMOR_NONE) == AresArmor::Force &&
            wh.Versus_Flags(ARMOR_FLAK) == retaliate && wh.Versus_Flags(ice) == retaliate,
            "game rounding preserves 1% and 2% targeting flags on builtin and custom armor");
        Check(wh.Versus_Flags(ARMOR_PLATE) == AresArmor::Force && wh.Versus_Flags(ARMOR_LIGHT) == retaliate,
            "game rounding preserves targeting flags for decimal ratios");
        Check(wh.Can_Passive_Acquire(ARMOR_MEDIUM) && wh.Can_Passive_Acquire(ARMOR_HEAVY) &&
            wh.Can_Passive_Acquire(ARMOR_WOOD) && wh.Can_Passive_Acquire(ARMOR_STEEL),
            "nearby non-sentinel damage ratios retain normal targeting");
    }
    WarheadTypeClass wh("ARMORWH");
    ini.Put_String(wh.Name(), "Verses", "0%,1%,2%,,bad,125%,33%,50%");
    ini.Put_String(wh.Name(), "Versus.steel.Retaliate", "no");
    ini.Put_String(wh.Name(), "Versus.ice", "0%");
    ini.Put_String(wh.Name(), "Versus.ICE.ForceFire", "yes");
    ini.Put_String(wh.Name(), "Versus.ice.Retaliate", "true");
    ini.Put_String(wh.Name(), "Versus.Ice.PassiveAcquire", "1");
    ini.Put_String(wh.Name(), "Versus.magic.ForceFire", "no");
    Check(wh.Read_INI(ini) && wh.Versus(ARMOR_LIGHT) == 1 && wh.Versus(ARMOR_MEDIUM) == 1 &&
        wh.Versus(ARMOR_HEAVY) == 1.25 && wh.Versus(ARMOR_SPECIAL_2) == 1 &&
        wh.Versus_Flags(ARMOR_NONE) == 0 && wh.Versus_Flags(ARMOR_FLAK) == AresArmor::Force &&
        wh.Versus_Flags(ARMOR_PLATE) == (AresArmor::Force | AresArmor::Retaliate),
        "short Verses keeps empty and invalid slots aligned with 0/1/2 percent defaults");
    Check(wh.Versus(layer) == 0.5 && wh.Versus(paper) == 0.5 && !wh.Can_Retaliate(layer) &&
        wh.Can_Force_Fire(paper) && wh.Can_Passive_Acquire(paper) && wh.Versus(magic) == 0.11 &&
        !wh.Can_Force_Fire(magic) && wh.Can_Retaliate(magic) && wh.Can_Passive_Acquire(magic) &&
        wh.Versus(Armor_From_Name("Fiber")) == 0.125,
        "forward aliases inherit per-warhead steel defaults and independent overrides");
    Check(!wh.Versus(ice) && wh.Can_Force_Fire(ice) && wh.Can_Retaliate(ice) && wh.Can_Passive_Acquire(ice) &&
        Modify_Damage(100, &wh, unit.Armor, 0) == 50 && Modify_Damage(100, &wh, ice, 0) == 0,
        "custom armor applies damage separately from all three targeting flags");
    Check(Modify_Damage(101,&wh,layer,0)==50 && Modify_Damage(-101,&wh,ice,7)==-101 &&
          !Modify_Damage(-101,&wh,ice,8),"E8 armor alias and legacy repairs before rules overlay");
    Check(!wh.Versus(static_cast<ArmorType>(INT_MIN)) && !wh.Versus_Flags(static_cast<ArmorType>(INT_MAX)) &&
        wh.Versus(Armor_From_Name("Loop")) == 1 && wh.Versus(Armor_From_Name("Missing")) == 1,
        "cycles, missing parents and invalid armor IDs remain bounded");
    CCINIClass map;
    map.Put_String("ArmorTypes", "Late", "PAPER");
    map.Put_String("ArmorTypes", "magic", "0.25");
    rules.ArmorTypes.Read(map);
    wh.Read_INI(map);
    const auto late = Armor_From_Name("late");
    Check(wh.Versus(late) == 0.5 && wh.Versus(magic) == 0.25 && !wh.Can_Force_Fire(magic) &&
        map.Get_ArmorType(unit.Name(), "Armor", paper) == paper,
        "armor-only layer updates absent warhead sections without losing earlier overrides");
    map.Put_String(wh.Name(), "Versus.paper", "1.5");
    map.Put_String(wh.Name(), "Versus.Layer.PassiveAcquire", "no");
    map.Put_String(wh.Name(), "Verses", "80%");
    Check(wh.Read_INI(map) && wh.Versus(ARMOR_STEEL) == 0.5 && wh.Versus(late) == 1.5 &&
        wh.Versus(layer) == 1.5 && !wh.Can_Passive_Acquire(layer) && wh.Can_Passive_Acquire(late) &&
        wh.Versus_Flags(ice) == AresArmor::All,
        "map damage and targeting overrides propagate to children only");
    Check(Modify_Damage(101,&wh,layer,0)==151 && Modify_Damage(101,&wh,late,0)==151,
          "E8 armor hits read refreshed Verses after map override");
    {
        const float spread=wh.SpreadFactor,edge=wh.PercentAtMax;
        const int cap=rules.MaxDamage;
        wh.SpreadFactor=1.f;
        wh.PercentAtMax=.5f;
        rules.MaxDamage=60;
        Check(Modify_Damage(101,&wh,layer,128)==60 && Modify_Damage(51,&wh,layer,128)==57 &&
              !Modify_Damage(51,&wh,static_cast<ArmorType>(INT_MAX),128),
              "E8 custom armor applies after distance and before the damage cap");
        wh.SpreadFactor=spread;
        wh.PercentAtMax=edge;
        rules.MaxDamage=cap;
    }
    IStream *stream = nullptr;
    bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(rules.Save(stream)) && SUCCEEDED(wh.Save(stream, FALSE)) &&
        SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    rules.ArmorTypes.Clear();
    wh.CustomVerses.Clear();
    Check(Armor_From_Name("paper") == ARMOR_NONE && !wh.Versus(paper),
        "clearing an armor registry drops names and stale custom slots");
    ok = ok && SUCCEEDED(rules.Load(stream)) && SUCCEEDED(wh.Load(stream)) && SUCCEEDED(Swizzler.Reset());
    Check(ok && Armor_From_Name("paper") == paper && wh.Versus(layer) == 1.5 &&
        wh.Versus_Flags(ice) == AresArmor::All && !wh.Can_Passive_Acquire(layer) &&
        !wh.Can_Retaliate(ARMOR_STEEL), "native rules and warhead saves restore custom armor and flags");
    if (stream) stream->Release();
    Swizzler.Discard();

    stream = nullptr;
    const int count = rules.ArmorTypes.Types.Count();
    bool truncated = count > 0 && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(stream->Write(&count, sizeof(count), nullptr)) &&
        SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    wh.CustomVerses.Clear();
    Check(truncated && FAILED(AresArmor::Load(wh, stream)) && !wh.CustomVerses.Count() &&
        SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) && FAILED(rules.ArmorTypes.Load(stream)) &&
        !rules.ArmorTypes.Types.Count() && Armor_From_Name("paper") == ARMOR_NONE,
        "truncated armor and verses records fail without leaving live indices or slots");
    if (stream) stream->Release();
    Rule = previous;
}
