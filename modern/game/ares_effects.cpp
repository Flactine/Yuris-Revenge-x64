// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_effects.h"
#include "game/common_scenario.h"
#include "anim.h"
#include "animtype.h"
#include "ccini.h"
#include "crc.h"
#include "globals.h"
#include "swizzle.h"
#include "persiststream.h"
#include "techno.h"
#include "techtype.h"
#include "warhead.h"
#include <climits>
#include <cmath>
#include <new>

namespace AresEffects {
Definition Definition::Defaults()
{
    Definition d{};
    d.Speed = d.Armor = d.Firepower = d.ROF = 1;
    return d;
}

void Definition::Read(CCINIClass const &ini, char const *name)
{
    char value[128];
    if (ini.Get_String(name, "AttachEffect.Animation", "", value, sizeof(value)))
        Animation = !_stricmp(value, "none") || !_stricmp(value, "<none>") ? nullptr : AnimTypeClass::Find_Or_Make(value);
    Duration = ini.Get_Int(name, "AttachEffect.Duration", Duration);
    if (Duration < -1) Duration = 0;
    Delay = ini.Get_Int(name, "AttachEffect.Delay", Delay);
    InitialDelay = ini.Get_Int(name, "AttachEffect.InitialDelay", InitialDelay);
    Speed = ini.Get_Float(name, "AttachEffect.SpeedMultiplier", Speed);
    Armor = ini.Get_Float(name, "AttachEffect.ArmorMultiplier", Armor);
    Firepower = ini.Get_Float(name, "AttachEffect.FirepowerMultiplier", Firepower);
    ROF = ini.Get_Float(name, "AttachEffect.ROFMultiplier", ROF);
    Cloak = ini.Get_Bool(name, "AttachEffect.Cloakable", Cloak);
    Decloak = ini.Get_Bool(name, "AttachEffect.ForceDecloak", Decloak);
    Discard = ini.Get_Bool(name, "AttachEffect.DiscardOnEntry", Discard);
    Penetrate = ini.Get_Bool(name, "AttachEffect.PenetratesIronCurtain", Penetrate);
    Cumulative = ini.Get_Bool(name, "AttachEffect.Cumulative", Cumulative);
    Reset = ini.Get_Bool(name, "AttachEffect.AnimResetOnReapply", Reset);
    TemporalHide = ini.Get_Bool(name, "AttachEffect.TemporalHidesAnim", TemporalHide);
}

void Definition::CRC(CRCEngine &crc) const
{
    crc(Animation ? int(Animation->HeapID) : -1);
    crc(Speed); crc(Armor); crc(Firepower); crc(ROF);
    crc(Duration); crc(Delay); crc(InitialDelay);
    crc(Cloak); crc(Decloak); crc(Discard); crc(Penetrate);
    crc(Cumulative); crc(Reset); crc(TemporalHide);
}

struct Record {
    WarheadTypeClass const *Warhead;
    TechnoTypeClass const *Self;
    AnimClass *Anim;
    int Remaining, Wait;
    TechnoClass const *Source;
};

struct Entry : Record {
    Entry *Next;
    Definition const &Settings() const { return Warhead ? Warhead->Effect : Self->Effect; }

