// SPDX-License-Identifier: GPL-3.0-or-later
std::unique_ptr<UnitTypeClass> convertedGuard;
std::unique_ptr<WarheadTypeClass> convertCapture,convertFree;
if (cargoGuard) {
    convertedGuard=std::make_unique<UnitTypeClass>("P6_CV_UNIT");
    convertedGuard->MaxStrength=200;
    convertedGuard->MaxPassengers=1;
    rules.Put_String("ShieldTypes","15","P6_CV_DEF");
    rules.Put_String("P6_CV_UNIT","ShieldType","P6_CV_DEF");
    rules.Put_String("P6_CV_DEF","Strength","200");
    rules.Put_String("P6_CV_DEF","Respawn","50%");
    rules.Put_String("P6_CV_DEF","Respawn.Rate","0.05");
    const auto convertHit=[&](const char* id,bool release) {
        auto wh=std::make_unique<WarheadTypeClass>(id);
        rules.Put_String(id,"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        rules.Put_String(id,"Malicious","no");
        rules.Put_String(id,"PreventScatter","yes");
        rules.Put_String(id,"AffectsOwner","no");
        rules.Put_String(id,"AffectsAllies","no");
        rules.Put_String(id,"AffectsEnemies","yes");
        rules.Put_String(id,"ApplyPerTargetEffectsOnDetonate","no");
        rules.Put_String(id,"RemoveMindControl",release ? "yes" : "no");
        rules.Put_String(id,"ChangeOwner","yes");
        rules.Put_String(id,"Convert.From","P6_ORD_HULL");
        rules.Put_String(id,"Convert.To","P6_CV_UNIT");
        rules.Put_String(id,"Convert.AffectsHouse","owner");
        rules.Put_String(id,"Shield.Break","yes");
        rules.Put_String(id,"Shield.Break.Types","P6_CV_DEF");
        Verify(wh->Read_INI(rules),"transfer conversion native INI");
        return wh;
    };
    convertCapture=convertHit("P6_CV_CAPTURE",false);
    convertFree=convertHit("P6_CV_FREE",true);
}

// Use a named, native animation in the catalog before the provider indexes it.
std::unique_ptr<AnimTypeClass> releasedRing;
std::unique_ptr<WarheadTypeClass> releaseAndMark;
if (cargoGuard) {
    releasedRing=std::make_unique<AnimTypeClass>("P6_MC_RING");
    releasedRing->End=releasedRing->LoopEnd=16;
    releasedRing->Rate=1;
    releasedRing->Layer=LAYER_GROUND;
    releaseAndMark=std::make_unique<WarheadTypeClass>("P6_MC_FREE");
    const auto putRelease=[&](const char* key,const char* value){rules.Put_String("P6_MC_FREE",key,value);};
    putRelease("Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
    putRelease("Malicious","no");
    putRelease("PreventScatter","yes");
    putRelease("AffectsOwner","no");
    putRelease("AffectsAllies","no");
    putRelease("AffectsEnemies","yes");
    putRelease("ApplyPerTargetEffectsOnDetonate","no");
    putRelease("RemoveMindControl","yes");
    putRelease("RemoveMindControl.OnVictim","yes");
    putRelease("RemoveMindControl.Silent","yes");
    putRelease("ChangeOwner","yes");
    putRelease("ChangeOwner.SetAsMindControl","yes");
    putRelease("ChangeOwner.MindControlAnim","P6_MC_RING");
    putRelease("Shield.Break","yes");
    putRelease("Shield.Break.Types","P6_ORD_DEF");
    Verify(releaseAndMark->Read_INI(rules),"release and mark warhead");
}
