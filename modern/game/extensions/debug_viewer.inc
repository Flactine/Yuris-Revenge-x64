// SPDX-License-Identifier: GPL-3.0-or-later
// Native diagnostic presentation. All engine pointers remain in the host.
#pragma once
namespace DebugViewer {
static void Text(int row,const char* text) {
    wchar_t wide[160]{};for(int i=0;i<159&&text[i];++i)wide[i]=static_cast<unsigned char>(text[i]);
    const Point2D at(TacticalRect.X+8,TacticalRect.Y+146+row*13);
    Simple_Text_Print_Wide(wide,LogicalSurface,&TacticalRect,&at,ColorSchemes[0],0,TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);
}
static void Diamond(const Cell& cell,int color) {
    if(!Map.In_Radar(cell))return;Point2D center;
    if(!TacticalMap->Coord_To_Pixel(Map[cell].Center_Coord(),center))return;
    const Point2D points[]={center+Point2D(0,-14),center+Point2D(29,0),center+Point2D(0,14),center+Point2D(-29,0)};
    for(int i=0;i<4;++i)LogicalSurface->Draw_Line(TacticalRect,points[i],points[(i+1)&3],color);
}
static void Draw() {
    if(!GameExtensions::Modules::LocalViewer()||!MouseCursor||!TacticalMap)return;
    Point2D pixel=MouseCursor->Get_Mouse_Point();
#if defined(YR_X64_DX11)
    if(!YR::Display::Battlefield_Contains(pixel.X,pixel.Y))return;
    if(YR::Display::Battlefield_Active())YR::Display::Battlefield_To_Render(pixel.X,pixel.Y);
#endif
    if(!TacticalRect.Is_Point_Within(pixel))return;
    const Cell cursor=TacticalMap->Pixel_To_Cell(pixel);if(!Map.In_Radar(cursor))return;
    const auto& tile=Map[cursor];char line[180]{};
    LogicalSurface->Fill_Rect_Trans(Rect(TacticalRect.X+4,TacticalRect.Y+142,460,245),RGBClass(0,0,0),65);
    int row=0;
    snprintf(line,sizeof line,"Mouse %d,%d Cell %d,%d Land %d Ramp %d Z %d",pixel.X,pixel.Y,cursor.X,cursor.Y,int(tile.Land),int(tile.Ramp),tile.Get_Height());Text(row++,line);
    snprintf(line,sizeof line,"Level %d Passability %d Region %d Zone %d",tile.GetLevel(),int(tile.Passability),Map.Cell_Region(cursor),Map.Get_Cell_Zone(&cursor));Text(row++,line);
    const int zoneIndex=Map.Get_Cell_Zone_Index(cursor);
    if(Map.CellSubzones && zoneIndex>=0 && zoneIndex<Map.CellZoneCount){const auto& sub=Map.CellSubzones[zoneIndex];
        snprintf(line,sizeof line,"Zone index %d Fine %d Rough %d Coarse %d",zoneIndex,int(sub.SubzoneID[0]),int(sub.SubzoneID[1]),int(sub.SubzoneID[2]));Text(row++,line);}
    snprintf(line,sizeof line,"Ground occupancy %02X Bridge occupancy %02X OccupiedBy %u",unsigned(tile.Flag.Composite),unsigned(tile.BridgeFlag.Composite),tile.OccupiedBy);Text(row++,line);
    snprintf(line,sizeof line,"Visible %d Mapped %d Fog %d Shroud %d Gaps %d",int(tile.IsVisible),int(tile.IsMapped),int(tile.IsFogged),tile.ShroudCounter,tile.GapsCoveringThisCell);Text(row++,line);
    snprintf(line,sizeof line,"Bridge %d Damaged %d Tube %d OccupyHeight %d Radiation %.2f",int(tile.IsBridgeDeck),int(tile.IsBridgeDamaged),int(tile.Tube),tile.Occupier_Height(),tile.RadLevel);Text(row++,line);
    // Only the two local cell chains are inspected, capped to detect cycles/corrupt chains.
    for(int layer=0;layer<2;++layer){auto* object=tile.Cell_Occupier(layer!=0);int count=0;
        while(object&&count<4){const auto* type=object->Class_Of();snprintf(line,sizeof line,"%s occupant %d: %s ID %d",layer?"Bridge":"Ground",count,type?type->Name():"?",object->Fetch_ID());Text(row++,line);object=object->Next; ++count;}}
    const TechnoClass* selected=nullptr;
    if(CurrentObject.Count()&&CurrentObject[0]&&CurrentObject[0]->Is_Techno())selected=static_cast<const TechnoClass*>(CurrentObject[0]);
    if(!selected)selected=tile.Cell_Techno();
    const int green=DSurface::Build_Hicolor_Pixel(RGBClass(40,240,100)),red=DSurface::Build_Hicolor_Pixel(RGBClass(250,70,50)),blue=DSurface::Build_Hicolor_Pixel(RGBClass(80,160,255));
    Diamond(cursor,blue);
    if(GetKeyState(VK_CONTROL)&0x8000){const int zone=Map.Get_Cell_Zone(&cursor);
        for(int y=-4;y<=4;++y)for(int x=-4;x<=4;++x){const Cell at(cursor.X+x,cursor.Y+y);if(Map.In_Radar(at))Diamond(at,Map.Get_Cell_Zone(&at)==zone?green:red);}}

    if(selected&&selected->Is_Foot()){
        const auto& foot=*static_cast<const FootClass*>(selected);Cell cell=foot.Center_Coord().As_Cell();Point2D previous;
        bool have=TacticalMap->Coord_To_Pixel(foot.Center_Coord(),previous);int steps=0;
        for(;steps<24&&steps<CONQUER_PATH_MAX;++steps){const int facing=int(foot.Path[steps]);if(unsigned(facing)>=8)break;
            static constexpr int dx[]={0,1,1,1,0,-1,-1,-1},dy[]={-1,-1,0,1,1,1,0,-1};cell.X+=dx[facing];cell.Y+=dy[facing];
            if(!Map.In_Radar(cell))break;Point2D next;
            if(TacticalMap->Coord_To_Pixel(Map[cell].Center_Coord(),next)){if(have)LogicalSurface->Draw_Line(TacticalRect,previous,next,green);previous=next;have=true;}Diamond(cell,green);}
        snprintf(line,sizeof line,"Stored path steps %d Retries %d Path delay %d",steps,foot.TryTryAgain,int(foot.PathDelay));Text(row++,line);
        if(foot.NavCom){Point2D end;if(TacticalMap->Coord_To_Pixel(foot.NavCom->Center_Coord(),end)&&have)LogicalSurface->Draw_Line(TacticalRect,previous,end,blue);}
        // Shift shows a bounded 9x9 movement preview; this reads native passability only.
        if(GetKeyState(VK_SHIFT)&0x8000){const auto* type=foot.Techno_Type_Class();
            for(int y=-4;y<=4;++y)for(int x=-4;x<=4;++x){const Cell at(cursor.X+x,cursor.Y+y);if(!Map.In_Radar(at))continue;
                const bool clear=Map[at].Is_Clear_To_Move(type->Speed, false,false,-1,type->MZone);Diamond(at,clear?green:red);}}
    }
    Text(row,"Shift: passability. Ctrl: regions. Green: stored path. Blue: destination.");
}
}
