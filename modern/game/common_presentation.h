// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_object.h"
#include "game/ares_csf.h"
#include "geometry.h"
#include "globals.h"
#include "tooltip.h"
#include "voc.h"
#include "vox.h"
#include "shapeset.h"

namespace YR::Common {
using LocalPresentation = Detail::PresentationScope;

// Immediate borrow for cursor queries. Never walk the group to substitute another actor.
inline const ObjectClass* PrimarySelection() {
    return Detail::OnThread() && CurrentObject.Count() ? CurrentObject[0] : nullptr;
}

inline const TechnoClass* ResolveSelection(TechnoRef ref) {
    const auto* subject = Resolve(ref).object;
    return subject && subject->IsSelected && !subject->IsInLimbo ? subject : nullptr;
}

inline bool ReplaceTooltip(ToolTipManager* manager, const ToolTip& tip) {
    if (!Detail::OnThread() || !manager) return false;
    manager->Remove(tip.ID);
    return tip.Region.Is_Valid() && manager->Add(&tip);
}

constexpr int SidebarButton(unsigned input, unsigned mask, unsigned first, unsigned count) {
    const unsigned index = input - (mask | first);
    return index < count ? int(index) : -1;
}

inline bool RefreshTab(int tab, int active, int count) {
    return Detail::OnThread() && tab >= 0 && tab < count && tab == active;
}

inline const wchar_t* LocalText(const char* key, const wchar_t* english, const wchar_t* chinese) {
    const auto* fallback = english ? english : L"";
    if (!Detail::OnThread() || !key || !*key) return fallback;
    return AresCSF::CommandText(key, fallback, chinese ? chinese : fallback);
}

inline bool PlaySound(int id) {
    if (!Detail::OnThread() || id < 0 || id >= VocArray.Count() || !VocArray[id] || !VocArray[id]->Voc) return false;
    return VocClass::PlayGlobal(id, 1.0f, 0x2000, nullptr) != nullptr;
}

inline void Announce(const char* name) {
    if (Detail::OnThread() && name && *name) VoxClass::Play(name);
}

// Stateless SHP playback only. No AnimClass creation, RNG, events or damage.
inline int LocalFrame(const ShapeSet* shape, unsigned tick, int period) {
    if (!Detail::OnThread() || !shape || shape->Get_Count() <= 0) return -1;
    if (period < 2) period = 2;
    return int(static_cast<unsigned long long>(shape->Get_Count()) * (tick % period) / period);
}
}
