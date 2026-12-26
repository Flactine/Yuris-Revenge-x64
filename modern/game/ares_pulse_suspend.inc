// SPDX-License-Identifier: GPL-3.0-or-later
// Included in AresPowers. Only queued cannon ownership changes touch this
// ledger. SuperClass counters and the native Control timer are persisted in
// their owner image and CRC; no borrowed reference or external DLL is retained.
namespace {
bool PulseShares(const SuperWeaponTypeClass& a,const SuperWeaponTypeClass& b) {
    const auto& x=a.Powers.Cannons;const auto& y=b.Powers.Cannons;
    if (!x.Any() || !y.Any()) return !x.Any() && !y.Any();
    // Configuration bitsets, once at acquisition/release, not world objects.
    const int count=(std::min)(x.Words.Count(),y.Words.Count());
    for (int i=0;i<count;++i) if (x.Words[i]&y.Words[i]) return true;
    return false;
}
void PulseHolds(SuperClass& source,bool hold) {
    if (!source.House || !source.Class || !source.Class->Powers.SuspendOthers) return;
    auto& supers=source.House->SuperWeapon;
    // Only the owner's indexed super slots at the first queue and last finish.
    // Every matching slot needs its own overlap count; a global tick scan would
    // be more expensive and would lose cancellation ordering.
    for (int i=0;i<supers.Count();++i) {
        auto* sw=supers[i];
        if (!sw || sw==&source || !sw->Class || sw->Class->Type!=SUPER_EMPULSE ||
            !PulseShares(*source.Class,*sw->Class)) continue;
        if (hold) {
            if (!sw->EMPPulseHolds++) {
                sw->EMPPulseResume=sw->Control.Is_Active();
                sw->Control.Stop();
            }
        } else if (sw->EMPPulseHolds>0 && !--sw->EMPPulseHolds) {
            if (sw->EMPPulseResume && !sw->IsSuspended && sw->IsPresent && !sw->Class->IsManualControl)
                sw->Control.Start();
            sw->EMPPulseResume=false;
        }
    }
}
}
void BeginPulse(SuperClass& sw) {
    if (sw.EMPPulsePending++==0) PulseHolds(sw,true);
}
void FinishPulse(BuildingClass& site,int index) {
    if (!site.House || unsigned(index)>=unsigned(site.House->SuperWeapon.Count())) return;
    auto* sw=site.House->SuperWeapon[index];
    if (sw && sw->Class && sw->Class->HeapID==index && sw->EMPPulsePending>0 && !--sw->EMPPulsePending)
        PulseHolds(*sw,false);
}
void CancelPulses(SuperClass& sw) {
    if (!sw.EMPPulsePending || !sw.House || !sw.Class) return;
    // Rare source revoke/destruction only. Launcher cancellation already owns
    // every other completion path (fire, power loss, capture, EMP and orders).
    // The native owner building list is the authoritative reverse relation.
    auto& buildings=sw.House->Buildings;
    for (int i=buildings.Count()-1;i>=0;--i) {
        auto* b=buildings[i];
        if (b && b->House==sw.House && b->PulseIndex==sw.Class->HeapID) {
            if (b->CurrentMission==MISSION_MISSILE) b->Status=3;
            GameExtensions::Battle::EndPulse(*b);
        }
    }
    // A removed launcher cannot leave a source lock alive indefinitely.
    if (sw.EMPPulsePending) {sw.EMPPulsePending=0;PulseHolds(sw,false);}
}
