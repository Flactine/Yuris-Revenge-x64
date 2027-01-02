// SPDX-License-Identifier: GPL-3.0-or-later
// Keep the two original cargo inputs unchanged.
std::unique_ptr<UnitTypeClass> cargoGuard;
std::unique_ptr<WarheadTypeClass> cargoCapture,cargoBreak;
if (cargoHull) {
    cargoGuard=std::make_unique<UnitTypeClass>("P6_ORD_HULL");
    cargoGuard->MaxPassengers=1;
    cargoGuard->MaxStrength=200;
    rules.Put_String("ShieldTypes","14","P6_ORD_DEF");
    rules.Put_String("P6_ORD_HULL","ShieldType","P6_ORD_DEF");
    rules.Put_String("P6_ORD_DEF","Strength","100");
    const auto makeOrder=[&](const char* id,bool receipt) {
        auto wh=std::make_unique<WarheadTypeClass>(id);
        rules.Put_String(id,"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        rules.Put_String(id,"CellSpread","0.5");
        rules.Put_String(id,"PercentAtMax","1");
        rules.Put_String(id,"AffectsOwner",receipt ? "no" : "yes");
        rules.Put_String(id,"AffectsAllies",receipt ? "no" : "yes");
        rules.Put_String(id,"AffectsEnemies","yes");
        rules.Put_String(id,"Malicious","no");
        rules.Put_String(id,"PreventScatter","yes");
        rules.Put_String(id,"ApplyPerTargetEffectsOnDetonate",receipt ? "no" : "yes");
        rules.Put_String(id,"PenetratesTransport.Level","11");
        rules.Put_String(id,"PenetratesTransport.DamageAll","yes");
        rules.Put_String(id,"PenetratesTransport.PassThrough","1");
        rules.Put_String(id,"PenetratesTransport.FatalRate","0");
        rules.Put_String(id,"PenetratesTransport.DamageMultiplier","1");
        if (receipt) rules.Put_String(id,"ChangeOwner","yes");
        else {
            rules.Put_String(id,"Shield.Break","yes");
            rules.Put_String(id,"Shield.Break.Types","P6_ORD_DEF");
        }
        Verify(wh->Read_INI(rules),"cargo order native INI");
        return wh;
    };
    cargoCapture=makeOrder("P6_ORD_CAPTURE",true);
    cargoBreak=makeOrder("P6_ORD_BREAK",false);
}
