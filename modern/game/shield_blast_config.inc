// SPDX-License-Identifier: GPL-3.0-or-later
// Populate the actual indexed warhead catalog before the provider binds.
std::unique_ptr<WarheadTypeClass> shieldRadius,shieldReset,shieldLocal,shieldBounce,shieldReply,shieldReceipt;
std::unique_ptr<WarheadTypeClass> shieldPoint,shieldSingle,shieldPull;
if (std::getenv("YR_P6_ARMOR") && std::getenv("YR_P6_BREAK")) {
    const auto blast=[&](const char* name) {
        auto warhead=std::make_unique<WarheadTypeClass>(name);
        rules.Put_String(name,"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        rules.Put_String(name,"CellSpread","0.5");
        rules.Put_String(name,"AffectsOwner","yes");
        rules.Put_String(name,"AffectsAllies","yes");
        rules.Put_String(name,"Malicious","no");
        rules.Put_String(name,"PreventScatter","yes");
        return warhead;
    };
    shieldRadius=blast("P6_RADIUS");
    shieldReset=blast("P6_RESET");
    shieldLocal=blast("P6_LOCAL");
    shieldReply=blast("P6_RESPONSE");
    shieldBounce=blast("P6_BOUNCE");
    shieldReceipt=blast("P6_BACK");
    shieldPoint=blast("P6_POINT");
    shieldSingle=blast("P6_SINGLE");
    shieldPull=blast("P6_PULL");
    for (const char* id:{"P6_RADIUS","P6_LOCAL","P6_BOUNCE","P6_BACK","P6_POINT","P6_SINGLE","P6_PULL"})
        rules.Put_String(id,"Shield.Break","yes");
    rules.Put_String("P6_PULL","Traction","yes");
    rules.Put_String("P6_POINT","CellSpread","0");
    rules.Put_String("P6_POINT","NoCellSpread","yes");
    rules.Put_String("P6_SINGLE","NoCellSpread","yes");
    rules.Put_String("P6_SINGLE","ReturnWarhead.ApplyChancePerTarget","yes");
    rules.Put_String("P6_RESET","Shield.SelfHealing.RestartTimer","yes");
    rules.Put_String("P6_LOCAL","Crit.ApplyChancePerTarget","yes");
    rules.Put_String("P6_LOCAL","ReturnWarhead.ApplyChancePerTarget","yes");
    rules.Put_String("P6_BACK","ApplyPerTargetEffectsOnDetonate","no");
    for (const char* id:{"P6_BOUNCE","P6_BACK","P6_PULL"}) {
        rules.Put_String(id,"ReturnWarhead","P6_RESPONSE");
        rules.Put_String(id,"ReturnWarhead.Damage","9");
        rules.Put_String(id,"ReturnWarhead.FullDetonation","no");
    }
    for (auto* wh:{shieldRadius.get(),shieldReset.get(),shieldLocal.get(),shieldReply.get(),
            shieldBounce.get(),shieldReceipt.get(),shieldPoint.get(),shieldSingle.get(),shieldPull.get()})
        Verify(wh->Read_INI(rules),"Mix blast warhead parsed by the native loader");
}
