// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
// Included from tactical.cpp. Keep both native alpha passes in their own
// positions, on either side of Draw_Objects and the visibility update.
namespace {
bool navigationPattern[16] = {
    true, true, true, true, true, false, false, false,
    true, true, true, true, true, false, false, false
};

void Submit_Rally_Guide(const YR::ECS::RallyGuide& guide, Surface& target, const Rect& clip)
{
    Point2D a(guide.from.x, guide.from.y + 2), b(guide.to.x, guide.to.y + 2);
    // The native rally line shifts the *clipped* previous stroke. This
    // matters at the top/side edges and differs from a waypoint polyline.
    for (int i = 0; i != 3; ++i, --a.Y, --b.Y) {
        if (Clip_Line_To_Rect(a, b, clip))
            target.Draw_Masked_Dashed_Line(a, b, i ? guide.color : guide.shadow, navigationPattern,
                guide.phase, guide.zeroAlpha);
    }
}

struct WaypointColors {
    unsigned short* table;
    unsigned short saved[8];
    YR::Display::PaletteBank888* bank = YR::Display::PaletteBank888::Active();
    RGBClass original[8];
    bool restore;

    explicit WaypointColors(ConvertClass& convert)
        : table(const_cast<unsigned short*>(static_cast<const unsigned short*>(convert.Get_Translate_Table()))),
          restore(bank && bank->ReadFlat(table, 1, original))
    {
        std::memcpy(saved, table + 1, sizeof(saved));
    }
    ~WaypointColors()
    {
        std::memcpy(table + 1, saved, sizeof(saved));
        if (restore) bank->PatchFlat(table, 1, original);
    }
};

struct WaypointRaster {
    Surface& target;
    const Rect clip;
    ConvertClass& convert;
    const ShapeSet* art;
    ColorScheme* scheme;
    int frame, color, phase;
    bool selected, zeroAlpha;

