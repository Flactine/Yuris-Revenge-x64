// SPDX-License-Identifier: GPL-3.0-or-later
// Register the names before the official DLL enumerates the native catalog.
std::unique_ptr<UnitTypeClass> cargoHull,cargoRider;
std::unique_ptr<WarheadTypeClass> cargoDirect,cargoArea,cargoFeedback;
std::unique_ptr<WeaponTypeClass> cargoWeapon;
if (shieldRadius) {
    cargoHull=std::make_unique<UnitTypeClass>("P6_CARGO_HULL");
    cargoRider=std::make_unique<UnitTypeClass>("P6_CARGO_RIDER");
    cargoHull->MaxPassengers=1;
    cargoHull->MaxStrength=200;
    cargoRider->MaxStrength=100;
    rules.Put_String("ShieldTypes","13","P6_CARGO_DEF");
    rules.Put_String("P6_CARGO_RIDER","ShieldType","P6_CARGO_DEF");
    rules.Put_String("P6_CARGO_DEF","Strength","60");
    rules.Put_String("P6_CARGO_DEF","BreakWeapon","P6_CARGO_GUN");
    const auto cargoHit=[&](const char* id,bool penetrate,bool detonate) {
        auto wh=std::make_unique<WarheadTypeClass>(id);
        rules.Put_String(id,"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        rules.Put_String(id,"CellSpread","0.5");
        rules.Put_String(id,"PercentAtMax","1");
        rules.Put_String(id,"AffectsOwner","yes");
        rules.Put_String(id,"AffectsAllies","yes");
        rules.Put_String(id,"Malicious","no");
        rules.Put_String(id,"PreventScatter","yes");
        rules.Put_String(id,"ApplyPerTargetEffectsOnDetonate",detonate ? "yes" : "no");
        if (penetrate) {
            rules.Put_String(id,"PenetratesTransport.Level","11");
            rules.Put_String(id,"PenetratesTransport.DamageAll","yes");
            rules.Put_String(id,"PenetratesTransport.PassThrough","1");
            rules.Put_String(id,"PenetratesTransport.FatalRate","0");
            rules.Put_String(id,"PenetratesTransport.DamageMultiplier","1");
        }
        Verify(wh->Read_INI(rules),"cargo warhead native INI");
        return wh;
    };
    cargoDirect=cargoHit("P6_CARGO_NO",true,false);
    cargoArea=cargoHit("P6_CARGO_YES",true,true);
    cargoFeedback=cargoHit("P6_CARGO_BACK",false,true);
    cargoWeapon=std::make_unique<WeaponTypeClass>("P6_CARGO_GUN");
    rules.Put_String("P6_CARGO_GUN","Damage","7");
    rules.Put_String("P6_CARGO_GUN","Projectile","P6_CHILD");
    rules.Put_String("P6_CARGO_GUN","Warhead","P6_CARGO_BACK");
    Verify(cargoWeapon->Read_INI(rules) && cargoWeapon->Bullet==&childShot &&
        cargoWeapon->WarheadPtr==cargoFeedback.get() && cargoWeapon->Attack==7,
        "cargo shield break weapon binds its actual projectile and warhead");
}
