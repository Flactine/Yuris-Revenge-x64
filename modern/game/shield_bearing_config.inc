// SPDX-License-Identifier: GPL-3.0-or-later
std::unique_ptr<UnitTypeClass> dirHull,dirRider;
std::unique_ptr<WarheadTypeClass> dirPenetration;
std::unique_ptr<BulletTypeClass> dirRound;
if (cargoHull) {
    dirHull=std::make_unique<UnitTypeClass>("P6_DIR_HULL");
    dirRider=std::make_unique<UnitTypeClass>("P6_DIR_RIDER");
    dirHull->MaxPassengers=1;
    dirHull->MaxStrength=200;
    dirRider->MaxStrength=100;
    rules.Put_String("P6_DIR_RIDER","ShieldType","P6_CARGO_DEF");
    for (auto* type:{dirHull.get(),dirRider.get()}) {
        const char* name=type->Name();
        rules.Put_String(name,"DirectionalArmor","yes");
        rules.Put_String(name,"DirectionalArmor.FrontField","0.5");
        rules.Put_String(name,"DirectionalArmor.BackField","0.25");
        rules.Put_String(name,"DirectionalArmor.FrontMultiplier","2");
        rules.Put_String(name,"DirectionalArmor.SideMultiplier","3");
        rules.Put_String(name,"DirectionalArmor.BackMultiplier","1");
    }
    dirRound=std::make_unique<BulletTypeClass>("P6_DIR_ROUND");
    dirPenetration=std::make_unique<WarheadTypeClass>("P6_DIR_SEAT");
    const auto putBearing=[&](const char* key,const char* value){rules.Put_String("P6_DIR_SEAT",key,value);};
    putBearing("Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
    putBearing("CellSpread","1");
    putBearing("PercentAtMax","1");
    putBearing("NoCellSpread","yes");
    putBearing("AffectsOwner","yes");
    putBearing("AffectsAllies","yes");
    putBearing("Malicious","no");
    putBearing("PreventScatter","yes");
    putBearing("ApplyPerTargetEffectsOnDetonate","no");
    putBearing("PenetratesTransport.Level","11");
    putBearing("PenetratesTransport.PassThrough","1");
    putBearing("PenetratesTransport.DamageAll","yes");
    putBearing("PenetratesTransport.FatalRate","0");
    putBearing("Directional","yes");
    Verify(dirPenetration->Read_INI(rules),"directional cargo receipt warhead");
}