    void Submit(const YR::ECS::WaypointStep& item)
    {
        Point2D pixel(item.pin.at.x, item.pin.at.y);
        if (item.pin.show) {
            const Point2D pos(pixel.X, pixel.Y - clip.Y - 1);
            if (art && unsigned(frame) < unsigned(art->Get_Count()))
                Draw_Shape(target, convert, art, frame, pos, clip, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
            if (scheme && BitFont::Instance && BitText::Instance) {
                wchar_t label[12];
                swprintf_s(label, L"%d", item.number);
                const Point2D at(pos.X - 1, pos.Y - 25);
                Simple_Text_Print_Wide(label, &target, &clip, &at, scheme, 0, TextPrintType(TPF_CENTER | TPF_EFNT), 1);
            }
        }
        if (!item.connected) return;
        Point2D next(item.next.x, item.next.y);
        if (!Clip_Line_To_Rect(pixel, next, clip)) return;
        if (selected) phase = target.Draw_Masked_Dashed_Line(pixel, next, color, navigationPattern, phase, zeroAlpha);
        else target.Draw_Masked_Line(pixel, next, color, zeroAlpha);
    }
};
} // namespace

void Tactical::Draw_Rally_Points(bool inshroud)
{
    if (!PlayerPtr || !LogicalSurface || !CurrentObject.Count()) return;
    const int phase = (0x7fffffff - Frame) % TICKS_PER_SECOND;
    const int shadow = DSurface::Build_Hicolor_Pixel(BlackColor);
    const int count = CurrentObject.Count();
    // Preserve reverse selection order. A newly created building replacing
    // a removed one cannot inherit a sampled endpoint in this pass.
    for (int i = count - 1; i >= 0; --i) {
        auto* obj = CurrentObject[i];
        if (!obj || obj->RTTI != RTTI_BUILDING || !obj->IsActive || !obj->IsSelected) continue;
        auto* site = static_cast<BuildingClass*>(obj);
        if (!site->Class || site->House != PlayerPtr || site->CurrentMission == MISSION_DECONSTRUCTION) continue;
        auto* const primary = site->ArchiveTarget;
        auto* const secondary = site->SecondaryRally;
        if (!primary && !secondary) continue;

        const YR::Display::LinkQuery query;
        const auto slot = [&] {
            return query.Current() && count == CurrentObject.Count() && CurrentObject[i] == site;
        };
        const auto admitted = [&] {
            return site->IsActive && site->IsSelected && site->House == PlayerPtr && site->Class &&
                site->CurrentMission != MISSION_DECONSTRUCTION;
        };
        const bool main = primary && site->Is_Move_Override();
        if (!slot()) return;
        if (!admitted()) continue;
        const bool alternate = secondary && GameExtensions::RuleViews::HasSecondaryRallyPoint(site->Class);
        if (!main && !alternate) continue;
        const Coord origin = site->Center_Coord();
        if (!slot()) return;
        if (!admitted()) continue;
        Point2D start;
        Coord_To_Pixel(origin, start);
        start += TacticalRect.Top_Left();
        const auto draw = [&](AbstractClass* target, bool second) {
            const auto current = [&] {
                return admitted() && (second ? site->SecondaryRally : site->ArchiveTarget) == target;
            };
            if (!current()) return true;
            Coord rally = target->Center_Coord();
            if (!slot()) return false;
            if (!current() || !Map.Is_Valid(rally.As_Cell())) return true;
            rally.Z = Map.Get_Height_GL(rally);
            if (Map[rally].IsUnderBridge) rally.Z += BRIDGE_LEPTON_HEIGHT;
            Point2D end;
            Coord_To_Pixel(rally, end);
            end += TacticalRect.Top_Left();
            const int color = DSurface::Build_Hicolor_Pixel(second ? RGBClass(255,255,255) : site->House->RemapColorRGB);
            Submit_Rally_Guide({{start.X, start.Y}, {end.X, end.Y}, color, shadow, phase, inshroud},
                *LogicalSurface, TacticalRect);
            return true;
        };
        if (main && !draw(primary, false)) return;
        if (alternate && !draw(secondary, true)) return;
    }
}

void Tactical::Draw_Waypoints(bool inshroud)
{
    if (Debug_Map || !PlayerPtr || !Scen || !LogicalSurface || !MouseDrawer) return;
    int first = PATH_FIRST;
    while (first < PATH_COUNT && (!PlayerPtr->Paths[first] || !PlayerPtr->Paths[first]->Waypoint_Count())) ++first;
    if (first == PATH_COUNT || !MouseDrawer->Get_Translate_Table()) return;

    YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
    WaypointColors colors(*MouseDrawer);
    const auto cursor = MouseType(60);
    const int frames = Map.Get_Mouse_Frame_Count(cursor);
    const int frame = frames > 0 ? WaypointAnimCounter % frames + Map.Get_Mouse_Start_Frame(cursor) : -1;
    const int index = Scen->Theater == THEATER_SNOW ? BLACK : LTGREY;
    auto* scheme = unsigned(index) < unsigned(ColorSchemes.Count()) ? ColorSchemes[index] : nullptr;
    WaypointRaster raster{*LogicalSurface, TacticalRect, *MouseDrawer, YR::Display::WaypointArt(), scheme, frame,
        0, (0x7fffffff - Frame) % TICKS_PER_SECOND, false, inshroud};

    // Twelve fixed routing slots, only live vertices. Never create a path
    // by drawing or share a shroud result across the two visibility passes.
    for (int i = first; i < PATH_COUNT; ++i) {
        auto* path = PlayerPtr->Paths[i];
        if (!path || !path->Waypoint_Count()) continue;
        Map.Update_Waypoint_Color(i);
        raster.selected = i == PlayerPtr->SelectedPath;
        raster.color = MouseDrawer->Convert_Pixel(3);
        YR::ECS::WaypointStep::Walk(path->Waypoint_Count(), path->Current_Waypoint(),
            [&](int vertex) {
                Point2D pixel;
                const auto& world = path->Get_Waypoint(vertex)->Location;
                const bool visible = Coord_To_Pixel(world, pixel) && Map.Is_Shrouded(world) == inshroud;
                return YR::ECS::WaypointPin{{pixel.X, pixel.Y + raster.clip.Y}, visible};
            }, [&](const YR::ECS::WaypointStep& item) { raster.Submit(item); });
    }
}
