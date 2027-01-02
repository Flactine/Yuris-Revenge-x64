// SPDX-License-Identifier: GPL-3.0-or-later
// Separate catalog entries preserve the previously frozen cargo inputs.
std::unique_ptr<UnitTypeClass> ammoCarrier;
std::unique_ptr<WarheadTypeClass> ammoReceipt,ammoPoint,ammoArea;
if (cargoHull) {
    ammoCarrier=std::make_unique<UnitTypeClass>("P6_AM_HULL");
    ammoCarrier->MaxPassengers=1;
    ammoCarrier->MaxStrength=200;
    ammoCarrier->MaxAmmo=6;
    ammoCarrier->InitialAmmo=4;
    const auto ammoHit=[&](const char* id,bool receipt,bool point) {
        auto wh=std::make_unique<WarheadTypeClass>(id);
        rules.Put_String(id,"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        rules.Put_String(id,"CellSpread",point ? "0" : "0.5");
        rules.Put_String(id,"PercentAtMax","1");
        rules.Put_String(id,"NoCellSpread",point ? "yes" : "no");
        rules.Put_String(id,"AffectsOwner","no");
        rules.Put_String(id,"AffectsAllies","no");
        rules.Put_String(id,"AffectsEnemies","yes");
        rules.Put_String(id,"Malicious","no");
        rules.Put_String(id,"PreventScatter","yes");
        rules.Put_String(id,"ApplyPerTargetEffectsOnDetonate",receipt ? "no" : "yes");
        rules.Put_String(id,"ChangeOwner","yes");
        rules.Put_String(id,"Ammo","-1");
        rules.Put_String(id,"PenetratesTransport.Level","11");
        rules.Put_String(id,"PenetratesTransport.DamageAll","yes");
        rules.Put_String(id,"PenetratesTransport.PassThrough","1");
        rules.Put_String(id,"PenetratesTransport.FatalRate","0");
        rules.Put_String(id,"PenetratesTransport.DamageMultiplier","1");
        Verify(wh->Read_INI(rules),"cargo ammo native INI");
        return wh;
    };
    ammoReceipt=ammoHit("P6_AM_RECEIPT",true,false);
    ammoPoint=ammoHit("P6_AM_POINT",false,true);
    ammoArea=ammoHit("P6_AM_AREA",false,false);
}

// 314a8b2: only the explicit non-projectile target includes distance 64.
std::unique_ptr<UnitTypeClass> edgeCarrier;
std::unique_ptr<WarheadTypeClass> edgeImpact;
if (cargoGuard) {
    edgeCarrier=std::make_unique<UnitTypeClass>("P6_EDGE_HULL");
    edgeCarrier->MaxStrength=200;
    edgeCarrier->MaxAmmo=6;
    edgeCarrier->InitialAmmo=4;
    rules.Put_String("P6_EDGE_HULL","ShieldType","P6_ORD_DEF");
    edgeImpact=std::make_unique<WarheadTypeClass>("P6_EDGE_WH");
    const auto putEdge=[&](const char* key,const char* value){ rules.Put_String("P6_EDGE_WH",key,value); };
    putEdge("Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
    putEdge("CellSpread","0");
    putEdge("NoCellSpread","yes");
    putEdge("AllowZeroDamage","no");
    putEdge("Malicious","no");
    putEdge("PreventScatter","yes");
    putEdge("AffectsOwner","no");
    putEdge("AffectsAllies","no");
    putEdge("AffectsEnemies","yes");
    putEdge("ApplyPerTargetEffectsOnDetonate","yes");
    putEdge("ChangeOwner","yes");
    putEdge("Ammo","-1");
    putEdge("Shield.Break","yes");
    putEdge("Shield.Break.Types","P6_ORD_DEF");
    Verify(edgeImpact->Read_INI(rules) && !edgeImpact->SpreadFactor,"zero-radius ownership and ammo warhead");
}
