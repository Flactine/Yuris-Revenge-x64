// SPDX-License-Identifier: GPL-3.0-or-later
namespace GameExtensions::Distribution {
static void Cue(int id) {
    if (id>=0) VocClass::PlayGlobal(id,1.f,0x2000);
}
bool Poll() {
    const bool held=mode.enabled && holdCommand && PlayerPtr && !Session.MultiplayerObserver &&
        !Session.Play && RulesActive() && YR::Input::Binding_Held(holdCommand);
    if (held!=mode.held) {
        mode.held=held;
        Cue(held ? mode.start : mode.end);
    }
    return held;
}
bool Scroll(int delta) {
    if (!delta || !mode.wheel || !mode.changeSpread || !Poll()) return false;
    mode.spread=std::clamp(mode.spread+(delta>0 ? 1 : -1),0,3);
    return true;
}

// One local snapshot per group click. Never keep candidates across frames.
// Only the chosen vanilla orders go into the network queue.
class Orders {
    struct Candidate {
        TechnoClass* target;
        YR::Common::Combat::Engine::Identity live;
        double distance;
        int assigned{};
    };
    std::vector<Candidate> items;
    int quota=1;
    ActionType action;
    static bool Grinding(TechnoClass* t) {
        return t->Fetch_RTTI()==RTTI_BUILDING && static_cast<BuildingClass*>(t)->Class->Grinding;
    }
    static bool Visible(TechnoClass* t) {
        if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0 || !t->House || !t->House->Class ||
            !t->TClass || t->In_Air() || t->IsDisguisedAs(PlayerPtr)) return false;
        const Cell at=t->Get_Cell();
        return Map.Is_Valid(at) && !Map[at].Is_Shrouded() && !Map[at].Is_Fogged() &&
            YR::View::VisibleToPointer(*t);
    }
public:
    Orders(ObjectClass* clicked,ActionType group) : action(group) {
        if (!mode.enabled || !clicked || !mode.spread || CurrentObject.Count()<2 || Planning_Active() || !Poll()) return;
        switch (action) {
        case ACTION_ATTACK: case ACTION_ENTER: case ACTION_CAPTURE: case ACTION_REPAIR:
        case ACTION_HEAL: case ACTION_SABOTAGE: case ACTION_TOTE: case ACTION_GREPAIR: break;
        default: return;
        }
        auto* center=As_Techno(clicked);
        if (!Visible(center) || !(PlayerPtr->Is_Ally(center->House) ? mode.allies : mode.enemies)) return;
        const auto origin=center->Get_Coord();
        const auto* type=center->TClass;
        std::unordered_set<int> seen;
        auto add=[&](TechnoClass* t) {
            if (!t || !seen.insert(t->Fetch_ID()).second || !Visible(t)) return;
            if (!center->House->Class->IsMultiplayPassive && t->House->Class->IsMultiplayPassive) return;
            if (action==ACTION_REPAIR && Grinding(center)!=Grinding(t)) return;
            const auto* other=t->TClass;
            if (type->FakeOf!=other && other->FakeOf!=type) {
                if (mode.filter==1 && type->Armor!=other->Armor) return;
                if (mode.filter==2 && center->Fetch_RTTI()!=t->Fetch_RTTI()) return;
                if (mode.filter==3 && _stricmp(type->Selection_Group(),other->Selection_Group())) return;
            }
            const auto pos=t->Get_Coord();
            const double dx=double(pos.X)-origin.X,dy=double(pos.Y)-origin.Y;
            YR::Common::Combat::Engine::Identity live(t);
            if (live.registration) items.push_back({t,live,dx*dx+dy*dy});
        };
        add(center);
        AreaDamage::Cells cells(center->Get_Cell(),2<<mode.spread);
        Cell cell;
        while (cells.Next(cell)) {
            if (!Map.Is_Valid(cell)) continue;
            for (int deck=0;deck<2;++deck)
                for (auto* obj=Map[cell].Cell_Occupier(deck!=0);obj;obj=obj->Next) add(As_Techno(obj));
        }
        std::sort(items.begin(),items.end(),[](const Candidate& a,const Candidate& b) {
            return a.distance!=b.distance ? a.distance<b.distance : a.live.id<b.live.id;
        });
        if (Active()) Cue(mode.add);
    }
    bool Active() const { return !items.empty(); }
    TechnoClass* Pick(ObjectClass* selected) {
        if (!Active()) return nullptr;
        auto* unit=As_Techno(selected);
        if (!unit || unit->House!=PlayerPtr || !unit->IsSelected || !unit->IsActive ||
            unit->IsInLimbo || unit->Strength<=0 || unit->Berzerk || !unit->House->Is_Player_Control()) return nullptr;
        Candidate* last=nullptr;
        for (auto& entry:items) {
            auto* t=entry.target;
            if (t==unit || !entry.live.Matches(t) || !t->IsActive || t->IsInLimbo || t->Strength<=0 ||
                unit->What_Action(t)!=action) continue;
            last=&entry;
            if (entry.assigned<quota) break;
        }
        if (!last) return nullptr;
        if (last->assigned>=quota) ++quota;
        ++last->assigned;
        return last->target;
    }
};
}
