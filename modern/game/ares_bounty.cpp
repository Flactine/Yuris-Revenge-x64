// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_bounty.h"
#include "frame_trace.h"
#include "ares_income.h"
#include "extensions/production_cash.h"
#include "extensions/rules_session.h"
#include "extensions/service_lookup.h"
#include "_rules.h"
#include "rules.h"
#include "builtype.h"
#include "ccini.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "session.h"
#include "techno.h"
#include "_map.h"
#include "_surface.h"
#include "map.h"
#include "tactical.h"
#include "dsurface.h"
#include "draw.h"
#include "_rect.h"
#include "dialog.h"
#include <cstring>
#include <cwchar>

namespace GameExtensions {
namespace {
bool Income_Visible(Coord const& where)
{
    return Map.Is_Valid(where.As_Cell()) && !Map.Is_Shrouded(where) && !Map.Is_Under_Fog(where);
}

void __cdecl Draw_Income(void* raw, int32_t x, int32_t y, int32_t z, int32_t lift, const wchar_t* text)
{
    auto& view = *static_cast<Tactical*>(raw);
    const Coord where(x, y, z);
    Point2D pos;
    if (!text || !view.Coord_To_Pixel(where, pos) || !Income_Visible(where)) return;
    pos.Y -= lift;
    const auto green = DSurface::Build_Hicolor_Pixel(RGBClass(0, 255, 0));
    Simple_Text_Print_Wide(text, LogicalSurface, &TacticalRect, &pos, green, 0, (TextPrintType)0x149, 1);
}

void Draw_Incomes(Tactical& view)
{
    if (!RulesActive()) return;
    const auto* api = Lookup<YR_ProductionCashV1>(YR_PRODUCTION_CASH_SERVICE, 1);
    if (api && api->draw) api->draw(api->state, Frame, Draw_Income, &view);
}
}

void ShowIncome(TechnoClass* producer, int amount, bool production)
{
    if (!RulesActive() || !producer || !producer->House || !producer->House->Is_Player_Control()) return;
    const auto* api = Lookup<YR_ProductionCashV1>(YR_PRODUCTION_CASH_SERVICE, 1);
    if (!api || !api->post) return;
    const auto where = producer->PositionCoord;
    if (!Income_Visible(where) || producer->Visual_Character() == VISUAL_HIDDEN) return;
    api->post(api->state, Frame, where.X, where.Y, where.Z, amount, production);
}
}

namespace AresBounty {
namespace {
// Local feedback must not retain dead objects or influence the simulation.
struct Notice {
    Coord Location;
    int Start;
    wchar_t Text[96];
    unsigned Color;
    bool Gain;
    int dx,dy;
};
constexpr unsigned Capacity = 64;
Notice notices[Capacity];
unsigned first = 0, size = 0;

void Show(Coord const &where, int amount)
{
    if (size == Capacity) {
        first = (first + 1) % Capacity;
        --size;
    }
    auto &n = notices[(first + size++) % Capacity];
    n.Location = where;
    n.Start = Frame;
    n.dx=n.dy=0;
    n.Gain = amount > 0;
    n.Color=n.Gain ? 0x00ff00 : 0xff0000;
    const long long value = amount;
    swprintf_s(n.Text, L"%lc$%lld", n.Gain ? L'+' : L'-', n.Gain ? value : -value);
}

bool Enabled(HouseClass const &owner)
{
    auto const &types = Rule->BountyEnablers;
    for (int i = 0; i < types.Count(); ++i)
        if (owner.Has_Building_Prerequisite(types[i])) return true;
    return !types.Count();
}
}

void Read(RulesClass &rules, CCINIClass const &ini)
{
    rules.BountyDisplay = ini.Get_Bool("AudioVisual", "BountyDisplay", rules.BountyDisplay);
    if (!ini.Is_Present("General", "BountyEnablers")) return;
    auto &types = rules.BountyEnablers;
    types.Clear();
    char line[INIClass::MAX_LINE_LENGTH], *context = nullptr;
    if (!ini.Get_String("General", "BountyEnablers", "", line, sizeof(line))) return;
    for (auto *item = strtok_s(line, ", \t", &context); item; item = strtok_s(nullptr, ", \t", &context)) {
        if (!_stricmp(item, "<none>") || !_stricmp(item, "none")) continue;
        // An unresolved gate must not turn an allowlist into unrestricted access.
        types.Add(static_cast<int>(BuildingTypeClass::From_Name(item)));
    }
}

void Award(TechnoClass &victim, TechnoClass const &killer)
{
    const auto *hunter = killer.Techno_Type_Class();
    if (!hunter || !hunter->Bounty || victim.BountyAwarded) return;
    auto *owner = killer.House;
    if (!owner || !owner->Class || !victim.House || !victim.House->Class ||
        !victim.House->Class->GivesBounty || owner == victim.House || owner->Is_Ally(victim.House)) return;
    const auto *type = victim.Techno_Type_Class();
    if (!type) return;
    const int rank = victim.Veterancy.Is_Elite() ? 2 : victim.Veterancy.Is_Veteran() ? 1 : 0;
    const int amount = type->BountyValues[rank];
    if (!amount || !Enabled(*owner)) return;
    victim.BountyAwarded = true;
    const int actual = AresIncome::AdjustCredits(*owner, amount);
    const bool display = hunter->BountyDisplay < 0 ? Rule->BountyDisplay : hunter->BountyDisplay != 0;
    if (actual && display && (owner == PlayerPtr || Session.MultiplayerObserver) && !victim.IsInLimbo)
        Show(victim.Center_Coord(), actual);
}

void Clear() { first = size = 0; }

void Resource(TechnoClass* unit,const wchar_t* text,unsigned color,int dx,int dy)
{
    if (!unit || unit->IsInLimbo || unit->Visual_Character()==VISUAL_HIDDEN) return;
    ResourceAt(unit->PositionCoord,text,color,dx,dy);
}

void ResourceAt(const Coord& where,const wchar_t* text,unsigned color,int dx,int dy)
{
    if (!text || !*text || !GameExtensions::Income_Visible(where)) return;
    if (size==Capacity) { first=(first+1)%Capacity; --size; }
    auto& n=notices[(first+size++)%Capacity];
    n.Location=where;
    n.Start=Frame;
    n.dx=dx;n.dy=dy;
    n.Color=color;
    wcsncpy_s(n.Text,text,_TRUNCATE);
}

void Draw(Tactical &view)
{
    while (size && static_cast<unsigned>(Frame - notices[first].Start) >= 30) {
        first = (first + 1) % Capacity;
        --size;
    }
    for (unsigned i = 0; i < size; ++i) {
        auto &n = notices[(first + i) % Capacity];
        Point2D pos;
        if (!view.Coord_To_Pixel(n.Location, pos) || Map.Is_Shrouded(n.Location)) continue;
        pos.X+=n.dx;pos.Y+=n.dy;
        pos.Y -= 12 + (Frame - n.Start) / 2;
        const auto color = DSurface::Build_Hicolor_Pixel(RGBClass((n.Color>>16)&255,(n.Color>>8)&255,n.Color&255));
        Simple_Text_Print_Wide(n.Text, LogicalSurface, &TacticalRect, &pos, color, 0, (TextPrintType)0x149, 1);
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"income-draw %d %d %d %d\n",int(Frame),n.Start,pos.X,pos.Y);
    }
    // Reuse the same screen-space pass without sharing bounty caps or lifetime.
    GameExtensions::Draw_Incomes(view);
}
}