    void Stop()
    {
        auto *anim = Anim;
        Anim = nullptr;
        if (anim && anim->IsActive) anim->Delete_Me();
    }
    void Display(TechnoClass &target)
    {
        const auto &d = Settings();
        if (!d.Animation || target.IsInLimbo || target.Cloak == CLOAKED || target.Cloak == CLOAKING ||
            (d.TemporalHide && target.IsBeingWarpedOut())) {
            if (Anim) {
                ObjectLinks::Changed(&target);
                Stop();
            }
        } else if (!Anim && Remaining) {
            Anim = new AnimClass(d.Animation, target.Center_Coord());
            if (Anim) {
                ObjectLinks::Changed(&target);
                Anim->RemainingIterations = UCHAR_MAX;
                Anim->Owner = target.House;
                Anim->Attach_To(&target);
            }
        }
    }
    void Start(TechnoClass &target)
    {
        const auto &d = Settings();
        Remaining = d.Duration;
        if (d.Decloak && (target.Cloak == CLOAKED || target.Cloak == CLOAKING)) target.Do_Uncloak();
        if (d.Animation) Display(target);
    }
};

static void Accumulate(List &list, Definition const &d)
{
    list.Speed *= d.Speed;
    list.Armor *= d.Armor;
    list.Firepower *= d.Firepower;
    list.ROF *= d.ROF;
    list.Cloak |= d.Cloak;
    if (!(list.Armor > 0)) list.Armor = 1;
}

void List::CollectSources(ObjectLinks::Collector& links) const
{
    for (auto *p = Head; p; p = p->Next) {
        ObjectLinks::Link(links, p->Source);
        ObjectLinks::Link(links, p->Anim);
    }
}

void List::Recalculate()
{
    ObjectLinks::EmbeddedChanged(this, offsetof(TechnoClass, Effects));
    Speed = Armor = Firepower = ROF = 1;
    Cloak = false;
    for (auto *p = Head; p; p = p->Next) {
        if (!p->Remaining) continue;
        Accumulate(*this, p->Settings());
    }
}

// Per-host list only. A query counts all stacks in one pass. A separate
// per-warhead index would add maintenance to every tick/removal and save.
State List::Query(WarheadTypeClass const &wh) const
{
    State state;
    for (auto *p = Head; p; p = p->Next) {
        if (p->Warhead != &wh) continue;
        ++state.stacks;
        if (state.stacks == 1) {
            state.remaining = p->Remaining;
            state.source = p->Source;
            if (!wh.Effect.Cumulative) break;
        }
    }
    return state;
}

static void Remove(Entry *&link, End reason)
{
    auto *p = link;
    link = p->Next;
    if (reason != End::Cleared || GameActive) p->Stop();
    delete p;
}

int List::Dispel(WarheadTypeClass const &wh)
{
    if (!YR::Common::DirectWritesAllowed() || !YR::Common::CommandsAllowed()) return 0;
    int removed = 0;
    auto **link = &Head;
    while (*link) {
        if ((*link)->Warhead != &wh) { link = &(*link)->Next; continue; }
        Remove(*link, End::Dispelled);
        ++removed;
        if (!wh.Effect.Cumulative) break;
    }
    if (removed) Recalculate();
    return removed;
}

Applied List::Apply(TechnoClass &target, WarheadTypeClass const &wh, TechnoClass const *source)
{
    // Engine setup can apply effects before Running. Display, input,
    // observers and background workers are never simulation writers.
    if (!YR::Common::DirectWritesAllowed()) return Applied::Rejected;
    const auto &d = wh.Effect;
    if (!d.Duration || (target.IsIronCurtained() && !d.Penetrate)) return Applied::Rejected;
    if (!d.Cumulative) {
        for (auto *p = Head; p; p = p->Next) {
            if (p->Warhead != &wh) continue;
            if (d.Reset) p->Stop();
            p->Source = source;
            ObjectLinks::Changed(&target);
            p->Start(target);
            return Applied::Refreshed;
        }
    }
    Head = new Entry{{&wh, nullptr, nullptr, 0, 0, source}, Head};
    ObjectLinks::Changed(&target);
    Head->Start(target);
    Accumulate(*this, d);
    return d.Cumulative ? Applied::Stacked : Applied::Added;
}

void List::OwnerChanged(HouseClass *house)
{
    // Hidden effects recreate the animation with the current house in Display.
    // Update live ones before the next animation tick, even during a time warp.
    for (auto *entry = Head; entry; entry = entry->Next) {
        if (entry->Anim) entry->Anim->Owner = house;
    }
}

void List::Tick(TechnoClass &target)
{
    // Setup can run engine logic before Ready. Restored entries, however,
    // still contain unresolved definitions until the loading barrier.
    using namespace YR::Common;
    if (!DirectWritesAllowed() || Detail::phase == Phase::Loading || Detail::phase == Phase::Clearing ||
        target.IsInLimbo || target.Transporter) return;
    if (target.IsBeingWarpedOut() || target.TemporalTargetingMe) {
        Hide(false);
        return;
    }
    const auto *type = target.Techno_Type_Class();
    bool self = false, dirty = false;
    auto **link = &Head;
    while (*link) {
        auto *p = *link;
        if (p->Self && p->Self != type) {
            Remove(*link, End::DefinitionLost);
            dirty = true;
            continue;
        }
        self |= p->Self != nullptr;
        if (p->Remaining > 0 && --p->Remaining == 0) {
            dirty = true;
            if (!p->Self) {
                Remove(*link, End::Expired);
                continue;
            }
            p->Stop();
            p->Wait = type->Effect.Delay;
            if (!p->Wait) p->Start(target);
        } else if (!p->Remaining && p->Wait > 0 && --p->Wait == 0) {
            p->Start(target);
            dirty = true;
        } else if (p->Remaining && p->Settings().Animation) p->Display(target);
        link = &p->Next;
    }
    if (!self && type && type->Effect.Duration) {
        Head = new Entry{{nullptr, type, nullptr, 0, type->Effect.InitialDelay, nullptr}, Head};
        if (Head->Wait <= 0) Head->Start(target);
        dirty = true;
    }
    if (dirty) Recalculate();
}

void List::Hide(bool transport)
{
    bool dirty = false;
    auto **link = &Head;
    while (*link) {
        auto *p = *link;
        const auto &d = p->Settings();
        if (transport && d.Discard) {
            Remove(*link, End::Discarded);
            dirty = true;
        } else {
            if (p->Anim && (transport || d.TemporalHide)) {
                ObjectLinks::EmbeddedChanged(this, offsetof(TechnoClass, Effects));
                p->Stop();
            }
            link = &p->Next;
        }
    }
    if (dirty) Recalculate();
}

void List::Expired(AbstractClass const *target)
{
    auto **link = &Head;
    bool dirty = false;
    while (*link) {
        auto *p = *link;
        if (p->Source == target) {
            p->Source = nullptr;
            ObjectLinks::EmbeddedChanged(this, offsetof(TechnoClass, Effects));
        }
        if (p->Anim && p->Anim == target) {
            p->Anim = nullptr;
            ObjectLinks::EmbeddedChanged(this, offsetof(TechnoClass, Effects));
        }
        if (target && (p->Warhead == target || p->Self == target)) {
            Remove(*link, End::DefinitionLost);
            dirty = true;
        } else link = &p->Next;
    }
    if (dirty) Recalculate();
}

void List::Clear()
{
    while (Head) Remove(Head, End::Cleared);
    Recalculate();
}

void List::CRC(CRCEngine &crc) const
{
    for (auto *p = Head; p; p = p->Next) {
        if (p->Warhead) crc(p->Warhead->Name());
        crc(p->Self ? int(p->Self->Fetch_Heap_ID()) : -1);
        crc(p->Remaining); crc(p->Wait);
        crc(p->Source ? p->Source->Fetch_ID() : -1);
    }
}

HRESULT List::Save(IStream *s) const
{
    if (!s) return E_POINTER;
    for (auto *p = Head; p; p = p->Next) {
        const auto &record = static_cast<Record const &>(*p);
        const HRESULT result = Write_Exact(s, &record, sizeof(record));
        if (FAILED(result)) return result;
    }
    Record end{};
    return Write_Exact(s, &end, sizeof(end));
}

HRESULT List::Load(IStream *s)
{
    // Do not follow the raw list pointer from the base object's byte image.
    Head = nullptr;
    if (!s) return E_POINTER;
    auto fail = [this](HRESULT error) {
        // These addresses still belong to the saved process. Never detach them.
        while (Head) {
            auto *entry = Head;
            Head = entry->Next;
            delete entry;
        }
        Recalculate();
        return error;
    };
    auto **link = &Head;
    for (;;) {
        Record r{};
        const HRESULT result = Read_Exact(s, &r, sizeof(r));
        if (FAILED(result)) return fail(result);
        if (!r.Self && !r.Warhead) {
            if (r.Anim || r.Remaining || r.Wait || r.Source) return fail(E_FAIL);
            break;
        }
        if ((r.Self && (r.Warhead || r.Source)) || r.Remaining < -1 || (!r.Remaining && r.Warhead)) return fail(E_FAIL);
        auto *p = new (std::nothrow) Entry{r, nullptr};
        if (!p) return fail(E_OUTOFMEMORY);
        *link = p;
        link = &p->Next;
    }
    for (auto *p = Head; p; p = p->Next) {
        if (p->Warhead) Swizzle_Pointer(&p->Warhead);
        if (p->Self) Swizzle_Pointer(&p->Self);
        if (p->Anim) Swizzle_Pointer(&p->Anim);
        if (p->Source) Swizzle_Pointer(&p->Source);
    }
    return S_OK;
}
}
