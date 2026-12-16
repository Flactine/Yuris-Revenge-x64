// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include <winerror.h>

class AbstractClass;
class AnimClass;
class AnimTypeClass;
class CCINIClass;
class CRCEngine;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
struct IStream;

namespace AresEffects {
// The engine placement-constructs type objects on load, so these settings must
// remain plain fields. The normal constructors call Defaults explicitly.
struct Definition {
    AnimTypeClass const *Animation;
    double Speed, Armor, Firepower, ROF;
    int Duration, Delay, InitialDelay;
    bool Cloak, Decloak, Discard, Penetrate, Cumulative, Reset, TemporalHide;

    static Definition Defaults();
    void Read(CCINIClass const &ini, char const *name);
    void CRC(CRCEngine &crc) const;
};

struct Entry;
struct List {
    Entry *Head;
    double Speed, Armor, Firepower, ROF;
    bool Cloak;
    void Apply(TechnoClass &target, WarheadTypeClass const &wh);
    void Tick(TechnoClass &target);
    void OwnerChanged(HouseClass *house);
    void Hide(bool transport);
    void Expired(AbstractClass const *p);
    void Clear();
    void CRC(CRCEngine &crc) const;
    HRESULT Save(IStream *s) const;
    HRESULT Load(IStream *s);

private:
    void Recalculate();
};
}
