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
namespace ObjectLinks { class Collector; }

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

enum class Applied { Rejected, Added, Refreshed, Stacked };
enum class End { Expired, Discarded, DefinitionLost, Dispelled, Cleared };
struct State {
    int stacks = 0;
    int remaining = 0; // newest stack, -1 is permanent
    TechnoClass const *source = nullptr; // borrowed until the next simulation mutation
};
struct Entry;
struct List {
    Entry *Head;
    void CollectSources(ObjectLinks::Collector& links) const;
    double Speed, Armor, Firepower, ROF;
    bool Cloak;
    Applied Apply(TechnoClass &target, WarheadTypeClass const &wh, TechnoClass const *source = nullptr);
    State Query(WarheadTypeClass const &wh) const;
    int Dispel(WarheadTypeClass const &wh);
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
