// SPDX-License-Identifier: GPL-3.0-or-later
// Include in GameExtensions::SelectedDisplay, after Cameo and Gauge.
// UI only. Borrow no object, surface, DLL or INI pointer across calls.
namespace UniqueColumn {
using Ref = YR_TechnoRefV1;
namespace N = YR::Common;
struct ArtName { char name[128]{}; };
struct Node {
    Ref ref{};
    Node* previous{};
    Node* next{};
};
struct State {
    // unordered_map rehash preserves references to nodes. Never copy the list.
    std::unordered_map<int,Node> index;
    std::unordered_map<const TechnoTypeClass*,ArtName> types;
    Node* first{};
    Node* last{};
    Ref shown[8]{};
    int count{},left{};
    uint64_t generation{},revision{};
    bool enabled=true;
    State()=default;
    State(const State&)=delete;
    State& operator=(const State&)=delete;
} cards;
struct InputView {
    Ref shown[8]{};
    int count{},left{},owner=-1;
    uint64_t generation{},revision{};
};
YR::Display::HudInputs<InputView> inputs;
void Clear() noexcept {
    inputs.Reset();
    cards.count=0;
    cards.first=cards.last=nullptr;
    cards.index.clear();
    cards.types.clear();
    cards.generation=cards.revision=0;
    cards.enabled=true;
}
void Bind(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type) {
    const auto* view=RuleViews::Type(&type);
    if (!view || !(view->entry_style.present&1u) || !view->entry_style.unique_techno) return;
    auto& art=cards.types[&type];
    art={};
    const char* tag=type.Graphic_Name();
    if (cfg.read && tag && *tag) {
        const int n=cfg.read(cfg.context,YR_INI_ART,tag,"CameoPCX.UniqueTechno",art.name,sizeof(art.name));
        if (n<=0 || n>=int(sizeof(art.name))-1 || art.name[n]) art={};
    }
    cards.revision=ServiceRevision();
}
bool Same(const Ref& a,const Ref& b) noexcept {
    return a.id==b.id && a.generation==b.generation && a.kind==b.kind && a.registration==b.registration;
}
void Erase(Node& n) noexcept {
    if (n.previous) n.previous->next=n.next; else cards.first=n.next;
    if (n.next) n.next->previous=n.previous; else cards.last=n.previous;
    cards.index.erase(n.ref.id);
}
bool Live() noexcept {
    return cards.generation && cards.revision==ServiceRevision() &&
        N::Scenario().Accepts(cards.generation) && PlayerPtr && !Session.MultiplayerObserver;
}
const TechnoClass* Owned(const Ref& ref) noexcept {
    const TechnoClass* t{};
    const auto status=TechnoRefs::ResolveRef(&ref,YR_TECHNO_ANY_TYPE,t);
    return (status==YR_TECHNO_OK || status==YR_TECHNO_LIMBO) &&
        t && t->House && t->House->Is_Player_Control() ? t : nullptr;
}
void Update(const Ref& ref,bool removed=false) {
    if (ref.generation!=cards.generation || !ref.registration || ref.id<=0) return;
    auto it=cards.index.find(ref.id);
    if (removed) {
        if (it!=cards.index.end() && Same(it->second.ref,ref)) Erase(it->second);
        return;
    }
    if (!Live()) return;
    const auto* t=Owned(ref);
    // A delayed event for an older registration must not evict its successor.
    if (it!=cards.index.end() && !Same(it->second.ref,ref)) {
        if (!t) return;
        Erase(it->second);
        it=cards.index.end();
    }
    if (!t || !cards.types.contains(t->Techno_Type_Class())) {
        if (it!=cards.index.end()) Erase(it->second);
        return;
    }
    if (it!=cards.index.end()) return;
    auto& n=cards.index.try_emplace(ref.id).first->second;
    n={ref,cards.last,nullptr};
    if (cards.last) cards.last->next=&n; else cards.first=&n;
    cards.last=&n;
}
void Notice(const N::ObjectNotice& n) noexcept {
    // Temporary limbo and boarding keep ownership and queue order.
    if (n.event==N::ObjectEvent::LeftWorld || !cards.generation) return;
    try { Update(TechnoRefs::Make(n.subject),n.event==N::ObjectEvent::Removed); }
    catch (...) { Clear(); }
}
bool Start(unsigned localPriority) noexcept {
    const auto state=N::Scenario();
    if (cards.generation || cards.types.empty() || !cards.revision || cards.revision!=ServiceRevision() ||
        !PlayerPtr || Session.MultiplayerObserver || state.phase!=N::Phase::Running ||
        !N::ObserveObjects(localPriority,Notice)) return false;
    cards.generation=state.generation;
    return true;
}
void Toggle() noexcept { cards.enabled=!cards.enabled; cards.count=0; }
// Return the tight rectangle for the caller's HUD publication. Only inspect
// the first eight queue nodes. Closed slots are promoted by the next draw.
Rect Render(Surface& dst,int width,int height,bool separate) {
    cards.count=0;
    if (!Live() || !cards.enabled || PlayerPtr->IsDefeated || width<65 || height<83 ||
        width>dst.Get_Width() || height>dst.Get_Height()) return Rect(0,0,0,0);
    cards.left=width-65;
    auto* node=cards.first;
    for (int checked=0;node && checked<8 && 83+cards.count*50<=height;++checked) {
        auto* current=node;
        node=node->next;
        const auto* t=Owned(current->ref);
        const auto* type=t?t->Techno_Type_Class():nullptr;
        auto art=cards.types.find(type);
        if (!t || art==cards.types.end()) { Erase(*current); continue; }
        const int x=cards.left,y=35+cards.count*50;
        if (separate) dst.Fill_Rect(Rect(x,y-(cards.count?2:0),60,cards.count?50:48),0xf81f);
        TypeView display{};
        if (auto* image=AresUI::Picture(art->second.name);
            image && image->Get_Width()==60 && image->Get_Height()==48) display.icon=image;
        // Same read-only native blitter and ordinary PCX/SHP fallback.
        Cameo(dst,*const_cast<TechnoClass*>(t),*type,display,x,y);
        if (type->MaxStrength>0) {
            const int pixels=Gauge{t->Strength,type->MaxStrength}.Width(58);
            dst.Fill_Rect(Rect(x+1,y+44,58,3),Color(0x1b1b1b));
            if (pixels>0) dst.Fill_Rect(Rect(x+1,y+44,pixels,3),Color(0x55be55));
        }
        cards.shown[cards.count++]=current->ref;
    }
    if (cards.count) {
        auto& input=inputs.Begin();
        input={};
        input.count=cards.count;
        input.left=cards.left;
        input.owner=PlayerPtr->ID;
        input.generation=cards.generation;
        input.revision=cards.revision;
        // At most eight cards, in the same bounded walk as their drawing.
        std::copy_n(cards.shown,cards.count,input.shown);
    }
    return Rect(cards.left,35,60,cards.count?cards.count*50-2:0);
}
struct Intent { Ref target{}; bool center{},occupied{}; };
bool Covers(int x,int y) noexcept {
    return cards.count && x>=cards.left && x<cards.left+60 &&
        y>=35 && y<35+cards.count*50 && (y-35)%50<48 && Live() && cards.enabled && !PlayerPtr->IsDefeated;
}
Intent Hit(int x,int y) noexcept {
    const auto* input=inputs.Shown();
    if (!input || !input->count || x<input->left || x>=input->left+60 ||
        y<35 || y>=35+input->count*50 || (y-35)%50>=48) return {};
    const Intent stale{{},false,true};
    if (!Live() || !cards.enabled || PlayerPtr->IsDefeated || input->owner!=PlayerPtr->ID ||
        input->generation!=cards.generation || input->revision!=ServiceRevision()) return stale;
    auto ref=input->shown[(y-35)/50];
    auto it=cards.index.find(ref.id);
    if (it==cards.index.end() || !Same(ref,it->second.ref)) return stale;
    auto* t=Owned(ref);
    if (!t || !cards.types.contains(t->Techno_Type_Class())) return stale;
    // Follow only this passenger's chain on a click. Reject link cycles.
    auto* slow=t;
    bool step=false;
    while (t->Transporter) {
        const TechnoClass* carrier=t->Transporter;
        ref=TechnoRefs::Make(*carrier);
        t=Owned(ref);
        if (!t) return stale;
        if (step) slow=slow->Transporter;
        step=!step;
        if (slow==t) return stale;
    }
    return t->IsInLimbo ? stale : Intent{ref,t->IsSelected && CurrentObject.Count()==1,true};
}
} // namespace UniqueColumn
