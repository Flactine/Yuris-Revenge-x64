// SPDX-License-Identifier: GPL-3.0-or-later
// Included by extension_ui.cpp; no retained producer/queue references or allocations.
namespace GameExtensions::LineCards {
namespace {
constexpr unsigned Slot = 11;
constexpr int Width = 60, Height = 54, Pitch = 64;
Rect bounds(0,0,0,0);
int offset{}, shown{};
HouseClass* viewer{};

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
}
bool Hit(int x, int y)
{
    return shown && x >= bounds.X && y >= bounds.Y &&
        x < bounds.X+bounds.Width && y < bounds.Y+bounds.Height &&
        (x-bounds.X)%Pitch < Width;
}
bool Wheel(int x, int y, bool up)
{
    if (!Hit(x,y) || !PlayerPtr) return false;
    const auto cards = Lines::Cards(*PlayerPtr);
    const int limit = (std::max)(0,int(cards.size())-shown);
    offset = (std::clamp)(offset+(up ? -1 : 1),0,limit);
    return true;
}
bool Mouse(int x, int y, bool left)
{
    if (!Hit(x,y) || !PlayerPtr) return false;
    if (!left) return true;
    // Reacquire the live entry on input: a producer/queue may disappear since
    // the last rendered frame. The UI retains only geometry and an offset.
    const auto cards = Lines::Cards(*PlayerPtr);
    const auto index = size_t(offset+(x-bounds.X)/Pitch);
    if (index < cards.size()) {
        auto* producer = cards[index].producer;
        if (producer && producer->IsActive && !producer->IsInLimbo && producer->House == PlayerPtr &&
            producer->CanBeSelectedNow()) {
            Unselect_All();
            producer->Select();
        }
    }
    return true;
}
void Draw()
{
    auto* dst = HudSurface();
    if (!dst || !PlayerPtr) { Reset(); return; }
    if (viewer != PlayerPtr) { Reset(); viewer = PlayerPtr; }
    const auto cards = Lines::Cards(*PlayerPtr);
    const int capacity = (std::max)(0,(HudWidth()-8)/Pitch);
    const int count = (std::min)(capacity,int(cards.size()));
    if (!count || HudHeight() < Height+8) { Hide(); offset = 0; return; }
    offset = (std::clamp)(offset,0,(std::max)(0,int(cards.size())-count));
    const int width = count*Pitch-(Pitch-Width);
    const Rect next((HudWidth()-width)/2,4,width,Height);
    if (next.X != bounds.X || next.Width != bounds.Width) Dirty(bounds);
    bounds = next;
    shown = count;
    if (SeparateHud()) dst->Fill_Rect(bounds,0xf81f);
    // Drawing requires visiting each visible card. The source is the event-
    // maintained line index, never all houses/objects; offscreen cards cost no
    // draw work. Overflow is reachable with the mouse wheel.
    for (int i = 0; i < count; ++i) {
        const auto& card = cards[offset+i];
        if (!card.producer || !card.factory || !card.product) continue;
        const int x = bounds.X+i*Pitch, y = bounds.Y;
        const Rect box(x,y,Width,48);
        const auto& type = *card.product;
        dst->Fill_Rect(box,Color(0x14243d));
        const auto fallback=GameExtensions::Battle::Cameo::Resolve(type.Icon.Image(false),
            static_cast<const ShapeSet*>(type.CameoData),PlayerPtr,type.Fetch_RTTI(),type.Fetch_Heap_ID());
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
