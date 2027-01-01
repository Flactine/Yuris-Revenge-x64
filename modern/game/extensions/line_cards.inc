// SPDX-License-Identifier: GPL-3.0-or-later
// Included by extension_ui.cpp; retain visible producer identities, never queue pointers.
#include "game/common_object.h"
#include "game/hud_input.h"
#include <vector>
namespace GameExtensions::LineCards {
namespace {
constexpr unsigned Slot = YR::Display::BattleHud::ProductionSlot;
constexpr int Width = 60, Height = 54, Pitch = 64;
Rect bounds(0,0,0,0);
int offset{}, shown{};
HouseClass* viewer{};
// One identity per visible card, written in the existing draw traversal. Reuse
// storage across draws; capacity grows only when the visible card count grows.
// Input resolves this identity instead of scanning or rebinding the live index.
struct InputFrame {
    Rect bounds{0,0,0,0};
    int viewer{-1};
    std::vector<YR::Common::TechnoRef> painted;
};
YR::Display::HudInputs<InputFrame> inputs;

int Color(int rgb)
{
    return DSurface::Build_Hicolor_Pixel((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}

void Dirty(const Rect& r)
{
    if (!SeparateHud() && TacticalMap && r.Is_Valid()) {
        const auto clip = Intersect(r,TacticalRect);
        if (clip.Is_Valid()) TacticalMap->Register_Dirty_Area(clip-TacticalRect.TopLeft,false);
    }
}
}
void Hide()
{
    Dirty(bounds);
    bounds = Rect(0,0,0,0);
    shown = 0;
    YR::Display::battleHud.mask &= ~(1u<<Slot);
}
void Reset()
{
    Hide();
    offset = 0;
    viewer = nullptr;
    inputs.Reset();
}
bool Hit(int x, int y)
{
    const auto* frame = inputs.Shown();
    if (!frame || frame->painted.empty()) return false;
    const auto& b = frame->bounds;
    return x >= b.X && y >= b.Y && x < b.X+b.Width && y < b.Y+b.Height &&
        (x-b.X)%Pitch < Width;
}
// Tooltip occlusion during DrawUI uses candidate geometry, not shown input.
bool PaintedHit(int x, int y)
{
    return shown && x >= bounds.X && y >= bounds.Y &&
        x < bounds.X+bounds.Width && y < bounds.Y+bounds.Height &&
        (x-bounds.X)%Pitch < Width;
}
bool Wheel(int x, int y, bool up)
{
    if (!Hit(x,y) || !PlayerPtr) return false;
    const auto* frame=inputs.Shown();
    if (!frame || frame->viewer!=PlayerPtr->ID) return true;
    const int visible=int(frame->painted.size());
    const auto cards=Lines::Cards(*PlayerPtr);
    const int limit=(std::max)(0,int(cards.size())-visible);
    offset = (std::clamp)(offset+(up ? -1 : 1),0,limit);
    return true;
}
bool Mouse(int x, int y, bool left)
{
    if (!Hit(x,y) || !PlayerPtr) return false;
    const auto* frame = inputs.Shown();
    if (!left || !frame || frame->viewer != PlayerPtr->ID) return true;
    const auto index = size_t((x-frame->bounds.X)/Pitch);
    if (index >= frame->painted.size()) return true;
    const YR::Display::HudEvent event;
    const auto target = frame->painted[index];
    const int player = frame->viewer;
    const auto* owner = PlayerPtr;
    const auto eligible = [&]() -> TechnoClass* {
        if (!event.Current() || PlayerPtr != owner || !PlayerPtr || PlayerPtr->ID != player) return nullptr;
        const auto found = YR::Common::Resolve(target);
        const auto* producer = found.object;
        return producer && producer->IsActive && !producer->IsInLimbo && producer->House == owner
            ? const_cast<TechnoClass*>(producer) : nullptr;
    };
    auto* producer = eligible();
    if (!producer || !producer->CanBeSelectedNow() || !eligible()) return true;
    Unselect_All();
    // Selection callbacks may retire or transfer the producer. Never retain
    // the borrowed pointer across them or let a reused address become a target.
    if ((producer = eligible())) producer->Select();
    return true;
}
void Draw()
{
    auto* dst = HudSurface();
    if (!dst) return;
    if (!PlayerPtr) { Hide(); return; }
    if (viewer != PlayerPtr) { offset = 0; viewer = PlayerPtr; }
    const auto cards = Lines::Cards(*PlayerPtr);
    const int capacity = (std::max)(0,(HudWidth()-8)/Pitch);
    const int count = (std::min)(capacity,int(cards.size()));
    if (!count || HudHeight() < Height+8) { Hide(); offset = 0; return; }
    const auto source=YR::Display::battleCapture.Read();
    auto* const owner=PlayerPtr;
    auto& frame = inputs.Begin();
    frame.bounds = {0,0,0,0};
    frame.viewer = PlayerPtr->ID;
    auto& painted = frame.painted;
    painted.clear();
    try { painted.resize(count); }
    catch (const std::bad_alloc&) { Hide(); return; }
    offset = (std::clamp)(offset,0,(std::max)(0,int(cards.size())-count));
    const int width = count*Pitch-(Pitch-Width);
    const Rect next((HudWidth()-width)/2,4,width,Height);
    if (next.X != bounds.X || next.Width != bounds.Width) Dirty(bounds);
    bounds = next;
    frame.bounds = next;
    shown = count;
    if (SeparateHud()) dst->Fill_Rect(bounds,0xf81f);
    // Drawing requires visiting each visible card. The source is the event-
    // maintained line index, never all houses/objects; offscreen cards cost no
    // draw work. Overflow is reachable with the mouse wheel.
    for (int i = 0; i < count; ++i) {
        painted[i] = {};
        const auto& card = cards[offset+i];
        if (!card.producer || !card.factory || !card.product) continue;
        painted[i] = YR::Common::Reference(*card.producer);
        const int x = bounds.X+i*Pitch, y = bounds.Y;
        const Rect box(x,y,Width,48);
        const auto& type = *card.product;
        dst->Fill_Rect(box,Color(0x14243d));
        const auto fallback=GameExtensions::Battle::Cameo::Resolve(type.Icon.Image(false),
            static_cast<const ShapeSet*>(type.CameoData),PlayerPtr,type.Fetch_RTTI(),type.Fetch_Heap_ID());
        // Resolving missing art may enter an extension. A replacement
        // capture owns its own vector and may have resized the same bank.
        if (YR::Display::battleCapture.Read()!=source || PlayerPtr!=owner) return;
        if (auto* image = fallback.picture) {
            dst->Blit_From(box,*image,image->Get_Rect(),false,true);
        } else {
            auto* art = fallback.shape;
            auto* palette = AresUI::Palette(type.Icon.palette,CameoDrawer);
            if (art && palette && art->Get_Count())
                Draw_Shape(*dst,*palette,art,fallback.frame,Point2D(0,0),box,SHAPE_WIN_REL);
            else {
                const Point2D at(1,14);
                Simple_Text_Print_Wide(type.UIName,dst,&box,&at,Color(0xffffff),TBLACK,
                    TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);
            }
        }
        if (card.producer->IsSelected) dst->Draw_Rect(box,Color(0xffffff));
        const int progress = (std::clamp)(card.factory->Completion(),0,int(FactoryClass::STEP_COUNT));
        const Rect gauge(x,y+49,Width,5);
        dst->Fill_Rect(gauge,Color(0x14243d));
        const int filled = progress*Width/FactoryClass::STEP_COUNT;
        if (filled) dst->Fill_Rect(Rect(x,y+49,filled,5),
            Color(card.factory->Is_Suspended() ? 0xffc040 : 0x40dc60));
    }
    PublishHud(bounds.X,bounds.Y,bounds.Width,bounds.Height,Slot);
}
}
